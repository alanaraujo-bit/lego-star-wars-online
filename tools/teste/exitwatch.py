"""Espera um processo terminar e mostra o código de saída: python exitwatch.py pid"""
import ctypes, sys, time
k = ctypes.WinDLL('kernel32'); k.OpenProcess.restype = ctypes.c_void_p
h = k.OpenProcess(0x00100000 | 0x1000, False, int(sys.argv[1]))
if not h: sys.exit('OpenProcess falhou')
k.WaitForSingleObject(ctypes.c_void_p(h), 0xFFFFFFFF)
c = ctypes.c_ulong(); k.GetExitCodeProcess(ctypes.c_void_p(h), ctypes.byref(c))
print(time.strftime('%H:%M:%S'), 'pid', sys.argv[1], 'saiu com', hex(c.value), flush=True)
