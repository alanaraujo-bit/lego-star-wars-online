/* Configuração: lsw-online.ini ao lado do exe (GetPrivateProfileInt). Sem o arquivo, valores padrão
 * que deixam o jogo igual ao original (só o overlay de debug aparece). */
#include "mod.h"

Config g_cfg;

void config_load(const wchar_t *ini)
{
    g_cfg.log                    = GetPrivateProfileIntW(L"mod",     L"log",                    1, ini);
    g_cfg.overlay                = GetPrivateProfileIntW(L"overlay", L"enabled",                1, ini);
    g_cfg.follow_slot            = GetPrivateProfileIntW(L"camera",  L"follow_slot",           -1, ini);
    g_cfg.screen_limit_off       = GetPrivateProfileIntW(L"camera",  L"screen_limit_off",       0, ini);
    g_cfg.keep_running_unfocused = GetPrivateProfileIntW(L"window",  L"keep_running_unfocused", 1, ini);
    if (g_cfg.follow_slot < -1 || g_cfg.follow_slot > 1) g_cfg.follow_slot = -1;
}
