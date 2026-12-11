<p align="center">
  <img src="docs/img/capa.jpg" alt="LEGO Star Wars Online: sabre de luz contra dróides, batalha espacial e Hoth, com o jogador remoto conectado pela rede" width="100%">
</p>

<p align="center">
  <a href="#-3-próximos-passos"><img alt="status" src="https://img.shields.io/badge/status-experimental%20v0.4-orange?style=for-the-badge"></a>
  <img alt="jogo" src="https://img.shields.io/badge/The%20Complete%20Saga-GOG%20(PC)-ffd640?style=for-the-badge">
  <img alt="plataforma" src="https://img.shields.io/badge/Windows-x86-0078d4?style=for-the-badge&logo=windows">
  <a href="translation/README.md"><img alt="tradução" src="https://img.shields.io/badge/tradu%C3%A7%C3%A3o-pt--BR%20completa-2e7d32?style=for-the-badge"></a>
  <a href="CONTRIBUTING.md"><img alt="contribua" src="https://img.shields.io/badge/PRs-bem--vindos-6fbf73?style=for-the-badge"></a>
</p>

<p align="center">
  <b>LEGO Star Wars: The Complete Saga</b> jogado a dois pela internet, <b>cada um no seu PC</b>,<br>
  em tela cheia, com <b>a própria câmera</b> seguindo <b>o próprio personagem</b>. E todo em português do Brasil.
</p>

<p align="center">
  <a href="#-1-de-onde-saímos">De onde saímos</a> ·
  <a href="#-2-onde-estamos--v04">Onde estamos</a> ·
  <a href="#-3-próximos-passos">Próximos passos</a> ·
  <a href="#-como-ajudar">Como ajudar</a> ·
  <a href="#-como-funciona">Como funciona</a> ·
  <a href="#-in-english">English</a>
</p>

---

O co-op de *LEGO Star Wars* é um dos melhores que já existiram, mas só funciona com os dois no mesmo sofá,
dividindo a mesma tela. Este projeto é uma tentativa aberta de levar esse co-op para a internet **sem
streaming de tela**: uma DLL roda dentro da cópia do jogo de cada um e sincroniza o que importa pela rede.
Tudo foi descoberto por engenharia reversa do executável. O jogo não tem nenhum código de rede.

<p align="center">
  <img src="docs/img/jornada.jpg" alt="A jornada do projeto: etapas 1 a 6 prontas, etapa 7 (gameplay sincronizado) em andamento, etapa 8 (teste a dois e instalador) a seguir" width="100%">
</p>

## 🪐 1. De onde saímos

<table>
<tr>
<td width="50%"><img src="docs/img/antes-cantina.jpg" alt="Jogo original: os dois jogadores presos na mesma tela, na cantina"></td>
<td width="50%"><img src="docs/img/camera-original.jpg" alt="Câmera original do jogo tentando enquadrar os dois jogadores"></td>
</tr>
<tr>
<td><sub><b>O jogo original.</b> Dois jogadores, um PC, uma tela. O segundo entra com F2 no mesmo teclado ou controle.</sub></td>
<td><sub><b>Uma câmera para os dois.</b> O jogo tenta manter os dois no quadro e prende quem se afasta numa "parede invisível".</sub></td>
</tr>
</table>

No começo não havia nada em que se apoiar: nenhum código de rede, nenhum SDK de mods, nenhuma documentação
dos formatos internos. Só um executável de 2007 de 32 bits. As perguntas eram:

- Onde ficam os jogadores, a vida, o personagem, o input?
- A câmera dá conta de seguir **um só** jogador com o outro longe, do outro lado da fase?
- Se o jogo foi feito para uma tela, existe jeito de cada PC ter a sua?

A etapa 4 respondeu à última. Era o marco de validação do projeto: se falhasse, o projeto parava.

<table>
<tr>
<td width="50%"><img src="docs/img/camera-propria.jpg" alt="Câmera seguindo só o jogador local, com o outro longe"></td>
<td width="50%"><img src="docs/img/boneco-rede.jpg" alt="Primeiro boneco do jogador remoto andando pela cantina"></td>
</tr>
<tr>
<td><sub><b>Etapa 4: a câmera é sua.</b> Dois patches reversíveis em memória: a câmera segue só o jogador local e a "parede invisível" some.</sub></td>
<td><sub><b>Etapa 6: o outro jogador chega pela rede.</b> O P2 de cada PC vira o "boneco" do jogador remoto.</sub></td>
</tr>
</table>

## 🎮 2. Onde estamos — v0.4

**Cada um controla o próprio personagem no próprio PC. O outro jogador aparece no seu jogo e faz o que
faz no dele: anda, pula, luta, usa a Força, pilota.**

<table>
<tr>
<td width="50%"><img src="docs/img/sabre-droides.jpg" alt="Obi-Wan destruindo dróides com o sabre enquanto o jogador remoto está conectado"></td>
<td width="50%"><img src="docs/img/pausa-sincronizada.jpg" alt="Menu de pausa aberto nos dois PCs, com o aviso 'o outro jogador pausou o jogo'"></td>
</tr>
<tr>
<td><sub><b>Combate.</b> Cada golpe num inimigo vale nos dois PCs. Quem bate decide.</sub></td>
<td><sub><b>Pausa junta.</b> Se um pausa, o jogo do outro pausa também, com aviso. Quando um volta, o outro volta.</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/img/veiculo-caca.jpg" alt="Batalha espacial sobre Coruscant com os dois caças"></td>
<td width="50%"><img src="docs/img/veiculo-hoth.jpg" alt="Batalha de Hoth com os dois snowspeeders"></td>
</tr>
<tr>
<td><sub><b>Naves.</b> Na batalha sobre Coruscant, cada um pilota o próprio caça.</sub></td>
<td><sub><b>Hoth.</b> Snowspeeders, pods, speeders e caças: o veículo do outro obedece ao controle dele.</sub></td>
</tr>
</table>

> O texto no canto das capturas é o **overlay de depuração** do mod (F9 esconde): posição dos dois
> jogadores, estado da rede, atraso e o que está sendo sincronizado.

### O que já funciona

| | |
|---|---|
| 🎥 **Câmera própria** | Cada PC segue só o seu jogador, em tela cheia. Sem "parede invisível" puxando um para perto do outro. |
| 🕹️ **Jogador remoto natural** | O outro jogador é um P2 movido pelo **input** dele, então anda, pula, ataca e usa a Força com as animações do jogo. Uma correção de posição suave mantém os dois PCs juntos. |
| 🔌 **Entrar sem mexer em nada** | O P2 entra sozinho quando a conexão abre e sai quando ela cai. O cliente segue o host de fase em fase. |
| 🧑‍🤝‍🧑 **Personagens** | O seu boneco no PC do outro é o mesmo personagem que você está usando. Se os dois começam com o mesmo, o cliente troca sozinho. A troca de personagem (K) aparece nos dois PCs. |
| 🔁 **Troca entre os dois** | Como no sofá: os dois apertam K um perto do outro e trocam de corpo, cada um levando a própria vida. |
| ❤️ **Vida e morte** | Cada um manda na própria vida. Golpes, piscadas, morte e renascimento aparecem no boneco do outro PC. |
| ⚔️ **Inimigos** | Quem acerta decide: cada golpe num inimigo vale também no PC do outro. |
| ⏸️ **Pausa** | A pausa de um pausa os dois. |
| 🚀 **Veículos** | Pod, caça, speeder e snowspeeder já recebem o controle do jogador remoto. |
| 📡 **Rede leve** | UDP próprio: snapshots de 60 bytes a 30 Hz com interpolação, canal confiável para eventos, reconexão, handshake pelo hash do executável. Sala por IP ou por **código de sala** fácil de ditar (`60N00-0A7K1`). |
| 🇧🇷 **Tudo em português** | Tradução completa: 1.458 textos do jogo, créditos, mensagens do sistema, menus do executável e uma fonte com `ã õ â ê ô ç`. |

### 🇧🇷 O jogo em português

<table>
<tr>
<td width="50%"><img src="docs/img/traducao-abertura.jpg" alt="Letreiro de abertura em português: Episódio I, A Ameaça Fantasma, Capítulo 1, Negociações"></td>
<td width="50%"><img src="docs/img/traducao-pausa.jpg" alt="Menu de pausa traduzido: Continuar, Opções, Ajuste de controles"></td>
</tr>
</table>

A tradução vai pela mesma DLL. Ela troca os arquivos de texto e a fonte na hora em que o jogo os abre,
**sem alterar nenhum arquivo do jogo**. Para voltar ao inglês, basta pôr `ptbr=0` no `.ini`. Como foi feita, o
glossário e o guia de estilo estão em [translation/](translation/README.md).

<details>
<summary><b>Como chegamos aqui (marcos)</b></summary>

1. **Setup.** Backup verificado por hash, cópia de trabalho e a build-alvo registrada (GOG, SHA-256 abaixo).
2. **Mapa do executável.** Com [REA](https://github.com/morluto/rea) e Ghidra: jogadores, input, câmera, troca de personagem e carregamento de fase, cada achado com endereço, referências e pseudocódigo ([research/](research/README.md)).
3. **Validação ao vivo.** Achamos a "parede invisível": um limite de tela de 85 % do quadro (`FUN_00415770`), provado desligando na memória.
4. **PoC da câmera.** A câmera segue só o jogador local, com o outro a mais de 12 unidades. O projeto passou no marco de validação.
5. **DLL do mod.** Proxy `dinput8.dll` em C puro, compilado com `zig cc`, com overlay no Direct3D 9, `.ini` e log.
6. **Rede.** Protocolo UDP próprio, testado com perda, jitter, sala cheia, hash errado e reconexão.
7. **Gameplay (em andamento).** Boneco pelo input remoto, entrada automática do P2, cliente seguindo a fase do host, personagem, vida e morte, troca entre os dois, golpes em inimigos, pausa e veículos.
8. **Tradução pt-BR**, em paralelo: extração do `GAME.DAT` com leitor próprio, tradução revisada e entrega pela DLL.

A história técnica completa está nas notas de [research/](research/README.md) e em [docs/decisoes.md](docs/decisoes.md).
</details>

## 🧭 3. Próximos passos

| Área | Status | O que falta |
|---|---|---|
| Câmera própria | ✅ Pronto | — |
| Rede, sala, reconexão | ✅ Pronto | — |
| Movimento, ações e Força do jogador remoto | ✅ Pronto | Conferir em todas as fases |
| Personagem, troca, vida e morte | ✅ Pronto | — |
| Golpes em inimigos | 🟡 v1 | Cada PC ainda roda a própria IA, então os inimigos podem andar diferente nos dois PCs. Falta o host mandar no mundo: inimigos, objetos quebrados, portas e peças. |
| Pausa | ✅ Pronto | — |
| Veículos | ✅ Pronto | Conferir as fases de veículo uma a uma |
| Cutscenes | 🔴 A fazer | Pular junto e começar a fase no mesmo ponto |
| Contador de peças do outro jogador | 🔴 A fazer | Mostrar o total real dele no HUD |
| **Teste com dois PCs de verdade** | 🔴 **O mais importante** | Até agora tudo foi testado num PC só, contra um par simulado (`tools/netpeer.py`), porque o jogo não abre duas vezes no mesmo PC. |
| Instalador e pacote para jogar | 🔴 A fazer (etapa 8) | Hoje é preciso compilar e configurar à mão |
| Tradução: texturas com texto e conferência fina | 🟡 Parcial | Créditos, dicas de carregamento e telas com texto desenhado |

Detalhes e critérios de cada etapa estão em [ROADMAP.md](ROADMAP.md).

## 🌌 4. O objetivo

<p align="center">
  <img src="docs/img/objetivo.jpg" alt="Qui-Gon e Obi-Wan na abertura do Episódio I" width="80%">
</p>

A saga inteira, dos seis episódios, de Naboo a Endor, com um amigo em outro lugar. Cada um com a sua tela e
a sua câmera, os dois no mesmo mundo. Um co-op que pareça ter vindo com o jogo, e em português.

---

## 🙌 Como ajudar

Toda ajuda conta, e nem toda precisa de programação:

| Você tem... | Pode ajudar com |
|---|---|
| 🖥️🖥️ **Dois PCs e um amigo** | O teste que mais falta: jogar uma fase a dois de verdade e [abrir uma issue](../../issues/new) com o que deu errado (de preferência com o `lsw-online.log` dos dois). |
| 🔧 **Engenharia reversa** | Mundo controlado pelo host (inimigos, objetos, portas, peças), cutscenes e contador de peças. As notas de [research/](research/README.md) mostram onde cada coisa já foi achada. |
| 💻 **C / Win32** | Instalador, interface de conexão dentro do jogo, robustez da rede. |
| 🎮 **A versão Steam** | O mod hoje só reconhece o executável da GOG. Ajude a mapear as diferenças da versão Steam. |
| ✍️ **Português** | Jogue com a tradução e aponte texto estranho, cortado ou em inglês. |

Leia o [guia de contribuição](CONTRIBUTING.md). Se o projeto te deu nostalgia, **deixe uma ⭐** para mais gente encontrar.

## 🧪 Quero testar

Ainda **não há pacote pronto**. Isso é a etapa 8. Quem quiser testar agora precisa compilar:

1. Tenha o jogo **GOG** com este executável (o mod recusa outros):
   ```
   LEGOStarWarsSaga.exe  SHA-256 239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113
   ```
   Confira com `.\tools\verify-build.ps1 -GameDir "C:\caminho\do\jogo"`. **Use uma cópia da pasta do jogo**, não a original.
2. Instale o [Zig](https://ziglang.org/) 0.17 (usado como compilador C) e compile e instale:
   ```powershell
   powershell -File src\build.ps1 -Zig "C:\caminho\do\zig.exe"
   powershell -File tools\install-mod.ps1 -GameDir "C:\caminho\da\copia"
   ```
3. No `lsw-online.ini` ao lado do jogo, um põe `mode=host` e o outro `mode=client` com `connect=` igual ao IP
   ou ao código de sala do host. Para jogar pela internet, o mais fácil é uma VPN de jogos (Tailscale,
   ZeroTier, Radmin). O passo a passo está em [docs/rede.md](docs/rede.md#como-jogar-a-dois).
4. (Opcional) Para jogar em português, gere a pasta `ptbr\` seguindo [translation/README.md](translation/README.md).

## ⚙️ Como funciona

```mermaid
flowchart LR
  subgraph A[PC 1 · host]
    JA[Jogo + dinput8.dll do mod] --> SA[Seu jogador: posição, input, vida]
    RA[Jogador remoto] --> PA[P2 local movido<br/>pelo input dele]
  end
  subgraph B[PC 2 · cliente]
    JB[Jogo + dinput8.dll do mod] --> SB[Seu jogador: posição, input, vida]
    RB[Jogador remoto] --> PB[P2 local movido<br/>pelo input dele]
  end
  SA -- "snapshot UDP 30 Hz + eventos confiáveis (golpes, troca, vida)" --> RB
  SB -- "snapshot UDP 30 Hz + eventos confiáveis" --> RA
```

- **DLL 32 bits em C**, carregada pelo próprio jogo como proxy de `dinput8.dll`. Nada é instalado no
  sistema e nenhum arquivo do jogo é alterado.
- O código do jogo é achado por **assinatura de bytes (AOB)**. O mod só liga com o executável identificado e só
  conecta jogadores com o **mesmo hash**.
- O jogador remoto é o **P2 do próprio jogo**: o mod injeta nele o input que chega pela rede, no mesmo ponto
  em que o jogo lê o controle. Por isso ele se comporta como um jogador de verdade, e não como um fantasma
  teleportando.
- Golpes, trocas de personagem, vida e mudanças de fase viajam num **canal confiável** com confirmação.

Protocolo: [docs/rede.md](docs/rede.md). Código: [src/README.md](src/README.md). Decisões e motivos: [docs/decisoes.md](docs/decisoes.md).

```
src/          código do mod (DLL proxy dinput8: câmera, rede, boneco, tradução, overlay)
tools/        apoio: build, instalador, par de rede simulado (netpeer.py), leitura de memória, tradução
translation/  texto pt-BR por ID, glossário e guia de estilo (sem nenhum texto original do jogo)
research/     engenharia reversa: cada achado com endereço, referências e status (fato × hipótese)
docs/         rede, decisões técnicas, build-alvo e imagens
```

## ⚖️ Aviso legal

Projeto de fã, sem fins lucrativos e **sem vínculo nem aprovação** da LEGO Group, Lucasfilm, Disney, TT Games
ou Warner Bros. Games. *LEGO* e *Star Wars* são marcas de seus donos. As capturas mostram o jogo rodando com este
mod e servem para documentar o projeto. Este repositório **não contém executável, asset nem texto original do jogo**: cada
jogador usa a própria cópia legítima. Mods podem derrubar o jogo ou estragar saves: faça backup e use por sua conta.

Código sob [MIT](LICENSE). Textos da tradução sob [CC BY-SA 4.0](LICENSE-TRADUCAO.md).

## 🌎 In English

**LEGO Star Wars Online** is an open-source mod that brings *LEGO Star Wars: The Complete Saga* (PC, GOG build) co-op to
the internet. Each player runs their own copy, full screen, with **their own camera** following **their own character**.
There is no screen streaming: a small `dinput8.dll` proxy written in C runs inside each game and syncs the state over UDP.
The remote player is the game's own P2, driven by the remote player's **input**, so they run, jump, fight, use the Force and
pilot vehicles with the game's own animations. Working today: own camera, network with room codes and reconnection,
character mirroring and tag swaps, health and death, hits on enemies, shared pause and vehicles. The mod also ships a
complete Brazilian Portuguese translation. **Help wanted:** a real two-PC playtest (so far everything was tested against a
simulated peer), host-authoritative world sync, cutscenes and Steam build support. The docs are in Portuguese, but issues
and PRs in English are welcome.

---

<p align="center">Feito com muita engenharia reversa e muito amor por esse jogo, por <a href="https://github.com/alanaraujo-bit">@alanaraujo-bit</a> e contribuidores, com uma mãozinha de IA (Claude).</p>
