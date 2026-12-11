# research/

Notas de engenharia reversa da build-alvo (ver `docs/build-alvo/`). Cada descoberta fica num arquivo
numerado por tema e traz a evidência que a sustenta.

## Convenções

- **Endereços**: sempre como **RVA** (relativo à base da imagem), com o VA entre parênteses quando ajudar.
  O executável não tem ASLR e carrega na base fixa `0x400000`, então `VA = 0x400000 + RVA`.
  Mesmo assim o mod vai localizar tudo por **assinatura AOB**, nunca por endereço fixo.
- **Status de cada achado** (obrigatório):
  - `CONFIRMADO-ESTÁTICO` — sustentado por xrefs/pseudocódigo no Ghidra/REA.
  - `CONFIRMADO-RUNTIME` — validado com o jogo rodando (x32dbg / scanner próprio em `tools/`), com a sessão descrita.
  - `HIPÓTESE` — plausível, ainda sem prova. Dizer o que falta para confirmar.
  - `REFUTADO` — testado e falso; manter a nota para ninguém repetir o caminho.
- **Evidência**: RVA, xrefs (quem chama / quem é chamado), trecho de pseudocódigo ou disassembly
  curto (só o necessário — nunca dumps grandes do binário), strings de referência e, para AOB,
  a assinatura com wildcards e quantas ocorrências ela tem no `.text`.
- Nada de bytes do jogo além de trechos mínimos para assinaturas. Dumps, bancos do Ghidra e tabelas
  de scanner ficam fora do repositório (`.gitignore`).

## Índice

| Arquivo | Tema | Status |
|---|---|---|
| [00-executavel.md](00-executavel.md) | Identificação do executável, PE, imports | CONFIRMADO-ESTÁTICO |
| [00-imports.json](00-imports.json) | Lista completa de imports por DLL (gerada por `tools/peinfo.py`) | CONFIRMADO-ESTÁTICO |
| [01-ferramentas-rea.md](01-ferramentas-rea.md) | Admissão do alvo x86 no REA/Ghidra | ver arquivo |
