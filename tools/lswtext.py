#!/usr/bin/env python3
"""lswtext.py — extrai e inventaria o texto de LEGO Star Wars: The Complete Saga (build GOG).

SOMENTE LEITURA nos arquivos do jogo. A saída (texto em inglês, dumps) vai para uma pasta LOCAL fora do
repositório (padrão: C:\\Games\\_lsw_ptbr_work) — nada do jogo é versionado.

Fontes de texto do jogo (todas dentro de GAME.DAT, ver translation/README.md):
  STUFF\\TEXT\\ENGLISH.TXT           tabela principal:  ID [pc] "texto"   (UTF-8 com BOM)
  STUFF\\TEXT\\ENGLISH_CREDITS.TXT   créditos (heading/title/name "texto") — o jogo lê SEMPRE a versão english
  STUFF\\TEXT\\TRC.CSV               mensagens de requisitos técnicos de plataforma (UTF-16)
  STUFF\\TEXT\\BADWORDS.TXT          filtro de palavrões (não traduzir)

Uso:
  python tools/lswtext.py extract [--game DIR] [--out DIR]   extrai tudo para --out (DATs lidos só para leitura)
  python tools/lswtext.py inventory [--out DIR]              gera inventario.json/.md a partir do extraído
"""
import argparse, collections, json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ttdat

DEF_GAME = r"C:\Games\LEGO Star Wars - work"
DEF_OUT = r"C:\Games\_lsw_ptbr_work"

# Linha de entrada: ID, etiqueta opcional de plataforma (pc/ps2/...), "texto", comentário opcional.
ENTRY_RX = re.compile(r'^\s*(\d+)\s*(?:(\w+)\s*)?"(.*)"\s*(?:(?://|;).*)?$')
# Códigos de controle/placeholder reconhecidos no texto (printf, botões, quebras)
CODE_RX = re.compile(r'%(?:[-+ 0#]*\d*(?:\.\d+)?[sdifxXc])|\[\[[^\]]*\]\]|\[[A-Z_]+\]|\\n|~\d+|\{[^}]*\}|<[^>]*>')


def parse_main(text):
    """Devolve (lista de entradas, linhas ignoradas). Entrada = dict(id, plat, text, line, section)."""
    entries, skipped = [], []
    section = ""
    for ln, raw in enumerate(text.split("\r\n"), 1):
        s = raw.strip()
        if not s:
            continue
        if s.startswith(";"):
            c = s.lstrip("; ").strip()
            if c and not set(c) <= set("@-=*# "):
                section = c
            continue
        m = ENTRY_RX.match(raw)
        if m:
            entries.append(dict(id=int(m.group(1)), plat=(m.group(2) or ""), text=m.group(3),
                                line=ln, section=section))
        else:
            skipped.append((ln, raw))
    return entries, skipped


def cmd_extract(a):
    game, out = a.game, a.out
    os.makedirs(out, exist_ok=True)
    dat = ttdat.Dat(os.path.join(game, "GAME.DAT"))
    files = dict((p.upper(), i) for p, i in dat.files())
    want = ["STUFF\\TEXT\\ENGLISH.TXT", "STUFF\\TEXT\\ENGLISH_CREDITS.TXT", "STUFF\\TEXT\\PC_ENGLISH_CREDITS.TXT",
            "STUFF\\TEXT\\TRC.CSV", "STUFF\\TEXT\\BADWORDS.TXT", "STUFF\\TEXT\\STARWARS_FONT.TXT",
            "STUFF\\TEXT\\STARWARS_FONT_PC.TXT", "STUFF\\TEXT\\STARWARS_FONT_PC.DDS",
            "STUFF\\TEXT\\STARWARS_FONT_PC.FNT", "STUFF\\TEXT\\BUTTONS_PC.FNT",
            "STUFF\\TEXT\\FRENCH.TXT", "STUFF\\TEXT\\SPANISH.TXT", "STUFF\\TEXT\\ITALIAN.TXT",
            "STUFF\\TEXT\\GERMAN.TXT"]
    base = os.path.join(out, "gamedat")
    for w in want:
        if w not in files:
            print("ausente:", w)
            continue
        p = os.path.join(base, *w.split("\\"))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(dat.read(files[w]))
        print("extraído", w)
    # lista completa de arquivos do jogo (só nomes e tamanhos)
    with open(os.path.join(out, "game_files.txt"), "w", encoding="utf-8") as f:
        for p, i in sorted(dat.files()):
            f.write("%s\t%d\n" % (p, dat.recs[i][2]))
    cmd_inventory(a)


def cmd_inventory(a):
    out = a.out
    p = os.path.join(out, "gamedat", "STUFF", "TEXT", "ENGLISH.TXT")
    text = open(p, "rb").read().decode("utf-8-sig")
    entries, skipped = parse_main(text)
    ids = [e["id"] for e in entries]
    dup = [k for k, v in collections.Counter(ids).items() if v > 1]
    used = [e for e in entries if e["id"] < 0x70D]      # o engine só guarda IDs < 0x70D (1805)
    codes = collections.Counter()
    for e in entries:
        for c in CODE_RX.findall(e["text"]):
            codes[c] += 1
    chars = collections.Counter(ch for e in entries for ch in e["text"] if ord(ch) > 126)
    sections = collections.OrderedDict()
    for e in entries:
        sections.setdefault(e["section"], []).append(e["id"])
    inv = dict(total=len(entries), unicos=len(set(ids)), duplicados=dup, usados_engine=len(used),
               ignorados=[l for _, l in skipped], codigos=codes.most_common(),
               nao_ascii=["%s U+%04X %d" % (c, ord(c), n) for c, n in chars.most_common()],
               secoes=[(s, min(v), max(v), len(v)) for s, v in sections.items()])
    json.dump(inv, open(os.path.join(out, "inventario.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    json.dump(entries, open(os.path.join(out, "en_entries.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print("strings:", len(entries), "IDs únicos:", len(set(ids)), "usados pelo engine (<1805):", len(used))
    print("linhas ignoradas:", skipped)
    print("códigos:", codes.most_common())
    print("não-ASCII:", inv["nao_ascii"])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", choices=["extract", "inventory"])
    ap.add_argument("--game", default=DEF_GAME)
    ap.add_argument("--out", default=DEF_OUT)
    a = ap.parse_args()
    {"extract": cmd_extract, "inventory": cmd_inventory}[a.cmd](a)


if __name__ == "__main__":
    main()
