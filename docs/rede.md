# Rede (etapas 6 e 7)

Transporte UDP próprio sobre Winsock (D-006), em `src/mod/net.c`, com a ponte para o jogo em `src/mod/sync.c`.
O par de teste `tools/netpeer.py` fala o mesmo protocolo sem o jogo.

## Como jogar a dois

Cada um tem o jogo GOG com o mod instalado (`tools/install-mod.ps1`, ou pelo pacote gerado com `tools/pacote.ps1` — ver também o roteiro em `docs/teste-dois-pcs.md`).

### Pelo menu dentro do jogo (padrão)

Com `mode=off` no `lsw-online.ini` (padrão de fábrica), ao abrir o jogo aparece o menu **LSW Online** no topo da tela (**F8** abre/fecha a qualquer momento):

1. **Host**: clica em `[1] Criar Sala (Host)` (ou aperta `1`). O código da sala (`XXXXX-XXXXX`) aparece na tela e é copiado automaticamente para a área de transferência (`Ctrl+V`).
2. **Cliente**: clica em `[2] Entrar em Sala` (ou aperta `2`), cola o código ou IP (`Ctrl+V`) e aperta `Enter`.
3. O menu fecha sozinho 2 s após conectar. Para sair da sala ou desconectar, aperte **F8** e escolha `[3] Sair`.

### Pelo `lsw-online.ini` (opcional / testes automatizados)

| Quem | `[net]` |
|---|---|
| Host | `mode=host`, `port=7777` (padrão), `name=...` |
| Cliente | `mode=client`, `connect=` com o IP do host (`1.2.3.4` ou `1.2.3.4:7777`) **ou** o código de sala, `name=...` |

1. O host abre o jogo. O overlay (F9) mostra `host aguardando, sala XXXXX-XXXXX (ip:porta)`.
2. O cliente abre o jogo e conecta sozinho; tenta de novo a cada 0,5 s enquanto o host não responde.
3. Os dois entram na mesma fase (o cliente segue a fase do host sozinho) e o P2 entra automaticamente. Cada um controla o próprio P1 (WASD ou controle 1), com a câmera seguindo só o P1.

Com `mode=host` ou `client` (ou ao criar/entrar pelo menu), o mod liga sozinho o PoC da câmera (câmera no P1, sem a "parede invisível", research/09).

### Alcançar o host

Sem servidor intermediário, o cliente precisa chegar ao IP:porta do host:

- **Mesma rede**: IP local do host (192.168.x.x). O código de sala já usa esse IP.
- **Internet**: uma VPN de LAN (Tailscale, ZeroTier, Radmin/Hamachi) é o caminho mais simples. O código de
  sala prefere o IP da VPN quando existe (Tailscale 100.64/10, Hamachi 25/8, Radmin 26/8). A outra opção é encaminhar a
  porta UDP 7777 no roteador do host e o cliente usar o IP público.
- **Firewall do Windows**: na primeira vez que o jogo abrir a porta (`bind=0.0.0.0`), o Windows pergunta se
  libera o `LEGOStarWarsSaga.exe`; o host precisa permitir em redes privadas. `bind=127.0.0.1` (só teste no
  mesmo PC) não dispara a pergunta.

### Código de sala

IPv4 (32 bits) + porta (16 bits) em base32 Crockford, no formato `XXXXX-XXXXX` (ex.: `192.168.0.5:7777` =
`60N00-0A7K1`). Aceita minúsculas, ignora `-` e espaço, lê `O` como 0 e `I`/`L` como 1. Não é segredo nem
senha: é só o endereço escrito de um jeito fácil de ditar. `python tools/netpeer.py sala <ip:porta|código>`
converte nos dois sentidos.

## Protocolo (versão 2)

Little-endian, sem padding. Todo pacote começa com o cabeçalho:

| Campo | Tipo | Valor |
|---|---|---|
| magic | u32 | `0x4F57534C` ("LSWO") |
| proto | u8 | 2 (a 1 era a da etapa 6, sem input nem eventos) |
| type | u8 | ver abaixo |
| rsv | u16 | 0 |
| session | u32 | escolhido pelo cliente a cada tentativa de conexão |

| Tipo | Direção | Corpo | Bytes |
|---|---|---|---|
| 1 HELLO | cliente → host | SHA-256 do exe (32), versão do mod (12, texto), nome (16, texto) | 72 |
| 2 WELCOME | host → cliente | nome do host (16) | 28 |
| 3 REJECT | host → cliente | motivo u8: 1 exe diferente, 2 versão do protocolo, 3 sala cheia | 13 |
| 4 SNAP | ambos | `NetSnap` (abaixo) | 72 |
| 5 PING / 6 PONG | ambos | `t_ms` u32 do remetente, ecoado no PONG | 16 |
| 7 EVT | ambos | `count u8` + `count ×` (`id u16, tipo u8, len u8, dados`) | ≤ 480 |
| 8 ACK | ambos | `next u16`: próximo id de evento esperado | 14 |

`NetSnap` (60 bytes): `seq u32, t_ms u32, level_hash u32, flags u16 (bit 0 = há jogador), yaw u16
(0x10000 = 360°), char_id s16, hp s8, rsv u8, pos float×3, vel float×3, held u32, pressed u32,
move_dir u16, move_mag u8, press_seq u8, level_idx s16, rsv2 u16`. `level_hash` é o FNV-1a do caminho
da fase (`[[0x802C54]+0x128]`); `level_idx` é o índice dela em `levels.txt` (entrada `+0x62`).
`held`/`pressed`/`move_*`/`press_seq` são o input do P1 (ver "Boneco remoto").

### Canal confiável de eventos

Para o que não pode se perder (avisos agora; dano, coletáveis e objetos depois). Go-back-N com ack
cumulativo: cada evento tem um id de 16 bits; o remetente reenvia todos os pendentes, do mais antigo em
diante, a cada `max(60 ms, 1,5 × RTT + 20 ms)` ou logo que entra um novo; o destinatário entrega só o id
esperado, em ordem, e responde ACK com o próximo que quer. Fila de 64 eventos de até 200 bytes por lado;
tudo recomeça (ids em 1) a cada sessão. Se o evento pendente mais antigo passar de 5 s sem confirmação, o mod
registra um aviso no log (com id, tipo, fila, `rx_expect` e sessão) e mostra `SEM ACK` no overlay. Tipos:

| Tipo | Dados | Uso |
|---|---|---|
| 1 EV_TEXT | texto | aviso no overlay por 6 s; cada lado avisa quando a própria fase muda ("fulano entrou em Negotiations_a") |
| 2 EV_HP | `antes u8, depois u8` | o P1 de quem manda perdeu vida (golpe; `depois = 0` é morte) |
| 3 EV_SWAP | — | o P1 de quem manda pediu troca com o outro jogador (K perto do boneco) |
| 4 EV_DMG | `char_id s16, antes u8, depois u8, flags u32, pos float×3, rsv u32` (24) | o P1 de quem manda acertou um inimigo (vida dele antes/depois, flags do golpe, posição antes do golpe) |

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

### Boneco remoto (`puppet=input`, padrão)

O P2 local é dirigido pelo **input** do jogador remoto e o próprio jogo anima, move, pula e ataca
(`puppet.c`, `research/10`):

- **Envio**: depois que o jogo processa o input do P1 (`FUN_00416190`), a DLL lê os botões mantidos, os
  recém-pressionados e o analógico; a direção vai em coordenadas de **mundo** (relativa à câmera + yaw da
  câmera), porque cada PC tem a sua câmera. Os direcionais digitais viram analógico.
- **Recém-pressionados**: viram lotes numerados (`press_seq`) repetidos em todos os SNAP até o próximo lote
  (no mínimo 70 ms, ≥ 2 SNAP). Perder um SNAP não perde o pulo; apertos dentro de 70 ms entram no lote seguinte.
- **Recebimento**: antes de o jogo processar o P2, a DLL escreve os botões no bloco de controle do P2 e o
  analógico no dispositivo dele, convertendo a direção para a câmera **local**. O lote novo entra como
  recém-pressionado num único quadro.
- **Correção**: a cada quadro a posição do P2 anda em direção à amostra interpolada do remoto (constante de
  tempo 0,12 s no plano e 0,5 s na altura, para não achatar o pulo); acima de 3 unidades de erro, teleporta.

Só quando a fase está carregada nos dois PCs (mesmo `level_hash`, fora dos títulos, sem troca pedida).
O overlay mostra `no P2 (input)` / `no P2 (salto)` com o erro antes da correção, `fase carregando`,
`outra fase`, `sem P2 local (F2)`, `remoto sem jogador`. `puppet=pos` volta ao modo da etapa 6: escreve
posição (+0x5C), velocidade (+0x68) e direção (+0x58, +0x5A, +0x27A) direto, sem animação.

### Personagem e vida do boneco (`actor.c`)

- **Personagem**: o P2 local passa a ser o mesmo personagem (`char_id`) que o P1 do outro PC. Quando o
  remoto troca (tecla K no PC dele), o P2 local troca para o membro do grupo com aquele `char_id`, pelo
  pedido de troca do próprio jogo: há som, o HUD muda o retrato e a vida passa junto (`research/10`). A
  tecla de troca do remoto não chega ao boneco, para o jogo local não escolher outro alvo.
- **Os dois com o mesmo personagem** (o começo de toda fase, porque os dois PCs têm o slot 0 no P1; ou
  os dois trocando para o mesmo ao mesmo tempo): o host espera e o **cliente cede**, trocando o próprio
  P1 com o P2. O jogador do cliente fica no mesmo lugar e com a mesma vida, só muda de personagem. Ex.:
  host Qui-Gon, cliente entra como Qui-Gon e passa a Obi-Wan logo que o P2 aparece.
- **Vida**: cada PC manda na vida do próprio P1. O boneco é imune ao dano local (os inimigos e o
  jogador local não o machucam; o overlay conta os golpes ignorados). Cada golpe do remoto chega como
  `EV_HP` e é repetido no boneco pela função de dano do jogo, que mostra o golpe, a piscada e, em 0, a
  morte e o renascimento. Ganhos de vida vêm do `hp` do SNAP.
- **Troca entre os dois jogadores**: como no co-op local, os dois apertam K um perto do outro. No PC de
  cada um o jogo monta o pedido e espera o P2 apertar; o mod manda o pedido como `EV_SWAP` e, com os
  dois pedidos em até 2,5 s, cada PC troca P1 e P2: cada jogador vai para o corpo (e o lugar) do outro e
  leva a própria vida. Por 1,5 s depois disso o espelho de personagem espera o snapshot do outro chegar,
  para não desfazer a troca. Se só um lado trocar (pedido vencido no outro), a regra de ceder acerta os
  dois em seguida.
- Personagem que não está no grupo local (ex.: Free Play com escolhas diferentes): o overlay mostra
  `personagem do remoto fora do grupo` e o P2 fica como está.
- **Inimigos: quem bate manda.** Cada PC simula os próprios inimigos. Os golpes do boneco nos inimigos
  locais não valem; cada golpe que o P1 dá num inimigo (e que tira vida) vai como `EV_DMG`, e o outro PC
  aplica o mesmo golpe no inimigo de mesmo `char_id` mais perto da posição informada (até 3 u), com o
  boneco como atacante (o empurrão sai na direção certa). Se as flags do golpe forem recusadas ali, o
  jogo escolhe outras. Membros do grupo ficam de fora. O overlay conta golpes mandados, recebidos, sem
  par e os do boneco ignorados.

### Pausa

Quem abre o menu de pausa manda o bit 1 do `flags`. O outro PC abre o menu de pausa do P1 dele
(`FUN_0055c120(0)`, o mesmo do Esc), com o aviso "o outro jogador pausou o jogo" no overlay; quando o
bit cai, fecha o menu que o mod abriu (`FUN_0055c560(1)`). Só a pausa aberta pelo próprio jogador vai na
rede, então as duas não se realimentam. Se o jogador daqui escolher Continuar antes, o jogo dele segue
(o boneco fica parado: com o jogo pausado, o outro PC manda input vazio).

### P2 automático (`auto_join=1`)

Com o remoto na mesma fase e o P2 local fora do jogo, a DLL faz o que o F2 faria, sem a tela de pausa:
associa o teclado 2 ao slot 1 e marca o slot para entrar no quadro seguinte (`research/10`). Tenta de novo
a cada 1 s até o P2 aparecer (no começo da fase o jogo costuma ignorar as 2 primeiras). Sem o remoto por 3 s (caiu ou mudou de fase), tira o P2 que ela mesma pôs.
Com o limite de tela desligado (sempre no online), o jogo também deixa de derrubar o jogador que fica fora
da tela (patch em `FUN_00427ec0`).

### Fase (`follow_host_level=1`, cliente)

O cliente compara o `level_idx` do host com o seu e, se diferem (e nenhum dos dois está nos títulos),
pede a mesma fase com `FUN_0057a580`, a função das portas do hub, no máximo a cada 10 s. O host não segue
ninguém. O cliente precisa estar dentro do jogo (Novo jogo/Carregar) para seguir.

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
| **Etapa 7** — boneco pelo input, `netpeer` orbitando (raio 3, 1 rad/s, 10 s) | P2 corre com animação; raio 2,81–3,15, desvio rms 0,06 u, maior salto entre quadros 0,13 u (o par anda a 3 u/s, mais devagar que a corrida do personagem: a correção compensa) |
| Pulo remoto (`--botao 40`) | P2 pula como o local: y até 0,46 |
| P2 automático | entra ~0,3 s depois da conexão, sem tela de pausa; fica no jogo; sai 3 s depois que o remoto some |
| Eventos com 30 % de perda e 30 ms de jitter (aviso a cada 0,5 s, 15 s) | 29 de 29 entregues, em ordem, sem duplicata |
| Jogo cliente no hub × `netpeer host --fase 3` | cliente pede `Negotiations_a`, carrega (letreiro do Episódio I) e o P2 entra quando a fase termina de carregar; os avisos de fase chegam ao par |
| **Parte 2** — cliente, host anuncia o mesmo personagem do P1 (Qui-Gon) | 12 ms depois de o P2 entrar o cliente cede: P1 Obi-Wan no mesmo lugar, P2 Qui-Gon, retratos do HUD certos |
| Host, cliente anuncia o mesmo personagem | overlay `mesmo personagem: o cliente troca`, P2 continua Obi-Wan |
| Remoto troca entre 3 personagens a cada 4–5 s (`--personagem 104,71,1`) | P2 troca junto a cada vez, com som e HUD; o P1 local não muda |
| Tecla de troca do remoto (`--botao 10`, 8 vezes) | nenhuma troca local |
| Remoto perde 1 coração a cada 2–3 s (`--vida 4 --golpe-a-cada`), como cliente e como host | P2 local acompanha 4→3→2→1→0 com o efeito de golpe, desmonta, renasce com 4; um golpe que chegou durante a invencibilidade do renascimento foi recusado pelo jogo e a vida do snapshot o corrigiu em 0,7 s |
| Golpes em inimigos (jogo cliente em `Negotiations_a`) | P1 derruba 3 dróides (flags `0x90C`/`0x88C`): 3 `EV_DMG` mandados; `EV_DMG` do par num dróide em (5,4; 0; 0,4): dróide local a 0,1 u morre |
| Veículos (par circulando com analógico cheio; `pursuit_a`, `Dogfight_A`, `PodRace_A`, `HothBattle_A`) | o veículo do P2 obedece ao input remoto (speeder, caça, pod, snowspeeder): o analógico chega ao bloco do P2 e ele vira e anda; erro de posição ~2 u em speeder; no Hoth os dois snowspeeders têm o mesmo `char_id` e não há troca |
| Pausa (par pausando 6 s a cada 96 s; Esc + Continuar no jogo) | o menu de pausa abre e fecha junto com o do par, com o aviso; Esc no jogo → o par vê a pausa, Continuar → o par vê a volta |
| Troca entre jogadores (jogo cliente em `Negotiations_a`, par pedindo a cada 2 s, K do P1 a 0,55 u do boneco) | 2 de 2: P1 Obi-Wan → Qui-Gon e de volta, P2 o contrário, o par assume o personagem certo; no hub o K não troca entre humanos (modo 3) |
| Inimigos atirando no boneco | 29 golpes ignorados numa rodada; o P1 local apanha normalmente e o par recebe os `EV_HP` |

O protocolo foi testado nos dois papéis contra o `netpeer.py`. O teste jogo × jogo ainda não foi feito: o
jogo não abre uma segunda instância no mesmo PC, nem sem o mod (a segunda fica na tela de carregamento
antes do título: o laço de `FUN_004ca5b0` espera `[0x88059C]`, que a thread de carga `FUN_004c9fb0` nunca
liga). Precisa de dois PCs: etapa 8, ou antes, se houver um segundo PC.

## Limitações conhecidas (resto da etapa 7)

- Free Play: o grupo de cada PC depende da escolha de cada jogador; personagem fora do grupo local não é
  espelhado.
- O mundo não é sincronizado além do dano em inimigos: cada PC simula os próprios inimigos (posições e
  quais estão vivos podem divergir), objetos, portas, peças e coletáveis. Como o boneco recebe o input
  do outro, ele quebra objetos, usa a Força e pega peças no PC de quem o vê, como o jogador faz no dele.
- O cliente que segue o host entra na fase pelo começo (como pela porta do hub), não no mesmo ponto.
- O teste com dois jogos de verdade continua pendente (precisa de dois PCs).

## Em aberto

- **Saída silenciosa logo após a troca para modo janela**: com `tools/gamectl.py janela`
  (minimizar/restaurar para forçar a perda do dispositivo), o processo às vezes termina ~1 s depois do
  `Reset` para janela, **com código de saída 0**: 2 vezes na etapa 6 e 2 de 5 lançamentos na etapa 7.
  Contorno: `[window] windowed=1` faz a DLL criar o dispositivo já em janela, sem o truque; nos 7
  lançamentos seguintes assim não houve saída. A causa (provavelmente o tratamento de minimizar do jogo)
  não foi investigada.
