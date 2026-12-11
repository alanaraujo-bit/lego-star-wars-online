# 04 — Câmera e "restrição de distância"

Endereços em VA (`RVA = VA − 0x400000`). Fonte: dump completo do Ghidra headless
([07-metodo-etapa2.md](07-metodo-etapa2.md)). Nada observado em execução ainda.

## Resumo para o mod

| O quê | Onde | Status |
|---|---|---|
| Objeto da câmera de jogo | `0x925188` (`PTR_DAT_008021b4` aponta para ele) | CONFIRMADO-ESTÁTICO |
| Update da câmera (1×/frame) | `FUN_0040ade0(cam)` (RVA `0xADE0`) | CONFIRMADO-ESTÁTICO |
| Chamador | `FUN_00491d50` (update do mundo), logo depois do update do grupo | CONFIRMADO-ESTÁTICO |
| Solver de trilho ("sock") com 1 ou 2 alvos | `FUN_00541e60` (RVA `0x141E60`) | CONFIRMADO-ESTÁTICO |
| Posição da câmera | `cam+0x11C` (vec3) | CONFIRMADO-ESTÁTICO |
| Alvo (look-at) | `cam+0x128` (vec3) | CONFIRMADO-ESTÁTICO |
| Modo atual / anterior | `byte cam+0x22C` / `cam+0x22D` | CONFIRMADO-ESTÁTICO |
| Yaw da câmera (usado no movimento) | `u16 cam+0x1FC` | CONFIRMADO-ESTÁTICO |
| Foco forçado num slot | `int [0x7F3B14]` (`-1` = todos os humanos) | CONFIRMADO-ESTÁTICO (uso) |
| Restrição dura de distância entre P1 e P2 | **não encontrada no estático** | ver abaixo |

## Estrutura da câmera (`cam`, base `0x925188`)

| Offset | Conteúdo | Status |
|---|---|---|
| `+0x01` | `char` índice do sock atual (`-1` = nenhum) | CONFIRMADO-ESTÁTICO |
| `+0x02` | `short` segmento dentro do sock | CONFIRMADO-ESTÁTICO |
| `+0x38` (`cam[0xE]`) | matriz 4×4 de vista montada no fim do update | CONFIRMADO-ESTÁTICO |
| `+0x11C` | posição (`cam[0x47..0x49]`) | CONFIRMADO-ESTÁTICO |
| `+0x128` | alvo (`cam[0x4A..0x4C]`) | CONFIRMADO-ESTÁTICO |
| `+0x14C..+0x160` | posição/alvo de origem e destino da transição (`cam[0x53..0x58]`) | CONFIRMADO-ESTÁTICO |
| `+0x1BC`, `+0x1C0` | timer/duração da transição (`FUN_0054a3e0` inicia) | HIPÓTESE |
| `+0x1E8..+0x1F4` | filtros do recuo (`pullback`) e do deslocamento lateral | CONFIRMADO-ESTÁTICO |
| `+0x1FC` | yaw (u16, 0x10000 = 360°) | CONFIRMADO-ESTÁTICO |
| `+0x214`, `+0x218` | ângulos manuais adicionados à matriz | HIPÓTESE |
| `+0x22C` / `+0x22D` | modo atual / anterior | CONFIRMADO-ESTÁTICO |

Ao final, a matriz é copiada para `[0x925184]` (16 dwords) e entregue a `FUN_00603cc0`
(motor de render). `FUN_00549a30` e `FUN_0040ab20` rodam depois — o segundo é o teste de oclusão
dos jogadores (linha de visão câmera→personagem, `FUN_0067b430`), que liga o "fantasma"
(`GameObj+0xEF0` bits `0x80000`/`0x100000`, fade em `+0xEE8`). Não é restrição.

## Modos (`cam+0x22C`) — `FUN_0040ade0`

| Modo | Quando | Status |
|---|---|---|
| 1 | Jogo normal: há slots (`[0x93D838] > 0`) e sistema de socks (`World+0x2988`) | CONFIRMADO-ESTÁTICO |
| 2 | Câmera scriptada com tempo (`[0x951504]`, `[0x951508]`, `[0x95193C]`) | HIPÓTESE (cutscene/pan) |
| 3 | Fase de títulos (`[0x951BA8]`) | CONFIRMADO-ESTÁTICO |
| 4 | Câmera fixa por gatilho (`[0x951440]`) | HIPÓTESE |
| 5 | Manual: lê o pad em `[0x7F1138]` em vez do de P1 | HIPÓTESE |
| 6–9, 0xB | Fases/veículos especiais (testes contra `World+0x2AC4`, `[0x880494]`, `[0x87B0FC]`) | HIPÓTESE |

Antes do `switch`, o update lê os 4 eixos analógicos **do pad de P1** (bloco `0x9253D0`, ponteiro
do dispositivo em `+0`, bytes `+0x90..+0x93`), centrados em 127,5 com zona morta de 34 — a câmera
reage só a P1 (HIPÓTESE: usados no modo manual/inclinação).

## Modo 1 — como a câmera segue o grupo

Pseudocódigo resumido (CONFIRMADO-ESTÁTICO):

```c
n = 0;
for (slot = 0; slot < 2; slot++) {                 // só os slots 0 e 1
    o = slots[slot];                                // [0x93D810 + slot*4]
    if (!o || !(human(o) || [0x9253B8])) continue;  // human = +0x1FC & 0x80
    if ([0x7F3B14] != -1 && slot != [0x7F3B14]) continue;  // foco forçado
    alvo[n] = o->pos (+0x5C)   // ou +0x1C0 se estado '+', ou o objeto em uso (+0x798)
    ref[n]  = o->ref (+0x80)
    n++;
}
if (n > 0)
    FUN_00541e60(World->socks, &cam->pos, mudouModo, ref, alvo, n, cam,
                 &eye, &target, ...);
// depois: recuo ("cam_pullback_dist", nível+0xB8) e lateral ("cam_lateral_dist", nível+0xBC)
// filtrados por cam+0x1E8..+0x1F4 com dt [0x925038]
```

`FUN_00541e60` (solver):

1. calcula o **centroide** das `n` referências (`+0x80`) e dos `n` alvos (`+0x5C`);
2. com `n == 2` (e sem troca de modo), usa `FUN_005405f0(target, ref0, ref1, pos)` em vez do centroide para o look-at;
3. localiza o centroide no trilho (`FUN_00541bc0` → sock/segmento em `cam+1/+2`) e interpola os
   parâmetros do segmento (tabelas a partir de `0x2983904`/`0x2983922`, passo `0x38`);
4. **com `n == 2`**, afasta a câmera ao longo do eixo de visão proporcionalmente à **distância
   entre os dois jogadores** (`FUN_005becc0`/`FUN_005bed80` sobre `ref0`–`ref1`, isto é, `+0x80` de
   cada um; ou só a diferença de altura se o sock tem flag `0x4000`), multiplicada por um fator do sock, limitado a não passar
   do alvo (`dist − 1`).

Ou seja: **a câmera compartilhada enquadra os dois jogadores e recua conforme eles se afastam**.
Isso é o que o PoC da etapa 4 precisa trocar (seguir só o jogador local).

## A "restrição de distância"

> **Runtime (etapa 3) — ACHADA, ver [08-runtime-etapa3.md](08-runtime-etapa3.md).** A "parede
> invisível" é **`FUN_00415770`** (CONFIRMADO-RUNTIME): com os dois jogadores humanos, ela testa a
> posição de cada um contra planos montados a partir da câmera em 85 % do quadro (`FUN_00549a30`,
> planos em `0x9250F0`) e, se o jogador sai, troca a velocidade-alvo por uma que desliza ao longo da
> borda e empurra para dentro (`+0x200/+0x208`). É um limite **de tela**, não de distância.
> Desligá-la na memória (`ret` no início) deixa os dois saírem do quadro. As duas hipóteses abaixo
> ficam **REFUTADAS**: não é colisão do trilho nem escritor direto da posição.

Busca estática feita (todas sem achar código que segure P2 perto de P1):

- funções que escrevem posição/velocidade (`+0x5C`/`+0x68`) **e** usam a câmera **e** os ponteiros
  P1/P2: só `FUN_00430430`, `FUN_00433160`, `FUN_00434a20` — nenhuma limita distância;
- passo de física por personagem `FUN_00416d60` (chamado pelo update do grupo `FUN_00434a20`) —
  não referencia P1/P2 nem a câmera;
- localizador de sock `FUN_00541bc0` — só lê a posição;
- testes de frustum (`FUN_005d6620`, planos em `0x80B988`) — usados para culling e para o
  **teletransporte do companheiro no Freeplay** (`FUN_004278c0`: se o personagem não-humano está
  fora da tela, `+0x288 == 0`, ele é posto na posição anterior de P1 `+0x1B4`) — não é restrição
  entre dois humanos;
- `distance_apart` é parâmetro de `specialmoves.txt` (REFUTADO como restrição, ver 02).

Hipóteses para a etapa 3 (o comportamento visível — personagem "bate" numa parede invisível na
borda da tela — precisa ser observado):

1. **HIPÓTESE A** — a parede é colisão contra os limites do trilho (`sock_limit_` → `sock+0x2C`),
   aplicada dentro da colisão de cenário, não por código que compare P1 e P2.
2. **HIPÓTESE B** — o limite vem do recuo máximo da câmera: o solver para de recuar e um teste
   em espaço de tela empurra o jogador de volta; o código estaria em função chamada só por tabela
   ainda sem nome.

Como provar na etapa 3: com P2 ativo, afastar os dois até travar e colocar **hardware breakpoint
de escrita** em `P2+0x5C` (x32dbg) — o primeiro escritor que reduz o deslocamento é a restrição.

## Parâmetros da fase que afetam a câmera

Lidos de `levelbeforeload` (ver [06-fase.md](06-fase.md)), gravados na entrada da fase:

| Chave | Campo | Uso no update |
|---|---|---|
| `cam_pullback_dist` | `float nível+0xB8` | recuo extra no modo 1 (se > 0) |
| `cam_lateral_dist` | `float nível+0xBC` | deslocamento lateral × 0,5 |
| `campos_seek` / `camang_seek` | `byte nível+0xCB` / `+0xCC` | velocidade de busca de posição/ângulo |
| `cam_tilt` | `float nível+0xA4` | inclinação |

Parâmetros por nó de sock (`CamMinDist` `+0x118`, `ManCam_MAX_X` `+0x130`, …) vêm da tabela de
chaves em `0x801E40` e são gravados em `[0x298391C]`.

## Funções auxiliares

| Função | Papel | Status |
|---|---|---|
| `FUN_0054a3e0(cam, dur, ?, ?)` | inicia transição suave | CONFIRMADO-ESTÁTICO |
| `FUN_0054a2f0(cam)` | reset (lê `campos_seek`/`camang_seek`) | CONFIRMADO-ESTÁTICO |
| `FUN_00549f10` / `FUN_00549fd0` | tremor | HIPÓTESE |
| `FUN_0054fad0(cur, alvo, dt)` / `FUN_0054fb40` | aproximação suave de escalar | CONFIRMADO-ESTÁTICO |
| `FUN_0040ab20` | oclusão dos jogadores (silhueta) | CONFIRMADO-ESTÁTICO |
