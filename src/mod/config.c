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
    g_cfg.windowed               = GetPrivateProfileIntW(L"window",  L"windowed",               0, ini);
    wchar_t w[64];
    GetPrivateProfileStringW(L"net", L"mode", L"off", w, 64, ini);
    g_cfg.net_mode = !_wcsicmp(w, L"host") ? 1 : !_wcsicmp(w, L"client") ? 2 : 0;
    g_cfg.net_port      = GetPrivateProfileIntW(L"net", L"port",         7777, ini);
    g_cfg.net_send_hz   = GetPrivateProfileIntW(L"net", L"send_hz",        30, ini);
    g_cfg.net_interp_ms = GetPrivateProfileIntW(L"net", L"interp_ms",     100, ini);
    g_cfg.net_apply_remote = GetPrivateProfileIntW(L"net", L"apply_remote", 1, ini);
    g_cfg.net_auto_join = GetPrivateProfileIntW(L"net", L"auto_join", 1, ini);
    g_cfg.net_follow_level = GetPrivateProfileIntW(L"net", L"follow_host_level", 1, ini);
    GetPrivateProfileStringW(L"net", L"puppet", L"input", w, 64, ini);
    g_cfg.net_puppet_input = _wcsicmp(w, L"pos") != 0;
    GetPrivateProfileStringW(L"net", L"connect", L"", w, 64, ini);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, g_cfg.net_connect, sizeof g_cfg.net_connect, NULL, NULL);
    GetPrivateProfileStringW(L"net", L"bind", L"0.0.0.0", w, 64, ini);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, g_cfg.net_bind, sizeof g_cfg.net_bind, NULL, NULL);
    GetPrivateProfileStringW(L"net", L"name", L"jogador", w, 64, ini);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, g_cfg.net_name, sizeof g_cfg.net_name, NULL, NULL);
    g_cfg.net_name[sizeof g_cfg.net_name - 1] = 0;
    if (g_cfg.net_port < 1 || g_cfg.net_port > 65535) g_cfg.net_port = 7777;
    if (g_cfg.net_send_hz < 10) g_cfg.net_send_hz = 10;
    if (g_cfg.net_send_hz > 60) g_cfg.net_send_hz = 60;
    if (g_cfg.net_interp_ms < 0) g_cfg.net_interp_ms = 0;
    if (g_cfg.net_interp_ms > 500) g_cfg.net_interp_ms = 500;
    if (g_cfg.follow_slot < -1 || g_cfg.follow_slot > 1) g_cfg.follow_slot = -1;
}
