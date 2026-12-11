"""Segue P1 e P2 a cada 0,5 s: posição, yaw, botões e analógico do bloco de controle do P2. Uso: python track.py segundos"""
import os,sys,struct,time; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from lswmem import Proc
p=Proc(); t0=time.time()
while time.time()-t0<float(sys.argv[1]):
    a,b=p.u32(0x93D830),p.u32(0x93D834)
    pa=struct.unpack('<3f',p.rd(a+0x5C,12)); pb=struct.unpack('<3f',p.rd(b+0x5C,12))
    ctl=p.u32(b+0xCA4); dev=p.u32(ctl) if ctl else 0
    print(f'{time.time()-t0:4.1f} P1 c{p.s16(a+0x1064)} ({pa[0]:7.2f},{pa[1]:6.2f},{pa[2]:7.2f}) P2 c{p.s16(b+0x1064)} ({pb[0]:7.2f},{pb[1]:6.2f},{pb[2]:7.2f}) yaw{p.u16(b+0x5A):6} btn{p.u32(ctl+4) if ctl else 0:x} ana({p.f32(ctl+0x2C):.2f},{p.f32(ctl+0x30):.2f}) dev({p.u8(dev+0x92) if dev else 0},{p.u8(dev+0x93) if dev else 0})', flush=True)
    time.sleep(0.5)
