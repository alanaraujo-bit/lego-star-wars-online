# Tradução pt-BR — LEGO Star Wars: A Saga Completa

Tradução completa do texto do jogo para português do Brasil, entregue por **sobreposição de arquivos** feita
pela DLL do mod (D-013). Nenhum arquivo do jogo é alterado e nenhum texto/arquivo original está neste repositório:
aqui ficam só as ferramentas, o glossário, o guia de estilo e o texto pt-BR indexado por ID.

## Estado

| Item | Situação |
|---|---|
| Texto do jogo (`ENGLISH.TXT`, 1458 entradas, ids 20…2008) | **traduzido e revisado** — `translation/ptbr/ptbr.tsv` |
| Créditos (`ENGLISH_CREDITS.TXT`, 109 linhas de cargos/títulos; nomes e empresas ficam como estão) | **traduzido** — `translation/ptbr/creditos.tsv` |
| Fonte (`ã õ Õ Â Ç Ô Ê` não existem no original) | **gerada** por `tools/lswfont.py` (glifos compostos a partir dos existentes) |
| Entrega no jogo (`src/mod/text.c`, pasta `ptbr\`) | **implementada**; ver "Teste em jogo" abaixo para o que já foi verificado |
| Texturas com texto (telas legais, ícones), vídeos `.bik` | **fora do escopo desta entrega** — plano abaixo |

## Como foi feito (reprodutível)

1. `python tools/lswtext.py extract` — lê o `GAME.DAT` da cópia de trabalho (somente leitura; leitor próprio em
   `tools/ttdat.py`, formato "MkDat v4.0") e grava os arquivos de texto/fonte numa pasta **local fora do repositório**
   (`C:\Games\_lsw_ptbr_work`), mais `inventario.json`.
2. `python tools/lswtrans.py batches` — divide o inglês local em 14 lotes de 60–180 strings, cada um com contexto
   (personagens, aberturas, dicas, menus…) e limite de tamanho.
3. Cada lote é traduzido por um subagente **Haiku** com o glossário (`glossario.md`), o guia (`guia-de-estilo.md`) e as
   regras de placeholders. `lswtrans.py ingest` junta o resultado em `translation/ptbr/ptbr.tsv`.
4. Revisão: segunda passada Haiku com checklist (`rbatches` → `ingest --dir review`), depois
   `lswtrans.py check` (placeholders `%s %i [TAG] [[botão]]` idênticos ao inglês, caracteres que a fonte tem,
   limites de tamanho, anglicismos, "tu", MAIÚSCULAS preservadas, traduções divergentes do mesmo texto inglês) e
   amostragem crítica minha (personagens, letreiros, dicas, menus). Correções manuais ficam no `.tsv`.
5. `lswtrans.py build` / `cbuild` geram `dist\ptbr\stuff\text\english.txt` e `english_credits.txt`;
   `lswfont.py build` gera `starwars_font_pc.fnt` e as duas texturas de fonte (`*_pc.dds`).
6. `tools\install-ptbr.ps1` monta `C:\Games\LEGO Star Wars - ptbr` (hardlinks da cópia de trabalho + a DLL + `ptbr\`).

Contagens de uso de caracteres novos no texto: `ã` 237, `õ` 27, `Ã` 24, `Ç` 9, `Ô` 8, `Â` 2, `Õ` 1.

## Como a entrega funciona

`text.c` encaixa um gancho em `FUN_004FA3F0` (abertura de arquivo). Se `ptbr\<caminho pedido>` existir ao lado do exe,
o jogo lê esse arquivo no lugar do que está no `.DAT`. Config em `lsw-online.ini`: `[text] ptbr=1` e `trace=1`
(registra no log cada caminho que o jogo abre e cada redirecionamento — é a forma de descobrir novos arquivos para
traduzir). Para desligar basta `ptbr=0` ou apagar a pasta `ptbr\`.

Arquivos servidos (todos em `ptbr\stuff\text\`): `english.txt`, `english_credits.txt`, `starwars_font_pc.fnt`,
`pc_starwars_font_pc.dds`, `starwars_font_pc_pc.dds`. O motor pede o texto como `stuff\text\english.txt` e os
créditos como `stuff\text\english_credits.txt` (nome montado no código, confirmado na decompilação); o caminho exato
da fonte/textura deve ser confirmado com `trace=1` (as duas variantes de DDS cobrem os candidatos).

## Teste em jogo

Ver a seção "Verificação" ao final deste arquivo (atualizada na última execução).

## O que ficou de fora (plano)

- **Telas legais** `STUFF\LEGAL\legal_*_pc.dds` (9 idiomas, ~700 KB cada): texto de direitos autorais/aviso de
  fotossensibilidade. Plano: gerar `legal_english_pc.dds` pt-BR (mesma resolução/formato) e colocar em
  `ptbr\stuff\legal\`; o gancho já serve qualquer caminho.
- **Texturas de interface com palavras** (botões/ícones em `BUTTONS_*_PC.DDS`, algumas texturas de fase em
  `EPISODE_*.DAT`): precisam de varredura visual; o `trace=1` lista as texturas realmente carregadas por tela, o que
  reduz a lista a revisar. Cada textura traduzida entra em `ptbr\` com o mesmo caminho.
- **Vídeos `.bik`**: só há `DEMOINTRO.BIK` e `INDY.BIK` (trailers de demonstração) em `Movies\NTSC`; as cutscenes
  de fase são cenas do próprio motor (texto em `ENGLISH.TXT`, já coberto). Sem legendas embutidas a tratar.
- **Dublagem**: o jogo não tem falas dubladas com texto (as cenas são mímica); nada a fazer.
- **Larguras reais de tela**: os limites de tamanho são heurísticas (a fonte é proporcional). Strings que
  estourarem uma caixa específica precisam ser ajustadas depois de ver a tela; use `trace`/capturas e edite o `.tsv`.

## Regras

- Nenhum arquivo do jogo, texto inglês, dump ou fonte extraída vai para o repositório.
- A instalação original (`C:\Games\LEGO Star Wars`) nunca é tocada (D-002); trabalha-se na cópia.
- Terminologia: `glossario.md` (fontes citadas lá). Estilo: `guia-de-estilo.md`.
