/* Personagem e vida do boneco (etapa 7, parte 2; research/10).
 *
 * Personagem: o P2 local tem de ser o mesmo personagem (char_id, GameObj+0x1064) que o P1 do outro
 * PC. A troca usa o caminho que o próprio jogo usa para trocar dois jogadores humanos: em
 * FUN_00434a20 (update do grupo), com [0x87A7F4] = 1, o jogo chama FUN_004876a0(A, B, 0, 0, 1) para
 * A = [0x87A7E8] e B = [0x87A7EC] (A passa o controle, o bit de humano e a vida para B), toca o som,
 * acerta a câmera e o HUD. Serve também para um humano e um membro do grupo controlado pela IA, que
 * é a troca normal (tecla K). Se o personagem pedido é o do próprio P1 (os dois escolheram o mesmo,
 * ou o começo da fase, quando os dois PCs têm o slot 0 no P1), quem cede é o cliente: troca P1 e P2.
 * A tecla de troca do remoto não é repassada ao boneco (puppet.c): só esta função troca o P2.
 *
 * Vida: cada PC manda na vida do próprio P1. O boneco fica imune ao dano local (desvio de
 * FUN_00438230, a função de dano de personagem) e cada perda de vida do remoto chega como evento
 * EV_HP pelo canal confiável; aqui ela é repetida no boneco com a mesma função, sem atacante, para o
 * jogo mostrar o golpe, piscar e, se chegar a 0, desmontar e renascer. Ganhos de vida (corações,
 * renascer) vêm do snapshot e são escritos direto. Tudo roda na thread do jogo. */
#include "mod.h"
#include <string.h>

#define A_P1        0x93D830u
#define A_P2        0x93D834u
#define A_NPLAYERS  0x93D838u
#define A_SLOTS     0x93D810u   /* GameObj* por slot (8) */
#define A_TAG_A     0x87A7E8u   /* troca entre jogadores: A passa o controle para B */
#define A_TAG_B     0x87A7ECu
#define A_TAG_T     0x87A7F0u   /* float: prazo do pedido */
#define A_TAG_OK    0x87A7F4u   /* 1 = aceito: troca no próximo update do grupo */
#define A_TAG_MASK  0x802284u   /* máscara do botão de troca (K no teclado 1) */
#define OFF_FLAGS   0x1FC
#define OFF_CHAR    0x1064
#define OFF_HPMAX   0x107E
#define OFF_HP      0x107F
#define OFF_INVULN  0x1010      /* float > 0: FUN_00438230 ignora o golpe */
#define TRY_MS      600
#define SWAP_WIN_MS 2500        /* os dois pedidos de troca entre jogadores têm de cair nessa janela */
#define SWAP_HOLD_MS 1500       /* depois da troca, o espelho espera o snapshot do outro chegar */
#define HP_QUIET_MS 700

#define U32(a) (*(volatile uint32_t *)(a))
#define S16(a) (*(volatile int16_t *)(a))
#define S8(a)  (*(volatile int8_t *)(a))

typedef void (__cdecl *DamageFn)(uint32_t atk, uint32_t victim, int dmg, uint32_t flags, int p5);
static DamageFn s_dmg;            /* trampolim: entra na original depois do desvio */
static int      s_ready, s_guard, s_allow;
static uint32_t s_blocked;
static uint32_t s_try_ms, s_hp_ev_ms;
static int      s_last_hp = -1;
static struct { uint32_t p1, p2; int hp1, hp2; float pos[3]; uint32_t ms; } s_yield;
static uint32_t s_own_req_ms, s_rem_req_ms, s_hswap_ms;   /* troca entre os dois jogadores */
static int      s_own_req;

static void __cdecl hk_damage(uint32_t atk, uint32_t victim, int dmg, uint32_t flags, int p5)
{
    if (s_guard && !s_allow && victim && victim == U32(A_P2) && victim != U32(A_P1)) { s_blocked++; return; }
    s_dmg(atk, victim, dmg, flags, p5);
}

int actor_init(void)
{
    /* FUN_00438230: sub esp,4Ch / mov eax,[829570h] (8 bytes copiados para o trampolim) */
    uint8_t *fn = aob_unique("83 EC 4C A1 70 95 82 00 33 C4 89 44 24 48 55 8B 6C 24 54 56 8B 74 24 5C 57 33 FF 3B F7");
    if (!fn) { LOG("actor: FUN_00438230 nao encontrada"); return 0; }
    uint8_t *tr = VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return 0;
    memcpy(tr, fn, 8);
    tr[8] = 0xE9; int32_t rel = (int32_t)((fn + 8) - (tr + 13)); memcpy(tr + 9, &rel, 4);
    s_dmg = (DamageFn)tr;
    uint8_t jmp[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
    rel = (int32_t)((uint8_t *)hk_damage - (fn + 5)); memcpy(jmp + 1, &rel, 4);
    if (!write_code(fn, jmp, 8)) { LOG("actor: falha ao desviar FUN_00438230"); return 0; }
    s_ready = 1;
    LOG("actor: dano desviado (FUN_00438230 em %p, trampolim %p)", fn, tr);
    return 1;
}

uint32_t actor_tag_mask(void) { return U32(A_TAG_MASK); }
uint32_t actor_blocked(void)  { return s_blocked; }

static int tag_ok(uint32_t o)    /* as condições de FUN_00434a20 para os dois lados da troca */
{
    uint32_t f = U32(o + OFF_FLAGS);
    return (f & 1) && (f & 0x1000) && !*(volatile uint8_t *)(o + 0x28B) && !(*(volatile uint8_t *)(o + 0x7C5) & 2);
}

static void request_swap(uint32_t a, uint32_t b)
{
    U32(A_TAG_A) = a; U32(A_TAG_B) = b;
    *(volatile float *)A_TAG_T = 1.0f;
    U32(A_TAG_OK) = 1;
}

static int pair(uint32_t *p1, uint32_t *p2)
{
    *p1 = U32(A_P1); *p2 = U32(A_P2);
    return *p1 && *p2 && *p1 != *p2 && U32(A_NPLAYERS) >= 2 && (U32(*p2 + OFF_FLAGS) & 0x80);
}

/* stable: fase carregada (os ponteiros de jogador valem); guard: o boneco está ativo (mesma fase,
 * remoto presente) e só então fica imune e é espelhado */
const char *actor_frame(int stable, int guard, int remote_char, int client, uint32_t now)
{
    s_guard = stable && guard && s_ready;
    uint32_t p1, p2;
    if (!stable || !pair(&p1, &p2)) { if (!stable) s_yield.p1 = 0; return ""; }
    if (s_yield.p1 && p1 == s_yield.p2) {   /* troca P1<->P2 concluída: cada um fica com a própria vida e o P1 onde estava */
        S8(p1 + OFF_HP) = (int8_t)s_yield.hp1; S8(p2 + OFF_HP) = (int8_t)s_yield.hp2;
        memcpy((void *)(p1 + 0x5C), s_yield.pos, 12);
        s_last_hp = s_yield.hp1; s_yield.p1 = 0;
    }
    else if (s_yield.p1 && now - s_yield.ms > 3000) s_yield.p1 = 0;
    if (!guard || remote_char < 0) return "";
    /* troca entre os dois jogadores: o P1 local apertou K para o P2 (o jogo monta o pedido A = P2, B = P1
     * e espera o P2 apertar, o que o boneco nunca faz). O pedido vai para o outro PC como EV_SWAP; com os
     * dois pedidos na janela, cada PC troca P1 e P2 (cada jogador leva a própria vida e vai para o corpo
     * do outro, como no jogo local). */
    int own = U32(A_TAG_A) == p2 && U32(A_TAG_B) == p1 && !U32(A_TAG_OK) && *(volatile float *)A_TAG_T > 0.0f;
    if (own && !s_own_req) { s_own_req_ms = now ? now : 1; net_event_send(EV_SWAP, "", 0); LOG("actor: P1 pede troca com o outro jogador"); }
    s_own_req = own;
    if (s_own_req_ms && s_rem_req_ms && now - s_own_req_ms < SWAP_WIN_MS && now - s_rem_req_ms < SWAP_WIN_MS
        && tag_ok(p1) && tag_ok(p2)) {
        s_own_req_ms = s_rem_req_ms = 0; s_hswap_ms = now ? now : 1; s_try_ms = now;
        request_swap(p2, p1);
        LOG("actor: os dois pediram: troca entre os jogadores");
        return "trocando com o outro jogador";
    }
    if (s_hswap_ms && now - s_hswap_ms < SWAP_HOLD_MS) return "trocando com o outro jogador";
    if (S16(p2 + OFF_CHAR) == remote_char) return "personagem ok";
    if (U32(A_TAG_OK) || now - s_try_ms < TRY_MS) return "trocando personagem";
    uint32_t tgt = 0;
    for (int i = 0; i < 8 && !tgt; i++) {
        uint32_t o = ((volatile uint32_t *)A_SLOTS)[i];
        if (o && S16(o + OFF_CHAR) == remote_char) tgt = o;
    }
    if (!tgt) return "personagem do remoto fora do grupo";
    if (tgt == p1) {
        if (!client) return "mesmo personagem: o cliente troca";
        if (!tag_ok(p1) || !tag_ok(p2)) return "esperando para trocar";
        s_yield.p1 = p1; s_yield.p2 = p2; s_yield.hp1 = S8(p1 + OFF_HP); s_yield.hp2 = S8(p2 + OFF_HP); s_yield.ms = now;
        memcpy(s_yield.pos, (const void *)(p1 + 0x5C), 12);
        s_try_ms = now;
        request_swap(p1, p2);
        LOG("actor: mesmo personagem (%d) que o host: P1 e P2 trocam", remote_char);
        return "cedendo o personagem";
    }
    if (U32(tgt + OFF_FLAGS) & 0x80) return "personagem do remoto com outro jogador";
    if (!tag_ok(p2) || !tag_ok(tgt)) return "esperando para trocar";
    s_try_ms = now;
    request_swap(p2, tgt);
    LOG("actor: P2 troca de %d para %d", S16(p2 + OFF_CHAR), remote_char);
    return "trocando personagem";
}

void actor_remote_swap(uint32_t now) { s_rem_req_ms = now ? now : 1; LOG("actor: o outro jogador pede troca"); }

/* P1 local: perda de vida vira EV_HP (antes, depois) */
void actor_local_hp(int has, int hp)
{
    if (!has) { s_last_hp = -1; return; }
    if (s_yield.p1) return;              /* P1 e P2 trocando: a vida do P1 muda sem golpe */
    if (s_last_hp >= 0 && hp < s_last_hp) {
        uint8_t d[2] = { (uint8_t)s_last_hp, (uint8_t)(hp < 0 ? 0 : hp) };
        net_event_send(EV_HP, d, 2);
    }
    s_last_hp = hp;
}

/* EV_HP do remoto: repete o golpe no boneco */
void actor_remote_hit(int before, int after, uint32_t now)
{
    s_hp_ev_ms = now ? now : 1;
    uint32_t p1, p2;
    if (!s_guard || !pair(&p1, &p2)) return;
    int cur = S8(p2 + OFF_HP);
    if (cur <= 0 || after >= cur) return;
    *(volatile float *)(p2 + OFF_INVULN) = 0.0f;   /* a piscada de um golpe local não segura o do remoto */
    s_allow = 1;
    s_dmg(0, p2, cur - after, 0, 0);
    s_allow = 0;
    LOG("actor: golpe do remoto (%d -> %d): P2 local %d -> %d", before, after, cur, S8(p2 + OFF_HP));
}

/* snapshot: vida do remoto quando não há golpe recente (ganhos, ou golpe que o jogo local recusou) */
void actor_remote_hp(int hp, uint32_t now)
{
    uint32_t p1, p2;
    if (!s_guard || !pair(&p1, &p2) || hp <= 0) return;
    int cur = S8(p2 + OFF_HP), max = *(volatile uint8_t *)(p2 + OFF_HPMAX);
    if (cur <= 0 || hp == cur || now - s_hp_ev_ms < HP_QUIET_MS) return;
    if (max > 0 && hp > max) hp = max;
    S8(p2 + OFF_HP) = (int8_t)hp;
}

void actor_view(int *p1c, int *p2c, int *p2hp)
{
    uint32_t p1 = 0, p2 = 0; int16_t c = -1; int8_t h = -1;
    *p1c = *p2c = *p2hp = -1;
    safe_read((void *)A_P1, &p1, 4); safe_read((void *)A_P2, &p2, 4);
    if (p1 && safe_read((void *)(p1 + OFF_CHAR), &c, 2)) *p1c = c;
    if (p2 && p2 != p1 && safe_read((void *)(p2 + OFF_CHAR), &c, 2) && safe_read((void *)(p2 + OFF_HP), &h, 1)) { *p2c = c; *p2hp = h; }
}
