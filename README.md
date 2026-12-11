# LEGO Star Wars Online

Mod de multiplayer online para **LEGO Star Wars: The Complete Saga (PC)**: dois jogadores, cada um no seu
PC, jogando a campanha juntos, cada um em tela cheia com a **própria câmera** seguindo o **próprio
personagem**. Sem streaming de tela: uma DLL nossa roda dentro de cada cópia do jogo e sincroniza o estado
pela rede, com o PC do host autoritativo sobre o mundo.

> Este repositório contém só código próprio, documentação e notas de pesquisa. **Nenhum executável, asset
> ou arquivo do jogo** é versionado — cada jogador usa a própria cópia.

## Status

| Etapa | Status |
|---|---|
| 1. Setup | ✅ concluída — ferramentas validadas, backup verificado, build-alvo registrada. Runtime sem Cheat Engine: x32dbg + scanner próprio (D-009) |
| 2. Mapeamento estático (REA + Ghidra) | ✅ concluída — jogadores, input, câmera, troca de personagem e fase mapeados em `research/02`–`07`; restrição de distância não localizada no estático |
| 3. Validação em runtime | ✅ concluída — "parede invisível" achada: `FUN_00415770`, limite de tela (85 % do quadro) com os dois humanos; fase, reinício e AOBs validados (`research/08-runtime-etapa3.md`) |
| 4. PoC da câmera (marco de validação) | ✅ passou — câmera segue só o jogador local e sem a "parede invisível", com o outro a 12+ unidades; patch reversível em memória (`tools/poc_camera.py`, `research/09-poc-camera.md`) |
| 5. DLL do mod | ✅ concluída — proxy `dinput8.dll` (C, `zig cc`), overlay de debug no D3D9, `lsw-online.ini`, log, PoC da câmera no F10 (`src/README.md`) |
| 6. Rede | ✅ concluída — UDP próprio (D-006): sala por IP ou código, handshake por hash do exe, snapshots 30 Hz com interpolação, reconexão; o P2 local vira o boneco do remoto. Testado contra `tools/netpeer.py` nos dois papéis; jogo × jogo pendente (precisa de 2 PCs) — [docs/rede.md](docs/rede.md) |
| 7. Sincronização de gameplay | ⏳ próxima |
| 8. Teste real e pacote | — |

Detalhes e critérios de pronto em [ROADMAP.md](ROADMAP.md).

## Build-alvo

Versão **GOG** de The Complete Saga, `LEGOStarWarsSaga.exe`:

```
SHA-256 239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113
```

PE32 i386, MSVC 8.0, base fixa `0x400000`, sem ASLR, sem DRM ([research/00-executavel.md](research/00-executavel.md)).
O mod só conecta jogadores com este mesmo hash. Para conferir a sua cópia:

```powershell
.\tools\verify-build.ps1 -GameDir "C:\Games\LEGO Star Wars"          # só o exe
.\tools\verify-build.ps1 -GameDir "C:\Games\LEGO Star Wars" -Full    # todos os 349 arquivos
```

## Arquitetura pretendida

- **DLL 32 bits** em C (`zig cc`, D-007) carregada no processo do jogo como proxy `dinput8.dll` (D-005).
- **Host autoritativo**: inimigos, objetos quebráveis, portas e puzzles são decididos pelo host; o cliente
  renderiza e envia input/estado.
- **UDP** com snapshots de 30 Hz e interpolação do personagem remoto (protocolo próprio, D-006,
  [docs/rede.md](docs/rede.md)); o jogador remoto é um P2 local movido pelo input dele, com correção de
  posição; eventos de gameplay vão por um canal confiável e são confirmados pelo host (etapa 7).
- Código localizado por **assinatura AOB**; dados globais por endereço fixo só depois de identificar a build (D-012);
  **handshake por hash do exe**.

## Tradução pt-BR

O jogo inteiro em português do Brasil (textos, mensagens de sistema, créditos, menus fixos do exe e uma
fonte com ã/õ/â/ê/ô/ç), entregue pela mesma DLL por sobreposição de arquivos, sem alterar nada do jogo
(D-013). Os arquivos traduzidos são gerados localmente a partir da cópia do jogo e ficam em
`<pasta do jogo>\ptbr\`. Processo, glossário e o que falta conferir: [translation/README.md](translation/README.md).

## Estrutura

```
src/        código do mod: DLL proxy dinput8 com overlay, config e rede (src/README.md)
tools/      scripts de apoio (build, PE, REA, dump do Ghidra; runtime: lswmem.py, hwbp.py, gamectl.py, poc_camera.py;
            mod: install-mod.ps1, peexports.py; rede: netpeer.py)
docs/       decisões técnicas, build-alvo, guias
research/   engenharia reversa: cada achado com RVA, xrefs, pseudocódigo e status (fato x hipótese)
```

## Ambiente de pesquisa

| Ferramenta | Versão |
|---|---|
| REA (`rea-agents`) | 7.1.0, provider Ghidra |
| Ghidra | 12.2 |
| JDK | Temurin 25.0.5.1 |
| x64dbg | snapshot 2026-05-27 (x32dbg) |
| Node.js | 26.14.0 |

Versões, hashes e motivos em [docs/decisoes.md](docs/decisoes.md). Para usar o REA no terminal:
`. .\tools\rea-env.ps1`.
