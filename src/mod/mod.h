/* LSW Online — DLL do mod (proxy dinput8.dll, 32 bits).
 * Cabeçalho comum: log, configuração, acesso ao jogo, patches e hooks.
 * Endereços em VA (exe sem ASLR, base 0x400000). Ver research/08 e research/09. */
#pragma once
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdint.h>

#define MOD_NAME    "LSW Online"
#define MOD_VERSION "0.1.0"
#define MOD_MARKER  "LSW-ONLINE-MOD"   /* o instalador procura esta marca antes de apagar a DLL */

/* ---- log.c ---- */
void log_open(const wchar_t *path, int enabled);
void logf_(const char *fmt, ...);
#define LOG(...) logf_(__VA_ARGS__)

/* ---- config.c ---- */
typedef struct {
    int log;                    /* [mod] log */
    int overlay;                /* [overlay] enabled: começa visível */
    int follow_slot;            /* [camera] follow_slot: -1 original, 0 = P1, 1 = P2 */
    int screen_limit_off;       /* [camera] screen_limit_off: 1 desliga FUN_00415770 */
    int keep_running_unfocused; /* [window] keep_running_unfocused: como -NoFocus_Process */
} Config;
extern Config g_cfg;
extern wchar_t g_game_dir[MAX_PATH];
void config_load(const wchar_t *ini_path);

/* ---- game.c ---- */
int  game_identify(void);                      /* 1 se é a build-alvo (D-001) */
int  safe_read(const void *addr, void *out, size_t n);
int  patches_init(void);                       /* acha os sítios por AOB e confere os bytes */
int  patch_camera(int slot);                   /* slot -1 restaura o original */
int  patch_screen_limit(int off);              /* 1 desliga, 0 restaura */
int  patch_camera_slot(void);                  /* slot atualmente aplicado (-1 = original) */
int  patch_screen_limit_state(void);           /* 1 desligado */
void game_tick(void);                          /* chamado 1x/quadro no Present */

typedef struct {
    int   valid;
    char  level[96];
    int   nplayers;
    int   has[2];
    float pos[2][3];
    float cam_pos[3];
    int   cam_mode;
} GameView;
void game_read(GameView *v);

/* ---- d3d9hook.c ---- */
int d3d9hook_install(void);
