"""Lista máquina, exportações e DLLs importadas de um PE (sem dependências). Uso: python tools/peexports.py arq.dll"""
import struct, sys
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
mach, nsec = struct.unpack_from('<HH', d, pe + 4); optsz = struct.unpack_from('<H', d, pe + 20)[0]
opt = pe + 24; magic = struct.unpack_from('<H', d, opt)[0]
dd = opt + (96 if magic == 0x10B else 112)
secs = [struct.unpack_from('<8sIIII', d, opt + optsz + 40 * i) for i in range(nsec)]
def off(rva):
    for nm, vs, va, rs, ra in secs:
        if va <= rva < va + max(vs, rs): return rva - va + ra
def cstr(o): return d[o:d.index(b'\0', o)].decode()
print('machine', hex(mach), 'PE32' if magic == 0x10B else 'PE32+')
erva = struct.unpack_from('<I', d, dd)[0]
if erva:
    e = off(erva); n = struct.unpack_from('<I', d, e + 24)[0]; names = off(struct.unpack_from('<I', d, e + 32)[0])
    print('exports:', [cstr(off(struct.unpack_from('<I', d, names + 4 * i)[0])) for i in range(n)])
irva = struct.unpack_from('<I', d, dd + 8)[0]
i = off(irva); imps = []
while True:
    name = struct.unpack_from('<I', d, i + 12)[0]
    if not name: break
    imps.append(cstr(off(name))); i += 20
print('imports:', imps)
