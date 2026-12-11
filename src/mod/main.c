/* Ponto de entrada: proxy de dinput8.dll (D-005).
 *
 * O exe importa DINPUT8.dll!DirectInput8Create; o Windows carrega primeiro a DLL da pasta do jogo.
 * Esta DLL encaminha as exportações para a dinput8.dll real do sistema (carregada na 1ª chamada, fora
 * do DllMain) e, no DLL_PROCESS_ATTACH, inicializa o mod: log, config, identificação da build,
 * patches pedidos na config e hook do Direct3D 9 (overlay). Tudo antes do WinMain do jogo. */
#include "mod.h"
#include <wchar.h>

wchar_t g_game_dir[MAX_PATH];
const char g_marker[] = MOD_MARKER " " MOD_VERSION;   /* marca procurada pelo instalador */

static HMODULE g_real;
static FARPROC real_proc(const char *name)
{
    if (!g_real) {
        wchar_t p[MAX_PATH];
        UINT n = GetSystemDirectoryW(p, MAX_PATH);   /* processo 32 bits: System32 -> SysWOW64 */
        if (!n || n > MAX_PATH - 16) return NULL;
        wcscat(p, L"\\dinput8.dll");
        g_real = LoadLibraryW(p);
        LOG("dinput8 real: %ls -> %p", p, g_real);
        if (!g_real) return NULL;
    }
    return GetProcAddress(g_real, name);
}

typedef HRESULT (WINAPI *DI8Create_t)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);
HRESULT WINAPI DirectInput8Create(HINSTANCE h, DWORD v, REFIID r, LPVOID *o, void *u)
{
    DI8Create_t f = (DI8Create_t)real_proc("DirectInput8Create");
    return f ? f(h, v, r, o, u) : E_FAIL;
}
typedef HRESULT (WINAPI *Void_t)(void);
HRESULT WINAPI DllCanUnloadNow(void)
{ Void_t f = (Void_t)real_proc("DllCanUnloadNow"); return f ? f() : S_FALSE; }
HRESULT WINAPI DllRegisterServer(void)
{ Void_t f = (Void_t)real_proc("DllRegisterServer"); return f ? f() : E_FAIL; }
HRESULT WINAPI DllUnregisterServer(void)
{ Void_t f = (Void_t)real_proc("DllUnregisterServer"); return f ? f() : E_FAIL; }
typedef HRESULT (WINAPI *GetCO_t)(REFCLSID, REFIID, LPVOID *);
HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID i, LPVOID *o)
{ GetCO_t f = (GetCO_t)real_proc("DllGetClassObject"); return f ? f(c, i, o) : E_FAIL; }

static void mod_init(void)
{
    GetModuleFileNameW(NULL, g_game_dir, MAX_PATH);
    wchar_t *s = wcsrchr(g_game_dir, L'\\'); if (s) s[1] = 0;
    wchar_t ini[MAX_PATH], log[MAX_PATH];
    _snwprintf(ini, MAX_PATH, L"%lslsw-online.ini", g_game_dir);
    _snwprintf(log, MAX_PATH, L"%lslsw-online.log", g_game_dir);
    config_load(ini);
    log_open(log, g_cfg.log);
    LOG("%s %s carregado (proxy dinput8). config: overlay=%d follow_slot=%d screen_limit_off=%d "
        "keep_running_unfocused=%d", MOD_NAME, MOD_VERSION, g_cfg.overlay, g_cfg.follow_slot,
        g_cfg.screen_limit_off, g_cfg.keep_running_unfocused);
    if (!game_identify()) return;                   /* build desconhecida: só o proxy funciona */
    if (g_cfg.net_mode) {          /* online: cada um vê o próprio P1, sem a parede invisível (research/09) */
        if (g_cfg.follow_slot < 0) g_cfg.follow_slot = 0;
        g_cfg.screen_limit_off = 1;
    }
    if (patches_init()) {
        if (g_cfg.follow_slot >= 0) patch_camera(g_cfg.follow_slot);
        if (g_cfg.screen_limit_off) patch_screen_limit(1);
    } else LOG("assinaturas dos patches nao conferem; patches desativados");
    if (g_cfg.net_mode && g_cfg.net_puppet_input) { puppet_init(); actor_init(); }   /* boneco: input, personagem e vida do remoto */
    text_init();           /* tradução pt-BR: sobreposição de arquivos em ptbr\ (D-013) */
    net_start();
    d3d9hook_install();   /* Present também atende F9/F10 e o keep_running_unfocused */
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID res)
{
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        mod_init();   /* só kernel32/user32 já carregados; nada de LoadLibrary aqui */
    }
    return TRUE;
}
