# 08 — Validação em runtime (etapa 3)

Endereços em VA (`RVA = VA − 0x400000`). Jogo: cópia de trabalho (`LEGOStarWarsSaga.exe`, SHA-256
`239F6C09…D259113`), sessões de 2026-12-11: hub da cantina (`Map\Map\Map`, idx 325) e Episódio I capítulo 1
(`Episode_I\Negotiations\Negotiations_a`), P1 Qui-Gon e P2 Obi-Wan, os dois humanos no teclado, mais um
reinício completo do jogo. Ferramentas: [`tools/lswmem.py`](../tools/lswmem.py) (leitura),
[`tools/hwbp.py`](../tools/hwbp.py) (breakpoint de hardware), [`tools/gamectl.py`](../tools/gamectl.py)
(modo janela + entrada por script). Nada foi escrito em arquivo do jogo: só memória do processo.

## Resumo

| Achado | Status |
|---|---|
| Ponteiros P1/P2, slots, câmera, blocos de controle, tabela de fases (ver tabela abaixo) | CONFIRMADO-RUNTIME |
| O P2 entra com **F2** no **dispositivo 13 = Keyboard2** (setas), não no controle Xbox | CONFIRMADO-RUNTIME |
| Teclado de jogo/menus é lido por **DirectInput** (estado real do dispositivo), não pelas mensagens de janela | CONFIRMADO-RUNTIME |
| Posição do jogador: só `FUN_00416d60` escreve; velocidade: `FUN_004ac620` → colisão → `FUN_005b3830` | CONFIRMADO-RUNTIME |
| A câmera **não se afasta** para enquadrar os dois: fica a ~1,2–2 unidades do jogador mais próximo | CONFIRMADO-RUNTIME |
| **A "parede invisível" é `FUN_00415770`**: limite **de tela** (85 % do quadro) aplicado a cada jogador humano quando P1 e P2 são humanos | **CONFIRMADO-RUNTIME** (fase e hub; desligada na memória, os dois saem do quadro) |
| Os planos do limite são montados por `FUN_00549a30(câmera)` em `0x9250F0` (6 planos × `0x18`) a partir dos cantos `±0,85` em `0x8021C8` e do FOV `[0x87B958]`/`[0x87B9B8]` | CONFIRMADO-RUNTIME |
| Não existe limite de **distância** entre P1 e P2: a distância só importa porque a câmera fica perto (no hub trava com d ≈ 1,7; andando "para dentro" da tela P2 chegou a d ≈ 8) | CONFIRMADO-RUNTIME |
| Outras paradas medidas no hub (cantos, mesas, terminal) eram colisão de cenário | CONFIRMADO-RUNTIME |
| Troca de fase: `[0x951BA0] = &levels[i]` durante a transição, `[[0x802C54]+0x128]` = entrada atual (passo `0x130`, começa pelo caminho da fase) | CONFIRMADO-RUNTIME |
| Endereços globais, campos e assinaturas iguais depois de reiniciar o jogo (só os objetos no heap mudam) | CONFIRMADO-RUNTIME |

> **Correção.** A primeira versão desta nota (commit `4f333d6`) dizia "trava de distância REFUTADA no
> hub" e atribuía a parede só ao cenário fora do quadro. Estava errado: as paradas testadas eram de
> fato cenário, mas o limite de tela existe também no hub. Ele só não apareceu porque, naqueles testes,
> um dos dois se afastava para o fundo da tela. Quando os dois vão para os lados, o limite aparece
> (ver "A parede invisível").

## Campos confirmados com o jogo rodando

| Campo | Valor observado |
|---|---|
| `[0x8021B4]` → objeto câmera | `0x925188` (fixo) |
| `[0x93D830]` / `[0x93D834]` P1/P2, `[0x93D810..]` slots, `[0x93D838]` contagem | P1 `0x9AAB250`, P2 `0x9AAC328`, contagem 2 |
| `GameObj+0x1FC` (bit `0x80` = humano) | `0x13081` / `0x13881` |
| `+0x280` slot, `+0xCA4` bloco de controle | 0 → `0x9253D0`, 1 → `0x925430` (`0x9253D0 + slot*0x60`) |
| `+0x5C` posição, `+0x68` velocidade, `+0x80` ref (y ≈ pos.y + 0,21), `+0x107F` vida | coerentes com o movimento; vida 4/4 |
| `+0x6A8..+0x6C3` último contato da varredura de colisão (ponto + normal), `+0x1078` nº de contatos, `+0x27E` id do objeto atingido (−1 = cenário) | ver "parede invisível" |
| Dispositivo: `dev+0x92` X, `dev+0x93` Y (128 = centro, Y baixo = cima) | P1: W/A/S/D; P2: setas |
| Bloco de controle `+4` botões segurados | P1 J = `0x20`, K = `0x10`; P2 Num2 = `0x20` |
| Mapa jogador→dispositivo `int[0x297E064]` (passo 12) | P1 → 11, P2 → 13 (os dois ativos) |
| Dono do dispositivo `int[0x917024]` (passo `0x84`) | dev 11 = 0, dev 13 = 1, o resto −1 (XInput 0 sem dono) |
| Mundo `[0x802C54]` → `+0x128` entrada da fase; fase pedida `[0x951BA0]`; tabela 335 fases | título = `titles\titles` (0); hub = `Map\Map\Map` (325) |
| `dt` `[0x925038]` | ≈ 0,0115–0,0167 |
| Câmera `+0x38` matriz de mundo (linha 0 direita, 1 cima, 2 frente, 3 posição), `+0x11C` posição, `+0x128` alvo, `+0x22C` modo | modo 1 andando, 8 no balcão de personagens |

Ao sair da fase para os títulos, `[0x93D830]` vira 0 mas **`[0x93D834]` continua apontando para o P2
antigo**: o mod deve validar P2 junto com P1 e a contagem `[0x93D838]`.

## Controles do teclado (padrão do exe, sem `Mappings.dat` no disco)

- P1 = **Keyboard1** (dispositivo 11): andar W/A/S/D, J = Exit/ação, U = Select, K = outro botão.
- P2 = **Keyboard2** (dispositivo 13): andar com as setas, Num2 = Exit, Num5 = Select; entra com **F2**
  ("Press F2 or any button to start" no HUD).
- Por isso, na primeira sessão, o controle Xbox não mexia o P2: o F2 pôs o P2 no Keyboard2.

## A "parede invisível"

### Como apareceu

Na fase `Negotiations_a`, com P1 segurando A (esquerda) e P2 segurando → (direita) ao mesmo tempo,
os dois pararam em `x/z ≈ −0,40` e `+0,40` (posição na tela no espaço da câmera; a borda real fica
em `±0,524`). Por cerca de 3 s, **sem nenhum contato de colisão** (`+0x1078 = 0`), o P1 escorregou
ao longo da borda, com a velocidade cortada para ~0,5 (a normal é 1,2). Na captura os dois aparecem
encostados nas laterais, em chão aberto. No hub, depois do reinício, aconteceu igual com d ≈ 1,7–1,9.

### O código

Breakpoint de hardware na escrita da velocidade-alvo `P1+0xF18/+0xF20` com o P1 preso na borda:
além do caminho normal (`0x4AE85B`, alvo = rapidez × direção), aparece em 199 de 511 quadros o
caminho `0x4AE9A9` de `FUN_004ac620`. Ele liga `0x10000000` em `+0xE20`, copia `+0x200/+0x208` para
o alvo e zera os dois. Quem escreve `+0x200/+0x208` é **`FUN_00415770(personagem)`** (`0x415C18`).

`FUN_00415770` (cdecl, chamada por `FUN_00434a20` e `FUN_004b6bf0`; CONFIRMADO-ESTÁTICO + RUNTIME):

1. Sai cedo se: `[0x87B758] != 0`; `+0xEF4 & 0x10000000`; não é humano (`+0x1FC & 0x80`) nem
   carregado por humano; `+0x28B != 0`; certos tipos (`+0x7B5` ∈ `+ 0x0F G 0x1F F Q`);
   `+0xEF0 & 0x40000 == 0`; `[0x855E00] != 0`; `FUN_00574e20() != -1`. Numa fase específica com a
   câmera no modo `0x0B` chama `FUN_00415510` em vez disso.
2. Só age com **P1 e P2 humanos** (`[0x93D810]`/`[0x93D814]` com bit `0x80`), a menos que
   `[0x9512A8] != 0`.
3. Para cada plano, `FUN_0054fd90(pos+0x80, ponto, normal, 0, −raio, 0)` diz se o jogador está fora;
   se estiver, `FUN_00572810` tira da velocidade a parte que aponta para fora e soma
   `rapidez × normal` (empurrão para dentro). O raio é `+0x1DC` (0,10) nas laterais e `+0x1E0`
   (0,21) em cima e embaixo. A rapidez vem do tipo do personagem (`[[+0x54]+0x24]+0x1C`).
4. Planos usados: perto (`0x9250F0`), esquerda (`0x925108`), direita (`0x925120`) e, conforme o
   ângulo da câmera e `[0x855E04]`, cima (`0x925138`) / baixo (`0x925150`).
5. Grava o resultado em `+0x200/+0x208`, soma `dt` em `+0xDA8` e chama `FUN_0058b180`.

Os planos são refeitos a cada quadro por **`FUN_00549a30(câmera)`** (chamada a partir do update da
câmera). Para cada canto `(±0,85, ±0,85, 1)` em `0x8021C8`, ela multiplica X por `[0x87B958]` (0,524,
tan da metade do FOV horizontal ≈ 55°) e Y por `[0x87B9B8]` (0,391 ≈ 43°, proporção 4:3), gira pela
matriz da câmera e monta os planos com `FUN_005499b0`. O 6º plano (`0x925168`) não é usado aqui.
`[0x8021F8]` = 5,0 é a distância do plano de fundo. Ou seja: **a parede fica em 85 % do quadro**,
menos o raio do personagem, o que dá os ±0,40 medidos.

### A prova

Com o jogo rodando, `0x415770` (`83 EC 14…`) trocado por `C3` (`ret`, só na memória do processo):
o mesmo teste levou P1 a `x/z = −0,945` e P2 a `+0,941`. Os dois saíram do quadro (a captura não
mostra nenhum) e só pararam em paredes de verdade (contatos com normal). Com o byte original de volta,
a função puxou os dois de novo para ±0,40. Isso vale como prévia do PoC da etapa 4, mas sozinho não
basta: a câmera continua sendo uma só e tentando enquadrar o centro entre os dois.

### Assinaturas (únicas no `.text` do arquivo e do processo, conferidas depois do reinício)

| Função | AOB |
|---|---|
| `FUN_00415770` (limite de tela) | `83 EC 14 56 57 8B 7C 24 20 D9 87 A8 0D 00 00 33 F6 D9 5C 24 0C D9 EE D9 9F A8 0D 00 00 39 35 ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? F7 87 F4 0E 00 00 00 00 00 10` |
| `FUN_00549a30` (planos da câmera) | `83 EC 6C 53 55 8B 6C 24 78 56 57 8D 9D 1C 01 00 00 8D 74 24 1C BF ?? ?? ?? ?? 8D 9B 00 00 00 00 83 3D ?? ?? ?? ?? 00 D9 47 FC D8 0D ?? ?? ?? ?? 8D 85 B8 00 00 00` |

### O que não era a parede

- Paradas no hub em (−30,60, −50,00), (−23,71, −53,70), (−24,62, −54,96) e no terminal ao lado da
  porta do Episódio I: contato com cenário (`+0x27E = −1`, normal horizontal), mesmo ponto com P2 em
  outro lugar.
- A câmera **não recua** para enquadrar os dois: fica a ~1,2–3 unidades do jogador mais próximo.
  Por isso, no hub, o limite de tela já aparece com os dois a menos de 2 unidades.

## Troca de fase (runtime)

Do hub à fase: na porta do Episódio I os dois são levados para a sala do episódio; a porta do
capítulo 1 abre o menu Story/Free Play/Challenge (U = Select do P1). Depois de escolher Story:

| Momento | `[0x951BA0]` | `[[0x802C54]+0x128]` (caminho) | P1/P2 | contagem |
|---|---|---|---|---|
| hub | 0 | `0x6A13AD0` (`Map\Map\Map`) | heap A | 2 |
| pedido | `0x69FBA10` | `0x6A13AD0` → 0 | heap A | 2 |
| abertura | 0 | `0x69FBA10` `Episode_I\Negotiations\Negotiations_Intro` | heap B | 3 |
| gameplay | `0x69FBC70` → 0 | `0x69FBC70` `Episode_I\Negotiations\Negotiations_a` | heap C | 3 (TC-14 no slot 2) |

`[0x951BA0]` guarda o **endereço** da entrada pedida (não o índice) e volta a 0 quando a troca
começa. A entrada começa pelo caminho da fase (passo `0x130`). P1/P2 são recriados a cada fase:
o mod precisa reler `[0x93D830]`/`[0x93D834]` depois de cada troca.

## Reinício

O jogo foi fechado e aberto de novo (`LEGOStarWarsSaga.exe -NoFocus_Process` na cópia de trabalho).
`-NoFocus_Process` liga `[0x2975C44] = 1`, como previsto. Câmera `0x925188`, blocos de controle
`0x9253D0`/`0x925430`, mapa jogador→dispositivo (11, 13), donos dos dispositivos (0, 1) e flags
humano iguais. P1/P2 em outros endereços do heap, como esperado, sempre achados por `[0x93D830]`/`[0x93D834]`.
As duas AOBs acima seguem únicas. Em tela cheia o Windows cria também uma janela `D3DProxyWindow`
do mesmo processo. A janela do jogo é a de classe `TTalesWindow` (= `REND+0x154`), e a volta para o
modo janela pode levar alguns segundos.

## Como o teste roda sem ninguém no teclado

[`tools/gamectl.py`](../tools/gamectl.py) faz três coisas, todas só em memória do processo:

- **Modo janela**: o renderizador (`[0x29765E8]`, `+0x138` = `D3DPRESENT_PARAMETERS`, `+0x158`
  Windowed, `+0x65C` "janela" pedido) recria o dispositivo em janela quando o `Present` devolve
  `D3DERR_DEVICELOST` (`FUN_006e41a0` → `FUN_006e3940`). O script marca `+0x65C = 1`, ajusta o
  tamanho (`[0x82647C]`/`[0x826480]`) e minimiza/restaura a janela. Com isso a captura funciona por
  `PrintWindow`, mesmo com o jogo atrás de outra janela.
- **Sem pausa ao perder o foco**: `[0x827610]` = janela ativa (`WM_ACTIVATE`) e `[0x2975C44]` = 1
  equivale à opção `-NoFocus_Process`; com os dois em 0 o laço principal dorme sem foco.
- **Teclas**: o jogo lê o teclado por DirectInput, então só `SendInput` com o jogo em primeiro plano
  funciona (o array `byte[0x2975818]`, preenchido por `WM_KEYDOWN` em `FUN_006de1c0`, serve só para
  modificadores). O script traz a janela para frente antes de cada tecla.

`pcconfig.txt` (`%LOCALAPPDATA%\LucasArts\…`) não tem chave de janela; a tabela de chaves fica em
`0x825F20` (`FileVersion`, `ScreenWidth`, …, `WindowWidth`/`WindowLeft`…).

## Pendências

- Etapa 4 (PoC): desligar `FUN_00415770` não basta. A câmera precisa seguir só o jogador local
  (`FUN_0040a570`/solver em `04-camera.md`) e o remoto pode sair do quadro.
- Dano/vida e troca de personagem ficam para validar junto com a sincronização (etapa 7).
