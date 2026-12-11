"""Mostra o pedido de troca entre jogadores ([0x87A7E8..F4]) quando muda. Uso: python tagprobe.py segundos"""
import os, sys, time, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from lswmem import Proc
p = Proc(); t0 = time.perf_counter(); last = None
while time.perf_counter() - t0 < float(sys.argv[1]):
    a, b = p.u32(0x87A7E8), p.u32(0x87A7EC); t = struct.unpack('<f', p.rd(0x87A7F0, 4))[0]; ok = p.u32(0x87A7F4)
    p1, p2 = p.u32(0x93D830), p.u32(0x93D834)
    k = (a, b, round(t, 1), ok)
    if k != last:
        nm = lambda o: 'P1' if o == p1 else 'P2' if o == p2 else hex(o)
        print(f'{time.perf_counter()-t0:5.2f} A={nm(a)} B={nm(b)} T={t:.2f} OK={ok}', flush=True); last = k
    time.sleep(0.005)
