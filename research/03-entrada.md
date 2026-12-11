# 03 — Input por jogador

Endereços em VA (`RVA = VA − 0x400000`). Status `CONFIRMADO-ESTÁTICO` salvo indicação.

## Camadas

```
dispositivo físico (XInput 0..3, DirectInput 4..9, teclado 10..13)
   │  FUN_006d74e0(dev, out)   lê e normaliza um dispositivo (struct de 0xC4 bytes)
   ▼
nupad (nu2api/nucore/nupad.cpp): struct de dispositivo alocada por FUN_004f41f0 (0x8A4 bytes)
   │  mapa jogador→dispositivo: DAT_0297E064 / DAT_00917024
   ▼
controle por jogador: 0x9253D0 + slot*0x60   (o GameObj aponta para ele em +0xCA4)
   │  +0x00 → ponteiro para a struct do dispositivo (nupad)
   │  +0x04 = botões mantidos, +0x08 = botões recém-pressionados (máscaras de bits)
   ▼
lógica do personagem (movimento, ataque, troca, pausa)
```

## Leitura física — `FUN_006d74e0(int dev, short *out)` (RVA `0x2D74E0`)

- `dev < 4`: `XInputGetState(dev)` (+ `XInputGetCapabilities` na primeira vez). Converte botões e
  eixos para o formato interno (eixo Y invertido, `-0x8000` saturado para `-0x7FFF`).
- `4 ≤ dev < 10`: DirectInput (`IDirectInputDevice8` em `this+0x4E38 + dev*0x17C`,
  `GetDeviceState(0x110)`).
- `10..13`: excluídos aqui (tratados como teclado em outro ponto — HIPÓTESE).
- Chamado em laço para os 14 dispositivos por `FUN_006d8760`.

## Mapa jogador ↔ dispositivo

| Função | RVA | Papel |
|---|---|---|
| `FUN_004f48e0(slot)` | `0xF48E0` | Retorna o dispositivo do jogador `slot` (ou −1): `DAT_0297E064[slot*3]` se `DAT_0297E068[slot*3] != 0` |
| `FUN_004f47f0(slot, dev)` | `0xF47F0` | Associa `dev` ao jogador `slot`; desassocia o anterior. `DAT_00917024[dev*0x21] = slot` (dono do dispositivo) |
| `FUN_004f42d0(slot, on)` | `0xF42D0` | Liga/desliga a associação sem trocar o dispositivo |

Tabelas: `int [0x297E064]` com passo 12 bytes por jogador (`+0` dispositivo, `+4` ativo);
`int [0x917024]` com passo `0x84` bytes por dispositivo (`+0` jogador dono, −1 = livre).

## Estado de controle por jogador — `0x9253D0 + slot*0x60`

- `GameObj+0xCA4` aponta para cá. O jogo recupera o índice do jogador com
  `(obj->ctrl − 0x9253D0) / 0x60` (ex.: `FUN_00427cd0`, abertura do menu de pausa).
- `FUN_0055eaa0` lê `ctrl+0x04` (mantidos) e `ctrl+0x08` (pressionados) com as máscaras
  `[0x802288]`/`[0x80228C]` (ciclar personagem para trás/frente no Freeplay).
- `FUN_0054a8d0(*ctrl, …)` = vibração no dispositivo do jogador.
- Na troca de personagem (`FUN_004876a0`) os ponteiros `+0xCA4` dos dois objetos são trocados —
  **o controle segue o jogador, não o personagem**.

## Laço por jogador — `FUN_0054b0b0` (RVA `0x14B0B0`)

Para `slot` 0 e 1: verifica se o dispositivo do jogador está conectado (`FUN_006d67a0`), trata
"Start" (pausa / entrada) e, se o slot é humano (`+0x1FC & 0x80`), chama `FUN_0054ad40(slot, …)`
(HIPÓTESE: aplica o input ao personagem). Só **dois** jogadores são tratados aqui.

## Do input ao movimento — `FUN_00416190(GameObj*)` (RVA `0x16190`) — CONFIRMADO-ESTÁTICO

Chamada pelo update do grupo (`FUN_00434a20`) para cada personagem sem update customizado.
`ctrl = obj+0xCA4` (bloco acima); `dev = *ctrl` (estrutura do dispositivo):

- **Analógico**: bytes `dev+0x92` (X) e `dev+0x93` (Y, invertido), centrados em 127,5; zona morta
  `x²+y² < 1806,25` (42,5²); escala `1/127,5`.
- **Digital**: se `ctrl+0x04` tem alguma das máscaras `[0x802290]`, `[0x802294]`, `[0x802298]`,
  `[0x80229C]` (direcionais), usa ±1 no eixo correspondente.
- Resultado gravado no próprio bloco de controle:

| Offset em `ctrl` | Conteúdo |
|---|---|
| `+0x25` | origem do input (1 = digital, 2 = analógico) |
| `+0x26` | `u16` direção desejada **relativa à câmera** (`FUN_005be5b0(dir, cam+0x1FC)`) |
| `+0x28` | `float` intensidade 0..1 (multiplicada pela velocidade do personagem) |
| `+0x2C`, `+0x30` | direção unitária (x, z) |
| `+0x38` | intensidade do frame anterior |
| `+0x58` | direção do frame anterior |
| `+0x5A` | flags (`0x8`, `0x40`) |

- Cópias por jogador para P1/P2: `u16 [0x9253C8 + i*2]` (direção), `float [0x926BE4 + i*4]`
  (intensidade) e histórico em `[0x926BD8]`/`[0x926BE0]` (`i` = 0 para `[0x93D810]`, 1 para `[0x93D814]`).
- Depois chama a IA/ações (`FUN_004b08d0`, `FUN_0049a260`, `FUN_00499e20`, `FUN_0049a8f0`) e o
  movimento (`FUN_004ac620` para personagens a pé, `FUN_004af0c0` para os com flag `0x2000` na
  definição — HIPÓTESE: veículos).

Consequência para o online: como a direção é relativa ao yaw da câmera **local**, o input remoto
do P2 deve ser enviado já convertido em direção de mundo (ou junto com o yaw da câmera do outro
PC) — senão o P2 andaria para o lado errado quando as câmeras divergirem.

## Implicação para o online

O ponto mais limpo para injetar o input remoto é **o bloco `0x9253D0 + 1*0x60`** (P2): escrever
botões mantidos/pressionados (+0x04/+0x08) e eixos antes da lógica do personagem rodar, mantendo
o dispositivo do P2 "conectado". Alternativa: interceptar `FUN_006d74e0` para o dispositivo
associado ao slot 1. Decisão e validação na etapa 3/5.

## Falta

- Layout completo do bloco de 0x60 bytes (eixos analógicos) — confirmar em runtime.
- `FUN_0054ad40`: papel ainda aberto (o input→movimento está em `FUN_00416190`).
- Qual eixo é qual em `dev+0x90..+0x93` (a câmera lê os quatro; o movimento, `+0x92/+0x93`).

## Runtime (etapa 3)

Ver [08-runtime-etapa3.md](08-runtime-etapa3.md): P1 = Keyboard1 (dispositivo 11, W/A/S/D), P2 entra com
F2 no Keyboard2 (dispositivo 13, setas); teclado lido por DirectInput; eixos `dev+0x92/+0x93` e botões
`bloco+4` confirmados.
