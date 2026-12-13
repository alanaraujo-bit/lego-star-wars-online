/* LSW Online — DLL do mod (proxy dinput8.dll, 32 bits).
 * Cabeçalho comum: log, configuração, acesso ao jogo, patches e hooks.
 * Endereços em VA (exe sem ASLR, base 0x400000). Ver research/08 e research/09. */
#pragma once
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdint.h>

#define MOD_NAME    "LSW Online"
#define MOD_VERSION "0.4.0"
#define MOD_MARKER  "LSW-ONLINE-MOD"   /* o instalador procura esta marca antes de apagar a DLL */

/* ---- log.c ---- */
void log_open(const wchar_t *path, int enabled);
void logf_(const char *fmt, ...);
#define LOG(...) logf_(__VA_ARGS__)

/* ---- config.c ---- */
typedef struct {
    int log;                    /* [mod] log */
    int overlay;                /* [overlay] enabled: começa visível */
    int follow_slot;            /* [camera] follow_slot: -1 original, 0 = P1, 1 = P2 */
    int screen_limit_off;       /* [camera] screen_limit_off: 1 desliga FUN_00415770 */
    int keep_running_unfocused; /* [window] keep_running_unfocused: como -NoFocus_Process */
    int windowed;               /* [window] windowed: 1 = roda em janela desde o início */
    int  net_mode;              /* [net] mode: 0 off, 1 host, 2 client */
    int  net_port;              /* [net] port (host escuta; cliente usa se connect não disser) */
    char net_connect[64];       /* [net] connect: IP[:porta] ou código de sala */
    char net_bind[32];          /* [net] bind: endereço local (0.0.0.0; 127.0.0.1 para teste local) */
    char net_name[16];          /* [net] name: nome do jogador */
    int  net_send_hz;           /* [net] send_hz: snapshots por segundo (20-60) */
    int  net_interp_ms;         /* [net] interp_ms: atraso de interpolação do remoto */
    int  net_apply_remote;      /* [net] apply_remote: 1 = o P2 local vira o boneco do remoto */
    int  net_follow_level;      /* [net] follow_host_level: 1 = o cliente vai para a fase do host */
    int  net_auto_join;         /* [net] auto_join: 1 = o P2 entra/sai sozinho conforme o remoto */
    int  net_puppet_input;      /* [net] puppet: input (1) = boneco movido pelo input remoto + correção; pos (0) */
} Config;
extern Config g_cfg;
extern wchar_t g_game_dir[MAX_PATH];
void config_load(const wchar_t *ini_path);

/* ---- game.c ---- */
int  game_identify(void);                      /* 1 se é a build-alvo (D-001) */
int  safe_read(const void *addr, void *out, size_t n);
uint8_t *aob_unique(const char *sig);           /* 1 ocorrência no .text ou NULL */
int  write_code(uint8_t *at, const uint8_t *data, size_t n);
int  patches_init(void);                       /* acha os sítios por AOB e confere os bytes */
int  patch_camera(int slot);                   /* slot -1 restaura o original */
int  patch_screen_limit(int off);              /* 1 desliga, 0 restaura */
int  patch_camera_slot(void);                  /* slot atualmente aplicado (-1 = original) */
int  patch_screen_limit_state(void);           /* 1 desligado */
void game_tick(void);                          /* chamado 1x/quadro no Present */

typedef struct {
    int   valid;
    char  level[96];
    int   nplayers;
    int   has[2];
    float pos[2][3];
    float cam_pos[3];
    int   cam_mode;
} GameView;
void game_read(GameView *v);

typedef struct {               /* estado de um jogador lido do GameObj (research/02) */
    float    pos[3], vel[3];
    uint16_t yaw;              /* +0x58, 0x10000 = 360° */
    int16_t  char_id;          /* +0x1064 */
    int8_t   hp;               /* +0x107F */
} PlayerState;
int      game_player_state(int slot, PlayerState *ps);     /* 0 se o jogador não existe */
int      game_player_write(int slot, const float pos[3], const float vel[3], uint16_t yaw);
int      game_player_setpos(int slot, const float pos[3]);
uint32_t game_level_hash(void);                            /* FNV-1a do caminho da fase; 0 = nenhuma */
int      game_level_index(void);                           /* índice em levels.txt; -1 = nenhuma; 0 = títulos */
int      game_level_name(int idx, char *out, int n);
int      game_level_pending(void);                         /* 1 com uma troca de fase pedida */
int      game_request_level(int idx);                      /* pede a troca (como uma porta do hub) */
int      safe_write(void *addr, const void *src, size_t n);

/* ---- net.c: transporte UDP (docs/rede.md) ---- */
#pragma pack(push, 1)
typedef struct {               /* 60 bytes; mesmo layout em tools/netpeer.py */
    uint32_t seq, t_ms, level_hash;
    uint16_t flags, yaw;
    int16_t  char_id;
    int8_t   hp;
    uint8_t  rsv;
    float    pos[3], vel[3];
    uint32_t held;             /* botões mantidos do P1 remoto (sem os direcionais) */
    uint32_t pressed;          /* lote de botões recém-pressionados, identificado por press_seq */
    uint16_t move_dir;         /* direção do analógico em coordenadas de mundo (0x10000 = 360°) */
    uint8_t  move_mag;         /* intensidade do analógico, 0..255 */
    uint8_t  press_seq;        /* muda a cada novo lote de "pressed" (repetido em vários snapshots) */
    int16_t  level_idx;        /* índice da fase em levels.txt (entrada +0x62); -1 = nenhuma */
    uint16_t rsv2;
} NetSnap;
#pragma pack(pop)
#define SNAP_HAS_PLAYER 1
#define SNAP_PAUSED     2   /* o jogador desse PC abriu o menu de pausa */

enum { NET_OFF, NET_LISTEN, NET_CONNECTING, NET_CONNECTED, NET_REJECTED, NET_ERROR };
typedef struct {
    int      state;
    char     text[112];        /* linha pronta para o overlay */
    char     room[16];         /* host: código de sala */
    int      rtt_ms;
    uint32_t rx, tx, reconnects;
    uint32_t ev_tx, ev_rx, ev_resent;   /* canal confiável de eventos */
    uint16_t ev_pending, ev_stalled;    /* eventos na fila de saída; stalled = pendente >= 5 s */
} NetStatus;
#define NET_EV_MAX 200          /* bytes de dados por evento */
enum { EV_TEXT = 1, EV_HP = 2, EV_SWAP = 3, EV_DMG = 4 }; /* bit 0x80 reservado; EV_HP: u8 vida antes, u8 depois; EV_SWAP: sem dados */
#pragma pack(push, 1)
typedef struct {               /* EV_DMG: golpe do P1 de quem manda num inimigo (24 bytes) */
    int16_t  char_id;
    uint8_t  before, after;    /* vida do inimigo antes/depois no PC de quem bateu */
    uint32_t flags;            /* flags do golpe (FUN_00438230) */
    float    pos[3];           /* posição do inimigo */
    uint32_t rsv;
} NetDmg;
#pragma pack(pop)
void     net_start(void);
void     net_begin(int mode, const char *connect_str);     /* inicia/reinicia rede em runtime (0 = off, 1 = host, 2 = client) */
void     net_status(NetStatus *out);
void     net_set_local(const NetSnap *s);                  /* thread do jogo */
int      net_event_send(uint8_t type, const void *data, int len);   /* 0 se fila cheia/desconectado */
int      net_event_poll(uint8_t *type, void *data, int *len);       /* 1 se havia evento */
int      net_remote_sample(int interp_ms, NetSnap *out, int *buffer_ms);
uint32_t net_now_ms(void);
void     room_encode(uint32_t ip, uint16_t port, char out[12]);
int      room_decode(const char *code, uint32_t *ip, uint16_t *port);

/* ---- sync.c: ponte jogo <-> rede (thread do jogo, 1x/quadro) ---- */
typedef struct {
    int      valid;            /* há snapshot remoto */
    NetSnap  s;                /* remoto interpolado */
    int      buffer_ms;
    const char *applied;       /* o que aconteceu com o P2 local */
    float    err;              /* distância P2 local -> amostra remota antes da correção */
    uint32_t puppet_frames;    /* quadros em que o P2 recebeu input remoto */
    const char *join;          /* estado da entrada automática do P2 */
    char     notice[96];       /* último aviso (evento EV_TEXT ou do próprio mod), some em 6 s */
    const char *chr;           /* estado do espelho de personagem (actor.c) */
    int      p1_char, p2_char, p2_hp;
    uint32_t blocked;          /* golpes locais no boneco ignorados */
} SyncView;
void sync_frame(void);
void sync_view(SyncView *v);

/* ---- puppet.c: input do personagem (hook de FUN_00416190, research/03) ---- */
typedef struct {
    uint32_t held, pressed;    /* pressed: acumulado desde a última leitura */
    uint16_t dir;              /* mundo */
    uint8_t  mag;
} PuppetInput;
int  puppet_init(void);                        /* acha FUN_00416190 e desvia as 2 chamadas */
int  puppet_ready(void);
void puppet_take_local(PuppetInput *out);      /* input do P1 local; zera o acumulado de pressed */
void puppet_set_remote(int active, const PuppetInput *in);  /* in->pressed: aplicado uma vez */
uint32_t puppet_frames(void);                  /* quantas vezes o P2 recebeu input remoto */
const char *puppet_autojoin(int want, uint32_t now_ms);  /* põe/tira o P2 do jogo conforme o remoto */

/* ---- actor.c: personagem e vida do boneco (research/10) ---- */
int  actor_init(void);                         /* desvia FUN_00438230 (dano de personagem) */
const char *actor_frame(int stable, int guard, int remote_char, int client, uint32_t now);
uint32_t actor_tag_mask(void);                 /* botão de troca: não vai para o boneco */
uint32_t actor_blocked(void);
void actor_remote_swap(uint32_t now);
void actor_remote_dmg(const void *data, int len);  /* EV_DMG */
int  actor_pause(int stable, int remote_paused);   /* retorna 1 se o jogador daqui pausou */
int  actor_paused(void);
void actor_npc_stats(uint32_t *tx, uint32_t *rx, uint32_t *miss, uint32_t *blocked);           /* EV_SWAP: o outro jogador pediu troca com o boneco dele */
void actor_local_hp(int has, int hp);          /* P1 local: perdas de vida viram EV_HP */
void actor_remote_hit(int before, int after, uint32_t now);
void actor_remote_hp(int hp, uint32_t now);
void actor_view(int *p1c, int *p2c, int *p2hp);
/* ---- text.c: tradução pt-BR por sobreposição de arquivos (D-013) ---- */
void text_init(void);

/* ---- d3d9hook.c ---- */
int d3d9hook_install(void);
