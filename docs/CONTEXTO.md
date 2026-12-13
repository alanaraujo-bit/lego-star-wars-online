# Contexto para continuar o projeto (leia isto primeiro)

Este arquivo é a **passagem de bastão** entre sessões de IA. Quem chegar agora (outra IA, outro contexto) deve ler
este documento inteiro antes de mexer em qualquer coisa. Ele diz o que é o projeto, quem é o dono, as regras,
onde está cada coisa no PC, o que já foi feito, como testar e o que vem a seguir.

Última atualização: **2026-12-13** (sessão atual: aviso de evento sem ACK e pacote para teste em 2 PCs).

---

## 1. O projeto em uma frase

Mod de **co-op online** para *LEGO Star Wars: The Complete Saga* (PC, versão **GOG**). Dois jogadores, cada um no seu PC,
cada um com a **própria câmera** seguindo o próprio personagem, sincronizados por uma DLL nossa (`dinput8.dll` proxy em C)
que roda dentro do jogo. Junto vem uma **tradução pt-BR completa**, entregue pela mesma DLL.

Repositório público: https://github.com/alanaraujo-bit/lego-star-wars-online (o README tem a apresentação com imagens).

## 2. O dono do projeto e como ele gosta de trabalhar

- Conversa em **português do Brasil**. Documentação, notas, commits e respostas: tudo em português.
- Costuma acompanhar pelo **Remote Control** (celular). As mensagens finais têm de se sustentar sozinhas: o que foi
  feito, o que falhou ou não foi verificado e, se precisar dele, **uma pergunta com as opções**.
- Deu **autonomia total**: "pode seguir, não precisa ficar parando… só para quando tiver tudo perfeito. Faça
  conforme achar melhor". Pode usar o PC dele (abrir o jogo, teclado, capturas) sem pedir. Não termine cada etapa
  perguntando "qual sigo agora?". Escolha, faça, teste, commite e siga. Pare só quando algo depender dele, por
  exemplo o teste em dois PCs, ou quando ele disser que vai usar o computador.
- **Prioridade: o multiplayer**, "funcional perfeitamente, sempre pensando na melhor experiência dos dois
  jogadores". Os detalhes pendentes da tradução esperam o online ficar pronto. O jogo já é usado traduzido.
- Gosta de README e documentação caprichados, com imagens. Os outros projetos dele no mesmo estilo:
  `alanaraujo-bit/tlou-coop` (co-op de The Last of Us) e `alanaraujo-bit/red-dead-revolver-ptbr` (tradução).

## 3. Regras invioláveis

1. **Nunca alterar a instalação original** `C:\Games\LEGO Star Wars` (D-002). Trabalhe só na cópia
   `C:\Games\LEGO Star Wars - work`. O `tools/install-mod.ps1` recusa a original.
2. **Nada do jogo no repositório**: executável, assets, dumps, pseudocódigo em massa, texto original em inglês.
   Só código próprio, notas e trechos mínimos de bytes para assinaturas AOB. O `.gitignore` bloqueia os tipos comuns.
3. **Sem Cheat Engine** (D-009). Runtime com scanner próprio (`tools/lswmem.py`), x32dbg e os scripts de `tools/`.
4. Endereços nas notas em **VA** (base fixa `0x400000`, sem ASLR). Todo achado leva um status:
   `CONFIRMADO-ESTÁTICO`, `CONFIRMADO-RUNTIME`, `HIPÓTESE` ou `REFUTADO`.
5. No código, o jogo é achado por **AOB** (`aob_unique` em `src/mod/game.c`). Assinatura que não bate desliga
   o recurso e registra no log. Nunca chute endereço de código.
6. Commits em português, prefixo da área (`gameplay:`, `rede:`, `traducao:`, `docs:`, `research:`, `netpeer:`…),
   terminando com `Co-Authored-By: <modelo> <noreply@anthropic.com>` quando for uma IA da Anthropic.
7. Não expor o e-mail pessoal do dono. Os commits usam o e-mail `noreply` do GitHub, e é assim que deve ficar.
8. A cada mudança relevante, atualize: `research/10-sincronizacao-etapa7.md` (achados), `docs/rede.md` (protocolo,
   comportamento, tabela de testes, limitações), `ROADMAP.md` (status da etapa) e, quando mudar o que o jogador vê,
   o `README.md`.

## 4. Onde está cada coisa no PC

| O quê | Onde |
|---|---|
| Repositório | `C:\Games\lego-star-wars-online` (remoto `origin` no GitHub, branch `main`) |
| Instalação original (**não tocar**) | `C:\Games\LEGO Star Wars` |
| Cópia de trabalho (onde o mod roda) | `C:\Games\LEGO Star Wars - work` (`LEGOStarWarsSaga.exe`, `dinput8.dll`, `lsw-online.ini`, `lsw-online.log`, pasta `ptbr\`) |
| Cópia montada pela tradução | `C:\Games\LEGO Star Wars - ptbr` (hardlinks; feita por `tools/install-ptbr.ps1`) |
| Extração local da tradução (fora do repo) | `C:\Games\_lsw_ptbr_work` |
| Compilador C | Zig 0.17.1: `C:\tools\zig\zig-x86_64-windows-0.17.1\zig.exe` (padrão do `src/build.ps1`) |
| REA + Ghidra | `. .\tools\rea-env.ps1` no PowerShell (versões em `docs/decisoes.md`, D-003) |
| Pseudocódigo do exe inteiro | Não fica no repo (17 MB, código do jogo). Para regerar, use Ghidra headless com `tools/ghidra/LswDump.java`, receita em `research/07-metodo-etapa2.md`. Ter esse `all.c` local e usar `grep`/`awk` nele é o jeito mais rápido de ler funções. |

Build-alvo: `LEGOStarWarsSaga.exe`, SHA-256 `239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113`
(PE32 i386, MSVC 8, sem ASLR nem DRM). O mod só liga com esse exe e só conecta jogadores com o mesmo hash.

Estado do `lsw-online.ini` da cópia de trabalho ao fim desta sessão: `mode=off`, `connect=` vazio,
`bind=0.0.0.0`, `windowed=1`, `[text] ptbr=1`. Para testar, troque `mode` e `connect`; depois devolva a `mode=off`.

## 5. Onde o projeto está

Roadmap de 8 etapas (`ROADMAP.md`): **1 a 6 prontas, 7 em andamento, 8 a fazer.**

| Etapa | Resultado |
|---|---|
| 1 Setup | backup verificado por hash, cópia de trabalho, build-alvo registrada |
| 2 Mapa estático | jogadores, input, câmera, troca, fase (`research/02`–`07`) |
| 3 Validação ao vivo | "parede invisível" = `FUN_00415770` (limite de tela), `research/08` |
| 4 PoC da câmera | câmera segue só o P1, sem limite de tela (2 patches em memória), `research/09` |
| 5 DLL | proxy `dinput8.dll` em C, overlay D3D9 (F9), ini, log (`src/README.md`) |
| 6 Rede | UDP próprio, sala por IP ou código, hash do exe, 30 Hz com interpolação, reconexão (`docs/rede.md`) |
| 7 Gameplay | **em andamento**, veja abaixo |
| 8 Teste real e pacote | a fazer: teste em 2 PCs, instalador, guia de uso |
| Tradução pt-BR | pronta e juntada ao `main` (D-013, `translation/README.md`) |

### O que a etapa 7 já tem (tudo testado contra o par simulado `tools/netpeer.py`)

- **Boneco pelo input** (D-014): o P2 local é o jogador remoto, movido pelo input dele (hook em `FUN_00416190`,
  `src/mod/puppet.c`), com correção de posição. Anda, pula, ataca, usa a Força e **pilota veículos** (pod, caça,
  speeder, snowspeeder: o mesmo `FUN_00416190`).
- **P2 automático**: entra quando a conexão abre e sai quando cai. O cliente **segue a fase do host**.
- **Canal confiável de eventos** (`net_event_send`): `EV_TEXT=1`, `EV_HP=2`, `EV_SWAP=3`, `EV_DMG=4`.
- **Personagem** (`src/mod/actor.c`): o P2 vira o mesmo personagem do remoto pela troca do próprio jogo. Se os dois
  têm o mesmo, **o cliente cede** (troca P1↔P2 mantendo lugar e vida).
- **Vida e morte**: cada PC manda na vida do próprio P1. O boneco é imune ao dano local. Golpes e morte do remoto
  chegam por `EV_HP` e são repetidos pela função de dano do jogo.
- **Troca entre os dois jogadores**: os dois apertam K um perto do outro (até 0,7 u, de frente) e cada PC troca
  P1↔P2 (`EV_SWAP`). No hub o K não troca entre humanos (modo de troca 3).
- **Golpes em inimigos**: quem bate manda. Cada golpe do P1 que tira vida vira `EV_DMG`, e o outro PC aplica no
  inimigo de mesmo `char_id` mais perto (até 3 u). Os golpes do boneco nos inimigos locais são ignorados.
- **Pausa junta**: bit `SNAP_PAUSED`. A pausa do outro abre o menu de pausa aqui e fecha junto.
- **Diagnóstico de eventos + menu online in-game + pacote para 2 PCs**: `net.c` registra no log e marca `SEM ACK` no overlay (`d3d9hook.c`) se um evento pendente passar de 5 s sem confirmação (`id`, `tipo`, `fila`, `rx_expect`, `sessao`), e agora suporta iniciar/parar a rede em runtime (`net_begin`). `d3d9hook.c` ganhou menu in-game (**F8**, abre sozinho quando `mode=off`) com `[1] Criar Sala (Host)` (copia código automaticamente), `[2] Entrar em Sala` (digita ou `Ctrl+V` + `Enter`) e `[3] Sair`. Criados `tools/pacote.ps1` (gera `build/lsw-online-0.4.0.zip` com `INSTALAR.bat` direto, sem perguntas de rede) e `docs/teste-dois-pcs.md`. Testado contra `netpeer.py` em `Negotiations_a` e via fluxo completo do menu (`Criar Sala`, `Sair`, `Entrar em Sala` com código `3Z000-027K1` conectando em `titles`).
- Últimos commits: `a36a500` troca entre jogadores · `aeb26b0` inimigos + pausa · `0d7f0bc` veículos ·
  `d895368` aviso de evento fora de ordem no netpeer · `b0b8cb7` README público.

## 6. Próximos passos (em ordem sugerida)

1. **Teste real em dois PCs (Etapa 8 — prioridade imediata)**: o dono já combinou com um amigo para testar.
   Usar `build/lsw-online-0.4.0.zip` (`tools/pacote.ps1`) no PC do amigo e `docs/teste-dois-pcs.md` como roteiro.
   Se algo falhar ou aparecer `SEM ACK`, coletar o `lsw-online.log` dos dois PCs.
2. **Contador de peças do P2**: o HUD do P2 mostra as peças que o boneco pegou no PC local. O certo é mostrar o
   total real do outro jogador, mandando o contador no snapshot. Endereço do contador ainda não achado: com o jogo
   aberto, o P1 pegou 10 peças em `Negotiations_a`. Dá para achar escaneando a memória pelo valor.
3. **Cutscenes**: pular junto e não dessincronizar o começo da fase. `puppet.c` já tem `s_cutscene` (AOB) para
   saber se há cutscene.
4. **Mundo controlado pelo host**: hoje cada PC roda a IA dos próprios inimigos (podem divergir), objetos, portas e
   peças. Só o dano em inimigos é sincronizado. Próximo nível: host manda posição e estado dos inimigos, cliente
   reconcilia.
5. Pendências da tradução (depois do online): conferir créditos, abertura de fase, dicas de carregamento,
   `Â/Ê/Ô/Õ`, texto cabendo nas caixas, texturas com texto.

## 7. Como testar (fluxo que funciona)

O jogo **não abre duas instâncias** no mesmo PC. Por isso o "outro jogador" é o **`tools/netpeer.py`**, um par
simulado que fala o protocolo, se move em círculo ou parado e gera eventos.

```bash
# Git Bash, na raiz do repositório
powershell -File src/build.ps1                        # compila build/dinput8.dll
# no ini da cópia de trabalho: mode=client, connect=127.0.0.1:7777, bind=127.0.0.1
python -u tools/netpeer.py host --fase 3 --parado --raio 1 --segundos 900 > peer.txt &   # par como host
bash tools/teste/abre-jogo.sh                         # reinstala a DLL, abre o jogo, New Game, espera o hub (~45 s)
# o cliente segue o host para a fase 3 (Negotiations_a) em ~25 s; o P2 entra sozinho
python tools/teste/party.py 0                         # grupo: personagem, vida, quem é humano
python tools/gamectl.py shot captura.png 800          # captura da janela do jogo
python tools/gamectl.py key k                         # tecla no jogo (WASD andar, H ação/ataque, U pulo, J Força, K troca, esc, enter)
```

- Para testar o jogo como **host**: ini `mode=host`, e `netpeer.py client 127.0.0.1:7777 ...`. Se o jogo ainda
  estiver aberto como host, a porta 7777 fica presa e o netpeer dá `WinError 10048`.
- Opções úteis do netpeer (lista no topo do arquivo): `--fase N`, `--parado`, `--raio`, `--personagem 104,1`,
  `--troca-a-cada`, `--vida 4 --golpe-a-cada 3`, `--pede-troca-a-cada 3`, `--golpe-inimigo 67,5.4,0,0.4 --golpe-apos 75`,
  `--pausa-a-cada 90 --pausa-dura 6`. Sem `--personagem`, ele anuncia o personagem do P1 do jogo ao entrar na fase
  e o mantém.
- Índices de fase (`levels.txt`, lido da memória em `[0x951B98]`, 0x130 bytes por entrada, nome no início):
  3 `Negotiations_a`, 30 `PodRace_A`, 62 `pursuit_a`, 110 `Dogfight_A`, 213 `HothBattle_A`. A lista completa
  sai lendo a tabela com `tools/lswmem.py`.
- Scripts de apoio em `tools/teste/`: `chars.py` (todos os personagens da fase), `party.py`, `track.py`
  (P1/P2 e controle do P2), `tagprobe.py` (pedido de troca), `tp.py` (teleporta o P1), `faceyaw.py` (vira o P1),
  `exitwatch.py` (código de saída do jogo).
- Log do mod: `C:\Games\LEGO Star Wars - work\lsw-online.log`. Overlay: F9 mostra ou esconde. As linhas dizem rede,
  personagem, vida, golpes, eventos `tx/rx (+pendentes)` e avisos.
- Ao terminar: feche o jogo e o netpeer e devolva o ini a `mode=off`, `connect=` e `bind=0.0.0.0`.

Pegadinhas já vistas:

- Trocar para janela pelo truque de minimizar às vezes fecha o jogo (código 0). Use `[window] windowed=1`, que já
  está no ini.
- O P2 às vezes precisa de ~3 tentativas de entrada no início da fase (a nova tentativa sai a cada 1 s).
- No hub o K não troca entre humanos. Teste trocas em `Negotiations_a`, com o boneco a menos de 0,7 u e o P1
  virado para ele.
- Golpe repetido com flags inventadas não faz efeito. Use as flags reais do golpe (`0x90C`, `0x88C`). O mod tenta
  de novo com `flags = 0`.
- Uma pausa aberta pelo mod não vai na rede (senão as duas pausas se realimentam).

## 8. Mapa rápido de endereços (VA, detalhes em `research/`)

| Endereço | O quê |
|---|---|
| `[0x93D830]` / `[0x93D834]` / `[0x93D838]` | P1, P2, número de jogadores |
| `[0x93D810 + i*4]` (8) | slots do grupo |
| `[0x93D520]` / `[0x93D524]` | contagem e base de **todos** os personagens da fase (passo `0x10D8`; inimigos incluídos) |
| GameObj `+0x5C` pos, `+0x5A`/`+0x27A` yaw, `+0x1FC` flags (`0x80` humano, `0x1000` ativo/vivo), `+0x280` slot, `+0xCA4` bloco de controle, `+0x1064` char_id (s16), `+0x107E` vida máx., `+0x107F` vida (s8), `+0x1010` invencibilidade (float) | campos do personagem |
| `FUN_00416190` | input → movimento (hook do boneco; vale para veículos) |
| `FUN_00438230(atk, vítima, dano, flags, p5)` | dano de personagem (desviado em `actor.c`) |
| `[0x87A7E8]`/`EC`/`F0`/`F4` | pedido de troca A, B, prazo, aceito; `FUN_004876a0` faz a troca |
| `[0x7FA564]` | modo da troca (3 no hub, 1 em `Negotiations_a`) |
| `[0x93B348]` | menu de pausa aberto; `FUN_0055c120(slot)` abre, `FUN_0055c560(som)` fecha |
| `[0x802C54]+0x128` | entrada de `levels.txt` da fase atual (`+0x62` índice) |
| `FUN_00415770` | limite de tela ("parede invisível"), desligado pelo PoC |
| `FUN_004FA3F0`, `FUN_004FD5D0` | abertura e carga de arquivo (ganchos da tradução, `text.c`) |

## 9. Mapa do código

| Arquivo | Papel |
|---|---|
| `src/mod/main.c` | entrada da DLL, encaminha o dinput8 real, inicia módulos |
| `src/mod/game.c` | identificação da build, AOB, PoC da câmera, leitura de jogadores e fase |
| `src/mod/net.c` | UDP: handshake, snapshots, eventos confiáveis, reconexão |
| `src/mod/sync.c` | ponte jogo ↔ rede a cada quadro (`sync_frame`): snapshot local, P2 boneco, pausa, avisos, seguir o host |
| `src/mod/puppet.c` | captura do input do P1 e injeção no P2, entrada/saída automática do P2 |
| `src/mod/actor.c` | personagem, vida, troca entre jogadores, dano em inimigos, pausa |
| `src/mod/text.c` | tradução por sobreposição de arquivos e troca de strings do exe |
| `src/mod/d3d9hook.c` | overlay de depuração e teclas (F9, F10) |
| `src/mod/mod.h` | tipos (`NetSnap` de 60 bytes, `NetDmg`, enums de evento), protótipos, `MOD_VERSION` "0.4.0" |
| `tools/netpeer.py` | par simulado do protocolo (o "outro jogador" nos testes) |
| `tools/gamectl.py`, `tools/lswmem.py` | teclado e captura do jogo, leitura de memória |

Decisões e motivos: `docs/decisoes.md` (D-001 a D-014). Protocolo completo: `docs/rede.md`.

## 10. Como começar uma sessão nova

1. Leia este arquivo, depois `ROADMAP.md`, `docs/rede.md` e `research/10-sincronizacao-etapa7.md`.
2. `git log --oneline | head -20` e `git status`: veja se há algo não commitado.
3. Escolha o próximo item da seção 6, implemente, teste pelo fluxo da seção 7, documente (regra 8), commite e
   envie (`git push`).
4. Ao fim, atualize **este arquivo** (seções 5 e 6 e a data no topo), para a próxima sessão também começar daqui.
