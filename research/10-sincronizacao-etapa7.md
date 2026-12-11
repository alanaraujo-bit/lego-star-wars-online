# 10 — Sincronização de gameplay, parte 1 (etapa 7)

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
