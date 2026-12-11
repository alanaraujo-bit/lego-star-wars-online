# 08 — Validação em runtime (etapa 3)

Endereços em VA (`RVA = VA − 0x400000`). Jogo: cópia de trabalho (`LEGOStarWarsSaga.exe`, SHA-256
`239F6C09…D259113`), sessão de 2026-12-11, hub da cantina (`Map\Map\Map`, idx 325), P1 Qui-Gon e P2
Obi-Wan, os dois humanos no teclado. Ferramentas: [`tools/lswmem.py`](../tools/lswmem.py) (leitura),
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
| As "paredes" medidas no hub são **colisão estática do cenário**, iguais com P2 em lugares diferentes | CONFIRMADO-RUNTIME (8 paradas) |
| Limite de distância entre P1 e P2 no hub | **REFUTADO até d ≈ 8** (P2 se afastou livre até 7,96) |
| A parede parece "invisível" porque fica **fora do quadro** (atrás/abaixo da câmera, que encosta no limite da sala) | HIPÓTESE forte |
| Limite em espaço de tela em fases maiores (mais abertas que o hub) | HIPÓTESE (não testado) |
| AOBs e cadeias de ponteiros estáveis entre reinicializações | pendente |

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

Método: P1 empurrado em cada direção por script, P2 parado, registrando 20×/s posição, velocidade,
câmera (matriz `+0x38`) e o último contato da colisão (`+0x6A8`/`+0x1078`). Posição na tela calculada
como `x/z` e `y/z` no espaço da câmera (o canto da tela fica em |x/z| ≈ 0,5, estimado pela captura).

Resultados:

1. **Toda parada medida tinha contato com o cenário** (`+0x1078 ≥ 1`, `+0x27E = −1`, normal
   horizontal). Ex.: (−30,60, −50,00), normal (0,88, −0,48): P1 parou no mesmo ponto com P2 a 4,69
   **e** com P2 em outro lugar a 7,95. (−23,71, −53,70) e (−24,62, −54,96): idem, com P2 em posições
   diferentes.
2. **P2 se afastou do P1 parado até d = 7,96** em área livre, sem travar, até bater num NPC/móvel.
3. A câmera não recua para enquadrar os dois: anda junto com o jogador e fica a ~1,2 unidade dele
   quando ele vem em direção à câmera (P1 desce até `y/z ≈ −0,38`, a borda de baixo). O jogador para
   na beirada da sala, que fica **fora do quadro**: por isso a parede parece invisível. As paradas que
   o usuário mediu antes (d ≈ 8,28 com a câmera logo atrás e d ≈ 4,81) batem com isso.
4. Quem escreve posição/velocidade durante o bloqueio (hardware breakpoint): só `FUN_004ac620`
   (`0x4AEE5C`/`0x4AEEF9`, velocidade → alvo `+0xF18/+0xF20` via `FUN_0054FB40`), `FUN_005B3830`
   (`0x5B3846`/`0x5B3854`, velocidade = deslocamento real / dt depois da colisão) e `FUN_00416d60`
   (`0x4178E2`/`0x417908`, posição). Nenhum escritor extra aparece quando trava: o corte acontece
   **dentro da varredura de colisão** `FUN_0068f940`.
5. Num trecho P1 deslizou com `+0x1078 = 0` e velocidade ~0,5 preso perto de `x/z ≈ −0,35`, mas a
   normal guardada tinha componente vertical grande (degrau/rampa) e o trecho terminou em colisão de
   cenário. Não conta como prova de limite em tela.

Conclusão para a etapa 4: **no hub não existe trava de distância entre P1 e P2**. O que trava é o
cenário, e a câmera compartilhada (que não se afasta nem gira para mostrar os dois) faz essa colisão
aparecer fora da tela. Ainda falta repetir o teste numa fase aberta (capítulo do Episódio I) para
descartar um limite em espaço de tela quando a câmera de trilho chega ao fim (`sock_limit_`,
HIPÓTESE A de [04-camera.md](04-camera.md)).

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

## Pendências da etapa 3

- Repetir o teste da parede numa fase aberta (capítulo do Episódio I).
- Validar troca de fase (`[0x951BA0]` ao entrar num capítulo), dano/vida e troca de personagem.
- Reiniciar o jogo e conferir AOBs e cadeias de ponteiros (`[0x93D830]`, `[0x8021B4]`, `0x9253D0`).
