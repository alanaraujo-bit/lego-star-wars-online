"""Leitor/scanner de memória do LEGOStarWarsSaga.exe em execução (somente leitura).

Usa ReadProcessMemory/VirtualQueryEx via ctypes (D-009). Nunca escreve no processo.
Endereços são VA (base fixa 0x400000, sem ASLR). Ver research/02..06 para o significado.

  python tools/lswmem.py estado              snapshot de P1/P2, slots, câmera, controle e fase
  python tools/lswmem.py watch [hz] [seg]    estado contínuo (Ctrl+C para sair)
  python tools/lswmem.py ler VA tipo [n]     tipo: u8 s8 u16 s16 u32 s32 f32 vec3 ptr str hex
  python tools/lswmem.py aob "8B 0D ?? ??"   procura assinatura no .text do processo
  python tools/lswmem.py scan tipo valor [tol]      novo scan (u32/s32/f32/u8) em memória gravável
  python tools/lswmem.py refine op [valor] [tol]    op: eq ne changed unchanged inc dec
  python tools/lswmem.py scanlist [n]               lista os candidatos atuais
"""
import ctypes, ctypes.wintypes as wt, struct, sys, time, os, array, re

EXE = 'LEGOStarWarsSaga.exe'
k32 = ctypes.WinDLL('kernel32', use_last_error=True)

class PE32(ctypes.Structure):
    _fields_ = [('dwSize', wt.DWORD), ('cntUsage', wt.DWORD), ('th32ProcessID', wt.DWORD),
                ('th32DefaultHeapID', ctypes.c_size_t), ('th32ModuleID', wt.DWORD),
                ('cntThreads', wt.DWORD), ('th32ParentProcessID', wt.DWORD),
                ('pcPriClassBase', ctypes.c_long), ('dwFlags', wt.DWORD), ('szExeFile', ctypes.c_wchar * 260)]

class MBI(ctypes.Structure):
    _fields_ = [('BaseAddress', ctypes.c_void_p), ('AllocationBase', ctypes.c_void_p),
                ('AllocationProtect', wt.DWORD), ('PartitionId', wt.WORD), ('RegionSize', ctypes.c_size_t),
                ('State', wt.DWORD), ('Protect', wt.DWORD), ('Type', wt.DWORD)]

k32.CreateToolhelp32Snapshot.restype = wt.HANDLE
k32.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
k32.Process32FirstW.argtypes = k32.Process32NextW.argtypes = [wt.HANDLE, ctypes.POINTER(PE32)]
k32.OpenProcess.restype = wt.HANDLE
k32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                  ctypes.POINTER(ctypes.c_size_t)]
k32.VirtualQueryEx.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.POINTER(MBI), ctypes.c_size_t]
k32.VirtualQueryEx.restype = ctypes.c_size_t
k32.CloseHandle.argtypes = [wt.HANDLE]

def find_pid(name=EXE):
    """PID do jogo. Com duas instâncias abertas, LSW_PID=<pid> escolhe qual (teste de rede com duas instâncias)."""
    if os.environ.get('LSW_PID'): return int(os.environ['LSW_PID'])
    snap = k32.CreateToolhelp32Snapshot(2, 0)
    e = PE32(); e.dwSize = ctypes.sizeof(PE32)
    ok = k32.Process32FirstW(snap, ctypes.byref(e)); pid = None
    while ok:
        if e.szExeFile.lower() == name.lower():
            pid = e.th32ProcessID; break
        ok = k32.Process32NextW(snap, ctypes.byref(e))
    k32.CloseHandle(snap)
    return pid

class Proc:
    def __init__(self):
        self.pid = find_pid()
        if not self.pid:
            sys.exit(f'{EXE} não está rodando')
        self.h = k32.OpenProcess(0x0410, False, self.pid)  # QUERY_INFORMATION | VM_READ
        if not self.h:
            sys.exit(f'OpenProcess falhou ({ctypes.get_last_error()})')

    def rd(self, va, n):
        buf = ctypes.create_string_buffer(n); got = ctypes.c_size_t()
        if not k32.ReadProcessMemory(self.h, ctypes.c_void_p(va), buf, n, ctypes.byref(got)) or got.value != n:
            return None
        return buf.raw

    def u(self, fmt, va):
        b = self.rd(va, struct.calcsize(fmt))
        return None if b is None else struct.unpack('<' + fmt, b)[0]

    def u8(self, va): return self.u('B', va)
    def s8(self, va): return self.u('b', va)
    def u16(self, va): return self.u('H', va)
    def s16(self, va): return self.u('h', va)
    def u32(self, va): return self.u('I', va)
    def f32(self, va): return self.u('f', va)
    def vec3(self, va):
        b = self.rd(va, 12)
        return None if b is None else struct.unpack('<3f', b)
    def cstr(self, va, n=64):
        b = self.rd(va, n)
        return None if b is None else b.split(b'\0', 1)[0].decode('latin-1')

    def regions(self, writable_only=True):
        va = 0x10000; m = MBI()
        while va < 0x7FFF0000 and k32.VirtualQueryEx(self.h, ctypes.c_void_p(va), ctypes.byref(m), ctypes.sizeof(m)):
            base, size = m.BaseAddress or 0, m.RegionSize
            if m.State == 0x1000 and not (m.Protect & 0x101):  # MEM_COMMIT, sem GUARD/NOACCESS
                w = m.Protect & 0xCC  # RW, WC, ERW, EWC
                if w or not writable_only:
                    yield base, size
            va = base + size

# ---------------------------------------------------------------- endereços (research/02..06)
P_SLOTS, P_COUNT, P1, P2 = 0x93D810, 0x93D838, 0x93D830, 0x93D834
FREEPLAY, DT = 0x93B2C4, 0x925038
CAM_PTR, CAM = 0x8021B4, 0x925188
CTRL, CTRL_SZ = 0x9253D0, 0x60
WORLD_PTR, LEVEL_PENDING, LEVELS, LEVEL_N = 0x802C54, 0x951BA0, 0x951B98, 0x951BA4
FOCUS_SLOT = 0x7F3B14

def yaw(v): return None if v is None else round(v * 360.0 / 65536, 1)
def fv(v): return 'None' if v is None else '(' + ', '.join(f'{x:9.3f}' for x in v) + ')'

def gameobj(p, o):
    flags = p.u32(o + 0x1FC)
    ctrl = p.u32(o + 0xCA4)
    cslot = (ctrl - CTRL) // CTRL_SZ if ctrl and CTRL <= ctrl < CTRL + 8 * CTRL_SZ else None
    return {
        'pos+5C': fv(p.vec3(o + 0x5C)), 'vel+68': fv(p.vec3(o + 0x68)), 'ref+80': fv(p.vec3(o + 0x80)),
        'prev+1B4': fv(p.vec3(o + 0x1B4)),
        'yaw+58': yaw(p.u16(o + 0x58)), 'yawAlvo+5A': yaw(p.u16(o + 0x5A)),
        'flags1FC': None if flags is None else hex(flags), 'humano': None if flags is None else bool(flags & 0x80),
        'slot+280': p.s8(o + 0x280), 'naTela+288': p.u8(o + 0x288), 'morto+28B': p.u8(o + 0x28B),
        'estado+7B5': p.u8(o + 0x7B5), 'charId+1064': p.s16(o + 0x1064),
        'vida+107F': p.s8(o + 0x107F), 'vidaMax+107E': p.u8(o + 0x107E),
        'ctrl+CA4': None if ctrl is None else hex(ctrl), 'ctrlSlot': cslot,
        'foraTela+F10': p.f32(o + 0xF10),
    }

def ctrl_block(p, i):
    b = CTRL + i * CTRL_SZ
    dev = p.u32(b)
    axes = p.rd(dev + 0x90, 4) if dev else None
    return {'dev': hex(dev) if dev else dev, 'held+4': hex(p.u32(b + 4) or 0), 'pressed+8': hex(p.u32(b + 8) or 0),
            'origem+25': p.u8(b + 0x25), 'dir+26': yaw(p.u16(b + 0x26)), 'int+28': p.f32(b + 0x28),
            'eixos dev+90..93': None if axes is None else list(axes)}

def level_name(p, lv):
    if not lv: return None
    return f"{p.cstr(lv, 0x40)}\\{p.cstr(lv + 0x40, 0x20)} (idx {p.s16(lv + 0x62)})"

def estado(p):
    out = []
    pr = lambda *a: out.append(' '.join(str(x) for x in a))
    p1, p2 = p.u32(P1), p.u32(P2)
    slots = [p.u32(P_SLOTS + 4 * i) for i in range(8)]
    pr(f'pid {p.pid}  dt={p.f32(DT)}  freeplay={p.u32(FREEPLAY)}  slots ocupados={p.u32(P_COUNT)}')
    pr('slots:', ' '.join(hex(s) if s else '0' for s in slots))
    pr(f'P1=[0x93D830]={hex(p1 or 0)}  P2=[0x93D834]={hex(p2 or 0)}')
    for name, o in (('P1', p1), ('P2', p2)):
        if o:
            pr(f'--- {name} @ {hex(o)}')
            for k, v in gameobj(p, o).items(): pr(f'   {k:14} {v}')
    if p1 and p2:
        a, b = p.vec3(p1 + 0x5C), p.vec3(p2 + 0x5C)
        if a and b:
            pr(f'distância P1–P2 (+0x5C): {sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5:.3f}')
    cam = p.u32(CAM_PTR)
    pr(f'--- câmera [0x8021B4]={hex(cam or 0)} (esperado 0x925188)')
    if cam:
        pr(f'   pos+11C {fv(p.vec3(cam + 0x11C))}  alvo+128 {fv(p.vec3(cam + 0x128))}')
        pr(f'   modo+22C {p.u8(cam + 0x22C)}  anterior+22D {p.u8(cam + 0x22D)}  sock+1 {p.s8(cam + 1)}'
           f'  seg+2 {p.s16(cam + 2)}  yaw+1FC {yaw(p.u16(cam + 0x1FC))}  foco[0x7F3B14]={p.u32(FOCUS_SLOT)}')
    for i in range(2):
        pr(f'--- controle {i} @ {hex(CTRL + i * CTRL_SZ)}: {ctrl_block(p, i)}')
    w = p.u32(WORLD_PTR)
    lv = p.u32(w + 0x128) if w else None
    pr(f'--- mundo [0x802C54]={hex(w or 0)}  fase atual: {level_name(p, lv)}')
    pend = p.u32(LEVEL_PENDING)
    pr(f'   fase pedida [0x951BA0]: {level_name(p, pend) if pend else 0}   fases na tabela: {p.u32(LEVEL_N)}')
    return '\n'.join(out)

# ---------------------------------------------------------------- AOB
def aob(p, pat):
    toks = pat.split()
    rx = re.compile(b''.join(b'.' if t in ('?', '??') else re.escape(bytes([int(t, 16)])) for t in toks), re.S)
    hits = []
    for base, size in p.regions(writable_only=False):
        if not (0x401000 <= base < 0x800000): continue
        b = p.rd(base, size)
        if b: hits += [base + m.start() for m in rx.finditer(b)]
    return hits

# ---------------------------------------------------------------- scanner
STATE = os.path.join(os.environ.get('TEMP', '.'), 'lswmem-scan')
FMT = {'u32': ('I', 4), 's32': ('i', 4), 'f32': ('f', 4), 'u8': ('B', 1), 'u16': ('H', 2)}

def save(kind, addrs, vals):
    os.makedirs(STATE, exist_ok=True)
    open(os.path.join(STATE, 'kind'), 'w').write(kind)
    with open(os.path.join(STATE, 'addr.bin'), 'wb') as f: array.array('I', addrs).tofile(f)
    with open(os.path.join(STATE, 'val.bin'), 'wb') as f: f.write(vals)

def load():
    kind = open(os.path.join(STATE, 'kind')).read()
    a = array.array('I'); a.frombytes(open(os.path.join(STATE, 'addr.bin'), 'rb').read())
    return kind, a, open(os.path.join(STATE, 'val.bin'), 'rb').read()

def match(kind, v, want, tol):
    return abs(v - want) <= tol if kind == 'f32' else v == want

def scan(p, kind, want, tol):
    fc, sz = FMT[kind]; addrs = array.array('I'); vals = bytearray()
    want = float(want) if kind == 'f32' else int(want, 0)
    for base, size in p.regions():
        b = p.rd(base, size)
        if not b: continue
        for i, (v,) in enumerate(struct.iter_unpack('<' + fc, b[:len(b) // sz * sz])):
            off = i * sz
            if match(kind, v, want, tol):
                addrs.append(base + off); vals += struct.pack('<' + fc, v)
    save(kind, addrs, bytes(vals)); return len(addrs)

def refine(p, op, want=None, tol=0.0):
    kind, addrs, old = load(); fc, sz = FMT[kind]
    if want is not None: want = float(want) if kind == 'f32' else int(want, 0)
    na = array.array('I'); nv = bytearray()
    for i, a in enumerate(addrs):
        b = p.rd(a, sz)
        if b is None: continue
        v = struct.unpack('<' + fc, b)[0]; o = struct.unpack_from('<' + fc, old, i * sz)[0]
        ok = {'eq': lambda: match(kind, v, want, tol), 'ne': lambda: not match(kind, v, want, tol),
              'changed': lambda: v != o, 'unchanged': lambda: v == o,
              'inc': lambda: v > o, 'dec': lambda: v < o}[op]()
        if ok: na.append(a); nv += b
    save(kind, na, bytes(nv)); return len(na)

def main(argv):
    sys.stdout.reconfigure(encoding='utf-8')
    if len(argv) < 2: print(__doc__); return
    p = Proc(); cmd = argv[1]
    if cmd == 'estado':
        print(estado(p))
    elif cmd == 'watch':
        hz = float(argv[2]) if len(argv) > 2 else 4; dur = float(argv[3]) if len(argv) > 3 else 1e9
        t0 = time.time()
        while time.time() - t0 < dur:
            print('\x1b[2J\x1b[H' + estado(p), flush=True); time.sleep(1 / hz)
    elif cmd == 'ler':
        va = int(argv[2], 0); t = argv[3] if len(argv) > 3 else 'u32'; n = int(argv[4], 0) if len(argv) > 4 else 1
        if t == 'hex':
            b = p.rd(va, n) or b''
            for i in range(0, len(b), 16): print(f'{va + i:08X}  {b[i:i + 16].hex(" ")}')
        elif t == 'str': print(p.cstr(va, n if n > 1 else 64))
        else:
            sz = {'u8': 1, 's8': 1, 'u16': 2, 's16': 2, 'u32': 4, 's32': 4, 'ptr': 4, 'f32': 4, 'vec3': 12}[t]
            fn = {'u8': p.u8, 's8': p.s8, 'u16': p.u16, 's16': p.s16, 'u32': p.u32, 'ptr': lambda a: hex(p.u32(a) or 0),
                  's32': lambda a: p.u('i', a), 'f32': p.f32, 'vec3': p.vec3}[t]
            for i in range(n): print(f'{va + i * sz:08X}  {fn(va + i * sz)}')
    elif cmd == 'aob':
        h = aob(p, argv[2]); print(len(h), 'ocorrência(s):', ' '.join(hex(x) for x in h[:20]))
    elif cmd == 'scan':
        print(scan(p, argv[2], argv[3], float(argv[4]) if len(argv) > 4 else 0.0), 'candidatos')
    elif cmd == 'refine':
        print(refine(p, argv[2], argv[3] if len(argv) > 3 else None, float(argv[4]) if len(argv) > 4 else 0.0), 'candidatos')
    elif cmd == 'scanlist':
        kind, addrs, vals = load(); fc, sz = FMT[kind]; n = int(argv[2]) if len(argv) > 2 else 30
        for i, a in enumerate(addrs[:n]): print(f'{a:08X}  {struct.unpack_from("<" + fc, vals, i * sz)[0]}')
        print(len(addrs), 'no total')
    else:
        print(__doc__)

if __name__ == '__main__':
    main(sys.argv)
