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
static IDirect3DTexture9     *g_tex;
static IDirect3DStateBlock9  *g_sb;
static HDC g_dc; static HBITMAP g_bmp; static uint32_t *g_bits; static HFONT g_font;
static DWORD g_last_text, g_fps_t0; static int g_frames, g_fps;
static int g_visible = 1, g_key9, g_key10;
static UINT g_bb_h;   /* altura do back buffer (0 = consultar); zera no Reset */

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

static void overlay_draw(IDirect3DDevice9 *dev)
{
    if (!g_dc && !gdi_init()) return;
    if (!g_tex && FAILED(IDirect3DDevice9_CreateTexture(dev, TEX_W, TEX_H, 1, 0, D3DFMT_A8R8G8B8,
                                                        D3DPOOL_MANAGED, &g_tex, NULL))) return;
    DWORD now = GetTickCount();
    if (now - g_last_text > 250) { overlay_update(); g_last_text = now; }

    if (!g_sb) { if (FAILED(IDirect3DDevice9_CreateStateBlock(dev, D3DSBT_ALL, &g_sb))) return; }
    else IDirect3DStateBlock9_Capture(g_sb);

    if (!g_bb_h) {
        IDirect3DSurface9 *bb; D3DSURFACE_DESC d;
        if (SUCCEEDED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb))) {
            if (SUCCEEDED(IDirect3DSurface9_GetDesc(bb, &d))) g_bb_h = d.Height;
            IDirect3DSurface9_Release(bb);
        }
        if (!g_bb_h) g_bb_h = TEX_H + 16;
    }
    /* canto inferior esquerdo: o HUD do jogo ocupa os cantos de cima */
    float x0 = 8.0f - 0.5f, y0 = (float)g_bb_h - TEX_H - 8.0f - 0.5f;
    struct { float x, y, z, rhw, u, v; } q[4] = {
        {x0,         y0,         0, 1, 0, 0},
        {x0 + TEX_W, y0,         0, 1, 1, 0},
        {x0,         y0 + TEX_H, 0, 1, 0, 1},
        {x0 + TEX_W, y0 + TEX_H, 0, 1, 1, 1},
    };
    if (SUCCEEDED(IDirect3DDevice9_BeginScene(dev))) {
        IDirect3DDevice9_SetVertexShader(dev, NULL);
        IDirect3DDevice9_SetPixelShader(dev, NULL);
        IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_TEX1);
        IDirect3DDevice9_SetTexture(dev, 0, (IDirect3DBaseTexture9 *)g_tex);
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
        IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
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
    if (g_visible) overlay_draw(dev);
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
    g_bb_h = 0;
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
        g_bb_h = 0;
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
