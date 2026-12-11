# 06 — Carregamento de fase

Endereços em VA (`RVA = VA − 0x400000`).

## Tabelas de dados (carregadas no boot) — `FUN_004c9fb0` (RVA `0xC9FB0`)

| Arquivo | Função de parse | Tabela | Contagem | Máximo | Passo |
|---|---|---|---|---|---|
| `chars\chars.txt` | `FUN_006307c0` | `[0x93B294]` | `[0x93B298]` | `0x154` (340) | `0x120` (HIPÓTESE pelo argumento) |
| `levels\levels.txt` | `FUN_005788f0` | `[0x951B98]` | `[0x951BA4]` | `0x16D` (365) | `0x130` |
| `levels\areas.txt` | `FUN_00572b00` | `[0x951374]` | `[0x951380]` | `0x48` (72) | — |
| `levels\episodes.txt` | `FUN_0059b360` | `[0x9562B0]` | `[0x9562B4]` | 6 | — |

### Entrada de `levels.txt` (`0x130` bytes) — CONFIRMADO-ESTÁTICO

| Offset | Campo |
|---|---|
| `+0x00` | `dir` — diretório da fase (char[0x40]) |
| `+0x40` | `file` — nome base (char[0x20]) |
| `+0x64` | flags (`0x2`, `0x4` = tem cena própria, `0x400`, `0x10000`, `0x20000`, …) |
| `+0xA0`, `+0xA2` | parâmetros de carga (episódio/tipo — HIPÓTESE) |
| `+0xCB`, `+0xCC` | `campos_seek`, `camang_seek` (lidos pela câmera ao resetar) |
| `+0xD8` | parâmetro passado ao carregador de cena |

Ponteiros especiais: `[0x951BA8]` (fase de títulos), `[0x951BB4]`, `[0x951BBC]`, `[0x951BAC]`,
`[0x951BB0]` (fases marcadas por flag). `LastLevel` (script) compara `[0x951B9C]+0x62`.

## Objeto "mundo" da fase

`PTR_DAT_00802c54` aponta para a estrutura da fase em execução (aqui chamada `World`):

| Offset | Conteúdo |
|---|---|
| `+0x80` | caminho do diretório da fase |
| `+0x10C` | > 0 quando há arquivo de configuração da fase |
| `+0x128` | **entrada de `levels.txt` da fase atual** |
| `+0x13C` | cena/geometria carregada |
| `+0x2988` | sistema de câmeras da fase (trilhos "sock", ver [04-camera.md](04-camera.md)) |
| `+0x298C` | pool de personagens (`GameObj`, `0x10D8` cada) → `[0x93D524]` |
| `+0x2AE8` | scripts de IA (`ai.pak` / `.ai2`) |

## Carga — `FUN_0048ce00(World *w)` (RVA `0x8CE00`)

CONFIRMADO-ESTÁTICO (sequência); papel de cada subchamada é HIPÓTESE salvo indicação.

1. `FUN_0057a420(w)`.
2. Se `w+0x10C > 0`: `FUN_00578f60(w->level, cfg, …)` → lê a seção **`levelbeforeload`** do `.txt`
   da fase com a tabela de chaves em `0x803BB8` (`farclip`, `cam_pullback_dist`,
   `cam_lateral_dist`, `campos_seek`, `camang_seek`, `cam_tilt`, `music`…) e grava em
   `[0x951B94] = w->level`.
3. Carrega a cena (`FUN_005ef7f0`/`FUN_005f4f00` → `w+0x13C`), ícones, terreno, gatilhos.
4. `FUN_00579b40(w->level, cfg, …)` → seção **`levelafterload`**; seguida de outros parsers da
   mesma configuração (`FUN_0055fbf0`, `FUN_004ce020`, …).
5. Câmeras da fase: `FUN_0053e3b0` → `w+0x2988`, configurada por `FUN_005404f0` e `FUN_005414f0`.
6. IA (`ai.pak`), pool de personagens (`FUN_0062a7d0(0x10D8, …)` → `w+0x298C`).
7. Callback opcional da fase: `(*(w->level + 0x68))(w, …)`.
8. Em qualquer erro (`[0x93D860] != 0`) desfaz via `FUN_0055f6c0`/`FUN_0055ffb0`.

Chamador: `FUN_00560630`. A montagem do grupo (`FUN_0041f940`, ver
[02-jogadores.md](02-jogadores.md)) é chamada por `FUN_005601a0`, logo depois.

## Troca de fase — CONFIRMADO-ESTÁTICO

Campos usados da entrada de `levels.txt`: `+0x62` (`short`) **índice da fase**, `+0xA3` (`char`)
índice da área em `areas.txt` (passo `0x9C`, base `[0x951374]`).

| Função | Papel |
|---|---|
| `FUN_00578da0(nome, &idx)` | procura a fase pelo nome (`+0x40`) e devolve o ponteiro da entrada |
| `FUN_0057a580(idx)` | **pede a troca**: `[0x951BA0] = &levels[idx]`; se `[0x93D86C] != -1`, `[0x93D870] = 1` |
| `FUN_0057a5b0(world)` | sai para a próxima fase padrão (`[0x950790] = 1`; cai no hub `[0x951BB4]` se não houver) |
| `FUN_00455fb0` | ação de script **`GoToNewLevel`** (`level=` / `cutscene=`) → `FUN_0057a580` |
| `FUN_00455e90` | ação de script **`CompleteLevel`** (`newlevel=` / `cutscene=`) → `FUN_0057a580` ou `FUN_0057a5b0` |
| `FUN_0044e2f0` | ação `GoToLevelPath` (não decompilada aqui) |
| `FUN_0057b200` | chave `goto_level` (portas do hub): grava o índice em `[0x951C6C]+0xEC` |
| `FUN_00491d50` | update do mundo: se `[0x951BA0] != 0`, dispara a transição (`FUN_005b11b0(2)`) |
| `FUN_00492b40` | ao sair da fase: `[0x951B9C] = fase anterior`, `[0x951BC0] = idx novo`, `[0x803784] = área nova` |

`[0x951BA0]` é o melhor ponto para o mod: no host, ler a fase pedida; no cliente, escrever o
mesmo índice com `FUN_0057a580` (validar na etapa 3 se basta isso ou se também é preciso o estado
de cutscene).

## Implicação para o online

- Identificar a fase pelo índice `+0x62` da entrada (igual à posição na tabela `[0x951B98]`), não por ponteiro.
- O host deve mandar "carregar fase N"; o ponto de sincronização natural é depois de
  `FUN_0041f940` (grupo montado) — validar na etapa 3.
