# Rede (etapa 6)

Transporte UDP próprio sobre Winsock (D-006), em `src/mod/net.c`, com a ponte para o jogo em `src/mod/sync.c`.
O par de teste `tools/netpeer.py` fala o mesmo protocolo sem o jogo.

## Como jogar a dois

Cada um tem o jogo GOG com o mod instalado (`tools/install-mod.ps1`). No `lsw-online.ini`:

| Quem | `[net]` |
|---|---|
| Host | `mode=host`, `port=7777` (padrão), `name=...` |
| Cliente | `mode=client`, `connect=` com o IP do host (`1.2.3.4` ou `1.2.3.4:7777`) **ou** o código de sala, `name=...` |

1. O host abre o jogo. O overlay (F9) mostra `host aguardando, sala XXXXX-XXXXX (ip:porta)`.
2. O cliente abre o jogo e conecta sozinho; tenta de novo a cada 0,5 s enquanto o host não responde.
3. Os dois entram na mesma fase e apertam **F2** para criar o P2 local. O P2 de cada PC passa a ser o boneco do
   outro jogador. Cada um controla o próprio P1 (WASD ou controle 1), com a câmera seguindo só o P1.

Com `mode=host` ou `client` o mod liga sozinho o PoC da câmera (câmera no P1, sem a "parede invisível",
research/09). O ini de fábrica vem com `mode=off`.

### Alcançar o host

Sem servidor intermediário, o cliente precisa chegar ao IP:porta do host:

- **Mesma rede**: IP local do host (192.168.x.x). O código de sala já usa esse IP.
- **Internet**: uma VPN de LAN (Tailscale, ZeroTier, Radmin/Hamachi) é o caminho mais simples. O código de
  sala prefere o IP da VPN quando existe (Tailscale 100.64/10, Hamachi 25/8). A outra opção é encaminhar a
  porta UDP 7777 no roteador do host e o cliente usar o IP público.
- **Firewall do Windows**: na primeira vez que o jogo abrir a porta (`bind=0.0.0.0`), o Windows pergunta se
  libera o `LEGOStarWarsSaga.exe`; o host precisa permitir em redes privadas. `bind=127.0.0.1` (só teste no
  mesmo PC) não dispara a pergunta.

### Código de sala

IPv4 (32 bits) + porta (16 bits) em base32 Crockford, no formato `XXXXX-XXXXX` (ex.: `192.168.0.5:7777` =
`60N00-0A7K1`). Aceita minúsculas, ignora `-` e espaço, lê `O` como 0 e `I`/`L` como 1. Não é segredo nem
senha: é só o endereço escrito de um jeito fácil de ditar. `python tools/netpeer.py sala <ip:porta|código>`
converte nos dois sentidos.

## Protocolo (versão 1)

Little-endian, sem padding. Todo pacote começa com o cabeçalho:

| Campo | Tipo | Valor |
|---|---|---|
| magic | u32 | `0x4F57534C` ("LSWO") |
| proto | u8 | 1 |
| type | u8 | ver abaixo |
| rsv | u16 | 0 |
| session | u32 | escolhido pelo cliente a cada tentativa de conexão |

| Tipo | Direção | Corpo | Bytes |
|---|---|---|---|
| 1 HELLO | cliente → host | SHA-256 do exe (32), versão do mod (12, texto), nome (16, texto) | 72 |
| 2 WELCOME | host → cliente | nome do host (16) | 28 |
| 3 REJECT | host → cliente | motivo u8: 1 exe diferente, 2 versão do protocolo, 3 sala cheia | 13 |
| 4 SNAP | ambos | `NetSnap` (abaixo) | 56 |
| 5 PING / 6 PONG | ambos | `t_ms` u32 do remetente, ecoado no PONG | 16 |

`NetSnap` (44 bytes): `seq u32, t_ms u32, level_hash u32, flags u16 (bit 0 = há jogador), yaw u16
(0x10000 = 360°), char_id s16, hp s8, rsv u8, pos float×3, vel float×3`. `level_hash` é o FNV-1a do caminho
da fase (`[[0x802C54]+0x128]`).

### Estados

- **Host**: `aguardando` → HELLO com o hash certo → `conectado` (responde WELCOME a todo HELLO da mesma
  sessão, porque o WELCOME pode se perder). Outro cliente com o primeiro ativo recebe REJECT 3. Hash errado
  recebe REJECT 1. Sem nenhum pacote do cliente por 3 s → volta a `aguardando`.
- **Cliente**: `conectando` (HELLO a cada 0,5 s) → WELCOME → `conectado`. Sem pacote do host por 3 s →
  nova sessão e volta a `conectando` (reconexão automática). REJECT 1 ou 2 → para de tentar e mostra o
  motivo. REJECT 3 → tenta de novo em 2 s.
- Conectados, os dois mandam SNAP a `send_hz` (30 por padrão) e PING a cada 1 s (RTT no overlay).
- A versão do mod vai no HELLO só para o log; o que tem de bater é o hash do exe e a versão do protocolo.

### Interpolação

Os SNAP recebidos vão para um anel de 64. Duplicados e fora de ordem (por `seq`) são descartados. A cada quadro, a thread do
jogo pede o remoto no instante `agora − deslocamento − interp_ms`, no relógio do remetente. O deslocamento
entre os relógios é o menor `recebido − t_ms` do anel, ou seja, o pacote que chegou mais rápido. A posição e
a velocidade são interpoladas linearmente entre os dois SNAP que cercam esse instante; o yaw pelo caminho
mais curto. Se faltar SNAP novo, extrapola pela velocidade por até 150 ms e depois segura.

### Boneco remoto

`sync.c`, 1x por quadro no `Present`. Escreve posição (+0x5C), velocidade (+0x68) e direção (+0x58, +0x5A,
+0x27A) no P2 local, só quando há P2, os dois estão na mesma fase e `apply_remote=1`. Escrever a velocidade
junto mantém a integração do jogo (`pos += vel*dt`) coerente até o próximo quadro. O overlay mostra o que
aconteceu: `no P2`, `outra fase`, `sem P2 local (F2)`, `remoto sem jogador`.

## Testes feitos (cópia de trabalho, um PC, 127.0.0.1)

| Teste | Resultado |
|---|---|
| Jogo host × `netpeer.py client` | conecta em <1 s; P2 orbita o P1 a d = 3,00; RTT 2 ms, buffer ~80 ms |
| Suavidade (P2 amostrado da memória a ~225 Hz, 6 s) | rede limpa: raio 3,000 (2,948–3,004), desvio rms 0,006 u, maior salto entre quadros 0,11 u |
| Idem com 10 % de perda e 40 ms de jitter | 36 SNAP descartados, RTT ~37 ms; raio 2,962–3,021, rms 0,006 u, maior salto 0,08 u |
| Segundo cliente com o primeiro ativo | REJECT "sala cheia"; entra sozinho quando o primeiro cai (3 s) |
| Cliente com hash errado | REJECT "exe diferente", cliente para de tentar, host registra no log |
| Jogo cliente × `netpeer.py host` | conecta, boneco no P2 |
| Host cai e volta | cliente mostra `sem resposta, reconectando` em 3 s e reconecta 2,5 s depois que o host volta |
| Fases diferentes | overlay `outra fase`, P2 não é movido |

O protocolo foi testado nos dois papéis contra o `netpeer.py`. O teste jogo × jogo ainda não foi feito: o
jogo não abre uma segunda instância no mesmo PC, nem sem o mod (a segunda fica na tela de carregamento
antes do título: o laço de `FUN_004ca5b0` espera `[0x88059C]`, que a thread de carga `FUN_004c9fb0` nunca
liga). Precisa de dois PCs: etapa 8, ou antes, se houver um segundo PC.

## Limitações conhecidas (etapa 7)

- O boneco desliza: não há animação de andar, porque estado/ação (+0x7B5) não é sincronizado. O personagem
  (`char_id`) e a vida vão no SNAP mas ainda não são aplicados.
- O P2 precisa ser criado à mão (F2) nos dois PCs.
- Nada de mundo é sincronizado: inimigos, objetos, portas, troca de fase, dano.
- Sem canal confiável ainda: eventos de gameplay (etapa 7) vão precisar de confirmação e reenvio.

## Em aberto

- **Saída silenciosa logo após a troca para modo janela**: 2 vezes em ~13 trocas (`tools/gamectl.py janela`)
  nesta etapa, o processo terminou 1–2 s depois do `Reset` para janela, sem evento de erro do Windows e
  sem nada no log do mod. As 4 repetições seguidas com observador de código de saída não reproduziram.
  Não se sabe se vem do mod (rede/overlay novos) ou da troca forçada de modo, que só os testes usam.
  Próxima vez: capturar o código de saída e a pilha (x32dbg) antes de concluir.
