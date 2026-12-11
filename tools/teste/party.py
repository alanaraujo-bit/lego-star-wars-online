"""Mostra o grupo (8 slots) e muda de linha quando algo muda (personagem, vida, humano). Uso: python party.py [segundos]"""
import os, sys, time, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from lswmem import Proc
p = Proc(); secs = float(sys.argv[1]) if len(sys.argv) > 1 else 0; t0 = time.perf_counter(); last = None
while True:
    p1, p2 = p.u32(0x93D830), p.u32(0x93D834)
    out = []
    for i in range(8):
        o = p.u32(0x93D810 + 4 * i)
        if not o: continue
        c = struct.unpack('<h', p.rd(o + 0x1064, 2))[0]; hp = struct.unpack('<b', p.rd(o + 0x107F, 1))[0]
        fl = p.u32(o + 0x1FC); tag = 'P1' if o == p1 else 'P2' if o == p2 else '  '
        out.append(f'{i}:{tag} c{c} hp{hp}{"H" if fl & 0x80 else ""}')
    s = ' | '.join(out)
    if s != last: print(f'{time.perf_counter()-t0:6.2f} {s}', flush=True); last = s
    if time.perf_counter() - t0 >= secs: break
    time.sleep(0.05)
