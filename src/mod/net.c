/* Transporte UDP do LSW Online (D-006, docs/rede.md).
 *
 * Uma thread própria cuida do socket: handshake (HELLO com SHA-256 do exe -> WELCOME/REJECT), envio de
 * snapshots a send_hz, PING/PONG para RTT, queda por silêncio de 3 s e reconexão automática do cliente.
 * A thread do jogo só troca dados com ela por net_set_local() e net_remote_sample(), sob uma seção
 * crítica. Os snapshots remotos ficam num anel; a amostragem interpola entre os dois que cercam
 * "agora - interp_ms" no relógio do remetente (deslocamento estimado pelo menor atraso visto). */
#include "mod.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define NET_MAGIC  0x4F57534Cu   /* "LSWO" */
#define NET_PROTO  2   /* 2: NetSnap com input (etapa 7) */
#define TIMEOUT_MS 3000
#define RING       64
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

enum { PK_HELLO = 1, PK_WELCOME, PK_REJECT, PK_SNAP, PK_PING, PK_PONG, PK_EVT, PK_ACK };
enum { REJ_HASH = 1, REJ_PROTO, REJ_FULL };

#pragma pack(push, 1)
typedef struct { uint32_t magic; uint8_t proto, type; uint16_t rsv; uint32_t session; } PkHdr;   /* 12 */
typedef struct { PkHdr h; uint8_t sha[32]; char mod_ver[12]; char name[16]; } PkHello;           /* 72 */
typedef struct { PkHdr h; char name[16]; } PkWelcome;                                              /* 28 */
typedef struct { PkHdr h; uint8_t reason; } PkReject;                                              /* 13 */
typedef struct { PkHdr h; NetSnap s; } PkSnap;                                                     /* 72 */
typedef struct { PkHdr h; uint32_t t_ms; } PkPing;                                                 /* 16 */
typedef struct { PkHdr h; uint8_t count; } PkEvt;          /* + count x (u16 id, u8 type, u8 len, dados) */
typedef struct { PkHdr h; uint16_t next; } PkAck;          /* 14: próximo id esperado (ack cumulativo) */
#pragma pack(pop)

/* ---- canal confiável de eventos (go-back-N com ack cumulativo) ----
 * Cada evento recebe um id de 16 bits. O remetente reenvia, do mais antigo sem ack em diante, a cada
 * EV_RESEND_MS (ou ~1,5 RTT); o destinatário entrega só o id esperado, em ordem, e responde com o
 * próximo id que quer. Duplicados e fora de ordem são descartados (vão chegar de novo). */
#define EVQ           64
#define EV_RESEND_MS  60
#define EV_PKT_MAX    480
typedef struct { uint16_t id; uint8_t type, len, warned, rsv[3]; uint32_t queued_ms; uint8_t data[NET_EV_MAX]; } Ev;
static Ev       g_out[EVQ];  static int g_out_n;  static uint16_t g_out_id = 1;   /* sob g_cs */
static Ev       g_in[EVQ];   static int g_in_n, g_in_head;                        /* sob g_cs */
static uint16_t s_rx_expect = 1;
static uint32_t s_ev_sent_ms;
static int      s_ev_dirty;

typedef struct { NetSnap s; uint32_t recv; } RSnap;

static CRITICAL_SECTION g_cs;
static NetStatus g_st;
static NetSnap   g_local;
static RSnap     g_ring[RING];
static int       g_ring_n, g_ring_head;
static uint32_t  g_last_seq;
static LARGE_INTEGER g_qpf, g_qp0;

/* estado só da thread de rede */
static SOCKET   s_sock = INVALID_SOCKET;
static struct sockaddr_in s_peer;
static int      s_has_peer, s_had_peer, s_is_host, s_give_up, s_wsa_ok;
static volatile LONG s_stop_req;
static HANDLE   s_thread;
static uint32_t s_session, s_last_rx, s_last_hello, s_last_ping, s_retry_at, s_seq;
static uint8_t  s_sha[32];
static char     s_peer_name[17], s_peer_addr[24], s_local_ip[16];

uint32_t net_now_ms(void)
{
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (uint32_t)((c.QuadPart - g_qp0.QuadPart) * 1000 / g_qpf.QuadPart);
}

/* ---- código de sala: IPv4 + porta (48 bits) em base32 Crockford, "XXXXX-XXXXX" ---- */
static const char B32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

void room_encode(uint32_t ip, uint16_t port, char out[12])
{
    uint64_t v = ((uint64_t)ip << 16) | port;
    char t[10];
    for (int i = 9; i >= 0; i--) { t[i] = B32[v & 31]; v >>= 5; }
    memcpy(out, t, 5); out[5] = '-'; memcpy(out + 6, t + 5, 5); out[11] = 0;
}

int room_decode(const char *c, uint32_t *ip, uint16_t *port)
{
    uint64_t v = 0; int n = 0;
    for (; *c; c++) {
        char ch = (char)toupper((unsigned char)*c);
        if (ch == '-' || ch == ' ') continue;
        if (ch == 'O') ch = '0';
        if (ch == 'I' || ch == 'L') ch = '1';
        const char *p = strchr(B32, ch);
        if (!p) return 0;
        v = v * 32 + (uint64_t)(p - B32); n++;
    }
    if (n != 10 || (v >> 48)) return 0;
    *ip = (uint32_t)(v >> 16); *port = (uint16_t)v;
    return 1;
}

/* ---- utilidades ---- */
static int hash_exe(uint8_t out[32])
{
    wchar_t path[MAX_PATH]; GetModuleFileNameW(NULL, path, MAX_PATH);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    BCRYPT_ALG_HANDLE alg; BCRYPT_HASH_HANDLE h; int ok = 0;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0) {
        if (BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0) {
            static uint8_t buf[1 << 16]; DWORD n;
            while (ReadFile(f, buf, sizeof buf, &n, NULL) && n) BCryptHashData(h, buf, n, 0);
            ok = BCryptFinishHash(h, out, 32, 0) == 0;
            BCryptDestroyHash(h);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    CloseHandle(f);
    return ok;
}

static void addr_str(const struct sockaddr_in *a, char *out, size_t n)
{
    char ip[16]; inet_ntop(AF_INET, &a->sin_addr, ip, sizeof ip);
    snprintf(out, n, "%s:%u", ip, ntohs(a->sin_port));
}

/* IP local mais provável de ser alcançável: VPN de LAN (Tailscale 100.64/10, Hamachi 25/8, Radmin 26/8),
 * rede privada, público; loopback por último. */
static uint32_t pick_local_ip(void)
{
    struct in_addr b; if (inet_pton(AF_INET, g_cfg.net_bind, &b) == 1 && b.s_addr) return ntohl(b.s_addr);
    char hn[256]; struct addrinfo hints = {0}, *res, *r; hints.ai_family = AF_INET;
    if (gethostname(hn, sizeof hn) || getaddrinfo(hn, NULL, &hints, &res)) return 0x7F000001;
    uint32_t best = 0x7F000001; int best_sc = -1;
    for (r = res; r; r = r->ai_next) {
        uint32_t ip = ntohl(((struct sockaddr_in *)r->ai_addr)->sin_addr.s_addr);
        int sc = (ip >> 24) == 127 ? 0 :
                 (ip & 0xFFC00000u) == 0x64400000u || (ip >> 24) == 25 || (ip >> 24) == 26 ? 4 :
                 (ip >> 24) == 10 || (ip >> 16) == 0xC0A8 || (ip & 0xFFF00000u) == 0xAC100000u ? 3 :
                 (ip >> 16) == 0xA9FE ? 1 : 2;
        if (sc > best_sc) { best_sc = sc; best = ip; }
    }
    freeaddrinfo(res);
    return best;
}

static void set_state(int state, const char *fmt, ...)
{
    char buf[112]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    EnterCriticalSection(&g_cs);
    int changed = g_st.state != state || strcmp(g_st.text, buf);
    g_st.state = state; strcpy(g_st.text, buf);
    LeaveCriticalSection(&g_cs);
    if (changed) LOG("rede: %s", buf);
}

static void ring_clear(void)
{
    EnterCriticalSection(&g_cs);
    g_ring_n = g_ring_head = 0; g_last_seq = 0;
    LeaveCriticalSection(&g_cs);
}

static void ev_reset(void)          /* nova sessão: ids recomeçam, pendentes velhos não valem mais */
{
    EnterCriticalSection(&g_cs);
    g_out_n = 0; g_out_id = 1; g_in_n = 0; g_in_head = 0;
    g_st.ev_pending = 0; g_st.ev_stalled = 0; s_ev_dirty = 0;
    LeaveCriticalSection(&g_cs);
    s_rx_expect = 1;
}

static void hdr(PkHdr *h, int type)
{
    h->magic = NET_MAGIC; h->proto = NET_PROTO; h->type = (uint8_t)type; h->rsv = 0; h->session = s_session;
}

static void send_to(const void *p, int n, const struct sockaddr_in *a)
{
    if (sendto(s_sock, (const char *)p, n, 0, (const struct sockaddr *)a, sizeof *a) == n) g_st.tx++;
}

static void send_reject(int reason, uint32_t session, const struct sockaddr_in *a)
{
    PkReject r; hdr(&r.h, PK_REJECT); r.h.session = session; r.reason = (uint8_t)reason;
    send_to(&r, sizeof r, a);
}

static void send_hello(void)
{
    PkHello p = {0}; hdr(&p.h, PK_HELLO);
    memcpy(p.sha, s_sha, 32);
    strncpy(p.mod_ver, MOD_VERSION, sizeof p.mod_ver - 1);
    strncpy(p.name, g_cfg.net_name, sizeof p.name - 1);
    send_to(&p, sizeof p, &s_peer);
}

static void connected_text(void)
{
    set_state(NET_CONNECTED, "%s %s com %s (%s)", s_is_host ? "host" : "cliente", "conectado", s_peer_name, s_peer_addr);
}

static void listen_text(const char *why)
{
    char room[12]; room_encode(pick_local_ip(), (uint16_t)g_cfg.net_port, room);
    EnterCriticalSection(&g_cs); strcpy(g_st.room, room); LeaveCriticalSection(&g_cs);
    set_state(NET_LISTEN, "host %s, sala %s (%s:%d)%s", "aguardando", room, s_local_ip, g_cfg.net_port, why);
}

/* ---- recepção ---- */
static void on_packet(const uint8_t *b, int n, const struct sockaddr_in *from, uint32_t now)
{
    if (n < (int)sizeof(PkHdr)) return;
    const PkHdr *h = (const PkHdr *)b;
    if (h->magic != NET_MAGIC) return;
    if (h->proto != NET_PROTO) {
        if (s_is_host && h->type == PK_HELLO) send_reject(REJ_PROTO, h->session, from);
        return;
    }
    g_st.rx++;
    int same = s_has_peer && from->sin_addr.s_addr == s_peer.sin_addr.s_addr && from->sin_port == s_peer.sin_port;

    switch (h->type) {
    case PK_HELLO: {
        if (!s_is_host || n < (int)sizeof(PkHello)) return;
        const PkHello *p = (const PkHello *)b;
        char who[24]; addr_str(from, who, sizeof who);
        int alive = g_st.state == NET_CONNECTED && now - s_last_rx < TIMEOUT_MS;
        if (alive && !same) { send_reject(REJ_FULL, h->session, from); return; }
        if (memcmp(p->sha, s_sha, 32)) {
            LOG("rede: HELLO de %s recusado: exe diferente (hash)", who);
            send_reject(REJ_HASH, h->session, from); return;
        }
        if (!same || h->session != s_session || g_st.state != NET_CONNECTED) {
            if (s_had_peer) g_st.reconnects++;
            s_peer = *from; s_has_peer = s_had_peer = 1; s_session = h->session; ring_clear(); ev_reset();
            memcpy(s_peer_name, p->name, 16); s_peer_name[16] = 0;
            strcpy(s_peer_addr, who);
            LOG("rede: cliente %s (%s, mod %.12s) entrou, sessao %08x", s_peer_name, who, p->mod_ver, s_session);
        }
        s_last_rx = now;
        PkWelcome w = {0}; hdr(&w.h, PK_WELCOME); strncpy(w.name, g_cfg.net_name, sizeof w.name - 1);
        send_to(&w, sizeof w, from);
        connected_text();
        break;
    }
    case PK_WELCOME: {
        if (s_is_host || !same || h->session != s_session || n < (int)sizeof(PkWelcome)) return;
        s_last_rx = now;
        if (g_st.state != NET_CONNECTED) {
            memcpy(s_peer_name, ((const PkWelcome *)b)->name, 16); s_peer_name[16] = 0;
            ring_clear(); ev_reset(); s_last_ping = 0;
            connected_text();
        }
        break;
    }
    case PK_REJECT: {
        if (s_is_host || !same || h->session != s_session || n < (int)sizeof(PkReject)) return;
        int r = ((const PkReject *)b)->reason;
        if (r == REJ_HASH) { s_give_up = 1; set_state(NET_REJECTED, "recusado pelo host: exe diferente (hash)"); }
        else if (r == REJ_PROTO) { s_give_up = 1; set_state(NET_REJECTED, "recusado pelo host: versao do protocolo"); }
        else { s_retry_at = now + 2000; set_state(NET_REJECTED, "sala cheia em %s, tentando de novo", s_peer_addr); }
        break;
    }
    case PK_SNAP: {
        if (!same || h->session != s_session || g_st.state != NET_CONNECTED || n < (int)sizeof(PkSnap)) return;
        s_last_rx = now;
        const NetSnap *sn = &((const PkSnap *)b)->s;
        EnterCriticalSection(&g_cs);
        if (!g_ring_n || (int32_t)(sn->seq - g_last_seq) > 0) {      /* descarta duplicado/fora de ordem */
            g_last_seq = sn->seq;
            g_ring[g_ring_head].s = *sn; g_ring[g_ring_head].recv = now;
            g_ring_head = (g_ring_head + 1) % RING;
            if (g_ring_n < RING) g_ring_n++;
        }
        LeaveCriticalSection(&g_cs);
        break;
    }
    case PK_PING: {
        if (!same || h->session != s_session || n < (int)sizeof(PkPing)) return;
        s_last_rx = now;
        PkPing p = *(const PkPing *)b; p.h.type = PK_PONG; send_to(&p, sizeof p, from);
        break;
    }
    case PK_EVT: {
        if (!same || h->session != s_session || g_st.state != NET_CONNECTED || n < (int)sizeof(PkEvt)) return;
        s_last_rx = now;
        const uint8_t *q = b + sizeof(PkEvt), *end = b + n;
        for (int k = 0; k < ((const PkEvt *)b)->count && q + 4 <= end; k++) {
            uint16_t id; memcpy(&id, q, 2);
            uint8_t type = q[2], len = q[3];
            if (len > NET_EV_MAX || q + 4 + len > end) break;
            if (id == s_rx_expect) {
                EnterCriticalSection(&g_cs);
                if (g_in_n < EVQ) {
                    Ev *e = &g_in[(g_in_head + g_in_n) % EVQ];
                    e->id = id; e->type = type; e->len = len; memcpy(e->data, q + 4, len);
                    g_in_n++; s_rx_expect++; g_st.ev_rx++;
                }
                LeaveCriticalSection(&g_cs);   /* fila cheia: não confirma; o remetente reenvia */
            }
            q += 4 + len;
        }
        PkAck a; hdr(&a.h, PK_ACK); a.next = s_rx_expect; send_to(&a, sizeof a, from);
        break;
    }
    case PK_ACK: {
        if (!same || h->session != s_session || g_st.state != NET_CONNECTED || n < (int)sizeof(PkAck)) return;
        s_last_rx = now;
        uint16_t next = ((const PkAck *)b)->next;
        EnterCriticalSection(&g_cs);
        int k = 0;
        while (k < g_out_n && (int16_t)(g_out[k].id - next) < 0) k++;   /* ids < next estão confirmados */
        if (k) { memmove(g_out, g_out + k, (size_t)(g_out_n - k) * sizeof(Ev)); g_out_n -= k; }
        g_st.ev_pending = (uint16_t)g_out_n;
        g_st.ev_stalled = (g_out_n && now - g_out[0].queued_ms >= 5000) ? 1 : 0;
        LeaveCriticalSection(&g_cs);
        break;
    }
    case PK_PONG: {
        if (!same || h->session != s_session || n < (int)sizeof(PkPing)) return;
        s_last_rx = now;
        int rtt = (int)(now - ((const PkPing *)b)->t_ms);
        g_st.rtt_ms = g_st.rtt_ms ? (g_st.rtt_ms * 3 + rtt) / 4 : rtt;
        break;
    }
    }
}

static uint32_t new_session(void)
{
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (uint32_t)(c.QuadPart * 2654435761u) ^ GetCurrentProcessId() ^ 0x5A5A0000u;
}

static int resolve_target(void)
{
    char host[64]; strncpy(host, g_cfg.net_connect, sizeof host - 1); host[63] = 0;
    uint32_t ip; uint16_t port;
    memset(&s_peer, 0, sizeof s_peer); s_peer.sin_family = AF_INET;
    if (!strchr(host, '.') && room_decode(host, &ip, &port)) {
        s_peer.sin_addr.s_addr = htonl(ip); s_peer.sin_port = htons(port);
    } else {
        char *colon = strrchr(host, ':'); int p = g_cfg.net_port;
        if (colon) { *colon = 0; p = atoi(colon + 1); }
        struct addrinfo hints = {0}, *res; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
        if (!host[0] || getaddrinfo(host, NULL, &hints, &res)) return 0;
        s_peer.sin_addr = ((struct sockaddr_in *)res->ai_addr)->sin_addr;
        s_peer.sin_port = htons((u_short)p);
        freeaddrinfo(res);
    }
    s_has_peer = 1;
    addr_str(&s_peer, s_peer_addr, sizeof s_peer_addr);
    return 1;
}

static void send_events(uint32_t now)
{
    uint8_t pkt[EV_PKT_MAX]; PkEvt *p = (PkEvt *)pkt; int n = sizeof(PkEvt), cnt = 0, resent = 0;
    EnterCriticalSection(&g_cs);
    s_ev_dirty = 0;
    for (int k = 0; k < g_out_n && cnt < 255; k++) {
        const Ev *e = &g_out[k];
        if (n + 4 + e->len > EV_PKT_MAX) break;
        memcpy(pkt + n, &e->id, 2); pkt[n + 2] = e->type; pkt[n + 3] = e->len; memcpy(pkt + n + 4, e->data, e->len);
        n += 4 + e->len; cnt++;
        if (e->type & 0x80) resent++;
    }
    for (int k = 0; k < cnt; k++) g_out[k].type |= 0x80;          /* marca "já enviado" (bit alto, só local) */
    g_st.ev_resent += (uint32_t)resent;
    g_st.ev_pending = (uint16_t)g_out_n;
    int warn_id = -1; uint8_t warn_type = 0; uint32_t warn_age = 0; int warn_n = g_out_n;
    if (g_out_n && (int32_t)(now - g_out[0].queued_ms) >= 5000) {
        g_st.ev_stalled = 1;
        if (!g_out[0].warned) {
            g_out[0].warned = 1;
            warn_id = g_out[0].id; warn_type = g_out[0].type & 0x7F; warn_age = now - g_out[0].queued_ms;
        }
    } else {
        g_st.ev_stalled = 0;
    }
    LeaveCriticalSection(&g_cs);
    if (warn_id >= 0) {
        LOG("rede: aviso — evento pendente id %d (tipo %u) sem ACK ha %u ms (fila %d, rx_expect %u, sessao %08x)",
            warn_id, warn_type, warn_age, warn_n, s_rx_expect, s_session);
    }
    if (!cnt) return;
    for (int k = 0, q = sizeof(PkEvt); k < cnt; k++) { pkt[q + 2] &= 0x7F; q += 4 + pkt[q + 3]; }
    hdr(&p->h, PK_EVT); p->count = (uint8_t)cnt;
    send_to(pkt, n, &s_peer);
    s_ev_sent_ms = now;
}

static DWORD WINAPI net_thread(LPVOID unused)
{
    (void)unused;
    if (!s_wsa_ok) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa)) { set_state(NET_ERROR, "erro: WSAStartup"); return 0; }
        s_wsa_ok = 1;
    }
    if (!hash_exe(s_sha)) { set_state(NET_ERROR, "erro: nao consegui ler o exe para o hash"); return 0; }
    LOG("rede: SHA-256 do exe %02X%02X%02X%02X...%02X%02X", s_sha[0], s_sha[1], s_sha[2], s_sha[3], s_sha[30], s_sha[31]);

    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock == INVALID_SOCKET) { set_state(NET_ERROR, "erro: socket %d", WSAGetLastError()); return 0; }
    u_long nb = 1; ioctlsocket(s_sock, FIONBIO, &nb);
    BOOL off = FALSE; DWORD br;   /* sem isto o Windows devolve WSAECONNRESET depois de um ICMP "porta fechada" */
    WSAIoctl(s_sock, SIO_UDP_CONNRESET, &off, sizeof off, NULL, 0, &br, NULL, NULL);

    struct sockaddr_in me = {0}; me.sin_family = AF_INET;
    if (inet_pton(AF_INET, g_cfg.net_bind, &me.sin_addr) != 1) me.sin_addr.s_addr = INADDR_ANY;
    me.sin_port = htons(s_is_host ? (u_short)g_cfg.net_port : 0);
    if (bind(s_sock, (struct sockaddr *)&me, sizeof me)) {
        set_state(NET_ERROR, "erro: porta %s:%d ocupada (%d)", g_cfg.net_bind, s_is_host ? g_cfg.net_port : 0, WSAGetLastError());
        closesocket(s_sock); s_sock = INVALID_SOCKET;
        return 0;
    }
    { struct in_addr a; a.s_addr = htonl(pick_local_ip()); inet_ntop(AF_INET, &a, s_local_ip, sizeof s_local_ip); }

    if (s_is_host) listen_text("");
    else {
        if (!resolve_target()) {
            set_state(NET_ERROR, "erro: connect=\"%s\" invalido", g_cfg.net_connect);
            closesocket(s_sock); s_sock = INVALID_SOCKET;
            return 0;
        }
        s_session = new_session();
        set_state(NET_CONNECTING, "cliente conectando a %s", s_peer_addr);
    }

    const uint32_t interval = 1000u / (uint32_t)g_cfg.net_send_hz;
    uint32_t next_snap = net_now_ms();
    while (!s_stop_req) {
        uint32_t now = net_now_ms();
        for (;;) {
            uint8_t buf[512]; struct sockaddr_in from; int fl = sizeof from;
            int n = recvfrom(s_sock, (char *)buf, sizeof buf, 0, (struct sockaddr *)&from, &fl);
            if (n <= 0) break;
            on_packet(buf, n, &from, now);
        }

        if (g_st.state == NET_CONNECTED && now - s_last_rx > TIMEOUT_MS) {
            ring_clear(); ev_reset();
            if (s_is_host) { s_has_peer = 0; listen_text(", o cliente caiu"); }
            else {
                g_st.reconnects++; s_session = new_session();
                set_state(NET_CONNECTING, "sem resposta de %s, reconectando", s_peer_addr);
            }
        }
        if (!s_is_host && !s_give_up && g_st.state != NET_CONNECTED && (int32_t)(now - s_retry_at) >= 0 &&
            now - s_last_hello >= 500) {
            send_hello(); s_last_hello = now;
        }
        if (g_st.state == NET_CONNECTED) {
            if ((int32_t)(now - next_snap) >= 0) {
                PkSnap p; hdr(&p.h, PK_SNAP);
                EnterCriticalSection(&g_cs); p.s = g_local; LeaveCriticalSection(&g_cs);
                p.s.seq = ++s_seq; p.s.t_ms = now;
                send_to(&p, sizeof p, &s_peer);
                next_snap += interval;
                if ((int32_t)(now - next_snap) > 0) next_snap = now + interval;
            }
            uint32_t resend = (uint32_t)(g_st.rtt_ms * 3 / 2 + 20);
            if (resend < EV_RESEND_MS) resend = EV_RESEND_MS;
            if (s_ev_dirty || now - s_ev_sent_ms >= resend) send_events(now);
            if (now - s_last_ping >= 1000) {
                PkPing p; hdr(&p.h, PK_PING); p.t_ms = now; send_to(&p, sizeof p, &s_peer); s_last_ping = now;
            }
        }
        fd_set rs; FD_ZERO(&rs); FD_SET(s_sock, &rs);
        struct timeval tv = {0, 4000};
        select(0, &rs, NULL, NULL, &tv);
    }
    if (s_sock != INVALID_SOCKET) { closesocket(s_sock); s_sock = INVALID_SOCKET; }
    return 0;
}

static void net_stop(void)
{
    if (s_thread) {
        s_stop_req = 1;
        WaitForSingleObject(s_thread, 2000);
        CloseHandle(s_thread);
        s_thread = NULL;
    }
    ring_clear(); ev_reset();
    s_has_peer = s_had_peer = s_give_up = 0;
    s_session = s_last_rx = s_last_hello = s_last_ping = s_retry_at = s_seq = 0;
    s_peer_name[0] = s_peer_addr[0] = s_local_ip[0] = 0;
    EnterCriticalSection(&g_cs);
    g_st.state = NET_OFF;
    strcpy(g_st.text, "desligada (F8 abre o menu online)");
    g_st.room[0] = 0; g_st.rtt_ms = 0;
    g_st.rx = g_st.tx = g_st.reconnects = 0;
    g_st.ev_tx = g_st.ev_rx = g_st.ev_resent = 0;
    g_st.ev_pending = g_st.ev_stalled = 0;
    LeaveCriticalSection(&g_cs);
}

void net_begin(int mode, const char *connect_str)
{
    net_stop();
    g_cfg.net_mode = mode;
    if (connect_str) {
        strncpy(g_cfg.net_connect, connect_str, sizeof g_cfg.net_connect - 1);
        g_cfg.net_connect[sizeof g_cfg.net_connect - 1] = 0;
    }
    if (!mode) { LOG("rede: desligada pelo menu"); return; }
    s_is_host = mode == 1;
    s_stop_req = 0;
    EnterCriticalSection(&g_cs);
    g_st.state = NET_CONNECTING; strcpy(g_st.text, "iniciando");
    LeaveCriticalSection(&g_cs);
    s_thread = CreateThread(NULL, 0, net_thread, NULL, 0, NULL);
    LOG("rede: modo %s, porta %d, bind %s, connect \"%s\", %d Hz, interp %d ms", s_is_host ? "host" : "cliente",
        g_cfg.net_port, g_cfg.net_bind, g_cfg.net_connect, g_cfg.net_send_hz, g_cfg.net_interp_ms);
}

void net_start(void)
{
    InitializeCriticalSection(&g_cs);
    QueryPerformanceFrequency(&g_qpf); QueryPerformanceCounter(&g_qp0);
    if (!g_cfg.net_mode) {
        g_st.state = NET_OFF; strcpy(g_st.text, "desligada (F8 abre o menu online)");
        return;
    }
    net_begin(g_cfg.net_mode, NULL);
}

void net_status(NetStatus *out)
{
    EnterCriticalSection(&g_cs); *out = g_st; LeaveCriticalSection(&g_cs);
}

int net_event_send(uint8_t type, const void *data, int len)
{
    if (len < 0 || len > NET_EV_MAX || (type & 0x80)) return 0;
    int ok = 0;
    EnterCriticalSection(&g_cs);
    if (g_st.state == NET_CONNECTED && g_out_n < EVQ) {
        Ev *e = &g_out[g_out_n++];
        e->id = g_out_id++; e->type = type; e->len = (uint8_t)len; e->warned = 0; e->queued_ms = net_now_ms();
        memcpy(e->data, data, (size_t)len);
        g_st.ev_tx++; g_st.ev_pending = (uint16_t)g_out_n; s_ev_dirty = 1; ok = 1;
    }
    LeaveCriticalSection(&g_cs);
    return ok;
}

int net_event_poll(uint8_t *type, void *data, int *len)
{
    int ok = 0;
    EnterCriticalSection(&g_cs);
    if (g_in_n) {
        const Ev *e = &g_in[g_in_head];
        *type = e->type; *len = e->len; memcpy(data, e->data, e->len);
        g_in_head = (g_in_head + 1) % EVQ; g_in_n--; ok = 1;
    }
    LeaveCriticalSection(&g_cs);
    return ok;
}

void net_set_local(const NetSnap *s)
{
    EnterCriticalSection(&g_cs); g_local = *s; LeaveCriticalSection(&g_cs);
}

static RSnap *ring_at(int i) { return &g_ring[(g_ring_head - g_ring_n + i + RING) % RING]; }

static uint16_t lerp_yaw(uint16_t a, uint16_t b, float t)
{
    int16_t d = (int16_t)(b - a);
    return (uint16_t)(a + (int)(d * t));
}

int net_remote_sample(int interp_ms, NetSnap *out, int *buffer_ms)
{
    int ok = 0;
    EnterCriticalSection(&g_cs);
    if (g_st.state == NET_CONNECTED && g_ring_n) {
        int64_t now = net_now_ms(), off = INT64_MAX;
        for (int i = 0; i < g_ring_n; i++) {                 /* menor atraso visto = melhor estimativa do relógio */
            int64_t o = (int64_t)ring_at(i)->recv - ring_at(i)->s.t_ms;
            if (o < off) off = o;
        }
        int64_t t = now - off - interp_ms;
        RSnap *a = NULL, *b = NULL, *newest = ring_at(g_ring_n - 1);
        for (int i = 0; i < g_ring_n; i++) {
            if ((int64_t)ring_at(i)->s.t_ms <= t) { a = ring_at(i); b = i + 1 < g_ring_n ? ring_at(i + 1) : NULL; }
        }
        if (!a) *out = ring_at(0)->s;                         /* antes do mais antigo: segura */
        else if (!b) {                                        /* depois do mais novo: extrapola até 150 ms */
            *out = newest->s;
            float dt = (float)((t - newest->s.t_ms) > 150 ? 150 : (t - newest->s.t_ms)) / 1000.0f;
            for (int k = 0; k < 3; k++) out->pos[k] += out->vel[k] * dt;
        } else {
            float f = (float)(t - a->s.t_ms) / (float)(b->s.t_ms - a->s.t_ms ? b->s.t_ms - a->s.t_ms : 1);
            *out = f < 0.5f ? a->s : b->s;
            for (int k = 0; k < 3; k++) {
                out->pos[k] = a->s.pos[k] + (b->s.pos[k] - a->s.pos[k]) * f;
                out->vel[k] = a->s.vel[k] + (b->s.vel[k] - a->s.vel[k]) * f;
            }
            out->yaw = lerp_yaw(a->s.yaw, b->s.yaw, f);
        }
        if (buffer_ms) *buffer_ms = (int)((int64_t)newest->s.t_ms - t);
        ok = 1;
    }
    LeaveCriticalSection(&g_cs);
    return ok;
}
