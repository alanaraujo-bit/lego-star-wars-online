/* Ponte jogo <-> rede, na thread do jogo (chamada 1x/quadro no Present).
 *
 * - Lê o P1 local e entrega para a rede (net_set_local); a thread de rede manda a send_hz.
 * - Amostra o remoto interpolado e, se apply_remote=1, os dois estão na mesma fase e o P2 local existe,
 *   escreve posição, velocidade e direção no P2: o P2 local vira o "boneco" do jogador remoto.
 *   Escrever a velocidade junto mantém a integração do jogo (pos += vel*dt) coerente até o próximo quadro.
 * Animação, personagem, vida e eventos ficam para a etapa 7. */
#include "mod.h"
#include <string.h>

static SyncView g_view;

void sync_frame(void)
{
    if (!g_cfg.net_mode) return;
    PlayerState me; NetSnap s; memset(&s, 0, sizeof s);
    uint32_t level = game_level_hash();
    s.level_hash = level;
    if (game_player_state(0, &me)) {
        s.flags = SNAP_HAS_PLAYER;
        memcpy(s.pos, me.pos, 12); memcpy(s.vel, me.vel, 12);
        s.yaw = me.yaw; s.char_id = me.char_id; s.hp = me.hp;
    }
    net_set_local(&s);

    SyncView v; memset(&v, 0, sizeof v);
    v.valid = net_remote_sample(g_cfg.net_interp_ms, &v.s, &v.buffer_ms);
    if (!v.valid)                                   v.applied = "sem dados";
    else if (!(v.s.flags & SNAP_HAS_PLAYER))        v.applied = "remoto sem jogador";
    else if (v.s.level_hash != level)               v.applied = "outra fase";
    else if (!g_cfg.net_apply_remote)               v.applied = "apply_remote=0";
    else if (game_player_write(1, v.s.pos, v.s.vel, v.s.yaw)) v.applied = "no P2";
    else                                            v.applied = "sem P2 local (F2)";
    g_view = v;
}

void sync_view(SyncView *v) { *v = g_view; }
