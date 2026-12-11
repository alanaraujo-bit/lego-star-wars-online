"""Observa quem ESCREVE num endereço do LEGOStarWarsSaga.exe usando breakpoints de hardware.

Anexa como depurador (Win32 debug API), arma DR0..DR3 em todas as threads, conta os EIPs que
dispararam por N segundos, desarma e se desanexa sem matar o jogo. Não altera código nem dados.

  python tools/hwbp.py ALVO[,ALVO...] [segundos] [--len 4] [--rw w|rw] [--funcs dump.c]

ALVO: VA (0x93D834) ou ponteiro+offset no formato [0x93D834]+0x5C (resolvido ao anexar).
Até 4 alvos (um por registrador). Com --len 4 e vec3 use três alvos: [P]+0x5C,[P]+0x60,[P]+0x64.
--funcs: dump do Ghidra (cabeçalhos "//### 0xVA nome [min-max]") para dizer a função de cada EIP.
O EIP reportado é o da instrução SEGUINTE à escrita (breakpoints de dados disparam depois).
"""
import ctypes, ctypes.wintypes as wt, struct, sys, time, re, collections
sys.path.insert(0, __import__('os').path.dirname(__file__))
from lswmem import find_pid, Proc

k32 = ctypes.WinDLL('kernel32', use_last_error=True)
for n, r, a in [
    ('DebugActiveProcess', wt.BOOL, [wt.DWORD]), ('DebugActiveProcessStop', wt.BOOL, [wt.DWORD]),
    ('DebugSetProcessKillOnExit', wt.BOOL, [wt.BOOL]),
    ('WaitForDebugEvent', wt.BOOL, [ctypes.c_void_p, wt.DWORD]),
    ('ContinueDebugEvent', wt.BOOL, [wt.DWORD, wt.DWORD, wt.DWORD]),
    ('OpenThread', wt.HANDLE, [wt.DWORD, wt.BOOL, wt.DWORD]),
    ('Wow64GetThreadContext', wt.BOOL, [wt.HANDLE, ctypes.c_void_p]),
    ('Wow64SetThreadContext', wt.BOOL, [wt.HANDLE, ctypes.c_void_p]),
    ('SuspendThread', wt.DWORD, [wt.HANDLE]), ('ResumeThread', wt.DWORD, [wt.HANDLE]),
    ('CloseHandle', wt.BOOL, [wt.HANDLE]),
    ('CreateToolhelp32Snapshot', wt.HANDLE, [wt.DWORD, wt.DWORD]),
    ('Thread32First', wt.BOOL, [wt.HANDLE, ctypes.c_void_p]), ('Thread32Next', wt.BOOL, [wt.HANDLE, ctypes.c_void_p])]:
    f = getattr(k32, n); f.restype = r; f.argtypes = a

class THREADENTRY32(ctypes.Structure):
    _fields_ = [('dwSize', wt.DWORD), ('cntUsage', wt.DWORD), ('th32ThreadID', wt.DWORD),
                ('th32OwnerProcessID', wt.DWORD), ('tpBasePri', ctypes.c_long), ('tpDeltaPri', ctypes.c_long),
                ('dwFlags', wt.DWORD)]

# WOW64_CONTEXT (716 bytes): só os campos usados
CTX_SIZE = 716
OFF = {'flags': 0, 'dr0': 4, 'dr6': 20, 'dr7': 24, 'edi': 156, 'esi': 160, 'ebx': 164, 'edx': 168,
       'ecx': 172, 'eax': 176, 'ebp': 180, 'eip': 184, 'esp': 196}
WOW64_CONTEXT_DEBUG = 0x10010
WOW64_CONTEXT_FULLDBG = 0x10013
THREAD_ACCESS = 0x0002 | 0x0008 | 0x0010 | 0x0040  # SUSPEND_RESUME | GET/SET_CONTEXT | QUERY_INFORMATION

STATUS_WX86_SINGLE_STEP, STATUS_WX86_BREAKPOINT = 0x4000001E, 0x4000001F
STATUS_BREAKPOINT, STATUS_SINGLE_STEP = 0x80000003, 0x80000004
DBG_CONTINUE, DBG_EXCEPTION_NOT_HANDLED = 0x00010002, 0x80010001

def get_ctx(h, flags):
    buf = ctypes.create_string_buffer(CTX_SIZE)
    struct.pack_into('<I', buf, 0, flags)
    return buf if k32.Wow64GetThreadContext(h, buf) else None

def r32(buf, k): return struct.unpack_from('<I', buf, OFF[k])[0]
def w32(buf, k, v): struct.pack_into('<I', buf, OFF[k], v & 0xFFFFFFFF)

LEN = {1: 0, 2: 1, 8: 2, 4: 3}

def dr7_for(n, length, rw):
    v = 0
    for i in range(n):
        v |= 1 << (2 * i)
        v |= ((1 if rw == 'w' else 3) | (LEN[length] << 2)) << (16 + 4 * i)
    return v

def arm(h, addrs, length, rw, suspend):
    if suspend: k32.SuspendThread(h)
    try:
        c = get_ctx(h, WOW64_CONTEXT_DEBUG)
        if c is None: return False
        for i in range(4):
            struct.pack_into('<I', c, OFF['dr0'] + 4 * i, addrs[i] if i < len(addrs) else 0)
        w32(c, 'dr6', 0)
        w32(c, 'dr7', dr7_for(len(addrs), length, rw) if addrs else 0)
        w32(c, 'flags', WOW64_CONTEXT_DEBUG)
        return bool(k32.Wow64SetThreadContext(h, c))
    finally:
        if suspend: k32.ResumeThread(h)

def threads(pid):
    snap = k32.CreateToolhelp32Snapshot(4, 0)
    e = THREADENTRY32(); e.dwSize = ctypes.sizeof(e); out = []
    ok = k32.Thread32First(snap, ctypes.byref(e))
    while ok:
        if e.th32OwnerProcessID == pid: out.append(e.th32ThreadID)
        ok = k32.Thread32Next(snap, ctypes.byref(e))
    k32.CloseHandle(snap)
    return out

def resolve(p, spec):
    m = re.fullmatch(r'\[(0x[0-9a-fA-F]+)\]\+(0x[0-9a-fA-F]+)', spec)
    if m:
        base = p.u32(int(m.group(1), 16))
        if not base: sys.exit(f'{spec}: ponteiro nulo (P2 inativo?)')
        return base + int(m.group(2), 16)
    return int(spec, 0)

def load_funcs(path):
    rx = re.compile(r'^//### 0x([0-9a-f]+) (\S+) \[([0-9a-f]+)-([0-9a-f]+)\]')
    fs = []
    for line in open(path, encoding='utf-8', errors='replace'):
        m = rx.match(line)
        if m: fs.append((int(m.group(3), 16), int(m.group(4), 16), m.group(2)))
    fs.sort()
    return fs

def func_of(fs, eip):
    best = None
    for lo, hi, name in fs:
        if lo <= eip - 1 <= hi: best = name
        if lo > eip: break
    return best

def main(argv):
    args, opt, it = [], {}, iter(argv[1:])
    for a in it:
        if a.startswith('--'): opt[a[2:]] = next(it)
        else: args.append(a)
    if not args: print(__doc__); return
    length = int(opt.get('len', 4)); rw = opt.get('rw', 'w')
    secs = float(args[1]) if len(args) > 1 else 10.0
    p = Proc()
    addrs = [resolve(p, s) for s in args[0].split(',')][:4]
    for a in addrs:
        if a % length: sys.exit(f'{a:#x} não está alinhado a {length}')
    pid = p.pid
    print(f'pid {pid}; alvos: ' + ', '.join(f'{a:#010x}' for a in addrs) + f'; {secs}s; len {length}; {rw}', flush=True)
    if not k32.DebugActiveProcess(pid):
        sys.exit(f'DebugActiveProcess falhou ({ctypes.get_last_error()})')
    k32.DebugSetProcessKillOnExit(False)
    handles = {}
    hits = collections.Counter(); first = {}
    ev = ctypes.create_string_buffer(176)
    armed = False; t_end = None
    try:
        while True:
            if t_end and time.time() > t_end: break
            if not k32.WaitForDebugEvent(ev, 100): continue
            code, epid, tid = struct.unpack_from('<III', ev, 0)
            cont = DBG_CONTINUE
            if code == 1:  # EXCEPTION
                exc = struct.unpack_from('<I', ev, 16)[0]
                if exc in (STATUS_WX86_SINGLE_STEP, STATUS_SINGLE_STEP) and armed:
                    h = handles.get(tid) or k32.OpenThread(THREAD_ACCESS, False, tid); handles[tid] = h
                    c = get_ctx(h, WOW64_CONTEXT_FULLDBG)
                    if c is not None:
                        dr6 = r32(c, 'dr6'); eip = r32(c, 'eip')
                        which = [i for i in range(4) if dr6 & (1 << i)]
                        for i in which:
                            hits[(eip, i)] += 1
                            if (eip, i) not in first:
                                val = p.rd(addrs[i], length)
                                first[(eip, i)] = {k: r32(c, k) for k in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp', 'esp')}
                                first[(eip, i)]['valor'] = val.hex() if val else None
                                st = p.rd(r32(c, 'esp'), 0x80)  # topo da pilha: candidatos a endereço de retorno
                                if st:
                                    ws = struct.unpack('<32I', st)
                                    first[(eip, i)]['pilha'] = [hex(w) for w in ws if 0x401000 <= w < 0x750000][:8]
                        w32(c, 'dr6', 0); w32(c, 'flags', WOW64_CONTEXT_DEBUG)
                        k32.Wow64SetThreadContext(h, c)
                        if not which: cont = DBG_EXCEPTION_NOT_HANDLED
                elif exc in (STATUS_WX86_BREAKPOINT, STATUS_BREAKPOINT) and not armed:
                    n = 0
                    for t in threads(pid):
                        h = handles.get(t) or k32.OpenThread(THREAD_ACCESS, False, t); handles[t] = h
                        n += arm(h, addrs, length, rw, suspend=False)
                    armed = True; t_end = time.time() + secs
                    print(f'armado em {n} threads', flush=True)
                elif exc in (STATUS_WX86_BREAKPOINT, STATUS_BREAKPOINT):
                    cont = DBG_CONTINUE if exc == STATUS_WX86_BREAKPOINT else DBG_EXCEPTION_NOT_HANDLED
                else:
                    cont = DBG_EXCEPTION_NOT_HANDLED
            elif code == 2:  # CREATE_THREAD
                h = k32.OpenThread(THREAD_ACCESS, False, tid); handles[tid] = h
                if armed: arm(h, addrs, length, rw, suspend=False)
            elif code == 3:  # CREATE_PROCESS: fecha hFile
                hf = struct.unpack_from('<Q', ev, 16)[0]
                if hf: k32.CloseHandle(hf)
            elif code == 6:  # LOAD_DLL: fecha hFile
                hf = struct.unpack_from('<Q', ev, 16)[0]
                if hf: k32.CloseHandle(hf)
            elif code == 5:  # EXIT_PROCESS
                print('o jogo fechou'); break
            k32.ContinueDebugEvent(epid, tid, cont)
    finally:
        for t in threads(pid):
            h = handles.get(t) or k32.OpenThread(THREAD_ACCESS, False, t)
            if h: arm(h, [], length, rw, suspend=True)
        # drena eventos pendentes antes de soltar
        while k32.WaitForDebugEvent(ev, 50):
            code, epid, tid = struct.unpack_from('<III', ev, 0)
            k32.ContinueDebugEvent(epid, tid, DBG_CONTINUE)
        k32.DebugActiveProcessStop(pid)
        for h in handles.values():
            if h: k32.CloseHandle(h)
        print('desanexado', flush=True)
    fs = load_funcs(opt['funcs']) if 'funcs' in opt else []
    print(f'{sum(hits.values())} disparos, {len(hits)} EIPs distintos')
    for (eip, i), n in hits.most_common():
        fn = func_of(fs, eip) if fs else ''
        print(f'  DR{i} alvo {addrs[i]:#010x}  EIP {eip:#010x}  x{n:<7} {fn or ""}  primeiro: {first[(eip, i)]}')

if __name__ == '__main__':
    main(sys.argv)
