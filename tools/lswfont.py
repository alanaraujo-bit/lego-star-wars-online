#!/usr/bin/env python3
"""lswfont.py — acrescenta os glifos pt-BR que faltam na fonte do jogo (STARWARS_FONT_PC.FNT).

O jogo não traz ã õ Õ Â Ç Ô Ê (só Ã, ç e as demais vogais acentuadas). Esta ferramenta lê o FNT original (extraído
localmente pelo lswtext.py; NUNCA entra no repositório), compõe os glifos que faltam a partir dos existentes
(letra base + til/circunflexo/cedilha) e grava um FNT novo em <trabalho>/dist/ptbr/stuff/text/starwars_font_pc.fnt,
que o mod (src/mod/text.c) serve no lugar do original sem alterar nenhum arquivo do jogo.

Formato do FNT (PC), descoberto por engenharia reversa (docs/traducao.md):
  0x00  u32 = tamanho até o fim do DDS; 0x04 = 12; 0x08 = 0xF78; ... 0x18 = fim do mapa; 0x1C = nº de glifos (239)
  0x24  f32 altura da linha (48.0), 0x2C f32 12.0
  0x60  tabela de glifos: 12 bytes por glifo = f32 x, y, largura (em px do atlas; linhas de 48 px)
  0xB90 mapa de caracteres: pares (u16 código Unicode, u16 índice do glifo) em ordem crescente, termina em FFFF FFFF
  0xF80 DDS 1024x1024 DXT5 (128 + 1 MiB) e 48 bytes finais.
Em vez de crescer o arquivo, REAPROVEITAMOS células de glifos de alfabetos que o pt-BR não usa (cirílico/polonês):
só mudam o código no mapa, a largura na tabela e os pixels da célula. O tamanho do arquivo não muda.

Uso:  python tools/lswfont.py build [--work PASTA] [--png]     (--png grava o atlas antes/depois p/ conferir)
"""
import argparse, os, struct, sys
import numpy as np

DEF_WORK = r"C:\Games\_lsw_ptbr_work"
MAP_START, MAP_END = 0xB90, 3936
GT = 0x60
DDS_OFF = 3968
ATLAS = 1024
ROW_H = 48


# ---------------- DXT5 ----------------
def dxt5_decode(data, w, h):
    n = (w // 4) * (h // 4)
    blk = np.frombuffer(data, dtype=np.uint8, count=n * 16).reshape(n, 16)
    a0 = blk[:, 0].astype(np.int32); a1 = blk[:, 1].astype(np.int32)
    ab = np.zeros(n, dtype=np.uint64)
    for i in range(6):
        ab |= blk[:, 2 + i].astype(np.uint64) << np.uint64(8 * i)
    tab = np.zeros((n, 8), dtype=np.int32)
    tab[:, 0] = a0; tab[:, 1] = a1
    gt = (a0 > a1)
    for k in range(6):
        tab[:, 2 + k] = np.where(gt, ((6 - k) * a0 + (k + 1) * a1) // 7, 0)
    for k in range(4):
        tab[:, 2 + k] = np.where(gt, tab[:, 2 + k], ((4 - k) * a0 + (k + 1) * a1) // 5)
    tab[:, 6] = np.where(gt, tab[:, 6], 0); tab[:, 7] = np.where(gt, tab[:, 7], 255)
    alpha = np.zeros((n, 16), dtype=np.int32)
    for p in range(16):
        idx = ((ab >> np.uint64(3 * p)) & np.uint64(7)).astype(np.int32)
        alpha[:, p] = tab[np.arange(n), idx]
    c0 = blk[:, 8].astype(np.int32) | (blk[:, 9].astype(np.int32) << 8)
    c1 = blk[:, 10].astype(np.int32) | (blk[:, 11].astype(np.int32) << 8)

    def rgb565(c):
        return np.stack([((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31], axis=1)
    r0, r1 = rgb565(c0), rgb565(c1)
    cols = np.zeros((n, 4, 3), dtype=np.int32)
    cols[:, 0] = r0; cols[:, 1] = r1
    cols[:, 2] = (2 * r0 + r1) // 3; cols[:, 3] = (r0 + 2 * r1) // 3   # DXT5: sempre o modo de 4 cores
    ci = blk[:, 12].astype(np.uint32) | (blk[:, 13].astype(np.uint32) << 8) | (blk[:, 14].astype(np.uint32) << 16) | (blk[:, 15].astype(np.uint32) << 24)
    out = np.zeros((h, w, 4), dtype=np.uint8)
    bw = w // 4
    for p in range(16):
        idx = ((ci >> np.uint32(2 * p)) & np.uint32(3)).astype(np.int32)
        rgb = cols[np.arange(n), idx]
        by, bx = np.divmod(np.arange(n), bw)
        py, px = divmod(p, 4)
        out[by * 4 + py, bx * 4 + px, :3] = rgb
        out[by * 4 + py, bx * 4 + px, 3] = alpha[:, p]
    return out


def _enc_alpha(a):
    """a: 16 valores 0..255 -> 8 bytes (modo 8 níveis a0>a1), erro mínimo entre alguns pares candidatos."""
    lo, hi = int(a.min()), int(a.max())
    if lo == hi:
        return bytes([hi, lo, 0, 0, 0, 0, 0, 0]) if hi != lo else bytes([hi, lo] + [0] * 6)
    best = None
    for a0, a1 in ((hi, lo), (min(255, hi), max(0, lo))):
        if a0 <= a1:
            continue
        pal = np.array([a0, a1] + [((6 - k) * a0 + (k + 1) * a1) // 7 for k in range(6)])
        idx = np.abs(a[:, None] - pal[None, :]).argmin(axis=1)
        err = int(((pal[idx] - a) ** 2).sum())
        if best is None or err < best[0]:
            best = (err, a0, a1, idx)
    _, a0, a1, idx = best
    bits = 0
    for p in range(16):
        bits |= int(idx[p]) << (3 * p)
    return bytes([a0, a1]) + bits.to_bytes(6, "little")


def _enc_color(px):
    """px: 16x3 -> 8 bytes (c0, c1, índices). Fonte quase toda branca: dois extremos por luminância."""
    lum = px.sum(axis=1)
    i0, i1 = int(lum.argmax()), int(lum.argmin())
    def to565(c):
        return ((int(c[0]) * 31 + 127) // 255) << 11 | ((int(c[1]) * 63 + 127) // 255) << 5 | ((int(c[2]) * 31 + 127) // 255)
    c0, c1 = to565(px[i0]), to565(px[i1])
    if c0 < c1:
        c0, c1 = c1, c0
    def rgb(c):
        return np.array([((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31])
    r0, r1 = rgb(c0), rgb(c1)
    pal = np.stack([r0, r1, (2 * r0 + r1) // 3, (r0 + 2 * r1) // 3])
    idx = ((px[:, None, :] - pal[None, :, :]) ** 2).sum(axis=2).argmin(axis=1)
    bits = 0
    for p in range(16):
        bits |= int(idx[p]) << (2 * p)
    return c0.to_bytes(2, "little") + c1.to_bytes(2, "little") + bits.to_bytes(4, "little")


def dxt5_encode_blocks(img, blocks, orig):
    """Reescreve só os blocos 4x4 (bx,by) em 'orig' (bytearray do DXT5); o resto fica byte a byte igual."""
    bw = img.shape[1] // 4
    for bx, by in blocks:
        t = img[by * 4:by * 4 + 4, bx * 4:bx * 4 + 4].reshape(16, 4).astype(np.int32)
        enc = _enc_alpha(t[:, 3]) + _enc_color(t[:, :3])
        o = (by * bw + bx) * 16
        orig[o:o + 16] = enc


# ---------------- FNT ----------------
class Fnt:
    def __init__(self, raw):
        self.raw = bytearray(raw)
        self.nglyph = struct.unpack_from("<I", raw, 0x1C)[0]
        self.glyph = [list(struct.unpack_from("<3f", raw, GT + 12 * i)) for i in range(self.nglyph)]
        self.cmap = [struct.unpack_from("<HH", raw, p) for p in range(MAP_START, MAP_END, 4)]
        assert raw[DDS_OFF:DDS_OFF + 4] == b"DDS "
        self.dxt = bytearray(raw[DDS_OFF + 128:DDS_OFF + 128 + ATLAS * ATLAS])
        self.img = dxt5_decode(bytes(self.dxt), ATLAS, ATLAS)

    def gid(self, ch):
        for c, g in self.cmap:
            if c == ord(ch):
                return g
        return None

    def cell(self, g, pad=0):
        x, y, w = self.glyph[g]
        return int(x), int(y), int(w)

    def tobytes(self):
        raw = bytearray(self.raw)
        for i, (x, y, w) in enumerate(self.glyph):
            struct.pack_into("<3f", raw, GT + 12 * i, x, y, w)
        cm = sorted(self.cmap)
        for i, (c, g) in enumerate(cm):
            struct.pack_into("<HH", raw, MAP_START + 4 * i, c, g)
        raw[DDS_OFF + 128:DDS_OFF + 128 + ATLAS * ATLAS] = self.dxt
        return bytes(raw)


def fillmask(cell):
    """pixels do preenchimento branco da letra (o contorno escuro e o antialias ficam de fora)"""
    return (cell[:, :, 0] > 128) & (cell[:, :, 3] > 128)


def dilate(m, r):
    out = np.zeros_like(m)
    h, w = m.shape
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            ys = slice(max(0, dy), h + min(0, dy)); yd = slice(max(0, -dy), h + min(0, -dy))
            xs = slice(max(0, dx), w + min(0, dx)); xd = slice(max(0, -dx), w + min(0, -dx))
            out[yd, xd] |= m[ys, xs]
    return out


def fill_clusters(cell):
    rows = np.where(fillmask(cell).any(axis=1))[0]
    out, start, prev = [], None, None
    for r in rows:
        if start is None:
            start = prev = r
        elif r == prev + 1:
            prev = r
        else:
            out.append((start, prev)); start = prev = r
    if start is not None:
        out.append((start, prev))
    return out


def get_cell(fnt, ch):
    g = fnt.gid(ch)
    x, y, w = fnt.cell(g)
    return fnt.img[y:y + ROW_H, x:x + w].copy(), g


def merge_into(dst, src_px, dy, dx):
    """põe os pixels de src_px (h,w,4; alfa 0 = vazio) em dst deslocados; o branco vence o contorno escuro."""
    h, w = src_px.shape[:2]
    for yy in range(h):
        ty = yy + dy
        if not 0 <= ty < dst.shape[0]:
            continue
        for xx in range(w):
            tx = xx + dx
            if not 0 <= tx < dst.shape[1]:
                continue
            s = src_px[yy, xx]
            if s[3] == 0:
                continue
            d = dst[ty, tx]
            if d[3] == 0:
                dst[ty, tx] = s
            elif s[3] >= 128 and d[3] >= 128:
                if s[0] > d[0]:
                    dst[ty, tx] = s
            elif s[3] > d[3]:
                dst[ty, tx] = s


def extract_part(cell, mask_rows, margin=3):
    """pixels (com contorno) em volta do preenchimento restrito às linhas mask_rows=(r0,r1); resto transparente."""
    fm = fillmask(cell)
    sel = np.zeros_like(fm)
    sel[mask_rows[0]:mask_rows[1] + 1] = fm[mask_rows[0]:mask_rows[1] + 1]
    keep = dilate(sel, margin) & (cell[:, :, 3] > 0)
    part = cell.copy()
    part[~keep] = 0
    cols = np.where(sel.any(axis=0))[0]
    return part, (cols.min() + cols.max()) / 2.0


def fill_center(cell):
    cols = np.where(fillmask(cell).any(axis=0))[0]
    return (cols.min() + cols.max()) / 2.0


def put_mark(base_cell, mark_cell, rows, dy=0):
    part, mc = extract_part(mark_cell, rows)
    out = base_cell.copy()
    dx = int(round(fill_center(base_cell) - mc))
    merge_into(out, part, dy, dx)
    return out


def strip_accent(cell):
    """só o corpo da letra (o último grupo de linhas de preenchimento) com seu contorno; tira a marca de cima"""
    fm = fillmask(cell)
    r0, r1 = fill_clusters(cell)[-1]
    body = np.zeros_like(fm)
    body[r0:r1 + 1] = fm[r0:r1 + 1]
    keep = dilate(body, 3) & (cell[:, :, 3] > 0)
    keep[:max(0, r0 - 3)] = False
    out = cell.copy()
    out[~keep] = 0
    return out


def compose(fnt):
    """devolve {caractere: imagem RGBA 48 x largura} com os glifos novos.
    Maiúsculas acentuadas do jogo são desenhadas MENORES (corpo a partir da linha ~11) para caber a marca em cima;
    por isso Â/Ê/Ô/Õ usam o corpo de Á/É/Ó e o resto vem das marcas de â, ñ e Ã."""
    cell = lambda ch: get_cell(fnt, ch)[0]
    n_t, A_t, a_c = cell("ñ"), cell("Ã"), cell("â")
    til_low, til_cap, circ = fill_clusters(n_t)[0], fill_clusters(A_t)[0], fill_clusters(a_c)[0]
    a_p, o_p, C_p = cell("a"), cell("o"), cell("C")
    new = {
        "ã": put_mark(a_p, n_t, til_low),
        "õ": put_mark(o_p, n_t, til_low),
        "Õ": put_mark(strip_accent(cell("Ó")), A_t, til_cap),
        "Â": put_mark(strip_accent(cell("Á")), a_c, circ, -1),
        "Ô": put_mark(strip_accent(cell("Ó")), cell("ô"), fill_clusters(cell("ô"))[0], -1),
        "Ê": put_mark(strip_accent(cell("É")), a_c, circ, -1),
    }
    # cedilha: o que o 'ç' tem abaixo da linha de base do 'c' comum
    c_p, c_cd = cell("c"), cell("ç")
    base_row = np.where(fillmask(c_p).any(axis=1))[0].max()
    rows_cd = np.where(fillmask(c_cd).any(axis=1))[0]
    if base_row + 1 > rows_cd.max():
        raise SystemExit("cedilha do ç não encontrada")
    new["Ç"] = put_mark(C_p, c_cd, (base_row + 1, rows_cd.max()))
    return new


# células aproveitadas: glifos de alfabetos que o pt-BR não usa; (caractere novo, código Unicode antigo da célula)
DONORS = [("ã", "Ж"), ("õ", "Ш"), ("Õ", "Щ"), ("Â", "Ф"), ("Ô", "Ю"), ("Ê", "Д"), ("Ç", "Ы")]


def paint(fnt, img, new):
    """grava os glifos novos em 'img' (RGBA do atlas) usando as células dos doadores; devolve os blocos 4x4 tocados"""
    cm = dict((c, g) for c, g in fnt.cmap)
    touched = set()
    for ch, donor in DONORS:
        g = cm[ord(donor)]
        x, y, w = fnt.cell(g)
        g_img = new[ch]
        if g_img.shape[1] > w:
            raise SystemExit(f"célula de {donor!r} (w={w}) menor que o glifo novo {ch!r} (w={g_img.shape[1]})")
        img[y:y + ROW_H, x:x + w, 3] = 0
        img[y:y + ROW_H, x:x + g_img.shape[1]] = g_img
        for by in range(y // 4, (y + ROW_H + 3) // 4):
            for bx in range(x // 4, (x + w + 3) // 4):
                touched.add((bx, by))
    return sorted(touched)


def build(work, png=False):
    tdir = os.path.join(work, "gamedat", "STUFF", "TEXT")
    out_dir = os.path.join(work, "dist", "ptbr", "stuff", "text")
    os.makedirs(out_dir, exist_ok=True)
    fnt = Fnt(open(os.path.join(tdir, "STARWARS_FONT_PC.FNT"), "rb").read())
    if png:
        from PIL import Image
        os.makedirs(os.path.join(work, "png"), exist_ok=True)
        Image.fromarray(fnt.img).save(os.path.join(work, "png", "fnt_before.png"))
    new = compose(fnt)
    cm = dict((c, g) for c, g in fnt.cmap)
    # atlas dentro do FNT + tabela de glifos e mapa de caracteres
    blocks = paint(fnt, fnt.img, new)
    # atlas soltos de 1024x1024 (o motor pode carregar a textura à parte; o layout é o mesmo), antes de mexer na tabela
    for name in ("PC_STARWARS_FONT_PC.DDS", "STARWARS_FONT_PC_PC.DDS"):
        raw = bytearray(open(os.path.join(tdir, name), "rb").read())
        dxt = bytearray(raw[128:128 + ATLAS * ATLAS])
        img = dxt5_decode(bytes(dxt), ATLAS, ATLAS)
        dxt5_encode_blocks(img, paint(fnt, img, new), dxt)
        raw[128:128 + ATLAS * ATLAS] = dxt
        open(os.path.join(out_dir, name.lower()), "wb").write(bytes(raw))
        print("gravado", name.lower())
    for ch, donor in DONORS:
        g = cm[ord(donor)]
        print(f"{ch}: glifo {g} (antes {donor}) larg {fnt.glyph[g][2]:.0f} -> {new[ch].shape[1]}")
        fnt.glyph[g][2] = float(new[ch].shape[1])
        fnt.cmap = [(ord(ch) if (c == ord(donor) and gg == g) else c, gg) for c, gg in fnt.cmap]
    # ã passa a ter glifo próprio (antes apontava para o de Ã)
    fnt.cmap = [(c, gg) for c, gg in fnt.cmap if not (c in {ord(ch) for ch, _ in DONORS} and gg == cm[ord("Ã")])]
    dxt5_encode_blocks(fnt.img, blocks, fnt.dxt)
    dst = os.path.join(out_dir, "starwars_font_pc.fnt")
    open(dst, "wb").write(fnt.tobytes())
    print("gravado", dst, "-", len(blocks), "blocos DXT5 reescritos")
    if png:
        from PIL import Image
        Image.fromarray(dxt5_decode(bytes(fnt.dxt), ATLAS, ATLAS)).save(os.path.join(work, "png", "fnt_after.png"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", choices=["build"])
    ap.add_argument("--work", default=DEF_WORK)
    ap.add_argument("--png", action="store_true")
    a = ap.parse_args()
    build(a.work, a.png)


if __name__ == "__main__":
    main()
