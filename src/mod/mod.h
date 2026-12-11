/* LSW Online — DLL do mod (proxy dinput8.dll, 32 bits).
 * Cabeçalho comum: log, configuração, acesso ao jogo, patches e hooks.
 * Endereços em VA (exe sem ASLR, base 0x400000). Ver research/08 e research/09. */
#pragma once
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdint.h>

#define MOD_NAME    "LSW Online"
#define MOD_VERSION "0.2.0"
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
    int  net_mode;              /* [net] mode: 0 off, 1 host, 2 client */
    int  net_port;              /* [net] port (host escuta; cliente usa se connect não disser) */
    char net_connect[64];       /* [net] connect: IP[:porta] ou código de sala */
    char net_bind[32];          /* [net] bind: endereço local (0.0.0.0; 127.0.0.1 para teste local) */
    char net_name[16];          /* [net] name: nome do jogador */
    int  net_send_hz;           /* [net] send_hz: snapshots por segundo (20-60) */
    int  net_interp_ms;         /* [net] interp_ms: atraso de interpolação do remoto */
    int  net_apply_remote;      /* [net] apply_remote: 1 = o P2 local vira o boneco do remoto */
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

typedef struct {               /* estado de um jogador lido do GameObj (research/02) */
    float    pos[3], vel[3];
    uint16_t yaw;              /* +0x58, 0x10000 = 360° */
    int16_t  char_id;          /* +0x1064 */
    int8_t   hp;               /* +0x107F */
} PlayerState;
int      game_player_state(int slot, PlayerState *ps);     /* 0 se o jogador não existe */
int      game_player_write(int slot, const float pos[3], const float vel[3], uint16_t yaw);
uint32_t game_level_hash(void);                            /* FNV-1a do caminho da fase; 0 = nenhuma */
int      safe_write(void *addr, const void *src, size_t n);

/* ---- net.c: transporte UDP (docs/rede.md) ---- */
#pragma pack(push, 1)
typedef struct {               /* 44 bytes; mesmo layout em tools/netpeer.py */
    uint32_t seq, t_ms, level_hash;
    uint16_t flags, yaw;
    int16_t  char_id;
    int8_t   hp;
    uint8_t  rsv;
    float    pos[3], vel[3];
} NetSnap;
#pragma pack(pop)
#define SNAP_HAS_PLAYER 1

enum { NET_OFF, NET_LISTEN, NET_CONNECTING, NET_CONNECTED, NET_REJECTED, NET_ERROR };
typedef struct {
    int      state;
    char     text[112];        /* linha pronta para o overlay */
    char     room[16];         /* host: código de sala */
    int      rtt_ms;
    uint32_t rx, tx, reconnects;
} NetStatus;
void     net_start(void);
void     net_status(NetStatus *out);
void     net_set_local(const NetSnap *s);                  /* thread do jogo */
int      net_remote_sample(int interp_ms, NetSnap *out, int *buffer_ms);
uint32_t net_now_ms(void);
void     room_encode(uint32_t ip, uint16_t port, char out[12]);
int      room_decode(const char *code, uint32_t *ip, uint16_t *port);

/* ---- sync.c: ponte jogo <-> rede (thread do jogo, 1x/quadro) ---- */
typedef struct {
    int      valid;            /* há snapshot remoto */
    NetSnap  s;                /* remoto interpolado */
    int      buffer_ms;
    const char *applied;       /* o que aconteceu com o P2 local */
} SyncView;
void sync_frame(void);
void sync_view(SyncView *v);

/* ---- text.c: tradução pt-BR por sobreposição de arquivos (D-013) ---- */
void text_init(void);

/* ---- d3d9hook.c ---- */
int d3d9hook_install(void);
