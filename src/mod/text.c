/* Tradução pt-BR por sobreposição de arquivos (D-013).
 *
 * O jogo abre todo arquivo por FUN_004FA3F0 (research/10-traducao.md): primeiro procura o caminho nos .DAT
 * e, se não achar, cai para o disco. Aqui interceptamos essa função na entrada e, se existir
 *     <pasta do jogo>\ptbr\<mesmo caminho>
 * trocamos o argumento por "ptbr\<caminho>"; como esse nome não está nos .DAT, o motor lê o arquivo solto.
 * Nenhum arquivo do jogo é alterado: tudo que a tradução precisa (STUFF\TEXT\ENGLISH.TXT em pt-BR, fonte
 * com ã/õ/ç/â/ô, créditos, telas) fica em ptbr\, gerado localmente por tools/lswtrans.py e tools/lswfont.py.
 *
 * Config (lsw-online.ini):  [text] ptbr=1 (liga)  trace=1 (registra no log cada caminho aberto, 1x cada).
 * Só vale para a build-alvo (game_identify, D-012); o endereço do gancho é conferido byte a byte. */
#include "mod.h"
#include <string.h>
#include <stdio.h>
#include <wchar.h>

#define VA_OPEN 0x4FA3F0u                 /* FUN_004FA3F0(path, mode, pak, nowait): abertura de arquivo */
static const uint8_t OPEN_PROLOGUE[6] = { 0x81, 0xEC, 0x04, 0x01, 0x00, 0x00 };   /* sub esp,0x104 */

#define MAX_FILES 512
static char (*g_files)[MAX_PATH];          /* caminhos relativos em minúsculas, com '\' */
static int  g_nfiles;
static int  g_trace;
static char g_ring[16][MAX_PATH];
static volatile LONG g_ring_i;
static void *g_tramp;                      /* prólogo original + salto de volta */

/* ---- varredura de ptbr\ ---- */
static void scan_dir(const char *root, const char *rel)
{
    char pat[MAX_PATH];
    _snprintf(pat, sizeof pat, "%s%s*", root, rel);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
        char sub[MAX_PATH];
        _snprintf(sub, sizeof sub, "%s%s", rel, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            size_t n = strlen(sub); if (n + 2 < sizeof sub) { sub[n] = '\\'; sub[n + 1] = 0; }
            scan_dir(root, sub);
        } else if (g_nfiles < MAX_FILES) {
            for (char *p = sub; *p; p++) *p = (char)((*p >= 'A' && *p <= 'Z') ? *p + 32 : *p == '/' ? '\\' : *p);
            strncpy(g_files[g_nfiles], sub, MAX_PATH - 1);
            g_files[g_nfiles++][MAX_PATH - 1] = 0;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* ---- chamado pelo stub: devolve o caminho a usar ---- */
static int g_nseen;
static uint32_t g_hs[4096];
__attribute__((used, cdecl)) const char *text_fixup(const char *path)
{
    if (!path || !*path) return path;
    char norm[MAX_PATH]; size_t n = 0;
    const char *p = path;
    while ((*p == '.' || *p == '\\' || *p == '/') && n < 4 && (p[1] == '\\' || p[1] == '/' || *p == '\\' || *p == '/')) p++;
    for (; *p && n < MAX_PATH - 1; p++, n++)
        norm[n] = (char)((*p >= 'A' && *p <= 'Z') ? *p + 32 : *p == '/' ? '\\' : *p);
    norm[n] = 0;
    if (strncmp(norm, "ptbr\\", 5) == 0) return path;             /* já redirecionado */
    for (int i = 0; i < g_nfiles; i++) {
        if (strcmp(norm, g_files[i]) != 0) continue;
        char *slot = g_ring[(InterlockedIncrement(&g_ring_i) & 15)];
        _snprintf(slot, MAX_PATH, "ptbr\\%s", g_files[i]);
        if (g_trace) LOG("text: %s -> %s", path, slot);
        return slot;
    }
    if (g_trace && g_nseen < 4096) {
        /* 1x por caminho: dedupe pelo hash FNV-1a */
        uint32_t h = 2166136261u; for (const char *q = norm; *q; q++) h = (h ^ (uint8_t)*q) * 16777619u;
        for (int i = 0; i < g_nseen; i++) if (g_hs[i] == h) return path;
        g_hs[g_nseen++] = h;
        LOG("open: %s", path);
    }
    return path;
}

/* Entrada do gancho: preserva todos os registradores, troca o 1º argumento (caminho) e segue para o prólogo
 * original no trampolim. Layout na pilha dentro do stub: [pushal 32][eflags 4][ret 4][arg1] => arg1 em esp+40. */
__attribute__((naked)) static void open_stub(void)
{
    __asm__ volatile(
        "pushfl\n\t"
        "pushal\n\t"
        "pushl 40(%esp)\n\t"
        "call _text_fixup\n\t"
        "addl $4, %esp\n\t"
        "movl %eax, 40(%esp)\n\t"
        "popal\n\t"
        "popfl\n\t"
        "jmpl *_g_tramp\n\t"
    );
}

static int hook_open(void)
{
    uint8_t *t = (uint8_t *)(uintptr_t)VA_OPEN;
    if (memcmp(t, OPEN_PROLOGUE, sizeof OPEN_PROLOGUE) != 0) { LOG("text: prologo de FUN_004FA3F0 nao confere"); return 0; }
    uint8_t *tr = (uint8_t *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return 0;
    memcpy(tr, t, 6);
    tr[6] = 0xE9; *(int32_t *)(tr + 7) = (int32_t)((uint8_t *)t + 6 - (tr + 11));      /* jmp t+6 */
    g_tramp = tr;
    uint8_t patch[6]; patch[0] = 0xE9; *(int32_t *)(patch + 1) = (int32_t)((uint8_t *)open_stub - (t + 5)); patch[5] = 0x90;
    DWORD old;
    if (!VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(t, patch, 6);
    VirtualProtect(t, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), t, 6);
    return 1;
}

void text_init(void)
{
    wchar_t ini[MAX_PATH];
    _snwprintf(ini, MAX_PATH, L"%lslsw-online.ini", g_game_dir);
    if (!GetPrivateProfileIntW(L"text", L"ptbr", 1, ini)) { LOG("text: desligado no ini"); return; }
    g_trace = GetPrivateProfileIntW(L"text", L"trace", 0, ini);
    char root[MAX_PATH];
    if (!WideCharToMultiByte(CP_ACP, 0, g_game_dir, -1, root, sizeof root - 8, NULL, NULL)) return;
    strcat(root, "ptbr\\");
    g_files = (char (*)[MAX_PATH])HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)MAX_FILES * MAX_PATH);
    if (!g_files) return;
    scan_dir(root, "");
    if (!g_nfiles && !g_trace) { LOG("text: sem pasta ptbr\\; sobreposicao inativa"); return; }
    LOG("text: %d arquivo(s) em ptbr\\ (trace=%d)", g_nfiles, g_trace);
    for (int i = 0; i < g_nfiles && i < 64; i++) LOG("text:   %s", g_files[i]);
    LOG(hook_open() ? "text: gancho em FUN_004FA3F0 instalado" : "text: FALHA ao instalar o gancho");
}
