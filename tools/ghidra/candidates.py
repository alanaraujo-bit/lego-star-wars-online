"""Gera inícios de função candidatos para o LswDump.java (um 0x... por linha).

Fontes (somente leitura do exe):
  - destinos de CALL rel32 (E8) dentro de .text;
  - dwords em seções de dados que apontam para .text (tabelas de handlers);
  - endereços alinhados em 16 logo após preenchimento CC/90.
Endereços já dentro de funções são ignorados pelo próprio LswDump.

uso: python candidates.py <exe> <saida.txt>
"""
import struct, sys

def main(exe, out):
    d = open(exe, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3C)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    base = struct.unpack_from('<I', d, pe + 24 + 28)[0]
    secs = []
    for i in range(nsec):
        name, vsz, va, rsz, raw = struct.unpack_from('<8sIIII', d, pe + 24 + optsz + 40 * i)
        secs.append((name.rstrip(b'\0').decode(), base + va, raw, rsz))
    name, tva, traw, tsz = next(s for s in secs if s[0] == '.text')
    text = d[traw:traw + tsz]
    in_text = lambda v: tva <= v < tva + tsz
    c = set()
    for i in range(len(text) - 5):
        if text[i] == 0xE8:
            t = tva + i + 5 + struct.unpack_from('<i', text, i + 1)[0]
            if in_text(t):
                c.add(t)
    for n, va, raw, rsz in secs:
        if n == '.text':
            continue
        for o in range(raw, raw + rsz - 3, 4):
            v = struct.unpack_from('<I', d, o)[0]
            if in_text(v):
                c.add(v)
    for i in range(1, len(text)):
        a = tva + i
        if a % 16 == 0 and text[i - 1] in (0xCC, 0x90) and text[i] not in (0xCC, 0x90, 0x00):
            c.add(a)
    with open(out, 'w') as f:
        for a in sorted(c):
            f.write('0x%x\n' % a)
    print(len(c), 'candidatos')

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
