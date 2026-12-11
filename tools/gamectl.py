"""Controle do jogo por script, para testes sem ninguém no teclado.

Escreve só na MEMÓRIA do processo em execução (nunca em arquivos do jogo) e manda teclas reais:
  - teclado: o jogo lê teclado de gameplay e menus por DirectInput (estado real do dispositivo).
    Mensagens WM_KEYDOWN postadas na janela só marcam byte[0x2975818 + código] (usado para
    modificadores) e NÃO movem menus nem personagens. Por isso as teclas vão por SendInput
    (scancode), com a janela do jogo trazida para frente antes — o jogo precisa ter o foco.
  - foco: [0x827610] = janela ativa (WM_ACTIVATE); [0x2975c44] = 1 equivale a -NoFocus_Process.
    Com o jogo sem foco e esses dois em 0, o laço principal dorme.
Captura: PrintWindow da janela do jogo, que precisa estar em modo janela (comando janela).

  python tools/gamectl.py janela                    põe em modo janela (memória) para captura sem foco
  python tools/gamectl.py vivo                      força "ativo" + NoFocus_Process
  python tools/gamectl.py key NOME [ms] [NOME ms]   segura cada tecla por ms (padrão 150)
  python tools/gamectl.py shot saida.png [W]        captura (W = largura reduzida opcional)
Nomes: enter esc space up down left right w a s d t y u i o p g h j k l z x c v q e r f
       num0..num8 1..0 f1..f12 tab (combinação: w+d)
"""
import ctypes, ctypes.wintypes as wt, sys, time, os
sys.path.insert(0, os.path.dirname(__file__))
from lswmem import find_pid, Proc

u32 = ctypes.WinDLL('user32', use_last_error=True)
k32 = ctypes.WinDLL('kernel32', use_last_error=True)
u32.SetProcessDPIAware()

KEYS = 0x2975818   # byte[código]: estado de tecla via WM_KEYDOWN (só modificadores)
ACTIVE = 0x827610
NOFOCUS = 0x2975C44

SC = {'esc': 0x01, 'enter': 0x1C, 'space': 0x39, 'tab': 0x0F, 'bksp': 0x0E,
      'w': 0x11, 'a': 0x1E, 's': 0x1F, 'd': 0x20, 'i': 0x17, 'u': 0x16, 'o': 0x18, 'p': 0x19, 'y': 0x15, 't': 0x14, 'g': 0x22, 'h': 0x23, 'j': 0x24, 'k': 0x25, 'l': 0x26,
      'z': 0x2C, 'x': 0x2D, 'c': 0x2E, 'v': 0x2F, 'q': 0x10, 'e': 0x12, 'r': 0x13, 'f': 0x21,
      'up': 0xC8, 'down': 0xD0, 'left': 0xCB, 'right': 0xCD, 'numenter': 0x9C,
      'num8': 0x48, 'num2': 0x50, 'num4': 0x4B, 'num6': 0x4D, 'num5': 0x4C, 'num0': 0x52,
      'lshift': 0x2A, 'rshift': 0x36, 'lctrl': 0x1D, 'rctrl': 0x9D, 'lalt': 0x38}
for i in range(1, 11): SC[f'f{i}'] = 0x3A + i
SC['f11'], SC['f12'] = 0x57, 0x58
for i, c in enumerate('1234567890'): SC[c] = 0x02 + i


class WProc(Proc):
    """Proc com escrita (PROCESS_VM_WRITE | VM_OPERATION | VM_READ | QUERY_INFORMATION)."""
    def __init__(self):
        super().__init__()
        k32.OpenProcess.restype = wt.HANDLE
        self.hw = k32.OpenProcess(0x0008 | 0x0020 | 0x0010 | 0x0400, False, self.pid)
        if not self.hw: raise OSError('OpenProcess (escrita) falhou')

    def wr(self, va, data):
        n = ctypes.c_size_t()
        ok = k32.WriteProcessMemory(wt.HANDLE(self.hw), ctypes.c_void_p(va), data, len(data), ctypes.byref(n))
        if not ok or n.value != len(data): raise OSError(f'WriteProcessMemory {va:#x} falhou')

    def w8(self, va, v): self.wr(va, bytes([v & 0xFF]))
    def w32(self, va, v): self.wr(va, int(v).to_bytes(4, 'little', signed=v < 0))

    def vivo(self):
        self.w32(NOFOCUS, 1); self.w32(ACTIVE, 1)


WNDENUM = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)

def game_hwnd():
    """Janela principal do jogo (classe TTalesWindow). Em tela cheia o Windows cria também um
    'D3DProxyWindow' do mesmo processo, que não serve para foco nem captura."""
    pid = find_pid(); found = []
    def cb(h, _):
        p = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid:
            c = ctypes.create_unicode_buffer(64); u32.GetClassNameW(h, c, 64)
            if c.value == 'TTalesWindow': found.append(h)
        return True
    u32.EnumWindows(WNDENUM(cb), 0)
    return found[0] if found else None

gdi = ctypes.WinDLL('gdi32')
_H = ctypes.c_void_p
u32.GetDC.restype = _H; u32.GetDC.argtypes = [wt.HWND]
u32.ReleaseDC.argtypes = [wt.HWND, _H]
u32.PrintWindow.argtypes = [wt.HWND, _H, wt.UINT]
gdi.CreateCompatibleDC.restype = _H; gdi.CreateCompatibleDC.argtypes = [_H]
gdi.CreateCompatibleBitmap.restype = _H; gdi.CreateCompatibleBitmap.argtypes = [_H, ctypes.c_int, ctypes.c_int]
gdi.SelectObject.restype = _H; gdi.SelectObject.argtypes = [_H, _H]
gdi.GetDIBits.argtypes = [_H, _H, wt.UINT, wt.UINT, ctypes.c_void_p, ctypes.c_void_p, wt.UINT]
gdi.DeleteObject.argtypes = [_H]; gdi.DeleteDC.argtypes = [_H]

def grab():
    """Captura a área cliente da janela do jogo mesmo coberta (PrintWindow, PW_RENDERFULLCONTENT).
    Só funciona com o jogo em modo janela (ver janela())."""
    from PIL import Image
    h = game_hwnd()
    r = wt.RECT(); u32.GetClientRect(h, ctypes.byref(r)); w, hh = r.right, r.bottom
    if not w or not hh: raise RuntimeError('janela do jogo minimizada ou em tela cheia')
    hdc = u32.GetDC(h); mdc = gdi.CreateCompatibleDC(hdc); bmp = gdi.CreateCompatibleBitmap(hdc, w, hh)
    gdi.SelectObject(mdc, bmp); u32.PrintWindow(h, mdc, 3)
    bi = (ctypes.c_int32 * 10)(40, w, -hh, 1 | (32 << 16), 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * hh * 4)
    gdi.GetDIBits(mdc, bmp, 0, hh, buf, bi, 0)
    gdi.DeleteObject(bmp); gdi.DeleteDC(mdc); u32.ReleaseDC(h, hdc)
    return Image.frombuffer('RGB', (w, hh), buf, 'raw', 'BGRX', 0, 1)

def shot(path, width=None):
    for _ in range(8):  # PrintWindow às vezes devolve quadro vazio (todo branco/preto)
        img = grab(); lo, hi = img.convert('L').getextrema()
        if hi - lo > 8: break
        time.sleep(0.15)
    if width: img = img.resize((width, int(img.height * width / img.width)))
    img.save(path); return img.size

REND = 0x29765E8  # objeto do renderizador: +0[IDirect3D9*] +0x138 D3DPRESENT_PARAMETERS (+0x158 Windowed)
                  # +0x154 hwnd, +0x5fc último HRESULT do Present, +0x65c "janela" desejado na próxima Reset

def janela(w=1024, h=768):
    """Põe o jogo em modo janela sem mexer em arquivo: marca +0x65c, ajusta o tamanho da janela
    ([0x82647c]/[0x826480]/[0x826484]/[0x826488]) e minimiza/restaura para forçar perda de
    dispositivo; FUN_006e41a0 vê D3DERR_DEVICELOST e FUN_006e3940 recria em janela."""
    p = WProc()
    if p.u32(REND + 0x158) == 1: return True
    p.w32(0x82647C, w); p.w32(0x826480, h); p.w32(0x826484, 100); p.w32(0x826488, 100)
    p.w8(REND + 0x65C, 1); p.w8(REND + 0x66E, 1); p.vivo()
    hw = game_hwnd(); u32.ShowWindow(hw, 6); time.sleep(1.5)
    fg = u32.GetForegroundWindow(); t1 = u32.GetWindowThreadProcessId(fg, None); t2 = k32.GetCurrentThreadId()
    u32.AttachThreadInput(t2, t1, True); u32.ShowWindow(hw, 9); u32.SetForegroundWindow(hw)
    u32.AttachThreadInput(t2, t1, False)
    for _ in range(80):  # a recriação do dispositivo pode levar alguns segundos
        time.sleep(0.25)
        if p.u32(REND + 0x158) == 1:
            # às vezes a janela volta com 2x2 px de tamanho: redimensiona a área cliente para w x h
            time.sleep(1.0); r = wt.RECT(); u32.GetClientRect(hw, ctypes.byref(r))
            if r.right < w // 2:
                r = wt.RECT(0, 0, w, h); u32.AdjustWindowRect(ctypes.byref(r), u32.GetWindowLongW(hw, -16), False)
                u32.SetWindowPos(hw, 0, 100, 100, r.right - r.left, r.bottom - r.top, 0x4 | 0x40)
            return True
    return False

class _KI(ctypes.Structure):
    _fields_ = [('wVk', wt.WORD), ('wScan', wt.WORD), ('dwFlags', wt.DWORD), ('time', wt.DWORD), ('ex', ctypes.c_size_t)]
class _U(ctypes.Union):
    _fields_ = [('ki', _KI), ('pad', ctypes.c_byte * 32)]
class _INP(ctypes.Structure):
    _anonymous_ = ('u',); _fields_ = [('type', wt.DWORD), ('u', _U)]

def send(code, up):
    """Uma tecla por SendInput com scancode (KEYEVENTF_SCANCODE, +EXTENDEDKEY se código >= 0x80)."""
    i = _INP(type=1); i.ki = _KI(0, code & 0x7F, 0x8 | (2 if up else 0) | (1 if code >> 7 else 0), 0, 0)
    u32.SendInput(1, ctypes.byref(i), ctypes.sizeof(i))

def front(hw=None):
    """Traz a janela do jogo para frente (AttachThreadInput contorna a trava de foco do Windows)."""
    hw = hw or game_hwnd()
    if u32.GetForegroundWindow() == hw: return
    fg = u32.GetForegroundWindow(); t1 = u32.GetWindowThreadProcessId(fg, None); t2 = k32.GetCurrentThreadId()
    u32.AttachThreadInput(t2, t1, True); u32.ShowWindow(hw, 5); u32.SetForegroundWindow(hw)
    u32.BringWindowToTop(hw); u32.AttachThreadInput(t2, t1, False); time.sleep(0.25)

def key(names, ms=150):
    """Aperta e solta uma tecla ou combinação ('w', 'up', 'w+d') segurando por ms."""
    front(); codes = [SC[n] for n in names.split('+')]
    for c in codes: send(c, False)
    time.sleep(ms / 1000)
    for c in codes: send(c, True)
    time.sleep(0.15)

def main(a):
    if len(a) < 2: print(__doc__); return
    if a[1] == 'shot':
        print(shot(a[2], int(a[3]) if len(a) > 3 else None))
    elif a[1] == 'janela':
        print('modo janela:', janela())
    elif a[1] == 'vivo':
        WProc().vivo(); print('ok')
    elif a[1] == 'key':
        WProc().vivo(); rest = a[2:]
        while rest:
            n = rest.pop(0); ms = int(rest.pop(0)) if rest and rest[0].isdigit() else 150
            key(n, ms)
    else:
        print(__doc__)

if __name__ == '__main__':
    main(sys.argv)
