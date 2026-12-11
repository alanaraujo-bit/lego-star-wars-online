/* Input do personagem: captura do P1 local e injeção do input remoto no P2 (etapa 7).
 *
 * FUN_00416190(GameObj*) (research/03) converte o bloco de controle do jogador (obj+0xCA4) em
 * intenção de movimento e dispara as ações (pulo, ataque, troca...). É chamada pelo update do grupo
 * em 2 sítios (`call rel32`); desviamos os dois para hk_char_input:
 *
 *  - antes da original, se obj é o P2 e há input remoto: escreve no bloco do P2 os botões mantidos
 *    (+0x04), o lote de recém-pressionados (+0x08, uma única vez) e o analógico no dispositivo
 *    (dev+0x92 X, dev+0x93 Y invertido, centro 127,5). A direção chega em coordenadas de mundo e é
 *    convertida para relativa à câmera LOCAL (câmera ativa [0x8021B4]+0x1FC), como o jogo espera;
 *  - depois da original, se obj é o P1: lê o que o jogo calculou (botões, analógico normalizado em
 *    ctrl+0x2C/+0x30) e acumula os recém-pressionados até sync.c levar.
 *
 * Os direcionais digitais (máscaras [0x802290..0x80229C]) são tirados dos botões: a direção viaja só
 * como analógico. Tudo roda na thread do jogo. */
#include "mod.h"
#include <math.h>
#include <string.h>

#define A_P1        0x93D830u
#define A_P2        0x93D834u
#define A_NPLAYERS  0x93D838u
#define A_CAMERA    0x8021B4u   /* PTR_DAT_008021b4: câmera ativa; +0x1FC = yaw u16 */
#define A_DIRMASKS  0x802290u   /* 4 x u32: máscaras dos direcionais digitais */
#define OFF_CTRL    0xCA4
#define PI_F        3.14159265f

typedef void (__cdecl *CharInputFn)(uint32_t obj);
static CharInputFn s_orig;
static uint8_t    *s_sites[2];
static int         s_ready;

static PuppetInput s_local;           /* P1: acumulado desde a última puppet_take_local */
static int         s_rem_active;
static PuppetInput s_rem;
static int         s_rem_press_pending;
static uint32_t    s_rem_frames;

static uint32_t dirmask(void)
{
    const uint32_t *m = (const uint32_t *)A_DIRMASKS;
    return m[0] | m[1] | m[2] | m[3];
}

static uint16_t cam_yaw(void)
{
    uint32_t cam = *(volatile uint32_t *)A_CAMERA;
    return cam ? *(volatile uint16_t *)(cam + 0x1FC) : 0;
}

/* FUN_005be2d0: ângulo de (x, z) com 0 = +z e 0x4000 = +x */
static uint16_t angle_of(float x, float z)
{
    return (uint16_t)(int32_t)lrintf(atan2f(x, z) * (32768.0f / PI_F));
}

static void capture(uint32_t obj)
{
    uint32_t ctrl = *(uint32_t *)(obj + OFF_CTRL);
    if (!ctrl) return;
    uint32_t dm = dirmask();
    float x = *(float *)(ctrl + 0x2C), z = *(float *)(ctrl + 0x30);
    float mag = sqrtf(x * x + z * z);
    if (mag > 1.0f) mag = 1.0f;
    s_local.held     = *(uint32_t *)(ctrl + 0x04) & ~dm;
    s_local.pressed |= *(uint32_t *)(ctrl + 0x08) & ~dm;
    s_local.mag      = (uint8_t)lrintf(mag * 255.0f);
    if (s_local.mag) s_local.dir = (uint16_t)(angle_of(x, z) + cam_yaw());
}

static uint8_t axis_byte(float v)        /* -1..1 -> 0..255 em torno de 127,5 */
{
    float b = 127.5f + v * 127.5f;
    return (uint8_t)(b < 0.0f ? 0 : b > 255.0f ? 255 : lrintf(b));
}

static void inject(uint32_t obj)
{
    uint32_t ctrl = *(uint32_t *)(obj + OFF_CTRL);
    if (!ctrl) return;
    uint32_t dev = *(uint32_t *)ctrl;
    if (!dev) return;                    /* sem dispositivo o jogo leria o analógico como (-127,5, ...) */
    uint32_t dm = dirmask() | actor_tag_mask(), held = s_rem.held & ~dm, edge = 0;   /* a troca de personagem vem de actor.c */
    if (s_rem_press_pending) {
        edge = s_rem.pressed & ~dm; s_rem_press_pending = 0;
    }
    *(uint32_t *)(ctrl + 0x04) = held | edge;
    *(uint32_t *)(ctrl + 0x08) = edge;
    float m = s_rem.mag / 255.0f, a = (float)(uint16_t)(s_rem.dir - cam_yaw()) * (PI_F / 32768.0f);
    *(uint8_t *)(dev + 0x92) = axis_byte(sinf(a) * m);
    *(uint8_t *)(dev + 0x93) = axis_byte(-cosf(a) * m);
    s_rem_frames++;
}

static void __cdecl hk_char_input(uint32_t obj)
{
    uint32_t p1 = *(volatile uint32_t *)A_P1, p2 = *(volatile uint32_t *)A_P2;
    int is_p2 = obj && obj == p2 && obj != p1 && *(volatile uint32_t *)A_NPLAYERS >= 2;
    if (is_p2 && s_rem_active) inject(obj);
    s_orig(obj);
    if (obj && obj == p1) capture(obj);
}

int puppet_init(void)
{
    uint8_t *fn = aob_unique("83 EC 2C 53 55 56 8B 74 24 3C 57 8B BE A4 0C 00 00 8B 07");
    if (!fn) { LOG("puppet: FUN_00416190 nao encontrada"); return 0; }
    extern uint8_t *g_text; extern size_t g_text_size;
    int n = 0;
    for (size_t i = 0; i + 5 <= g_text_size && n <= 2; i++) {
        if (g_text[i] != 0xE8) continue;
        int32_t rel; memcpy(&rel, g_text + i + 1, 4);
        if (g_text + i + 5 + rel == fn) { if (n < 2) s_sites[n] = g_text + i; n++; }
    }
    if (n != 2) { LOG("puppet: %d chamadas para FUN_00416190 (esperado 2)", n); return 0; }
    s_orig = (CharInputFn)fn;
    for (int k = 0; k < 2; k++) {
        int32_t rel = (int32_t)((uint8_t *)hk_char_input - (s_sites[k] + 5));
        if (!write_code(s_sites[k] + 1, (const uint8_t *)&rel, 4)) { LOG("puppet: falha ao desviar %p", s_sites[k]); return 0; }
    }
    s_ready = 1;
    LOG("puppet: FUN_00416190 em %p, chamadas desviadas em %p e %p", fn, s_sites[0], s_sites[1]);
    return 1;
}

int puppet_ready(void) { return s_ready; }

void puppet_take_local(PuppetInput *out)
{
    *out = s_local;
    s_local.pressed = 0;
}

void puppet_set_remote(int active, const PuppetInput *in)
{
    s_rem_active = active && s_ready;
    if (!s_rem_active) { s_rem_press_pending = 0; return; }
    uint32_t keep = s_rem_press_pending ? s_rem.pressed : 0;
    s_rem = *in;
    if (in->pressed) { s_rem.pressed = in->pressed | keep; s_rem_press_pending = 1; }
    else s_rem.pressed = keep;
}

uint32_t puppet_frames(void) { return s_rem_frames; }

/* ---- entrada/saída automática do P2 (research/05) ----
 * Quando alguém aperta F2, FUN_00427ec0 associa o teclado 2 ao slot 1 (FUN_004f47f0) e abre a tela
 * "entrar no jogo?" (FUN_0055c120 + FUN_00423610(2, 1, 1, 0), com [0x7F396D] = slot). Confirmada a
 * tela, FUN_00493ce0 copia o slot para [0x7F396C] e, no quadro seguinte, FUN_00427ec0 chama
 * FUN_00421410(slot), que põe o jogador no jogo. O mod pula a tela: associa o dispositivo e escreve
 * [0x7F396C] = 1 direto. A saída é a mesma chamada do jogo: FUN_00427cd0(1, 0, 1).
 * Só mexe num P2 que o próprio mod pôs no jogo. */
#define A_SLOTS      0x93D810u   /* GameObj* por slot (8) */
#define A_BUSY       0x87B758u   /* != 0: FUN_00427ec0 nem roda */
#define A_MENU       0x93B348u   /* 1 com o menu de pausa/entrada aberto */
#define A_JOIN_SLOT  0x7F396Cu   /* char: slot que entra no próximo quadro (-1 = nenhum) */
typedef void    (__cdecl *AssocFn)(int slot, int dev);
typedef int     (__cdecl *CutsceneFn)(void);
typedef void    (__cdecl *DropFn)(int slot, int a, int keep_dev);
static AssocFn s_assoc; static CutsceneFn s_cutscene; static DropFn s_drop;
static int s_join_ready, s_joined;
static uint32_t s_join_try_ms, s_want_lost_ms;

static int join_init(void)
{
    s_assoc    = (AssocFn)aob_unique("56 8B 74 24 0C 85 F6 0F 8C A8 00 00");
    s_cutscene = (CutsceneFn)aob_unique("A1 44 09 80 00 69 C0 E0 00 00 00 0F B7 80 74 14");
    s_drop     = (DropFn)aob_unique("8B 44 24 04 83 EC 0C 56 8B 34 85 10");
    s_join_ready = s_assoc && s_cutscene && s_drop;
    LOG("puppet: entrada automatica %s (%p %p %p)", s_join_ready ? "pronta" : "INDISPONIVEL", s_assoc, s_cutscene, s_drop);
    return s_join_ready;
}

const char *puppet_autojoin(int want, uint32_t now_ms)
{
    if (!s_join_ready && !join_init()) { s_join_ready = -1; }
    if (s_join_ready != 1) return "sem entrada automatica";
    uint32_t p2 = ((volatile uint32_t *)A_SLOTS)[1];
    if (!p2) return "sem slot 2 na fase";
    int human = (*(volatile uint32_t *)(p2 + 0x1FC) & 0x80) != 0;
    if (want) s_want_lost_ms = 0;
    else if (!s_want_lost_ms) s_want_lost_ms = now_ms ? now_ms : 1;
    if (want && !human) {
        if (now_ms - s_join_try_ms < 1000) return "P2 entrando";
        if (*(volatile uint32_t *)A_BUSY || *(volatile uint32_t *)A_MENU || s_cutscene() != -1) return "P2 aguardando a fase";
        s_join_try_ms = now_ms;
        int dev = 13;                    /* teclado 2 do slot 1 (FUN_006d9510(10, 1)), research/08 */
        s_assoc(1, dev);
        *(volatile int8_t *)A_JOIN_SLOT = 1;
        s_joined = 1;
        LOG("puppet: P2 entrou automaticamente (dispositivo %d)", dev);
        return "P2 entrou";
    }
    if (!want && human && s_joined && now_ms - s_want_lost_ms > 3000) {
        s_drop(1, 0, 1);
        s_joined = 0;
        LOG("puppet: P2 saiu (remoto ausente)");
        return "P2 saiu";
    }
    return human ? "P2 no jogo" : "P2 fora";
}
