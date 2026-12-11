/* Acesso ao jogo: identificação da build, busca AOB, patches da câmera/limite e leitura do estado.
 *
 * Código (sítios de patch) é achado por AOB e conferido byte a byte antes de escrever.
 * Dados globais usam endereços fixos: só valem porque game_identify() recusa qualquer exe que não seja
 * a build-alvo (D-001, D-012). Ver research/08-runtime-etapa3.md e research/09-poc-camera.md. */
#include "mod.h"
#include <string.h>
#include <stdlib.h>

/* ---- endereços de dados da build-alvo (CONFIRMADO-RUNTIME) ---- */
#define A_P1        0x93D830u   /* GameObj* P1 */
#define A_P2        0x93D834u   /* GameObj* P2 (fica "velho" nos títulos: validar com P1 e contagem) */
#define A_NPLAYERS  0x93D838u
#define A_WORLD     0x802C54u   /* World*; +0x128 = entrada da fase (começa pelo caminho) */
#define A_CAMERA    0x925188u   /* objeto câmera: +0x11C posição, +0x22C modo */
#define A_NOFOCUS   0x2975C44u  /* 1 = -NoFocus_Process */
#define OFF_POS     0x5C

uint8_t *g_text; size_t g_text_size;   /* .text do exe (puppet.c também varre) */

int game_identify(void)
{
    uint8_t *base = (uint8_t *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(base + dos->e_lfanew);
    LOG("exe: base %p TimeDateStamp %08lx SizeOfImage %08lx", base,
        nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
    if ((uintptr_t)base != 0x400000 || nt->FileHeader.TimeDateStamp != 0x4A92FD8Cu ||
        nt->OptionalHeader.SizeOfImage != 0x2636000u) {
        LOG("exe NAO e a build-alvo (GOG, PE 2009-08-24); mod desativado");
        return 0;
    }
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++)
        if (!memcmp(s->Name, ".text", 6)) { g_text = base + s->VirtualAddress; g_text_size = s->Misc.VirtualSize; }
    return g_text != NULL;
}

int safe_write(void *addr, const void *src, size_t n)
{
    SIZE_T done = 0;
    if (!addr) return 0;
    return WriteProcessMemory(GetCurrentProcess(), addr, src, n, &done) && done == n;
}

int safe_read(const void *addr, void *out, size_t n)
{
    SIZE_T got = 0;
    if (!addr) return 0;
    return ReadProcessMemory(GetCurrentProcess(), addr, out, n, &got) && got == n;
}

/* "83 EC ?? 56" -> bytes + máscara. Retorna o endereço se houver exatamente 1 ocorrência no .text. */
uint8_t *aob_unique(const char *sig)
{
    uint8_t pat[128]; uint8_t msk[128]; int n = 0;
    for (const char *p = sig; *p && n < 128;) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (p[0] == '?') { pat[n] = 0; msk[n++] = 0; p += (p[1] == '?') ? 2 : 1; continue; }
        pat[n] = (uint8_t)strtoul(p, (char **)&p, 16); msk[n++] = 1;
    }
    uint8_t *hit = NULL; int count = 0;
    for (size_t i = 0; i + n <= g_text_size; i++) {
        int k = 0;
        while (k < n && (!msk[k] || g_text[i + k] == pat[k])) k++;
        if (k == n) { if (!count) hit = g_text + i; count++; }
    }
    return count == 1 ? hit : NULL;
}

int write_code(uint8_t *at, const uint8_t *data, size_t n)
{
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(at, data, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}

/* ---- sítios ---- */
static uint8_t *s_limit;             /* FUN_00415770: 83 EC 14 -> C3 */
static uint8_t *s_cam[2];            /* mov eax,[0x7F3B14] (A1 14 3B 7F 00) -> mov eax,slot */
static const uint8_t LIMIT_ORIG[3] = {0x83, 0xEC, 0x14};
static const uint8_t FOCUS_ORIG[5] = {0xA1, 0x14, 0x3B, 0x7F, 0x00};
static uint8_t *s_drop;              /* FUN_00427ec0: jne (75 2B) -> jmp (EB 2B): não tira jogador fora da tela */
static int g_cam_slot = -1, g_limit_off = 0;

int patches_init(void)
{
    s_limit = aob_unique("83 EC 14 56 57 8B 7C 24 20 D9 87 A8 0D 00 00 33 F6 D9 5C 24 0C D9 EE D9 9F "
                         "A8 0D 00 00 39 35 ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? F7 87 F4 0E 00 00 00 00 00 10");
    s_cam[0] = aob_unique("A1 14 3B 7F 00 DD D9 DD 05");
    uint8_t *c2 = aob_unique("89 44 BC 10 A1 14 3B 7F 00");
    s_cam[1] = c2 ? c2 + 4 : NULL;
    uint8_t *dr = aob_unique("83 3D 14 3B 7F 00 FF 75 2B D9 05 34 67 7F 00");
    s_drop = dr && dr[7] == 0x75 ? dr + 7 : NULL;
    if (s_limit && memcmp(s_limit, LIMIT_ORIG, 3)) s_limit = NULL;
    for (int i = 0; i < 2; i++) if (s_cam[i] && memcmp(s_cam[i], FOCUS_ORIG, 5)) s_cam[i] = NULL;
    LOG("AOB: limite %p, camera %p / %p, saida fora da tela %p", s_limit, s_cam[0], s_cam[1], s_drop);
    return s_limit && s_cam[0] && s_cam[1];
}

int patch_camera(int slot)
{
    if (!s_cam[0] || !s_cam[1]) return 0;
    uint8_t b[5];
    if (slot < 0) memcpy(b, FOCUS_ORIG, 5);
    else { b[0] = 0xB8; b[1] = (uint8_t)slot; b[2] = b[3] = b[4] = 0; }
    int ok = write_code(s_cam[0], b, 5) && write_code(s_cam[1], b, 5);
    if (ok) g_cam_slot = slot;
    LOG("patch camera: %s", slot < 0 ? "original (enquadra os dois)" : slot ? "segue P2" : "segue P1");
    return ok;
}

int patch_screen_limit(int off)
{
    if (!s_limit) return 0;
    uint8_t b[3]; memcpy(b, LIMIT_ORIG, 3);
    if (off) b[0] = 0xC3;
    int ok = write_code(s_limit, b, 3);
    /* Com a câmera em cada um, o outro jogador fica fora da tela e o jogo o tiraria da partida
     * depois de um tempo (fim de FUN_00427ec0 -> FUN_00427cd0). Vai junto com o limite de tela. */
    if (s_drop) { uint8_t j = off ? 0xEB : 0x75; ok = write_code(s_drop, &j, 1) && ok; }
    if (ok) g_limit_off = off;
    LOG("patch limite de tela: %s", off ? "desligado" : "original");
    return ok;
}

int patch_camera_slot(void) { return g_cam_slot; }
int patch_screen_limit_state(void) { return g_limit_off; }

void game_tick(void)
{
    if (g_cfg.keep_running_unfocused) {
        volatile uint32_t *nf = (volatile uint32_t *)A_NOFOCUS;
        if (*nf != 1) *nf = 1;
    }
}

void game_read(GameView *v)
{
    memset(v, 0, sizeof *v);
    uint32_t p1 = 0, p2 = 0, n = 0, world = 0, entry = 0;
    if (!safe_read((void *)A_P1, &p1, 4) || !safe_read((void *)A_P2, &p2, 4) ||
        !safe_read((void *)A_NPLAYERS, &n, 4)) return;
    v->valid = 1;
    v->nplayers = (int)n;
    if (p1 && safe_read((void *)(p1 + OFF_POS), v->pos[0], 12)) v->has[0] = 1;
    if (p1 && p2 && n >= 2 && safe_read((void *)(p2 + OFF_POS), v->pos[1], 12)) v->has[1] = 1;
    safe_read((void *)(A_CAMERA + 0x11C), v->cam_pos, 12);
    uint8_t mode = 0; safe_read((void *)(A_CAMERA + 0x22C), &mode, 1); v->cam_mode = mode;
    if (safe_read((void *)A_WORLD, &world, 4) && world && safe_read((void *)(world + 0x128), &entry, 4) && entry) {
        safe_read((void *)entry, v->level, sizeof v->level - 1);
        v->level[sizeof v->level - 1] = 0;
    }
}

/* ---- jogadores e fase para a rede (research/02: campos de GameObj) ---- */
#define OFF_YAW      0x58    /* u16 atual; +0x5A alvo; +0x27A cópia visual */
#define OFF_VEL      0x68
#define OFF_CHAR_ID  0x1064
#define OFF_HP       0x107F

static uint32_t player_obj(int slot)
{
    uint32_t p1 = 0, p2 = 0, n = 0;
    if (!safe_read((void *)A_P1, &p1, 4) || !p1) return 0;
    if (slot == 0) return p1;
    if (!safe_read((void *)A_P2, &p2, 4) || !safe_read((void *)A_NPLAYERS, &n, 4)) return 0;
    return (n >= 2 && p2 && p2 != p1) ? p2 : 0;
}

int game_player_state(int slot, PlayerState *ps)
{
    uint32_t o = player_obj(slot);
    memset(ps, 0, sizeof *ps);
    if (!o) return 0;
    return safe_read((void *)(o + OFF_POS), ps->pos, 12) && safe_read((void *)(o + OFF_VEL), ps->vel, 12) &&
           safe_read((void *)(o + OFF_YAW), &ps->yaw, 2) && safe_read((void *)(o + OFF_CHAR_ID), &ps->char_id, 2) &&
           safe_read((void *)(o + OFF_HP), &ps->hp, 1);
}

int game_player_write(int slot, const float pos[3], const float vel[3], uint16_t yaw)
{
    uint32_t o = player_obj(slot);
    if (!o) return 0;
    return safe_write((void *)(o + OFF_POS), pos, 12) && safe_write((void *)(o + OFF_VEL), vel, 12) &&
           safe_write((void *)(o + OFF_YAW), &yaw, 2) && safe_write((void *)(o + OFF_YAW + 2), &yaw, 2) &&
           safe_write((void *)(o + 0x27A), &yaw, 2);
}

int game_player_setpos(int slot, const float pos[3])
{
    uint32_t o = player_obj(slot);
    return o && safe_write((void *)(o + OFF_POS), pos, 12);
}

/* Fases (research/06): tabela levels.txt em [0x951B98], 0x130 bytes por entrada, contagem [0x951BA4];
 * +0x40 nome, +0x62 índice. [0x951BA0] = troca pedida (FUN_00491d50 dispara a transição). */
#define A_LEVELS     0x951B98u
#define A_LEVELS_N   0x951BA4u
#define A_LEVEL_REQ  0x951BA0u

static uint32_t level_entry(void)
{
    uint32_t world = 0, entry = 0;
    if (!safe_read((void *)A_WORLD, &world, 4) || !world || !safe_read((void *)(world + 0x128), &entry, 4)) return 0;
    return entry;
}

int game_level_index(void)
{
    uint32_t e = level_entry(); int16_t idx = -1;
    if (!e || !safe_read((void *)(e + 0x62), &idx, 2)) return -1;
    return idx;
}

int game_level_name(int idx, char *out, int n)
{
    uint32_t base = 0, cnt = 0;
    out[0] = 0;
    if (!safe_read((void *)A_LEVELS, &base, 4) || !safe_read((void *)A_LEVELS_N, &cnt, 4) || !base ||
        idx < 0 || (uint32_t)idx >= cnt || n < 2) return 0;
    char tmp[32] = {0};
    if (!safe_read((void *)(base + (uint32_t)idx * 0x130 + 0x40), tmp, 31)) return 0;
    strncpy(out, tmp, (size_t)n - 1); out[n - 1] = 0;
    return 1;
}

int game_level_pending(void)
{
    uint32_t r = 0;
    return safe_read((void *)A_LEVEL_REQ, &r, 4) && r != 0;
}

/* FUN_0057a580(idx): o mesmo pedido que as portas do hub e os scripts GoToNewLevel fazem */
int game_request_level(int idx)
{
    static void (__cdecl *req)(int);
    static int looked;
    if (!looked) {
        looked = 1;
        req = (void (__cdecl *)(int))aob_unique("8B 44 24 04 8B 0D 6C D8 93 00 69 C0 30 01 00 00");
        LOG("FUN_0057a580 (troca de fase) em %p", (void *)req);
    }
    uint32_t cnt = 0;
    if (!req || !safe_read((void *)A_LEVELS_N, &cnt, 4) || idx <= 0 || (uint32_t)idx >= cnt) return 0;
    req(idx);
    return 1;
}

uint32_t game_level_hash(void)
{
    uint32_t world = 0, entry = 0; char lvl[96] = {0};
    if (!safe_read((void *)A_WORLD, &world, 4) || !world || !safe_read((void *)(world + 0x128), &entry, 4) || !entry ||
        !safe_read((void *)entry, lvl, sizeof lvl - 1)) return 0;
    uint32_t h = 2166136261u;
    for (const char *c = lvl; *c; c++) { h ^= (uint8_t)*c; h *= 16777619u; }
    return h;
}
