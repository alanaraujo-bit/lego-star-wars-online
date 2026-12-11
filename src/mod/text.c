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
#include <stdlib.h>

#define VA_OPEN 0x4FA3F0u                 /* FUN_004FA3F0(path, mode, pak): abertura de arquivo (stream) */
#define VA_LOAD 0x4FD5D0u                 /* FUN_004FD5D0(path, buf, size): carrega arquivo inteiro */

#define MAX_FILES 512
static char (*g_files)[MAX_PATH];          /* caminhos relativos em minúsculas, com '\' */
static int  g_nfiles;
static int  g_trace;
static char g_ring[16][MAX_PATH];
static volatile LONG g_ring_i;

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
 * original no trampolim. Layout na pilha dentro do stub: [pushal 32][eflags 4][ret 4][arg1] => arg1 em esp+40.
 * Um stub por função ganchada (cada um com seu trampolim). */
#define HOOK_STUB(name, tramp) \
    __attribute__((naked)) static void name(void) \
    { \
        __asm__ volatile( \
            "pushfl\n\t" "pushal\n\t" "pushl 40(%esp)\n\t" "call _text_fixup\n\t" "addl $4, %esp\n\t" \
            "movl %eax, 40(%esp)\n\t" "popal\n\t" "popfl\n\t" "jmpl *" #tramp "\n\t"); \
    }
static void *g_tramp_open, *g_tramp_load;
HOOK_STUB(open_stub, _g_tramp_open)
HOOK_STUB(load_stub, _g_tramp_load)

/* Ganchos: FUN_004FA3F0 (abre arquivo em stream) e FUN_004FD5D0 (carrega arquivo inteiro num buffer; passa antes
 * pelo pak e só depois por FUN_004FA3F0 — fonte e tabelas pequenas entram por aqui). */
static int hook_at(uint32_t va, const uint8_t *prologue, int plen, void *stub, void **tramp_out)
{
    uint8_t *t = (uint8_t *)(uintptr_t)va;
    if (memcmp(t, prologue, plen) != 0) { LOG("text: prologo de %08X nao confere", va); return 0; }
    uint8_t *tr = (uint8_t *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return 0;
    memcpy(tr, t, plen);
    tr[plen] = 0xE9; *(int32_t *)(tr + plen + 1) = (int32_t)((uint8_t *)t + plen - (tr + plen + 5));
    *tramp_out = tr;
    uint8_t patch[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
    *(int32_t *)(patch + 1) = (int32_t)((uint8_t *)stub - (t + 5));
    DWORD old;
    if (!VirtualProtect(t, plen, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(t, patch, 5);
    for (int i = 5; i < plen; i++) t[i] = 0x90;
    VirtualProtect(t, plen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), t, plen);
    return 1;
}

static int hook_open(void)
{
    static const uint8_t p_open[6] = { 0x81, 0xEC, 0x04, 0x01, 0x00, 0x00 };   /* sub esp,0x104 */
    static const uint8_t p_load[5] = { 0xA1, 0xA8, 0xEE, 0x91, 0x00 };         /* mov eax,[0x91EEA8] (absoluto) */
    int a = hook_at(VA_OPEN, p_open, sizeof p_open, (void *)open_stub, &g_tramp_open);
    int b = hook_at(VA_LOAD, p_load, sizeof p_load, (void *)load_stub, &g_tramp_load);
    LOG("text: ganchos FUN_004FA3F0=%d FUN_004FD5D0=%d", a, b);
    return a || b;
}

/* ---- textos fixos do exe: menu de vídeo/efeitos/sair do PC ----
 * Ficam em tabelas de idioma {id, ponteiro} (inglês: 0x827800 e 0x827940, 39 entradas). Trocamos só o PONTEIRO
 * (várias strings são compartilhadas com outras telas), lendo "VA<TAB>texto" de ptbr\exe_strings.txt (UTF-8, como no exe). */
#define EXE_TABLES_N 2
static const uint32_t EXE_TABLES[EXE_TABLES_N] = { 0x827800, 0x827940 };
#define EXE_TABLE_ENTRIES 39

static void patch_exe_strings(const char *root)
{
    char path[MAX_PATH];
    _snprintf(path, sizeof path, "%sexe_strings.txt", root);
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(h, NULL), rd = 0;
    char *buf = (char *)HeapAlloc(GetProcessHeap(), 0, sz + 1);
    if (!buf || sz > (1u << 20) || !ReadFile(h, buf, sz, &rd, NULL)) { CloseHandle(h); return; }
    CloseHandle(h);
    buf[rd] = 0;
    int done = 0, total = 0;
    for (char *ln = strtok(buf, "\r\n"); ln; ln = strtok(NULL, "\r\n")) {
        char *tab = strchr(ln, '\t');
        if (!tab) continue;
        *tab = 0;
        uint32_t va = (uint32_t)strtoul(ln, NULL, 16);
        size_t n = strlen(tab + 1);
        char *ansi = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1);     /* o exe guarda UTF-8 (ex.: Aufl\xC3\xB6sung) */
        if (!ansi || !va) continue;
        memcpy(ansi, tab + 1, n + 1);
        total++;
        int hit = 0;
        for (int t = 0; t < EXE_TABLES_N; t++)
            for (int i = 0; i < EXE_TABLE_ENTRIES; i++) {
                uint32_t *e = (uint32_t *)(uintptr_t)(EXE_TABLES[t] + 8u * i + 4);
                if (*e != va) continue;
                DWORD old;
                if (VirtualProtect(e, 4, PAGE_READWRITE, &old)) { *e = (uint32_t)(uintptr_t)ansi; VirtualProtect(e, 4, old, &old); hit++; }
            }
        done += hit != 0;
    }
    LOG("text: %d/%d strings do exe trocadas", done, total);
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
    if (!hook_open()) LOG("text: FALHA ao instalar os ganchos");
    patch_exe_strings(root);
}
