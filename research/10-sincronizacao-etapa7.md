# 10 — Sincronização de gameplay (etapa 7)

Endereços em VA (`RVA = VA − 0x400000`). Testes na cópia de trabalho, jogo × `tools/netpeer.py`
(127.0.0.1). Só memória do processo; nenhum arquivo do jogo foi alterado.

## Botões do bloco de controle — CONFIRMADO-RUNTIME

Teclado 1 do P1, lido em `ctrl+0x04` (mantidos) e `ctrl+0x08` (recém-pressionados), `ctrl = obj+0xCA4`:

| Tecla | Bit | Papel |
|---|---|---|
| U | `0x40` | **pulo** (P1 sobe até y +0,46, vy inicial 2,3); máscara `[0x802278]` |
| H | `0x80` | ação (estado `+0x7B5` = 5 enquanto segura) — HIPÓTESE: ataque; máscara `[0x80227C]` |
| J | `0x20` | máscara `[0x802280]` — papel não verificado |
| K | `0x10` | mostra o seletor de troca (anel sobre outro personagem); máscara `[0x802284]` |
| Espaço | `0x08` | papel não verificado |
| W/A/S/D | `0x1000/0x4000/0x8000/0x2000` | direcionais digitais (`[0x802290..0x80229C]`) |

As máscaras são preenchidas por `FUN_004017c0` no boot. A IA "aperta" botões escrevendo os mesmos bits em
`ctrl+0x08` (ex.: `FUN_00405d70` faz `|= [0x802278]` para pular). Por isso injetar bits no bloco do P2 é
o mesmo caminho que o jogo usa.

Analógico: `FUN_00416190` lê o normalizado em `ctrl+0x2C` (x) e `ctrl+0x30` (z) e a direção **relativa à
câmera** em `ctrl+0x26` (`atan2(x, z)`, 0 = frente). A direção de mundo é essa mais o yaw da câmera ativa
(`[0x8021B4]+0x1FC`). No teclado o analógico sobe de 0,35 a 1,0 em ~70 ms.

## Boneco pelo input — CONFIRMADO-RUNTIME

`FUN_00416190` tem exatamente 2 chamadas (`0x434F50`, `0x4352F9`). A DLL desvia as duas (`puppet.c`):

- antes da original, se o objeto é o P2: escreve botões/recém-pressionados em `ctrl+0x04/+0x08` e o
  analógico no dispositivo (`dev+0x92` X, `dev+0x93` Y invertido, centro 127,5; zona morta 42,5);
- depois da original, se é o P1: lê botões, recém-pressionados e analógico (convertido para mundo).

Resultado: o P2 corre com animação, pula (y até 0,46, igual ao local) e vira para onde anda. O
dispositivo do P2 é o teclado 2 (`[[0x925430]]`); o jogo relê o dispositivo a cada quadro, então o valor
escrito vale só naquele quadro.

## Entrada do P2 (drop-in) — CONFIRMADO-RUNTIME

Caminho real do F2 em `FUN_00427ec0`: tecla `0x3C` num teclado livre → `FUN_004f47f0(slot, dev)` →
`FUN_0055c120(slot)` + `FUN_00423610(2, slot, slot, 0)` abrem a tela de pausa/entrada, com
`[0x7F396D] = slot`. Confirmada a tela, `FUN_00493ce0` copia para `[0x7F396C]`; no quadro seguinte
`FUN_00427ec0` vê `slot == [0x7F396C]` e chama `FUN_00421410(slot)`, que põe o jogador no jogo.

O mod pula a tela: `FUN_004f47f0(1, 13)` (teclado 2 do slot 1 = `FUN_006d9510(10, 1)`) e `[0x7F396C] = 1`.
Chamar `FUN_0055c120` sozinho abre o menu de pausa normal (testado). `FUN_006d95d0` (consultada pelo jogo
antes) compara mapas de teclas e acusa "conflito" quando nenhuma tecla do teclado 2 está apertada: não é
usada.

## Saída automática por ficar fora da tela — CONFIRMADO-RUNTIME

No fim de `FUN_00427ec0`, com os dois jogadores humanos, um jogador fora da tela (`+0xC5C/+0xC60` fora de
0..1) por mais que um tempo (`+0xDA8`) é tirado da partida: `FUN_00427cd0(slot, 0, 1)`, desde que
`[0x7F3B14] == −1`. Como o patch de câmera da etapa 4 muda só as leituras desse global, o jogo achava que
a câmera ainda enquadrava os dois e derrubava o P2 a cada ~6 s. Patch: `jne` em `0x4288F7`
(`75 2B` → `EB 2B`), AOB `83 3D 14 3B 7F 00 FF 75 2B D9 05 34 67 7F 00`. Vai junto com o limite de tela.

## Troca de fase pelo mod — CONFIRMADO-RUNTIME

`FUN_0057a580(idx)` (AOB `8B 44 24 04 8B 0D 6C D8 93 00 69 C0 30 01 00 00`) chamada no `Present` com o
jogo no hub leva à fase pedida: com `idx = 3` (`Negotiations_a`) o jogo mostra o letreiro do Episódio I e
carrega a fase em ~45 s (cópia de trabalho). Índice atual = `[[0x802C54]+0x128]+0x62`; 0 = títulos,
325 = hub (`Map`). Durante a carga a entrada da fase some (`game_level_hash() == 0`) e os ponteiros de
jogador ficam velhos: o mod não mexe no P2 nesse intervalo.

## Saída silenciosa ao trocar para janela

Repetiu 2 vezes nesta etapa, sempre ~1 s depois do `Reset` para janela feito por `tools/gamectl.py janela`
(minimizar/restaurar), com **código de saída 0** (o jogo saiu "normalmente"). Com `[window] windowed=1` a
DLL cria o dispositivo já em janela e o truque deixa de ser preciso; nos 7 lançamentos seguintes assim
não houve saída.

## Parte 2 — troca de personagem — CONFIRMADO-RUNTIME

Troca por botão (`FUN_00487dc0`, por personagem humano): com o recém-pressionado `[0x802284]` (`0x10`, K)
o alvo é o próximo membro do grupo na lista de personagens da fase (`FUN_00486f60`, a partir de
`obj+0x28D`), que pode ser outro humano. Para um alvo da IA, chama `FUN_004876a0(eu, alvo, 0, 0, 1)`.
Para o outro jogador humano, monta um pedido que os dois têm de apertar: `[0x87A7E8]` = alvo,
`[0x87A7EC]` = quem pediu, prazo `[0x87A7F0]` (float). Quando o outro aperta, o par confere e liga
`[0x87A7F4] = 1`. Em `FUN_00434a20` (update do grupo, todo quadro), com `[0x87A7F4] == 1` e os dois
objetos em condição (`+0x1FC` bits `1` e `0x1000`, `+0x28B == 0`, `+0x7C5 & 2 == 0`), o jogo chama
`FUN_004876a0([0x87A7E8], [0x87A7EC], 0, 0, 1)` e, se deu certo, toca o som, acerta a
câmera e o HUD (`FUN_0055e1b0(0, char P1, char P2)`) e limpa o pedido.

`FUN_004876a0(A, B, …)` troca entre os dois objetos: o bloco de controle (`+0xCA4`), o bit de humano
(`+0x1FC & 0x80`), o índice do slot (`+0x280`, e com ele `[0x93D810 + i*4]`) e a vida (`+0x107F`, limitada
ao máximo do novo personagem). Não move ninguém. O P1/P2 são recalculados dos slots 0 e 1
(`FUN_0055e410`).

**O mod usa o pedido de troca** para os dois casos: escreve `[0x87A7E8]`, `[0x87A7EC]`, `[0x87A7F0] = 1.0`
e `[0x87A7F4] = 1`, e o jogo troca no quadro seguinte, com som e HUD. Funciona também entre um humano e
um membro da IA. Testado: P2 trocando entre Qui-Gon (104), Obi-Wan (1) e TC-14 (71) a cada 4–5 s.
Vale para os dois lados (`A` = P1, `B` = P2), o que o mod usa quando o cliente cede o personagem.

Modo de troca `[0x7FA564]` (escrito por `FUN_00486f50`): no hub vale **3** (K troca com o
personagem mais próximo do bar, `FUN_00487020` sobre todos os personagens; sem troca entre humanos); em
`Negotiations_a` vale **1**: K escolhe o membro do grupo mais próximo **na frente** do P1, a distância² <
`[0x759950]` = 0,49 (0,7 u; 1,44 em veículo). Fora do alcance o K não faz nada. Os outros modos usam o
ciclo de `FUN_00486f60`. Com o boneco a 0,55 u e o P1 virado para ele, o K monta o pedido
(`A = P2, B = P1`, prazo 0,49 s visto) e o mod completa a troca quando o outro PC também pediu.

`char_id` em `Negotiations_a`: Qui-Gon 104, Obi-Wan 1, TC-14 71; um droide inimigo da sala seguinte, 67.

## Parte 2 — dano e morte — CONFIRMADO-RUNTIME

`FUN_00438230(atacante, vítima, dano, flags, ?)` (cdecl, 33 chamadas) é o dano de personagem. Sai cedo se
a vítima tem `+0x1010 > 0` (float: invencível, ex. piscando depois de um golpe ou ao renascer). `dano = −1`
mata. Atacante 0 é aceito (dano do cenário). Com `flags = 0`, o jogo pega `FUN_0058b720(atacante)`, que
devolve 0 para atacante 0. Para um jogador humano, chegar a 0 leva a `+0x107F = 0` e derruba moedas. O
personagem desmonta e o jogo o faz renascer ~2 s depois com a vida cheia (`+0x107E`).

O mod desvia a entrada (`83 EC 4C A1 70 95 82 00`, 8 bytes para um trampolim) para ignorar golpes locais
no boneco. Para repetir um golpe do remoto, chama a original com atacante 0, zerando `+0x1010` antes.
O jogo mostra o golpe, a piscada e a morte. Golpe que chega durante a invencibilidade de quem acabou de
renascer volta sem efeito; a vida do snapshot corrige 0,7 s depois.

## Golpes em inimigos — CONFIRMADO-RUNTIME

Os inimigos estão no mesmo vetor de personagens: `[0x93D520]` = contagem, `[0x93D524]` = base, passo
`0x10D8` (em `Negotiations_a`, 26: grupo, dróides `c67`/`c70`/`c100` com vida 1, e reservas sem o bit
`0x1000` em `+0x1FC`). Ao morrer, o bit `0x1000` cai e a vida vai a 0.

Golpe de sabre do P1 num dróide: `FUN_00438230(P1, dróide, 1, 0x90C ou 0x88C, 0)`. Repetir com atacante
= P2 e as mesmas flags derruba o dróide; com flags inventadas (`0x92`) a função sai sem efeito (algum dos
desvios por flags), por isso o mod tenta de novo com `flags = 0` quando a vida não muda.

## Pausa — CONFIRMADO-RUNTIME

`[0x93B348]` = 1 enquanto o menu de pausa está aberto. `FUN_0055c120(slot)` abre (o slot vai para
`[0x802AF8]`, dono do menu); `FUN_0055c560(som)` fecha; `FUN_0055c350` é uma variante sem slot (outra
mensagem); `[0x93B34C]` é uma segunda trava lida junto em vários pontos. Chamadas da thread do jogo
(`Present`), abrir e fechar funcionam como pelo Esc/Continuar.

## Veículos — CONFIRMADO-RUNTIME

Nas fases de veículo cada jogador tem o próprio (pod `c257`/`c258`, caças `c221`/`c291`, speeders `c3`/`c4`;
no Hoth os dois snowspeeders são `c32`). O input do veículo passa pelo mesmo `FUN_00416190`: com o boneco
injetando o analógico, o veículo do P2 vira e anda (`ctrl+0x2C/+0x30` seguem o injetado).
`FUN_00415c60` é a física de voo, não o input. A troca para ceder o personagem também funciona nos
veículos.
