#!/usr/bin/env python3
"""ttdat.py — leitor dos arquivos .DAT da TT Games (MkDat v4.0) de LEGO Star Wars: The Complete Saga.

SOMENTE LEITURA: nunca escreve nos .DAT. Extrai para uma pasta local (nunca versionada).

Formato (descoberto na etapa de tradução, ver translation/README.md):
  dword  toc_offset   (offset absoluto do TOC; = tamanho do arquivo - toc_size)
  dword  toc_size
  ...dados dos arquivos...
  TOC @ toc_offset:
    int32  versão (-3)
    int32  N  (nº de registros)
    N x { u32 offset (em blocos de 256 bytes), u32 tam_comprimido, u32 tam_bruto, u32 tipo }   tipo 0 = bruto, 2 = LZH (lh5, janela 8 KB)
    u32 nNos, u32 nNomes, u32, u32
    nNos x { u32 off_nome, i16 a, u16 b }  (árvore de diretórios: a<0 = diretório; a>=0 = arquivo)
    tabela de nomes (strings ASCIIZ concatenadas)
    N x u32 hashes dos caminhos, em ordem crescente (aqui: um por registro, na mesma ordem dos registros)

Uso:
  python tools/ttdat.py list  <DAT> [filtro]
  python tools/ttdat.py get   <DAT> <registro|nome> <saida>
  python tools/ttdat.py dump  <DAT> <pasta> [filtro]
"""
import struct, sys, os, re

# ---------------------------------------------------------------- LZH (lh5)

class _Bits:
    def __init__(self, data):
        self.d = data
        self.pos = 0       # bit position
        self.n = len(data) * 8

    def peek(self, k):
        # k <= 16; lê além do fim como zeros
        p = self.pos
        byte = p >> 3
        chunk = int.from_bytes(self.d[byte:byte + 4].ljust(4, b"\0"), "big")
        return (chunk >> (32 - (p & 7) - k)) & ((1 << k) - 1)

    def get(self, k):
        if k == 0:
            return 0
        v = self.peek(k)
        self.pos += k
        return v

    def skip(self, k):
        self.pos += k


class _Huff:
    """Huffman canônico (códigos atribuídos por comprimento, depois por índice do símbolo)."""
    def __init__(self, lens, single=None):
        self.single = single
        self.table = {}
        self.maxlen = 0
        if single is not None:
            return
        code = 0
        maxl = max(lens) if lens else 0
        self.maxlen = maxl
        for l in range(1, maxl + 1):
            for s, sl in enumerate(lens):
                if sl == l:
                    self.table[(l, code)] = s
                    code += 1
            code <<= 1

    def decode(self, b):
        if self.single is not None:
            return self.single
        code = 0
        for l in range(1, self.maxlen + 1):
            code = (code << 1) | b.get(1)
            s = self.table.get((l, code))
            if s is not None:
                return s
        raise ValueError("código Huffman inválido")


def _read_pt_len(b, nn, nbit, i_special):
    n = b.get(nbit)
    if n == 0:
        return _Huff(None, single=b.get(nbit))
    lens = [0] * nn
    i = 0
    while i < n:
        c = b.peek(3)
        if c == 7:
            mask = 0x1000
            bits = b.peek(16)
            c = 7
            while bits & mask:
                mask >>= 1
                c += 1
            b.skip(c - 3)
        else:
            b.skip(3)
        lens[i] = c
        i += 1
        if i == i_special:
            c = b.get(2)
            for _ in range(c):
                lens[i] = 0
                i += 1
    return _Huff(lens)


def lh5_decompress(data, out_size):
    NC, NT, NP = 510, 19, 14
    b = _Bits(data)
    out = bytearray()
    blocksize = 0
    ctab = ptab = None
    while len(out) < out_size:
        if blocksize == 0:
            blocksize = b.get(16)
            tt = _read_pt_len(b, NT, 5, 3)
            # read_c_len
            n = b.get(9)
            if n == 0:
                ctab = _Huff(None, single=b.get(9))
            else:
                clen = [0] * NC
                i = 0
                while i < n:
                    c = tt.decode(b)
                    if c <= 2:
                        if c == 0:
                            c = 1
                        elif c == 1:
                            c = b.get(4) + 3
                        else:
                            c = b.get(9) + 20
                        i += c
                    else:
                        clen[i] = c - 2
                        i += 1
                ctab = _Huff(clen)
            ptab = _read_pt_len(b, NP, 4, -1)
        blocksize -= 1
        c = ctab.decode(b)
        if c < 256:
            out.append(c)
        else:
            ln = c - 256 + 3
            j = ptab.decode(b)
            if j:
                j = (1 << (j - 1)) + b.get(j - 1)
            src = len(out) - j - 1
            for _ in range(ln):
                out.append(out[src] if src >= 0 else 0)
                src += 1
    return bytes(out[:out_size])


def lz2k_decompress(data, out_size):
    """Contêiner "LZ2K": sequência de blocos [b'LZ2K', u32 tam_bruto, u32 tam_comp] + fluxo lh5."""
    out = bytearray()
    p = 0
    while p < len(data) and len(out) < out_size:
        if data[p:p + 4] != b"LZ2K":
            raise ValueError("bloco sem LZ2K em %d" % p)
        raw, comp = struct.unpack_from("<II", data, p + 4)
        out += lh5_decompress(data[p + 12:p + 12 + comp], raw)
        p += 12 + comp
    return bytes(out[:out_size])


# ---------------------------------------------------------------- DAT

class Dat:
    def __init__(self, path):
        self.path = path
        self.f = open(path, "rb")
        self.size = os.path.getsize(path)
        toc_off, toc_size = struct.unpack("<II", self.f.read(8))
        self.f.seek(toc_off)
        toc = self.f.read(toc_size)
        self.ver, self.n = struct.unpack_from("<iI", toc, 0)
        self.recs = [struct.unpack_from("<IIII", toc, 8 + 16 * i) for i in range(self.n)]
        p = 8 + 16 * self.n
        (self.n_nodes,) = struct.unpack_from("<I", toc, p)
        # nó: (i16 filho/-arquivo, i16 irmão, u32 off_nome); nó 0 = raiz (X = 1º nó do nível 0)
        self.nodes = [struct.unpack_from("<hhI", toc, p + 4 + 8 * i) for i in range(self.n_nodes)]
        p += 4 + 8 * self.n_nodes
        (nsz,) = struct.unpack_from("<I", toc, p)
        self.names_base = p + 4
        self.toc = toc
        # os arquivos estão gravados na ordem da árvore: folha -X = X-ésimo registro por offset
        self.by_off = sorted(range(self.n), key=lambda i: self.recs[i][0])
        self._files = None

    def _name(self, o):
        e = self.toc.index(b"\0", self.names_base + o)
        return self.toc[self.names_base + o:e].decode("latin1")

    def files(self):
        """lista [(caminho, índice_do_registro)] percorrendo a árvore."""
        if self._files is not None:
            return self._files
        out = []
        stack = [(self.nodes[0][0], "")]
        while stack:
            i, prefix = stack.pop()
            while i:
                x, y, no = self.nodes[i]
                name = self._name(no)
                if x > 0:
                    stack.append((x, prefix + name + "\\"))
                else:
                    out.append((prefix + name, self.by_off[-x]))
                i = y
        self._files = out
        return out

    def read(self, i):
        off, comp, raw, typ = self.recs[i]
        self.f.seek(off * 256)
        d = self.f.read(comp)
        if typ == 0:
            return d
        if typ == 2:
            return lz2k_decompress(d, raw)
        raise ValueError("tipo %d desconhecido" % typ)


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 1
    cmd, path = argv[1], argv[2]
    d = Dat(path)
    if cmd == "info":
        print("versão", d.ver, "registros", d.n, "nós", d.n_nodes)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
