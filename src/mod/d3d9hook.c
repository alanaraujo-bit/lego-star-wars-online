/* Hooks do Direct3D 9 e overlay de debug.
 *
 * Sem biblioteca de hook: troca a entrada Direct3DCreate9 na IAT do exe; no IDirect3D9 devolvido,
 * troca CreateDevice (vtable índice 16); no dispositivo criado, troca Reset (16) e Present (17).
 * As vtables ficam no d3d9.dll e são compartilhadas, então cada troca é feita uma vez só.
 *
 * Overlay: o texto é desenhado com GDI num bitmap, copiado para uma textura D3DPOOL_MANAGED (sobrevive
 * ao Reset) e desenhado num quad XYZRHW antes do Present, com o estado salvo/restaurado por state block.
 * Teclas: F9 mostra/esconde o overlay; F10 liga/desliga os patches do PoC da câmera. */
#include "mod.h"
#include <d3d9.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef IDirect3D9 *(WINAPI *Create9_t)(UINT);
typedef HRESULT (STDMETHODCALLTYPE *CreateDevice_t)(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD,
                                                    D3DPRESENT_PARAMETERS *, IDirect3DDevice9 **);
typedef HRESULT (STDMETHODCALLTYPE *Reset_t)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);
typedef HRESULT (STDMETHODCALLTYPE *Present_t)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND,
                                               const RGNDATA *);

static Create9_t      o_Create9;
static CreateDevice_t o_CreateDevice;
static Reset_t        o_Reset;
static Present_t      o_Present;

/* ---- utilidades ---- */
static int patch_ptr(void **slot, void *val, void **old)
{
    DWORD prot;
    if (*slot == val) return 1;
    if (!VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &prot)) return 0;
    if (old) *old = *slot;
    *slot = val;
    VirtualProtect(slot, sizeof(void *), prot, &prot);
    return 1;
}

/* ---- overlay ---- */
#define TEX_W 640
#define TEX_H 244
#define MENU_W 460
#define MENU_H 176
static IDirect3DTexture9     *g_tex, *g_mtex;
static IDirect3DStateBlock9  *g_sb;
static HDC g_dc, g_mdc; static HBITMAP g_bmp, g_mbmp; static uint32_t *g_bits, *g_mbits; static HFONT g_font, g_mfont;
static DWORD g_last_text, g_fps_t0, g_menu_t, g_conn_at; static int g_frames, g_fps;
static int g_visible = 1, g_key9, g_key10;
static UINT g_bb_w, g_bb_h;   /* tamanho do back buffer (0 = consultar); zera no Reset */

/* ---- menu online in-game (F8) ---- */
static HWND    g_hwnd;
static WNDPROC o_WndProc;
static int     g_menu;          /* 0 = fechado, 1 = principal, 2 = digitar codigo/IP */
static int     g_copied;        /* 1 = codigo ja copiado para a area de transferencia */
static int     g_was_conn, g_eat_char;
static char    g_input[64];
static char    g_last_room[16];
static RECT    g_btn[3];        /* areas clicaveis dentro do card do menu */
static int     g_btn_act[3];    /* acao de cada botao: 1=criar, 2=entrar, 3=sair, 4=copiar, 5=conectar, 6=voltar, 7=fechar */

static void overlay_text(wchar_t *out, size_t cap)
{
    GameView v; game_read(&v);
    wchar_t lvl[96]; MultiByteToWideChar(CP_ACP, 0, v.level[0] ? v.level : "?", -1, lvl, 96);
    int slot = patch_camera_slot();
    const wchar_t *cam = slot < 0 ? L"original (os dois)" : slot ? L"segue P2" : L"segue P1";
    wchar_t p1[64] = L"-", p2[64] = L"-", dist[32] = L"";
    if (v.has[0]) swprintf(p1, 64, L"(%.2f, %.2f, %.2f)", v.pos[0][0], v.pos[0][1], v.pos[0][2]);
    if (v.has[1]) swprintf(p2, 64, L"(%.2f, %.2f, %.2f)", v.pos[1][0], v.pos[1][1], v.pos[1][2]);
    NetStatus ns; net_status(&ns);
    SyncView sv; sync_view(&sv);
    uint32_t ntx, nrx, nmiss, nblk; actor_npc_stats(&ntx, &nrx, &nmiss, &nblk);
    wchar_t remote[512] = L"";
    if (ns.state == NET_CONNECTED) {
        if (sv.valid)
            swprintf(remote, 512, L"remoto (%.2f, %.2f, %.2f) %hs  erro %.2f  btn %x\n%hs  buffer %d ms  rtt %d ms  eventos %u/%u (+%u%ls)\n"
                     L"personagem P1 %d  P2 %d  remoto %d  %hs\nvida P2 %d  remoto %d  golpes locais ignorados %u\n"
                     L"inimigos: golpes meus %u  do outro %u (sem par %u)  do boneco ignorados %u%hs%hs",
                     sv.s.pos[0], sv.s.pos[1], sv.s.pos[2], sv.applied, sv.err, sv.s.held, sv.join, sv.buffer_ms, ns.rtt_ms,
                     ns.ev_tx, ns.ev_rx, ns.ev_resent, ns.ev_stalled ? L" SEM ACK" : L"", sv.p1_char, sv.p2_char, sv.s.char_id, sv.chr ? sv.chr : "",
                     sv.p2_hp, sv.s.hp, sv.blocked, ntx, nrx, nmiss, nblk, sv.notice[0] ? L"\naviso: " : L"", sv.notice);
        else swprintf(remote, 512, L"remoto: aguardando snapshots  rtt %d ms", ns.rtt_ms);
    }
    if (v.has[0] && v.has[1]) {
        float dx = v.pos[0][0] - v.pos[1][0], dz = v.pos[0][2] - v.pos[1][2];
        swprintf(dist, 32, L"  d = %.2f", sqrtf(dx * dx + dz * dz));
    }
    swprintf(out, cap,
             L"LSW Online %hs  (F9 esconde, F10 PoC câmera)   %d fps\n"
             L"fase: %ls\n"
             L"P1 %ls   P2 %ls%ls\n"
             L"câmera: (%.2f, %.2f, %.2f) modo %d\n"
             L"PoC: câmera %ls, limite de tela %ls\n"
             L"rede: %hs\n"
             L"%ls",
             MOD_VERSION, g_fps, lvl, p1, p2, dist,
             v.cam_pos[0], v.cam_pos[1], v.cam_pos[2], v.cam_mode, cam,
             patch_screen_limit_state() ? L"desligado" : L"original", ns.text, remote);
}

static void copy_to_clipboard(const char *s)
{
    if (!s || !s[0] || !OpenClipboard(g_hwnd)) return;
    EmptyClipboard();
    size_t len = strlen(s) + 1;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, len);
    if (h) {
        void *p = GlobalLock(h);
        if (p) { memcpy(p, s, len); GlobalUnlock(h); SetClipboardData(CF_TEXT, h); }
        else GlobalFree(h);
    }
    CloseClipboard();
}

static void paste_from_clipboard(void)
{
    if (!OpenClipboard(g_hwnd)) return;
    HANDLE h = GetClipboardData(CF_TEXT);
    if (h) {
        const char *p = (const char *)GlobalLock(h);
        if (p) {
            int n = (int)strlen(g_input);
            for (; *p && n < (int)sizeof(g_input) - 1; p++) {
                char c = *p;
                if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    c == '.' || c == ':' || c == '-') g_input[n++] = c;
            }
            g_input[n] = 0;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
}

static void online_start(int mode, const char *connect_str)
{
    if (mode) {
        if (g_cfg.follow_slot < 0) g_cfg.follow_slot = 0;
        patch_camera(g_cfg.follow_slot);
        patch_screen_limit(1);
    } else {
        puppet_set_remote(0, NULL);
        patch_camera(-1);
        patch_screen_limit(0);
    }
    g_copied = 0; g_last_room[0] = 0; g_conn_at = 0; g_was_conn = 0;
    net_begin(mode, connect_str);
    g_menu_t = 0;
}

static void menu_action(int act)
{
    NetStatus ns; net_status(&ns);
    if (act == 1) online_start(1, NULL);
    else if (act == 2) {
        if (!g_input[0] && g_cfg.net_connect[0]) strncpy(g_input, g_cfg.net_connect, sizeof(g_input) - 1);
        g_menu = 2;
    } else if (act == 3) online_start(0, NULL);
    else if (act == 4 && ns.room[0]) { copy_to_clipboard(ns.room); g_copied = 1; }
    else if (act == 5 && g_input[0]) { online_start(2, g_input); g_menu = 1; }
    else if (act == 6) g_menu = 1;
    else if (act == 7) g_menu = 0;
    g_menu_t = 0;
}

static void menu_coords(float *x0, float *y0)
{
    UINT w = g_bb_w ? g_bb_w : 1024;
    *x0 = (float)(((int)w - MENU_W) / 2);
    *y0 = 16.0f;
}

static LRESULT CALLBACK h_WndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_F8) {
        g_menu = g_menu ? 0 : 1; g_menu_t = 0;
        return 0;
    }
    if (g_menu == 2) {
        if (msg == WM_KEYDOWN) {
            if (wp == VK_ESCAPE) { menu_action(6); return 0; }
            if (wp == VK_RETURN) { menu_action(5); return 0; }
            if (wp == VK_BACK) {
                int n = (int)strlen(g_input);
                if (n > 0) g_input[n - 1] = 0;
                g_menu_t = 0; return 0;
            }
            if (wp == 'V' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                paste_from_clipboard(); g_menu_t = 0; return 0;
            }
            return 0;
        }
        if (msg == WM_KEYUP) return 0;
        if (msg == WM_CHAR) {
            if (g_eat_char) { g_eat_char = 0; return 0; }
            char c = (char)wp;
            if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                c == '.' || c == ':' || c == '-') {
                int n = (int)strlen(g_input);
                if (n < (int)sizeof(g_input) - 1) { g_input[n] = c; g_input[n + 1] = 0; g_menu_t = 0; }
            }
            return 0;
        }
    } else if (g_menu == 1 && msg == WM_KEYDOWN) {
        NetStatus ns; net_status(&ns);
        if ((wp == '1' || wp == VK_NUMPAD1) && ns.state == NET_OFF) { menu_action(1); return 0; }
        if ((wp == '2' || wp == VK_NUMPAD2) && ns.state == NET_OFF) { g_eat_char = 1; menu_action(2); return 0; }
        if ((wp == '3' || wp == VK_NUMPAD3) && ns.state != NET_OFF) { menu_action(3); return 0; }
        if (wp == 'C' && ns.room[0]) { menu_action(4); return 0; }
    }
    if (g_menu && msg == WM_LBUTTONDOWN) {
        float mx0, my0; menu_coords(&mx0, &my0);
        int x = (int)(short)LOWORD(lp) - (int)mx0, y = (int)(short)HIWORD(lp) - (int)my0;
        if (x >= 0 && x < MENU_W && y >= 0 && y < MENU_H) {
            for (int i = 0; i < 3; i++) {
                if (g_btn_act[i] && x >= g_btn[i].left && x <= g_btn[i].right &&
                    y >= g_btn[i].top && y <= g_btn[i].bottom) {
                    menu_action(g_btn_act[i]);
                    break;
                }
            }
            return 0;
        }
    }
    return CallWindowProcW(o_WndProc, hw, msg, wp, lp);
}

static int gdi_init(void)
{
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = TEX_W; bi.bmiHeader.biHeight = -TEX_H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    g_dc = CreateCompatibleDC(NULL);
    g_bmp = CreateDIBSection(g_dc, &bi, DIB_RGB_COLORS, (void **)&g_bits, NULL, 0);
    g_font = CreateFontW(-14, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY,
                         FIXED_PITCH, L"Consolas");
    if (!g_dc || !g_bmp) return 0;
    SelectObject(g_dc, g_bmp); SelectObject(g_dc, g_font);
    SetBkMode(g_dc, TRANSPARENT); SetTextColor(g_dc, RGB(255, 255, 255));

    bi.bmiHeader.biWidth = MENU_W; bi.bmiHeader.biHeight = -MENU_H;
    g_mdc = CreateCompatibleDC(NULL);
    g_mbmp = CreateDIBSection(g_mdc, &bi, DIB_RGB_COLORS, (void **)&g_mbits, NULL, 0);
    g_mfont = CreateFontW(-16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY,
                          FF_SWISS, L"Segoe UI");
    if (g_mdc && g_mbmp) {
        SelectObject(g_mdc, g_mbmp); SelectObject(g_mdc, g_mfont);
        SetBkMode(g_mdc, TRANSPARENT); SetTextColor(g_mdc, RGB(255, 255, 255));
    }
    return 1;
}

static void overlay_update(void)
{
    wchar_t txt[1024]; overlay_text(txt, 1024);
    memset(g_bits, 0, TEX_W * TEX_H * 4);
    RECT r = {6, 4, TEX_W - 4, TEX_H - 2};
    DrawTextW(g_dc, txt, -1, &r, DT_LEFT | DT_TOP | DT_NOPREFIX);
    GdiFlush();
    D3DLOCKED_RECT lr;
    if (FAILED(IDirect3DTexture9_LockRect(g_tex, 0, &lr, NULL, 0))) return;
    for (int y = 0; y < TEX_H; y++) {
        uint32_t *dst = (uint32_t *)((uint8_t *)lr.pBits + y * lr.Pitch), *src = g_bits + y * TEX_W;
        for (int x = 0; x < TEX_W; x++) {
            uint32_t l = src[x] & 0xFF;              /* texto branco: usa o vermelho como intensidade */
            dst[x] = l ? (0xFF000000u | 0x00E0FFE0u) : 0xA0000000u;
        }
    }
    IDirect3DTexture9_UnlockRect(g_tex, 0);
}

static void menu_draw_btn(int idx, int x, int y, int w, int h, const wchar_t *label, int act, uint32_t bg)
{
    g_btn[idx].left = x; g_btn[idx].top = y; g_btn[idx].right = x + w; g_btn[idx].bottom = y + h;
    g_btn_act[idx] = act;
    for (int py = y; py < y + h && py < MENU_H; py++)
        for (int px = x; px < x + w && px < MENU_W; px++)
            g_mbits[py * MENU_W + px] = (py == y || py == y + h - 1 || px == x || px == x + w - 1) ? 0xFF4B8BE8u : bg;
    RECT r = {x + 8, y, x + w - 8, y + h};
    DrawTextW(g_mdc, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static void menu_update(void)
{
    if (!g_mdc || !g_mbits || !g_mtex) return;
    NetStatus ns; net_status(&ns);
    if (ns.room[0] && strcmp(ns.room, g_last_room) != 0) {
        strcpy(g_last_room, ns.room);
        copy_to_clipboard(ns.room);
        g_copied = 1;
    }
    memset(g_btn_act, 0, sizeof g_btn_act);
    for (int i = 0; i < MENU_W * MENU_H; i++) g_mbits[i] = 0xE2101824u;
    for (int x = 0; x < MENU_W; x++) { g_mbits[x] = 0xFF3A7BD5u; g_mbits[(MENU_H - 1) * MENU_W + x] = 0xFF3A7BD5u; }
    for (int y = 0; y < MENU_H; y++) { g_mbits[y * MENU_W] = 0xFF3A7BD5u; g_mbits[y * MENU_W + MENU_W - 1] = 0xFF3A7BD5u; }

    /* desenha texto primeiro no buffer zerado? nao: GDI escreve pixels nao-pretos com alpha 0, entao marcamos depois */
    wchar_t hdr[96], sub[128] = L"";
    swprintf(hdr, 96, L"LSW Online %hs  (F8 abre/fecha)", MOD_VERSION);
    RECT rh = {14, 10, MENU_W - 14, 34};
    /* truque: pinta GDI em g_bits? Nao, GDI preserva RGB onde escreve; vamos usar fundo escuro e corrigir alpha */
    DrawTextW(g_mdc, hdr, -1, &rh, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);

    if (g_menu == 2) {
        swprintf(sub, 128, L"Digite ou cole (Ctrl+V) o codigo da sala ou IP:");
        RECT rs = {14, 42, MENU_W - 14, 66};
        DrawTextW(g_mdc, sub, -1, &rs, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);

        wchar_t box[80]; swprintf(box, 80, L" %hs_", g_input);
        for (int py = 72; py < 104; py++)
            for (int px = 14; px < MENU_W - 14; px++)
                g_mbits[py * MENU_W + px] = (py == 72 || py == 103 || px == 14 || px == MENU_W - 15) ? 0xFF6BA6FFu : 0xFF0A0E16u;
        RECT rb = {20, 72, MENU_W - 20, 104};
        DrawTextW(g_mdc, box, -1, &rb, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        menu_draw_btn(0, 14, 122, 208, 38, L"[Enter] Conectar", 5, 0xFF1E5631u);
        menu_draw_btn(1, 238, 122, 208, 38, L"[Esc] Voltar", 6, 0xFF333B48u);
    } else if (ns.state == NET_OFF) {
        swprintf(sub, 128, L"Escolha como jogar online (clique ou aperte a tecla):");
        RECT rs = {14, 42, MENU_W - 14, 66};
        DrawTextW(g_mdc, sub, -1, &rs, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        menu_draw_btn(0, 14, 74, 208, 42, L"[1] Criar Sala (Host)", 1, 0xFF1C4E80u);
        menu_draw_btn(1, 238, 74, 208, 42, L"[2] Entrar em Sala", 2, 0xFF1E5631u);
        menu_draw_btn(2, 14, 126, MENU_W - 28, 34, L"[F8] Fechar menu (jogar offline)", 7, 0xFF2B323Eu);
    } else {
        if (ns.room[0]) {
            swprintf(sub, 128, L"Sala criada! Codigo: %hs%ls", ns.room, g_copied ? L"  (copiado!)" : L"");
        } else {
            swprintf(sub, 128, L"%hs", ns.text);
        }
        RECT rs = {14, 42, MENU_W - 14, 88};
        DrawTextW(g_mdc, sub, -1, &rs, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);

        if (ns.room[0]) {
            menu_draw_btn(0, 14, 96, 140, 38, L"[C] Copiar", 4, 0xFF1C4E80u);
            menu_draw_btn(1, 164, 96, 140, 38, L"[3] Sair", 3, 0xFF6B2424u);
            menu_draw_btn(2, 314, 96, 132, 38, L"[F8] Fechar", 7, 0xFF2B323Eu);
        } else {
            menu_draw_btn(0, 14, 108, 208, 40, L"[3] Desconectar", 3, 0xFF6B2424u);
            menu_draw_btn(1, 238, 108, 208, 40, L"[F8] Fechar menu", 7, 0xFF2B323Eu);
        }
    }
    GdiFlush();
    D3DLOCKED_RECT lr;
    if (FAILED(IDirect3DTexture9_LockRect(g_mtex, 0, &lr, NULL, 0))) return;
    for (int y = 0; y < MENU_H; y++) {
        uint32_t *dst = (uint32_t *)((uint8_t *)lr.pBits + y * lr.Pitch), *src = g_mbits + y * MENU_W;
        for (int x = 0; x < MENU_W; x++) {
            uint32_t p = src[x];
            if ((p >> 24) == 0) p |= 0xFF000000u;   /* GDI zera o byte alfa onde desenhou texto */
            dst[x] = p;
        }
    }
    IDirect3DTexture9_UnlockRect(g_mtex, 0);
}

static void draw_quad(IDirect3DDevice9 *dev, IDirect3DTexture9 *tex, float x0, float y0, float w, float h)
{
    struct { float x, y, z, rhw, u, v; } q[4] = {
        {x0,     y0,     0, 1, 0, 0},
        {x0 + w, y0,     0, 1, 1, 0},
        {x0,     y0 + h, 0, 1, 0, 1},
        {x0 + w, y0 + h, 0, 1, 1, 1},
    };
    IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9 *)tex);
    IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
}

static void overlay_draw(IDirect3DDevice9 *dev)
{
    if (!g_dc && !gdi_init()) return;
    if (g_visible && !g_tex && FAILED(IDirect3DDevice9_CreateTexture(dev, TEX_W, TEX_H, 1, 0, D3DFMT_A8R8G8B8,
                                                                     D3DPOOL_MANAGED, &g_tex, NULL))) return;
    if (g_menu && !g_mtex && FAILED(IDirect3DDevice9_CreateTexture(dev, MENU_W, MENU_H, 1, 0, D3DFMT_A8R8G8B8,
                                                                   D3DPOOL_MANAGED, &g_mtex, NULL))) return;
    DWORD now = GetTickCount();
    if (g_visible && now - g_last_text > 250) { overlay_update(); g_last_text = now; }
    if (g_menu && now - g_menu_t > 200) { menu_update(); g_menu_t = now; }

    if (!g_sb) { if (FAILED(IDirect3DDevice9_CreateStateBlock(dev, D3DSBT_ALL, &g_sb))) return; }
    else IDirect3DStateBlock9_Capture(g_sb);

    if (!g_bb_h) {
        IDirect3DSurface9 *bb; D3DSURFACE_DESC d;
        if (SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) {
            if (SUCCEEDED(IDirect3DSurface9_GetDesc(bb, &d))) { g_bb_w = d.Width; g_bb_h = d.Height; }
            IDirect3DSurface9_Release(bb);
        }
        if (!g_bb_h) { g_bb_w = 1024; g_bb_h = TEX_H + 16; }
    }
    if (SUCCEEDED(IDirect3DDevice9_BeginScene(dev))) {
        IDirect3DDevice9_SetVertexShader(dev, NULL);
        IDirect3DDevice9_SetPixelShader(dev, NULL);
        IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_TEX1);
        IDirect3DDevice9_SetTexture(dev, 1, NULL);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_ZENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_ZWRITEENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_LIGHTING, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_FOGENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_NONE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_STENCILENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_ALPHATESTENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_SCISSORTESTENABLE, FALSE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_COLORWRITEENABLE, 0xF);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_ALPHABLENDENABLE, TRUE);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        IDirect3DDevice9_SetTextureStageState(dev, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        IDirect3DDevice9_SetTextureStageState(dev, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        IDirect3DDevice9_SetTextureStageState(dev, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        IDirect3DDevice9_SetTextureStageState(dev, 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        IDirect3DDevice9_SetSamplerState(dev, 0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        IDirect3DDevice9_SetSamplerState(dev, 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        if (g_visible && g_tex)
            draw_quad(dev, g_tex, 8.0f - 0.5f, (float)g_bb_h - TEX_H - 8.0f - 0.5f, TEX_W, TEX_H);
        if (g_menu && g_mtex) {
            float mx0, my0; menu_coords(&mx0, &my0);
            draw_quad(dev, g_mtex, mx0 - 0.5f, my0 - 0.5f, MENU_W, MENU_H);
        }
        IDirect3DDevice9_EndScene(dev);
    }
    IDirect3DStateBlock9_Apply(g_sb);
}

static int key_pressed(int vk, int *state)
{
    int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    int edge = down && !*state; *state = down; return edge;
}

static int game_has_focus(void)
{
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

/* ---- hooks ---- */
static HRESULT STDMETHODCALLTYPE h_Present(IDirect3DDevice9 *dev, const RECT *a, const RECT *b, HWND w,
                                           const RGNDATA *r)
{
    game_tick();
    sync_frame();
    g_frames++;
    DWORD now = GetTickCount();
    if (now - g_fps_t0 >= 1000) { g_fps = g_frames; g_frames = 0; g_fps_t0 = now; }
    if (game_has_focus()) {
        if (key_pressed(VK_F9, &g_key9)) { g_visible = !g_visible; LOG("overlay %s", g_visible ? "visivel" : "escondido"); }
        if (key_pressed(VK_F10, &g_key10)) {
            int on = patch_camera_slot() < 0;
            patch_camera(on ? (g_cfg.follow_slot >= 0 ? g_cfg.follow_slot : 0) : -1);
            patch_screen_limit(on);
        }
    }
    {
        NetStatus ns; net_status(&ns);
        if (ns.state == NET_CONNECTED && !g_was_conn) { g_was_conn = 1; g_conn_at = now; }
        else if (ns.state != NET_CONNECTED) { g_was_conn = 0; g_conn_at = 0; }
        if (g_menu == 1 && g_was_conn && g_conn_at && now - g_conn_at > 2000) { g_menu = 0; g_conn_at = 0; }
    }
    if (g_visible || g_menu) overlay_draw(dev);
    return o_Present(dev, a, b, w, r);
}

/* [window] windowed=1: cria/recria o dispositivo já em janela. Evita o truque de minimizar/restaurar
 * (tools/gamectl.py janela), que às vezes fazia o jogo fechar sozinho. pp aponta para a cópia do
 * renderizador ([0x29765E8]+0x138), então o jogo passa a "saber" que está em janela. */
#define A_REND 0x29765E8u
static void force_windowed(HWND w, D3DPRESENT_PARAMETERS *pp)
{
    if (!g_cfg.windowed || !pp) return;
    pp->Windowed = TRUE;
    pp->FullScreen_RefreshRateInHz = 0;
    uint32_t rend = *(volatile uint32_t *)A_REND;
    if (rend) { *(volatile uint8_t *)(rend + 0x65C) = 1; *(volatile uint8_t *)(rend + 0x66E) = 1; }
    HWND hw = w ? w : pp->hDeviceWindow;
    if (!hw || !pp->BackBufferWidth) return;
    LONG st = (GetWindowLongW(hw, GWL_STYLE) & ~WS_POPUP) | WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    SetWindowLongW(hw, GWL_STYLE, st);
    RECT r = {0, 0, (LONG)pp->BackBufferWidth, (LONG)pp->BackBufferHeight};
    AdjustWindowRect(&r, st, FALSE);
    SetWindowPos(hw, HWND_NOTOPMOST, 80, 60, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
}

static HRESULT STDMETHODCALLTYPE h_Reset(IDirect3DDevice9 *dev, D3DPRESENT_PARAMETERS *pp)
{
    force_windowed(NULL, pp);
    if (g_sb) { IDirect3DStateBlock9_Release(g_sb); g_sb = NULL; }
    g_bb_w = 0; g_bb_h = 0;
    HRESULT hr = o_Reset(dev, pp);
    LOG("Reset: %08lx (janela=%d %ux%u)", hr, pp ? pp->Windowed : -1, pp ? pp->BackBufferWidth : 0,
        pp ? pp->BackBufferHeight : 0);
    return hr;
}

static HRESULT STDMETHODCALLTYPE h_CreateDevice(IDirect3D9 *d3d, UINT ad, D3DDEVTYPE t, HWND w, DWORD f,
                                                D3DPRESENT_PARAMETERS *pp, IDirect3DDevice9 **out)
{
    force_windowed(w, pp);
    HRESULT hr = o_CreateDevice(d3d, ad, t, w, f, pp, out);
    LOG("CreateDevice: %08lx dev %p (janela=%d %ux%u)", hr, out ? *out : NULL, pp ? pp->Windowed : -1,
        pp ? pp->BackBufferWidth : 0, pp ? pp->BackBufferHeight : 0);
    if (SUCCEEDED(hr) && out && *out) {
        /* recurso MANAGED e state block pertencem ao dispositivo antigo: descarta */
        if (g_sb) { g_sb = NULL; }
        if (g_tex) { g_tex = NULL; }
        if (g_mtex) { g_mtex = NULL; }
        g_bb_w = 0; g_bb_h = 0;
        HWND hw = w ? w : (pp ? pp->hDeviceWindow : NULL);
        if (hw && hw != g_hwnd) {
            g_hwnd = hw;
            o_WndProc = (WNDPROC)SetWindowLongPtrW(hw, GWLP_WNDPROC, (LONG_PTR)h_WndProc);
        }
        void **vt = *(void ***)*out;
        if (vt[17] != (void *)h_Present) {
            patch_ptr(&vt[16], (void *)h_Reset, (void **)&o_Reset);
            patch_ptr(&vt[17], (void *)h_Present, (void **)&o_Present);
            LOG("hooks Reset/Present instalados (vtable %p)", vt);
        }
    }
    return hr;
}

static IDirect3D9 *WINAPI h_Create9(UINT sdk)
{
    IDirect3D9 *d = o_Create9(sdk);
    LOG("Direct3DCreate9(%u) -> %p", sdk, d);
    if (d) {
        void **vt = *(void ***)d;
        if (vt[16] != (void *)h_CreateDevice) patch_ptr(&vt[16], (void *)h_CreateDevice, (void **)&o_CreateDevice);
    }
    return d;
}

int d3d9hook_install(void)
{
    g_visible = g_cfg.overlay;
    if (!g_cfg.net_mode) g_menu = 1;   /* offline ao abrir: mostra Criar/Entrar em Sala */
    uint8_t *base = (uint8_t *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dd->VirtualAddress);
    for (; imp->Name; imp++) {
        if (_stricmp((char *)(base + imp->Name), "d3d9.dll")) continue;
        IMAGE_THUNK_DATA32 *names = (IMAGE_THUNK_DATA32 *)(base + imp->OriginalFirstThunk);
        IMAGE_THUNK_DATA32 *iat = (IMAGE_THUNK_DATA32 *)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (names->u1.Ordinal & IMAGE_ORDINAL_FLAG32) continue;
            IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (strcmp((char *)ibn->Name, "Direct3DCreate9")) continue;
            int ok = patch_ptr((void **)&iat->u1.Function, (void *)h_Create9, (void **)&o_Create9);
            LOG("IAT Direct3DCreate9 em %p: %s", &iat->u1.Function, ok ? "hook instalado" : "falhou");
            return ok;
        }
    }
    LOG("Direct3DCreate9 nao encontrado na IAT");
    return 0;
}
