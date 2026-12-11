# 02 — Jogadores, grupo e objeto de personagem

Fonte: pseudocódigo Ghidra 12.2 (via REA `decompile_all`/`batch_decompile` e dump headless, ver
[07-metodo-etapa2.md](07-metodo-etapa2.md)). Endereços são **VA** (`RVA = VA − 0x400000`).
Nada aqui foi observado em execução: tudo é `CONFIRMADO-ESTÁTICO` ou `HIPÓTESE` até a etapa 3.

## Resumo para o mod

| O quê | Onde | Status |
|---|---|---|
| Ponteiro do jogador 1 | `[0x93D830]` (`GameObj*`) | CONFIRMADO-ESTÁTICO |
| Ponteiro do jogador 2 | `[0x93D834]` (`GameObj*`, **0 se P2 inativo**) | CONFIRMADO-ESTÁTICO |
| Slots do grupo (personagens controláveis) | `GameObj* [0x93D810][8]` | CONFIRMADO-ESTÁTICO |
| Nº de slots ocupados | `int [0x93D838]` | CONFIRMADO-ESTÁTICO |
| Todos os personagens da fase | `GameObj* [0x93D524]`, contagem `int [0x93D520]`, passo `0x10D8` | CONFIRMADO-ESTÁTICO |
| Tamanho de `GameObj` | `0x10D8` bytes | CONFIRMADO-ESTÁTICO |
| Delta de tempo do frame | `float [0x925038]` | CONFIRMADO-ESTÁTICO (uso como `dt`) |
| Freeplay ativo | `int [0x93B2C4]` | CONFIRMADO-ESTÁTICO |

## Quem é P1 e P2 — `FUN_0055e410` (RVA `0x15E410`)

Recalcula os dois ponteiros a partir dos slots 0 e 1 do grupo. Um slot é "controlado por humano"
quando `obj+0x1FC` tem o bit `0x80`:

```c
if (slot[0] && (slot[0]->flags1FC & 0x80)) {
    P1 = slot[0];
    P2 = (slot[1] && (slot[1]->flags1FC & 0x80)) ? slot[1] : 0;
} else {
    P1 = (slot[1] && (slot[1]->flags1FC & 0x80)) ? slot[1] : 0;
    P2 = 0;
}
```

Chamado no início do update do grupo (`FUN_00434a20`, ver abaixo) e por `FUN_0042b7c0`,
`FUN_0044f930`. Consequência: **o "P2" é simplesmente o slot 1 com o bit `0x80` ligado**. Para o
online, o cliente remoto pode ocupar o slot 1 sem mexer no resto do grupo.

A condição de script `Player2Active` (tabela de condições em `0x7F6C0C`, handler `0x442250`)
retorna `[0x93D834] != 0`; `Player1Is`/`Player2Is` (`0x440F60`/`0x440F80`) comparam o argumento com
`ctx+0x138C` / `ctx+0x1390`.

## Montagem do grupo no início da fase — `FUN_0041f940` (RVA `0x1F940`)

- Zera `slot[0..7]` e `[0x93D838]`.
- Lê a lista de IDs de personagem do grupo: `short [0x93D5B0][8]` (ou `[0x95109C]` em certos
  modos), terminada por `-1`. IDs válidos `< 0x154` (340 personagens em `chars.txt`).
- Para cada ID: cria o objeto (`FUN_0055c9f0`), aplica o personagem (`FUN_0041c7c0(obj, id, 1)`) e:
  - `slot[i] = obj`; `obj+0x280 = i` (índice do slot / do jogador);
  - `obj+0xCA8 = 0x93D650 + i*0x38`;
  - `obj+0xCC0 = 0x8548B8 + i*0xB4` (bloco por jogador, papel exato HIPÓTESE);
  - `obj+0x107E = [0x802BD4]` (máximo de corações do grupo) e `obj+0x107F` = corações atuais;
  - restaura de `0x93D530 + i*0x10` o estado salvo por slot (bit `0x80` de "humano" vem de
    `byte [0x93D536 + i*0x10]`, vida de `[0x93D538 + i*0x10]`).
- Há uma troca explícita de `ids[0]`/`ids[1]` quando `[0x9510B0]`/`[0x9510B4]` pedem — mantém o
  personagem de cada jogador ao trocar de fase.

## Campos de `GameObj` (`0x10D8` bytes)

| Offset | Tipo | Significado | Evidência / status |
|---|---|---|---|
| `+0x54` | ptr | Definição do personagem carregado (`[0x2913104]+0x20 + id*0x4C`) | `FUN_0041c7c0` — CONFIRMADO-ESTÁTICO |
| `+0x58` | u16 | Direção atual (yaw, 0x10000 = 360°) | converge para `+0x5A` via `FUN_00550070(atual, alvo, [0x7F2388]=10.0)` — CONFIRMADO-ESTÁTICO |
| `+0x5A` | u16 | Direção desejada (yaw alvo) | `+= 0x8000` = meia-volta (caso "BeingTowed"); fixado junto com `+0x58` no respawn — CONFIRMADO-ESTÁTICO |
| `+0x5C` `+0x60` `+0x64` | float×3 | **Posição** (x, y, z) | `pos += vel*dt` no update; `FUN_005becc0(P1+0x5C, P2+0x5C)` = distância — CONFIRMADO-ESTÁTICO |
| `+0x68` `+0x6C` `+0x70` | float×3 | **Velocidade** | `*(obj+0x5C) = *(obj+0x68)*dt + *(obj+0x5C)` em `FUN_00434a20` — CONFIRMADO-ESTÁTICO |
| `+0x80` `+0x84` `+0x88` | float×3 | Posição de referência (centro/colisão); usada para distância à câmera | HIPÓTESE (diferença exata para `+0x5C` não determinada) |
| `+0x1B4..` | float×3 | Posição anterior (comparada com `+0x5C` para "parado") | HIPÓTESE forte |
| `+0x1F8` | u32 | Flags de estado/física (`0x400`, `0x40000`…) | parcial |
| `+0x1FC` | u32 | Flags de controle: **`0x80` = controlado por humano** (CONFIRMADO-ESTÁTICO); `0x1` e `0x1000` juntos = objeto ativo/atualizável (HIPÓTESE) | ver coluna |
| `+0x1C0` | float×3 | Posição usada pela câmera no estado `'+'` (`+0x7B5 == 0x2B`) | CONFIRMADO-ESTÁTICO (uso) |
| `+0x1DC`, `+0x1E0` | float | Altura / raio (teste de frustum e oclusão) | HIPÓTESE |
| `+0x27A` | u16 | Cópia do yaw (visual) | CONFIRMADO-ESTÁTICO |
| `+0x27E` | s16 | Índice de "nó/zona" atual (−1 = nenhum) | HIPÓTESE |
| `+0x280` | s8 | Índice do slot no grupo / jogador (0 = P1, 1 = P2), −1 se fora do grupo | CONFIRMADO-ESTÁTICO |
| `+0x288` | u8 | **Na tela** (script `IsOnScreen`, `FUN_004417a0`); 1 ao nascer | CONFIRMADO-ESTÁTICO |
| `+0x28B` | u8 | Morto / respawnando (≠0 desliga controle) | HIPÓTESE |
| `+0x670` | 0x38 bytes | Posição no trilho de câmera: `+0x671` sock, `+0x672` segmento (`FUN_00541bc0`) | CONFIRMADO-ESTÁTICO |
| `+0x798` | ptr | Objeto com que está interagindo | CONFIRMADO-ESTÁTICO (uso), papel exato HIPÓTESE |
| `+0x7B5` | u8 | Estado/ação atual (índice na tabela `[0x7FB0E4]`, passo 0x10) | CONFIRMADO-ESTÁTICO |
| `+0x7FC` | ptr | Bloco de HUD/pontuação do jogador (trocado na troca de personagem) | HIPÓTESE |
| `+0xCA4` | ptr | **Estado do controle** do jogador: `0x9253D0 + slot*0x60` (ver [03-entrada.md](03-entrada.md)) | CONFIRMADO-ESTÁTICO |
| `+0xCD0` | ptr | Veículo/objeto montado (≠0 bloqueia troca) | HIPÓTESE |
| `+0xEE4`, `+0xEE8`, `+0xEF0` | | Oclusão: timer, fade e bits `0x80000`/`0x100000` (`FUN_0040ab20`) | CONFIRMADO-ESTÁTICO |
| `+0xF10` | float | Tempo fora da tela (script `OffScreenTimer`, `FUN_00441800`) | CONFIRMADO-ESTÁTICO |
| `+0x1064` | s16 | **ID do personagem** (índice em `chars.txt`) | CONFIRMADO-ESTÁTICO |
| `+0x107E` | u8 | Máximo de corações | CONFIRMADO-ESTÁTICO |
| `+0x107F` | s8 | **Vida** (corações atuais) | CONFIRMADO-ESTÁTICO |
| `+0x10B0` | fnptr | Update customizado (se ≠0, substitui o padrão) | CONFIRMADO-ESTÁTICO |

## Update por frame do grupo — `FUN_00434a20` (RVA `0x34A20`)

Ordem observada:

1. `FUN_0055e410()` → recalcula P1/P2.
2. Percorre todos os personagens (`[0x93D524]`, `[0x93D520]`) e atualiza timers.
3. Percorre `slot[0..7]`: decrementa timers com `dt`; se o slot é humano (`0x80`) e há
   Freeplay, chama `FUN_0055eaa0(obj,0,1)` (troca de personagem no Freeplay); depois chama
   `obj+0x10B0` ou o movimento padrão `FUN_00416190(obj)` (input → direção/intensidade, ver
   [03-entrada.md](03-entrada.md)).
4. Integra a física: `pos(+0x5C) += vel(+0x68) * dt`.

## Vida e dano

- **Dano**: `FUN_00438230(?, vítima, quantidade, flags, atacante?)` (RVA `0x38230`, 25 chamadores):
  `novo = vítima+0x107F − quantidade`; `< 1` → ramo de morte. CONFIRMADO-ESTÁTICO (cálculo);
  semântica dos parâmetros 1 e 5 é HIPÓTESE.
- **Morte/respawn**: `FUN_00414ab0(obj, …)` e `FUN_0055e4a0(obj,1)` no ramo de morte; ao renascer o
  yaw vem de `short [0x93D5CC + slot*0x10]`. HIPÓTESE — confirmar na etapa 3.

## O que falta confirmar em runtime (etapa 3)

- Ler `[0x93D830]`/`[0x93D834]` com o jogo rodando e conferir posição (`+0x5C`) e vida (`+0x107F`).
- Ver se `[0x93D834]` vira 0 ao P2 sair (drop-out) e volta ao entrar.
- Diferença entre `+0x5C` e `+0x80` (a câmera usa `+0x80` para medir a distância entre P1 e P2).
- Companheiro do Freeplay fora da tela é teleportado para `P1+0x1B4` (`FUN_004278c0`) — reforça `+0x1B4` = posição anterior.
