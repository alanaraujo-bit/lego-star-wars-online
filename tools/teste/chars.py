"""Lista todos os personagens da fase (vetor [0x93D524], passo 0x10D8): char_id, vida, flags, posição, P1/P2/grupo. Uso: python chars.py"""
import os, sys, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from lswmem import Proc
p = Proc(); n = p.u32(0x93D520); base = p.u32(0x93D524)
p1, p2 = p.u32(0x93D830), p.u32(0x93D834); slots = [p.u32(0x93D810 + 4*i) for i in range(8)]
print('n', n, 'base', hex(base))
for i in range(n):
    o = base + i * 0x10D8
    c = p.s16(o + 0x1064); hp = p.s8(o + 0x107F); mx = p.u8(o + 0x107E); fl = p.u32(o + 0x1FC)
    pos = struct.unpack('<3f', p.rd(o + 0x5C, 12)); act = p.u8(o + 0x7B5); slot = p.s8(o + 0x280)
    tag = 'P1' if o == p1 else 'P2' if o == p2 else ('grp' if o in slots else '')
    print(f'{i:2} {hex(o)} c{c:4} hp{hp:3}/{mx:3} fl{fl:08x} act{act:3} slot{slot:3} ({pos[0]:7.2f},{pos[1]:6.2f},{pos[2]:7.2f}) {tag}')
