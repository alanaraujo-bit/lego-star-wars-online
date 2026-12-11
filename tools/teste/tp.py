"""Teleporta o P1 (escreve +0x5C). Uso: python tp.py x y z"""
import os,sys,struct,ctypes; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from lswmem import Proc
p=Proc(); a=p.u32(0x93D830); x,y,z=map(float,sys.argv[1:4])
k=ctypes.windll.kernel32; h=k.OpenProcess(0x1F0FFF,False,p.pid); n=ctypes.c_size_t()
k.WriteProcessMemory(h,ctypes.c_void_p(a+0x5C),struct.pack('<3f',x,y,z),12,ctypes.byref(n)); k.CloseHandle(h)
