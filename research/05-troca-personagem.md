# 05 — Troca de personagem e entrada/saída de jogador

Endereços em VA (`RVA = VA − 0x400000`).

## Troca normal (tag) — `FUN_004876a0(GameObj *a, GameObj *b, int modo, int ?)` (RVA `0x876A0`)

CONFIRMADO-ESTÁTICO. Troca entre os dois objetos tudo o que pertence ao *jogador*, não ao
personagem:

| Trocado | Campo |
|---|---|
| Controle (dispositivo/estado de botões) | `+0xCA4` |
| Bit "humano" | `+0x1FC & 0x80` |
| Índice do slot / jogador | `+0x280` (e atualiza `slot[+0x280] = obj` em `0x93D810`) |
| HUD/pontuação | `+0x7FC`, `+0x800` |
| Vida (ajustada ao máximo do novo) | `+0x107F` (limitada por `+0x107E`) |
| Timers diversos | `+0xDA8`, `+0xDEC`, `+0xEA8`, `+0x1000` |

Bloqueada se `[0x951C7C] != 0`. Chamadores: `FUN_00434a20` (update do grupo), `FUN_00487ca0`,
`FUN_00487dc0` (2×), `FUN_004882d0`, `FUN_00488660` — HIPÓTESE: os gatilhos "trocar com o
personagem mais próximo" e "trocar com o personagem apontado".

**Para o online**: um evento de troca precisa ser replicado como "jogador X agora controla o
objeto de ID Y". Como `+0xCA4` e `+0x280` mudam de objeto, o mod deve sempre achar o personagem do
P2 pelo slot (`[0x93D814]`/`[0x93D834]`), nunca guardar o ponteiro antigo.

## Troca no Freeplay — `FUN_0055eaa0(GameObj *obj, int dir, int ?)` (RVA `0x15EAA0`)

CONFIRMADO-ESTÁTICO. Só roda com Freeplay (`[0x93B2C4] != 0`) e fora de veículos/cutscenes.
Lê botões do controle (`obj+0xCA4`, máscaras `[0x802288]`/`[0x80228C]`), percorre a lista de
personagens desbloqueados (`[0x2913104]+0x18`, passo `0x54`, contagem `+0x10`) a partir do ID atual
(`obj+0x1064`) e escolhe o próximo disponível. Há um gancho opcional `[0x93D854]` chamado antes.

## Entrada (drop-in) — `FUN_00427ec0` (RVA `0x27EC0`)

CONFIRMADO-ESTÁTICO (fluxo); detalhes de tecla HIPÓTESE.

- Para cada slot **não humano** varre os dispositivos livres (`FUN_006d9120`), ignorando os já
  associados aos jogadores 0 e 1 (`FUN_004f48e0`).
- Ao detectar "Start" num dispositivo livre: `FUN_004f47f0(slot, dev)` associa o dispositivo e
  segue para ativar o jogador. Os códigos `0x3B`/`0x3C` comparados para slot 0/1 coincidem com os
  scan codes de **F1/F2** (strings `GEN_PCPRESSSTARTP1/P2`) — HIPÓTESE.

## Saída (drop-out) — `FUN_00427cd0(int slot, int ?, int manterDispositivo)` (RVA `0x27CD0`)

CONFIRMADO-ESTÁTICO.

1. Se `manterDispositivo == 0`: `FUN_004f42d0(slot, 0)` desliga o dispositivo do jogador.
2. `obj+0x1FC &= ~0x80` (o personagem vira IA) e `FUN_00415000(obj)`.
3. Guarda a vida em `byte [0x93D538 + slot*0x10]`.
4. Câmera: `FUN_0054a3e0(camera, 1.0 ou 0.5, 0, 1)` (inicia transição) e, se o outro jogador
   (`slot[slot == 0]`) existe, testa linha de visão câmera→jogador (`FUN_0067b430`) e reseta a
   câmera (`FUN_0054a2f0`) se bloqueada.

Depois disso `FUN_0055e410` deixa `[0x93D834] = 0`.

## Falta (etapa 3)

- Confirmar F1/F2 e o caminho completo da ativação após `FUN_004f47f0`.
- Disparar uma troca e observar `+0xCA4`/`+0x280` mudando de objeto.
