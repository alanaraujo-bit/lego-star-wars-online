/* Ponte jogo <-> rede, na thread do jogo (chamada 1x/quadro no Present).
 *
 * Envio: lê o P1 local (estado + input de puppet.c) e entrega para a rede (net_set_local); a thread de
 * rede manda a send_hz. Os recém-pressionados viram "lotes" numerados (press_seq) que se repetem em
 * vários snapshots até o próximo lote: perder um pacote não perde o pulo. Um novo lote só sai depois
 * de PRESS_HOLD_MS, tempo de pelo menos 2 snapshots; o que for apertado nesse meio entra no próximo.
 *
 * Recebimento (apply_remote=1, mesma fase, P2 local existe):
 *  - puppet=input: o P2 recebe o input remoto (puppet.c) e o jogo anima/move o personagem; aqui só
 *    corrigimos a posição em direção à amostra interpolada (constantes CORR_TAU_S no plano e
 *    CORR_TAU_Y_S na altura, mais lenta para não achatar o pulo do próprio boneco), com salto direto
 *    se o erro passar de SNAP_DIST;
 *  - puppet=pos (ou sem o hook): escreve posição, velocidade e direção no P2 (modo da etapa 6).
 *
 * Fase: o snapshot leva o índice da fase (levels.txt). O cliente com follow_host_level=1 pede a
 * mesma fase do host (FUN_0057a580, como uma porta do hub) quando as duas diferem, fora dos títulos.
 * Avisos: a troca de fase de cada lado vira um evento EV_TEXT no canal confiável e aparece no overlay. */
#include "mod.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PRESS_HOLD_MS 70
#define CORR_TAU_S    0.12f   /* constante de tempo da correção no plano (x, z) */
#define CORR_TAU_Y_S  0.50f   /* e na altura */
#define SNAP_DIST     3.0f    /* acima disso, teleporta */

static SyncView g_view;
static uint32_t s_pend, s_batch, s_batch_ms;
static uint8_t  s_bseq;
static int      s_rx_seq = -1;
static LARGE_INTEGER s_qpf, s_last;
static int      s_last_level = -2;
static uint32_t s_follow_ms, s_notice_ms;
static int      s_rpause;
static char     s_notice[96];

static void notice(uint32_t now, const char *fmt, const char *a, const char *b)
{
    _snprintf(s_notice, sizeof s_notice - 1, fmt, a, b); s_notice[sizeof s_notice - 1] = 0;
    s_notice_ms = now ? now : 1;
    LOG("aviso: %s", s_notice);
}

static void level_events(uint32_t now, int level)
{
    if (level != s_last_level && level >= 0) {              /* a minha fase mudou: avisa o outro */
        char name[32]; game_level_name(level, name, sizeof name);
        char msg[NET_EV_MAX]; int n = _snprintf(msg, sizeof msg - 1, "%s entrou em %s", g_cfg.net_name, name);
        if (n > 0 && s_last_level != -2) net_event_send(EV_TEXT, msg, n);
    }
    s_last_level = level;
    uint8_t type; char buf[NET_EV_MAX + 1]; int len;
    while (net_event_poll(&type, buf, &len)) {
        if (type == EV_TEXT) { buf[len] = 0; notice(now, "%s%s", buf, ""); }
        else if (type == EV_HP && len >= 2) actor_remote_hit((uint8_t)buf[0], (uint8_t)buf[1], now);
        else if (type == EV_SWAP) actor_remote_swap(now);
        else if (type == EV_DMG) actor_remote_dmg(buf, len);
    }
}

static void follow_host(uint32_t now, const NetSnap *r, int level)
{
    if (g_cfg.net_mode != 2 || !g_cfg.net_follow_level) return;
    int want = r->level_idx;
    if (want <= 0 || level <= 0 || want == level || game_level_pending() || now - s_follow_ms < 10000) return;
    s_follow_ms = now;
    char name[32]; game_level_name(want, name, sizeof name);
    if (game_request_level(want)) notice(now, "seguindo o host para %s%s", name, "");
}

static float frame_dt(void)
{
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (!s_qpf.QuadPart) QueryPerformanceFrequency(&s_qpf);
    float dt = s_last.QuadPart ? (float)(now.QuadPart - s_last.QuadPart) / (float)s_qpf.QuadPart : 1.0f / 60;
    s_last = now;
    return dt > 0.1f ? 0.1f : dt;
}

static const char *correct_p2(const NetSnap *r, float dt, float *err_out)
{
    PlayerState p2;
    if (!game_player_state(1, &p2)) return "sem P2 local (F2)";
    float e[3], d2 = 0;
    for (int k = 0; k < 3; k++) { e[k] = r->pos[k] - p2.pos[k]; d2 += e[k] * e[k]; }
    float d = sqrtf(d2);
    *err_out = d;
    if (d > SNAP_DIST) {
        game_player_write(1, r->pos, r->vel, r->yaw);
        return "no P2 (salto)";
    }
    float a = 1.0f - expf(-dt / CORR_TAU_S), ay = 1.0f - expf(-dt / CORR_TAU_Y_S), pos[3];
    for (int k = 0; k < 3; k++) pos[k] = p2.pos[k] + e[k] * (k == 1 ? ay : a);
    game_player_setpos(1, pos);
    return "no P2 (input)";
}

void sync_frame(void)
{
    if (!g_cfg.net_mode) return;
    float dt = frame_dt();
    uint32_t now = net_now_ms();
    PlayerState me; NetSnap s; memset(&s, 0, sizeof s);
    uint32_t level = game_level_hash();
    int level_idx = game_level_index();
    s.level_hash = level; s.level_idx = (int16_t)level_idx;
    level_events(now, level_idx);
    if (game_player_state(0, &me)) {
        s.flags = SNAP_HAS_PLAYER;
        memcpy(s.pos, me.pos, 12); memcpy(s.vel, me.vel, 12);
        s.yaw = me.yaw; s.char_id = me.char_id; s.hp = me.hp;
        actor_local_hp(level_idx > 0 && !game_level_pending(), me.hp);
        if (puppet_ready()) {
            PuppetInput in; puppet_take_local(&in);
            s_pend |= in.pressed;
            if (s_pend && now - s_batch_ms >= PRESS_HOLD_MS) { s_batch = s_pend; s_pend = 0; s_bseq++; s_batch_ms = now; }
            s.held = in.held; s.move_dir = in.dir; s.move_mag = in.mag;
        }
    }
    else actor_local_hp(0, 0);
    s.pressed = s_batch; s.press_seq = s_bseq;

    SyncView v; memset(&v, 0, sizeof v);
    v.valid = net_remote_sample(g_cfg.net_interp_ms, &v.s, &v.buffer_ms);
    {   /* pausa: a do outro abre a daqui; com o jogo parado, nada de botão preso no boneco do outro PC */
        int rp = v.valid && (v.s.flags & SNAP_PAUSED);
        int st = level && level_idx > 0 && !game_level_pending();
        if (rp && !s_rpause) notice(now, "o outro jogador pausou o jogo%s", "", 0);
        s_rpause = rp;
        if (actor_paused()) { s.held = 0; s.move_mag = 0; }
        if (actor_pause(st, rp)) s.flags |= SNAP_PAUSED;
    }
    net_set_local(&s);
    int active = 0;
    PuppetInput rin; memset(&rin, 0, sizeof rin);
    /* fase carregada e estável: há entrada de fase, não é a de títulos, não há troca pedida e o P1 existe */
    int stable = level && level_idx > 0 && !game_level_pending() && (s.flags & SNAP_HAS_PLAYER);
    int want = stable && v.valid && (v.s.flags & SNAP_HAS_PLAYER) && v.s.level_hash == level && g_cfg.net_apply_remote;
    v.join = (g_cfg.net_auto_join && puppet_ready()) ? puppet_autojoin(want, now) : "";
    if (!v.valid)                                   v.applied = "sem dados";
    else if (!(v.s.flags & SNAP_HAS_PLAYER))        v.applied = "remoto sem jogador";
    else if (!stable)                               v.applied = "fase carregando";
    else if (v.s.level_hash != level)               v.applied = "outra fase";
    else if (!g_cfg.net_apply_remote)               v.applied = "apply_remote=0";
    else if (puppet_ready()) {
        rin.held = v.s.held; rin.dir = v.s.move_dir; rin.mag = v.s.move_mag;
        if (s_rx_seq >= 0 && v.s.press_seq != (uint8_t)s_rx_seq) rin.pressed = v.s.pressed;
        v.applied = correct_p2(&v.s, dt, &v.err);
        active = strncmp(v.applied, "sem", 3) != 0;
    }
    else if (game_player_write(1, v.s.pos, v.s.vel, v.s.yaw)) v.applied = "no P2";
    else                                            v.applied = "sem P2 local (F2)";
    v.chr = actor_frame(stable, active, active ? v.s.char_id : -1, g_cfg.net_mode == 2, now);
    if (active) actor_remote_hp(v.s.hp, now);
    actor_view(&v.p1_char, &v.p2_char, &v.p2_hp);
    v.blocked = actor_blocked();
    if (v.valid) { s_rx_seq = v.s.press_seq; follow_host(now, &v.s, level_idx); }   /* lotes vistos fora do boneco não disparam depois */
    if (s_notice_ms && now - s_notice_ms < 6000) memcpy(v.notice, s_notice, sizeof v.notice);
    puppet_set_remote(active, &rin);
    v.puppet_frames = puppet_frames();
    g_view = v;
}

void sync_view(SyncView *v) { *v = g_view; }
