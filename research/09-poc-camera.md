# 09 — PoC da câmera (etapa 4, marco de validação)

Endereços em VA (`RVA = VA − 0x400000`). Sessão de 2026-12-11, cópia de trabalho do jogo, hub e
Episódio I capítulo 1 (`Negotiations_a`), P1 e P2 humanos no teclado. Tudo só na memória do processo,
com [`tools/poc_camera.py`](../tools/poc_camera.py). Nenhum arquivo do jogo foi alterado.

## Resultado

**Passou.** Com dois patches de poucos bytes, reversíveis:

- a câmera segue **só o jogador escolhido** (P1 ou P2);
- a "parede invisível" some;
- o outro jogador pode ficar longe, fora do quadro, e continua jogável.

| Teste | Resultado |
|---|---|
| Hub, P2 se afasta com P1 parado | câmera centrada em P1 (`x/z ≈ 0`); P2 sai do quadro, até atrás da câmera (d ≈ 4,2) |
| Fase, P1 anda pelo corredor com P2 parado na sala inicial | d = **12,6**; câmera em P1, P2 a 9,9 unidades atrás da câmera, sem teletransporte |
| P2 anda enquanto está longe e fora do quadro | anda normal (de d = 12,6 para 9,0) |
| `--slot 1` (câmera no P2), P1 se afasta | câmera centrada em P2; P1 sai do quadro |
| Troca de fase com os patches ligados | continuam valendo (o código não é recarregado) |
| `off` com os dois longe | volta ao original: em 4 s o jogo puxa P2 para perto de P1 (d 9,0 → 1,3) |

## Os patches

| Nome | VA | Original | Patch | Efeito |
|---|---|---|---|---|
| `limite` | `0x415770` | `83 EC 14` (`sub esp,0x14`) | `C3 EC 14` (`ret`) | desliga `FUN_00415770`, o limite de tela (ver [08](08-runtime-etapa3.md)). A função é cdecl, então `ret` imediato é seguro |
| `camera` | `0x40B6D3` e `0x40B9FA` | `A1 14 3B 7F 00` (`mov eax,[0x7F3B14]`) | `B8 ss 00 00 00` (`mov eax,slot`) | no modo 1 de `FUN_0040ade0`, o laço que junta os alvos da câmera aceita só o slot `ss`; o solver `FUN_00541e60` recebe 1 alvo e não recua para enquadrar dois |

Por que não escrever direto em `[0x7F3B14]` (o "foco forçado" da câmera): essa variável global é lida
em ~30 lugares, inclusive na física (`FUN_00416d60`) e no movimento (`FUN_004ac620`). O patch muda só
a cópia local que o laço da câmera usa.

Uma primeira versão trocava o limite do laço (`0x40BA24`, `cmp edx,2` → `cmp edx,1`). Funcionava para
P1, mas não servia para seguir P2. Foi descartada.

### Assinaturas (únicas no `.text`)

| Sítio | AOB | Deslocamento do patch |
|---|---|---|
| `limite` | `83 EC 14 56 57 8B 7C 24 20 D9 87 A8 0D 00 00 33 F6 D9 5C 24 0C D9 EE D9 9F A8 0D 00 00 39 35 ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? F7 87 F4 0E 00 00 00 00 00 10` | +0 |
| `camera` 1 | `A1 14 3B 7F 00 DD D9 DD 05` | +0 |
| `camera` 2 | `89 44 BC 10 A1 14 3B 7F 00` | +4 |

A sequência `A1 14 3B 7F 00` sozinha aparece 3 vezes (a 3ª, `0x4842B5`, não é da câmera). Por isso a
DLL deve usar as assinaturas com contexto.

## Como usar

```
python tools/poc_camera.py on              # câmera no P1, sem limite
python tools/poc_camera.py on --slot 1     # câmera no P2
python tools/poc_camera.py off             # volta tudo ao original
python tools/poc_camera.py status
```

O script confere os bytes antes de escrever e recusa se encontrar algo inesperado.

## Troca de fase por memória (usada no teste)

Escrever `[0x951BA0] = base + i*0x130` (base `[0x951B98]`, 335 entradas) carrega a fase `i`, como
`FUN_0057a580`. Foi assim que o teste entrou em `Negotiations_a` (i = 3) direto do hub. P1/P2 são
recriados e os dois continuam humanos. É o caminho natural para o cliente seguir o host na etapa 6/7.

## Limites e o que isto não prova

- **Gatilhos de dois jogadores.** A porta do capítulo 1, no hub do episódio, não abriu com só o P1 na
  frente. Portas/gatilhos que esperam os dois vão precisar de regra no mod (etapa 7).
- **Câmeras especiais.** Balcões/menus do hub (modo 8), cutscenes e fases de veículo (modos 2–9,
  `0x0B`) não passam por esse laço. Não foram testados com o jogador remoto longe.
- **Morte/renascimento, inimigos mirando no jogador fora do quadro, troca de personagem (tag) com o
  outro longe:** não testados.
- Na mesma máquina os dois jogadores continuam no mesmo processo. Online, cada instância vai rodar
  isto com o seu jogador local como slot seguido, e o remoto vira posição recebida pela rede (etapa 6).

## Botões do teclado (P1, Keyboard1), medidos em `bloco+4`

`Space` = `0x08`, `K` = `0x10` (tag), `J` = `0x20` (ação/Força: "Hold J to use the Force"),
`U` = `0x40` (Select), `H` = `0x80` (pausa). P2 (Keyboard2): setas e teclado numérico (Num2 = ação).
