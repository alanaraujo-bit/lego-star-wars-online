#!/usr/bin/env python3
"""lswtrans.py — pipeline de tradução pt-BR do LEGO Star Wars: A Saga Completa.

Fluxo (nenhum texto/arquivo do jogo entra no repositório; só o pt-BR por ID):

  lswtext.py extract            -> extrai ENGLISH.TXT etc. do GAME.DAT para a pasta local de trabalho
  lswtrans.py batches           -> divide o inglês local em lotes (pasta de trabalho/batches/)
  (subagentes traduzem)         -> pasta de trabalho/out/batch_XX.json   {"id": "texto pt-BR"}
  lswtrans.py ingest            -> junta out/*.json em translation/ptbr/ptbr.tsv  (id <TAB> texto)
  lswtrans.py check             -> valida contra o inglês local (placeholders, tamanho, glossário, glifos)
  lswtrans.py build / cbuild    -> gera dist/ptbr/stuff/text/english.txt e english_credits.txt (entrega local)

A pasta de trabalho local (padrão C:\\Games\\_lsw_ptbr_work) NÃO faz parte do repositório.
"""
import argparse, json, os, re, sys, glob

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
DEF_WORK = r"C:\Games\_lsw_ptbr_work"
TSV = os.path.join(REPO, "translation", "ptbr", "ptbr.tsv")

# Faixas de IDs -> (nome do lote, contexto para o tradutor)
BATCHES = [
    ("01_misc", 20, 99, "Nome do jogo, nomes de missões e textos diversos de menu/HUD/mensagens de jogo (o jogador vê "
        "na tela durante e depois das fases). Use o glossário para termos de jogo."),
    ("02_personagens", 100, 278, "NOMES DE PERSONAGENS (lista de seleção, visualizador, loja). Mantenha nomes próprios "
        "como no glossário; traduza só os descritores e variantes entre parênteses. Respeite o limite de tamanho: são "
        "rótulos curtos exibidos em caixas de largura fixa."),
    ("03_missoes_minikits", 280, 399, "Nomes das missões do LEGO Star Wars I, textos de missões/progresso e nomes de "
        "minikits e veículos (Mini-kit = 'minikit')."),
    ("04a_abertura_ep1_3", 400, 499, "Textos de abertura (estilo letreiro dos filmes) e textos das fases. Tom épico e "
        "cinematográfico, como na dublagem brasileira de Star Wars. Limite DURO de 256 caracteres por texto."),
    ("04b_abertura_ep4_6", 500, 573, "Textos de abertura (estilo letreiro dos filmes) e textos das fases dos episódios "
        "IV a VI e extras. Tom épico e cinematográfico. Limite DURO de 256 caracteres por texto."),
    ("05_dicas_codigos", 574, 699, "Nomes antigos de minikits, DICAS exibidas no menu de pausa (instruções ao jogador, "
        "imperativo com 'você') e nomes de CÓDIGOS/cheats (divertidos e curtos)."),
    ("06_menus", 700, 858, "Menus do jogo, loja, modos, opções, mensagens de salvar/carregar e textos de interface. "
        "Atenção aos limites de largura dos botões."),
    ("07_sistema_pc", 859, 931, "Mensagens do cartão de memória/sistema, instalador de PC, menus de PC e opções de "
        "resolução. Não altere números/resoluções (ex.: 640x480)."),
    ("08_teclas", 932, 1180, "NOMES DE TECLAS e botões de joystick no menu de controles. Siga a regra de teclas do guia."),
    ("09_opcoes_sistema", 1181, 1267, "Menus de opções (vídeo, som, controle) e mensagens de sistema (Xbox, salvamento)."),
    ("10_controles_custom", 1268, 1349, "Configuração de controles do PC e peças do criador de personagens "
        "(Customiser)."),
    ("11_ep2_ep3", 1350, 1449, "Textos dos Episódios II e III (fases, objetivos, abertura)."),
    ("12_trc_psp", 1450, 1599, "Mensagens técnicas de plataforma (TRC) e mensagens do PSP/online."),
    ("13_missoes_bonus", 1600, 1699, "Textos de missões 1–10, bônus de personagens/veículos e outros textos de jogo."),
    ("14_online_arcade", 1700, 2008, "Mensagens online/multijogador, 'em vez de', arcade e demo do Indiana Jones."),
]

CODE_RX = re.compile(r"%(?:\.\d+)?[sidcf]|\[\[[A-Za-z_]+\]\]|\[[A-Z_]+\]|~\d")
ALLOWED_EXTRA = "áàâãçéêíóôõúÁÀÂÃÇÉÊÍÓÔÕÚªº’…™®©"
# Glifos que a fonte do jogo NÃO tem de fábrica e que o patch de fonte (tools/lswfont.py) acrescenta: ã õ Õ Â
FONT_NEEDS_PATCH = "ãõÕÂ"


def load_en(work):
    with open(os.path.join(work, "en_entries.json"), encoding="utf-8") as f:
        return json.load(f)


def max_len(en, soft=False):
    """Limite de tamanho. 'soft' (revisão) é mais folgado; a validação final em jogo decide os casos de borda."""
    n = len(en)
    if soft:
        if n <= 12:
            return n + 9
        if n <= 40:
            return int(n * 1.5) + 4
        return min(256, int(n * 1.3) + 6)
    if n <= 12:
        return max(n + 6, 12)
    if n <= 40:
        return int(n * 1.3) + 3
    return min(256, int(n * 1.2) + 4) if n < 230 else 256


def cmd_batches(a):
    ents = load_en(a.work)
    bd = os.path.join(a.work, "batches")
    os.makedirs(bd, exist_ok=True)
    seen = 0
    for name, lo, hi, ctx in BATCHES:
        items = [{"id": e["id"], "secao": e["section"], "en": e["text"], "max": max_len(e["text"])}
                 for e in ents if lo <= e["id"] <= hi]
        seen += len(items)
        with open(os.path.join(bd, f"batch_{name}.json"), "w", encoding="utf-8") as f:
            json.dump({"lote": name, "contexto": ctx, "itens": items}, f, ensure_ascii=False, indent=1)
        print(f"batch_{name}.json  {len(items)} itens")
    print("total", seen, "de", len(ents))


def cmd_rbatches(a):
    """Lotes de revisão: inglês + tradução atual (+ limite folgado) -> review/batch_*.json"""
    ents = {e["id"]: e for e in load_en(a.work)}
    pt = read_tsv()
    rd = os.path.join(a.work, "rbatches")
    os.makedirs(rd, exist_ok=True)
    for name, lo, hi, ctx in BATCHES:
        items = [{"id": i, "secao": ents[i]["section"], "en": ents[i]["text"], "pt": pt[i],
                  "max": max_len(ents[i]["text"], soft=True)} for i in sorted(ents) if lo <= i <= hi]
        with open(os.path.join(rd, f"batch_{name}.json"), "w", encoding="utf-8") as f:
            json.dump({"lote": name, "contexto": ctx, "itens": items}, f, ensure_ascii=False, indent=1)
        print(f"rbatch_{name}.json {len(items)}")


CRED_TSV = os.path.join(REPO, "translation", "ptbr", "creditos.tsv")
CRED_RX = re.compile(r'^(heading|title)(\s*)"(.*?)"?\s*$')


def credit_lines(work):
    """(nº da linha, tipo, texto) das linhas heading/title do ENGLISH_CREDITS.TXT local."""
    raw = open(os.path.join(work, "gamedat", "STUFF", "TEXT", "ENGLISH_CREDITS.TXT"), "rb").read().decode("utf-8-sig")
    out = []
    for n, ln in enumerate(raw.splitlines()):
        m = CRED_RX.match(ln.strip())
        if m and "colour" not in ln:
            out.append((n, m.group(1), m.group(3).strip()))
    return out, raw.splitlines()


def cmd_cbatch(a):
    items, _ = credit_lines(a.work)
    os.makedirs(os.path.join(a.work, "batches"), exist_ok=True)
    o = {"lote": "creditos", "contexto": "Créditos finais do jogo: só CARGOS e DEPARTAMENTOS (não os nomes de pessoas). "
         "Linhas 'heading' em MAIÚSCULAS ficam em MAIÚSCULAS com acentos; as demais em caixa de título/frase como no original.",
         "itens": [{"id": n, "tipo": k, "en": t, "max": int(len(t) * 1.6) + 6} for n, k, t in items]}
    with open(os.path.join(a.work, "batches", "batch_creditos.json"), "w", encoding="utf-8") as f:
        json.dump(o, f, ensure_ascii=False, indent=1)
    print(len(items), "linhas de créditos")


def cmd_cingest(a):
    d = {}
    p = os.path.join(a.work, "out", "batch_creditos.json")
    for k, v in json.load(open(p, encoding="utf-8")).items():
        d[int(k)] = v.strip()
    os.makedirs(os.path.dirname(CRED_TSV), exist_ok=True)
    with open(CRED_TSV, "w", encoding="utf-8", newline="\n") as f:
        f.write("# nº da linha do arquivo de créditos original <TAB> texto pt-BR (cargos/departamentos)\n")
        for k in sorted(d):
            f.write(f"{k}\t{d[k]}\n")
    print("créditos:", len(d))


def cmd_cbuild(a):
    items, lines = credit_lines(a.work)
    pt = {}
    for ln in open(CRED_TSV, encoding="utf-8"):
        if ln.startswith("#") or not ln.strip():
            continue
        k, t = ln.rstrip("\n").split("\t", 1)
        pt[int(k)] = t
    for n, kind, _ in items:
        if n in pt:
            lines[n] = f'{kind}\t"{pt[n]}"'
    dst = a.out or os.path.join(a.work, "dist", "ptbr", "stuff", "text", "english_credits.txt")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write("\r\n".join(lines).encode("utf-8") + b"\r\n")
    print("gravado", dst, len(pt), "linhas traduzidas")


def read_tsv():
    out = {}
    if os.path.exists(TSV):
        with open(TSV, encoding="utf-8") as f:
            for ln in f:
                ln = ln.rstrip("\n")
                if not ln or ln.startswith("#"):
                    continue
                i, t = ln.split("\t", 1)
                out[int(i)] = t
    return out


def write_tsv(d):
    os.makedirs(os.path.dirname(TSV), exist_ok=True)
    with open(TSV, "w", encoding="utf-8", newline="\n") as f:
        f.write("# id<TAB>texto pt-BR (gerado por tools/lswtrans.py ingest; não contém texto em inglês)\n")
        for i in sorted(d):
            f.write(f"{i}\t{d[i]}\n")


def cmd_ingest(a):
    d = read_tsv()
    n = 0
    for p in sorted(glob.glob(os.path.join(a.work, a.dir, "batch_*.json"))):
        with open(p, encoding="utf-8") as f:
            o = json.load(f)
        if isinstance(o, dict) and "alteracoes" in o:
            o = {k: (v["pt"] if isinstance(v, dict) else v) for k, v in o["alteracoes"].items()}
        elif isinstance(o, dict) and "itens" in o:
            o = {str(i["id"]): i["pt"] for i in o["itens"]}
        for k, v in o.items():
            d[int(k)] = v.replace("\t", " ").replace("\r", "").replace("\n", " ")
            n += 1
    write_tsv(d)
    print("ingeridos", n, "total", len(d))


def codes(s):
    return CODE_RX.findall(s)


def glyph_problems(t):
    bad = []
    for ch in t:
        if ord(ch) < 128 or ch in ALLOWED_EXTRA:
            continue
        bad.append(ch)
    return bad


def run_check(work, verbose=True):
    ents = {e["id"]: e for e in load_en(work)}
    pt = read_tsv()
    errs, warns = [], []
    for i, e in ents.items():
        if i not in pt:
            errs.append((i, "sem tradução"))
            continue
        en, t = e["text"], pt[i]
        if codes(en) != codes(t):
            # a ordem pode mudar; a contagem não
            if sorted(codes(en)) != sorted(codes(t)):
                errs.append((i, f"placeholders: {codes(en)} -> {codes(t)}"))
            else:
                warns.append((i, f"placeholders em outra ordem: {codes(en)} -> {codes(t)}"))
        for g in glyph_problems(t):
            if g not in en:  # caracteres que já existem no original (ex.: ý em 1455) ficam como estão
                errs.append((i, f"caractere sem glifo: {g!r}"))
        if not t.strip() and en.strip():
            errs.append((i, "vazio"))
        ml = max_len(en, soft=True)
        if len(t) > ml:
            warns.append((i, f"longo: {len(t)} > {ml}: {t[:60]}"))
        if len(t) > 256 and 400 <= i <= 573:
            errs.append((i, f"crawl > 256: {len(t)}"))
        if re.search(r"\bstuds?\b|\blevel\b|\bscore\b", t, re.I):
            warns.append((i, f"anglicismo: {t[:60]}"))
        if re.search(r"\b(tu|teu|tua)\b", t, re.I):
            warns.append((i, f"'tu': {t[:60]}"))
        if en.isupper() and not t.isupper() and any(c.isalpha() for c in t):
            warns.append((i, f"original em CAIXA ALTA: {t[:60]}"))
    byen = {}
    for i, e in ents.items():
        byen.setdefault(e["text"], []).append(i)
    for en, ids in byen.items():
        if len(ids) > 1 and len({pt.get(i) for i in ids}) > 1:
            warns.append((ids[0], f"mesmo inglês, traduções diferentes {ids}: {sorted({pt.get(i) for i in ids if i in pt})}"))
    extra = set(pt) - set(ents)
    for i in sorted(extra):
        errs.append((i, "ID inexistente no inglês"))
    if verbose:
        for i, m in errs:
            print("ERRO ", i, m)
        for i, m in warns:
            print("AVISO", i, m)
    print(f"{len(pt)} traduzidas de {len(ents)}; {len(errs)} erros, {len(warns)} avisos")
    return errs, warns


def cmd_check(a):
    errs, _ = run_check(a.work)
    sys.exit(1 if errs else 0)


def cmd_build(a):
    """Gera ptbr.txt a partir do ENGLISH.TXT local: troca só o texto entre aspas das linhas 'ID [tag] "texto"'."""
    pt = read_tsv()
    src = os.path.join(a.work, "gamedat", "STUFF", "TEXT", "ENGLISH.TXT")
    raw = open(src, "rb").read().decode("utf-8-sig")
    rx = re.compile(r'^(\s*)(\d+)(\s*(?:\w+\s*)?)"(.*)"(\s*(?://|;).*)?\s*$')
    out, n = [], 0
    for ln in raw.splitlines():
        m = rx.match(ln)
        if m:
            i = int(m.group(2))
            if i in pt:
                ln = f'{m.group(2)} {m.group(3).strip()} "{pt[i]}"'.replace("  ", " ")
                n += 1
            else:
                print("sem tradução, mantido inglês:", i)
        elif ln.strip() and not ln.lstrip().startswith(";") and not ln.strip().isdigit():
            pass
        if ln.lstrip().startswith(";"):
            continue  # comentários do original não vão para o arquivo gerado
        out.append(ln)
    dst = a.out or os.path.join(a.work, "dist", "ptbr", "stuff", "text", "english.txt")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write(b"\xef\xbb\xbf" + "\r\n".join(out).encode("utf-8") + b"\r\n")
    print("gravado", dst, n, "entradas")


# ---- TRC.CSV: mensagens de sistema (salvar/carregar, "Press START", PC_*...) em 8 idiomas; coluna ENGLISH = texto no jogo ----
TRC_TSV = os.path.join(REPO, "translation", "ptbr", "trc.tsv")


def trc_rows(work):
    import csv, io
    raw = open(os.path.join(work, "gamedat", "STUFF", "TEXT", "TRC.CSV"), "rb").read().decode("utf-16")
    return list(csv.reader(io.StringIO(raw)))


def cmd_tbatch(a):
    rows = trc_rows(a.work)
    items = []
    for r in rows[1:]:
        if len(r) >= 2 and r[0] and r[1].strip():
            items.append({"id": r[0], "en": r[1], "max": int(len(r[1]) * 1.5) + 8})
    os.makedirs(os.path.join(a.work, "batches"), exist_ok=True)
    o = {"lote": "trc", "contexto": "Mensagens de SISTEMA do jogo: salvar/carregar/apagar jogo, cartão de memória, "
         "'Pressione START', erros de PC. O id é o rótulo (prefixos PS2_/PS3_/360_/NGC_ = console, PC_ = PC, GEN_ = geral). "
         "Mantenha EXATAMENTE os marcadores '¬' (espaço que não quebra linha), %s/%i/%d, [botões] e nomes de produto "
         "(PlayStation®, Xbox 360, Memory Card, Wii...). 'LEGO® Star Wars™' fica; 'The Complete Saga' = 'A Saga Completa'. "
         "Tom de interface, claro e curto; 'você' (nunca 'tu').",
         "itens": items}
    with open(os.path.join(a.work, "batches", "batch_trc.json"), "w", encoding="utf-8") as f:
        json.dump(o, f, ensure_ascii=False, indent=1)
    print(len(items), "mensagens TRC")


def cmd_tingest(a):
    d = json.load(open(os.path.join(a.work, "out", "batch_trc.json"), encoding="utf-8"))
    if "itens" in d:
        d = {i["id"]: i["pt"] for i in d["itens"]}
    os.makedirs(os.path.dirname(TRC_TSV), exist_ok=True)
    en = {r[0]: r[1] for r in trc_rows(a.work)[1:] if len(r) >= 2 and r[0]}
    bad = 0
    with open(TRC_TSV, "w", encoding="utf-8", newline="\n") as f:
        f.write("# rótulo do TRC.CSV <TAB> texto pt-BR (vale para as colunas ENGLISH e AMERICAN)\n")
        for k in sorted(d):
            t = str(d[k]).strip()
            if codes(t) != codes(en.get(k, "")) or t.count("\u00ac") != en.get(k, "").count("\u00ac"):
                print("AVISO códigos/¬ diferentes:", k, repr(en.get(k)), "->", repr(t)); bad += 1
            f.write(f"{k}\t{t}\n")
    print("trc:", len(d), "avisos:", bad)


def cmd_tbuild(a):
    import csv, io
    rows = trc_rows(a.work)
    pt = {}
    for ln in open(TRC_TSV, encoding="utf-8"):
        if ln.startswith("#") or not ln.strip():
            continue
        k, t = ln.rstrip("\n").split("\t", 1)
        pt[k] = t
    out = io.StringIO()
    w = csv.writer(out, quoting=csv.QUOTE_ALL, lineterminator="\r\n")
    hdr = rows[0]
    cols = [i for i, h in enumerate(hdr) if h in ("ENGLISH", "AMERICAN")]
    n = 0
    for r in rows:
        if r and r[0] in pt:
            for c in cols:
                if c < len(r):
                    r[c] = pt[r[0]]
            n += 1
        if not any(x for x in r):
            out.write("," * (len(r) - 1) + "\r\n")
        else:
            w.writerow(r)
    dst = a.out or os.path.join(a.work, "dist", "ptbr", "stuff", "text", "trc.csv")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write(out.getvalue().encode("utf-16"))
    print("gravado", dst, n, "mensagens traduzidas")


EXE_TSV = os.path.join(REPO, "translation", "ptbr", "exe.tsv")


def cmd_ebuild(a):
    """exe.tsv -> ptbr\\exe_strings.txt (UTF-8, 'VA<TAB>texto'); o DLL lê e troca os ponteiros na memória."""
    out = [ln.rstrip("\n") for ln in open(EXE_TSV, encoding="utf-8") if ln.strip() and not ln.startswith("#")]
    for ln in out:
        va, t = ln.split("\t", 1)
        int(va, 16)
    dst = a.out or os.path.join(a.work, "dist", "ptbr", "exe_strings.txt")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as f:
        f.write(("\r\n".join(out) + "\r\n").encode("utf-8"))
    print("gravado", dst, len(out), "strings do exe")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--work", default=DEF_WORK)
    sp = ap.add_subparsers(dest="cmd", required=True)
    sp.add_parser("batches").set_defaults(f=cmd_batches)
    sp.add_parser("rbatches").set_defaults(f=cmd_rbatches)
    sp.add_parser("cbatch").set_defaults(f=cmd_cbatch)
    sp.add_parser("cingest").set_defaults(f=cmd_cingest)
    p = sp.add_parser("ebuild")
    p.add_argument("--out")
    p.set_defaults(f=cmd_ebuild)
    sp.add_parser("tbatch").set_defaults(f=cmd_tbatch)
    sp.add_parser("tingest").set_defaults(f=cmd_tingest)
    p = sp.add_parser("tbuild")
    p.add_argument("--out")
    p.set_defaults(f=cmd_tbuild)
    p = sp.add_parser("cbuild")
    p.add_argument("--out")
    p.set_defaults(f=cmd_cbuild)
    p = sp.add_parser("ingest")
    p.add_argument("--dir", default="out")
    p.set_defaults(f=cmd_ingest)
    sp.add_parser("check").set_defaults(f=cmd_check)
    p = sp.add_parser("build")
    p.add_argument("--out")
    p.set_defaults(f=cmd_build)
    a = ap.parse_args()
    a.f(a)


if __name__ == "__main__":
    main()
