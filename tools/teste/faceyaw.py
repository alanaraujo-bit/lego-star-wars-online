"""Vira o P1 para um ângulo (u16, 0 = +z, 16384 = +x). Uso: python faceyaw.py 16384"""
import os,sys,struct,ctypes; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from lswmem import Proc
p=Proc(); a=p.u32(0x93D830); y=int(sys.argv[1])
k=ctypes.windll.kernel32; h=k.OpenProcess(0x1F0FFF,False,p.pid); n=ctypes.c_size_t()
for off in (0x58,0x5A,0x27A):
    b=struct.pack('<H',y); k.WriteProcessMemory(h,ctypes.c_void_p(a+off),b,2,ctypes.byref(n))
k.CloseHandle(h)
