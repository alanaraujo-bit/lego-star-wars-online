# Decisões técnicas

Formato: cada decisão tem ID, data, status (`ADOTADA`, `PROPOSTA`, `PENDENTE`, `SUBSTITUÍDA`) e justificativa.

---

## D-001 — Build-alvo oficial · ADOTADA · 2026-12-11

`LEGOStarWarsSaga.exe` da versão GOG (gameId 1731318270, buildId 50738496078485180), SHA-256
`239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113`. O manifesto de todos os 349 arquivos
da instalação está em `docs/build-alvo/manifest-sha256.tsv` (só tamanhos e hashes, nenhum conteúdo).
O handshake de rede (etapa 6) vai recusar pares cujo exe tenha outro hash. `tools/verify-build.ps1`
permite ao segundo jogador conferir a própria cópia.

## D-002 — Instalação original intocada; trabalho numa cópia · ADOTADA · 2026-12-11

| Pasta | Papel |
|---|---|
| `C:\Games\LEGO Star Wars` | Original. **Nunca modificada.** |
| `C:\Games\_lsw_backup\LEGO Star Wars - original` | Backup íntegro (robocopy, conferido por SHA-256). |
| `C:\Games\LEGO Star Wars - work` | Cópia de trabalho: onde entram patches, DLL do mod e testes. |
| `C:\Games\_lsw_backup\manifest-sha256.tsv` | Manifesto gerado a partir do original. |

As três pastas foram comparadas arquivo a arquivo (`tools/hashtree.py`): 349 arquivos, 0 diferenças.
Restaurar a cópia de trabalho = apagar e recopiar do backup.

## D-003 — Versões das ferramentas · ADOTADA · 2026-12-11

Todas de fonte oficial, com hash conferido quando o fornecedor publica um.

| Ferramenta | Versão | Origem | Local | Verificação |
|---|---|---|---|---|
| Node.js | 26.14.0 (já instalado) | nodejs.org | `C:\Program Files\nodejs` | ≥ 26.12.1, exigido pelo REA |
| REA | `rea-agents` 7.1.0 | npm (`npm i -g rea-agents@7.1.0`) | `C:\AI\tools\npm` | `rea doctor` healthy |
| Ghidra | 12.2 PUBLIC (20261016) | github.com/NationalSecurityAgency/ghidra | `C:\tools\ghidra_12.2_PUBLIC` | SHA-256 = release notes (abaixo) |
| JDK | Temurin 25.0.5.1+2 (x64, full JDK) | Adoptium (github.com/adoptium) | `C:\tools\jdk-25.0.5.1+2` | SHA-256 = API Adoptium (abaixo) |
| x64dbg | snapshot 2026-05-27 | github.com/x64dbg/x64dbg | `C:\tools\x64dbg\release` (`x32\x32dbg.exe`) | SHA-256 = digest do release (abaixo) |
| Python | 3.13 (já instalado) | python.org | — | usado só em `tools/` |
| Cheat Engine | — (não usado) | — | — | substituído por x32dbg + scanner próprio, ver D-009 |

SHA-256 dos arquivos baixados (conferidos com o publicado pelo fornecedor):

```
2c2cd776db3c1f6a097ba418922378ac3649cadd5e844a6f5f088ae628a7be67  ghidra_12.2_PUBLIC_20261016.zip
849d380ab0a64d9098e7d3a2de28beb73841c3b255c8284f019ccd8748c5eb5b  OpenJDK25U-jdk_x64_windows_hotspot_25.0.5.1_2.zip
d41966dfc5b435a372798245300ca0ab7bb8e48bdbf48512c6fb20fcca427697  snapshot_2026-05-27_12-11.zip (x64dbg)
```

Ghidra 12.2 exige JDK ≥ 25 (`application.java.min=25`); o REA 7.1 só aceita Ghidra ≥ 12.2. Por isso o JDK
17 que já existia na máquina não servia.

## D-004 — JAVA_HOME restrito ao REA · ADOTADA · 2026-12-11

A máquina tem `JAVA_HOME` de sistema apontando para o Microsoft JDK 17, possivelmente usado por outros
projetos. Em vez de trocá-lo globalmente:

- `GHIDRA_INSTALL_DIR` e `REA_ANALYSIS_PROVIDER=ghidra` foram definidos como variáveis **de usuário**
  (novas, não afetam nada além do REA);
- `JAVA_HOME` = JDK 25 fica no `env` do registro MCP do REA (`~/.claude.json`) e em `tools/rea-env.ps1`
  para uso no terminal.

Reversível: remover as duas variáveis de usuário e a entrada `rea` do `~/.claude.json` (há backup).

## D-005 — Método de injeção da DLL · PROPOSTA (decidir na etapa 5)

O exe importa `DINPUT8.dll` (`DirectInput8Create`) e o Windows procura DLLs primeiro na pasta do
executável. Proposta: **proxy `dinput8.dll`** na pasta do jogo, que carrega a DLL real do System32 (SysWOW64,
já que o processo é 32 bits) e encaminha `DirectInput8Create`, e então inicializa o mod.

- Prós: sem injetor separado nem `CreateRemoteThread`; o mod sobe antes do loop do jogo; desinstalar =
  apagar o arquivo; nenhum byte do exe é alterado.
- Contras: conflita com outros mods que usem o mesmo proxy (não é o caso aqui).
- Alternativa: injetor (launcher) com `CreateProcess` suspenso + `LoadLibrary`. Fica como plano B.

## D-006 — Biblioteca de rede · PROPOSTA (decidir na etapa 6)

Inclinação: **ENet**.

- O processo é **x86 sem LargeAddressAware** (limite de 2 GB): ENet é C puro, ~poucos milhares de linhas,
  compila para 32 bits com CMake sem dependências.
- Oferece exatamente o que o projeto precisa: canais confiáveis (eventos confirmados pelo host) e não
  confiáveis/sequenciados (snapshots de posição a 20–30 Hz) sobre UDP, além de detecção de desconexão
  para reconexão.
- GameNetworkingSockets traz criptografia, P2P/ICE e roteamento, mas puxa protobuf e OpenSSL/libsodium,
  tem build 32 bits pouco exercitado e é bem mais pesado na memória. O NAT traversal dele seria a principal
  vantagem; com ENet usaremos encaminhamento de porta/VPN de LAN (ex.: Tailscale/ZeroTier) ou um relay
  simples para o "código de sala".

Decisão final na etapa 6, depois de medir o tamanho da DLL e definir o modelo de sala.

## D-007 — Toolchain 32 bits · ADOTADA · 2026-12-11

Tudo que roda dentro do processo do jogo (DLL do mod, MinHook, ENet) é compilado para **Win32 (x86)** com
MSVC. Ainda não há compilador C++ nem CMake instalados na máquina; serão instalados (Visual Studio Build
Tools, workload C++, componente x86) no início da etapa 5.

## D-008 — Análise estática via REA no Windows, não WSL2 · ADOTADA · 2026-12-11

O REA 7.1.0 admite o PE x86 do jogo com Ghidra no Windows (`research/01-ferramentas-rea.md`). Plano B
(Ghidra headless direto ou REA no WSL2) não é necessário. Limitação aceita: o Ghidra via REA no Windows é
somente leitura; anotações vão para `research/`.

## D-009 — Sem Cheat Engine: x32dbg + scanner de memória próprio · ADOTADA · 2026-12-11

O instalador Windows oficial do Cheat Engine 7.7 (cheatengine.org) é um stub que, segundo o próprio site,
inclui "recomendações de software extra" de terceiros; o instalador limpo é distribuído só via Patreon. O
repositório no GitHub não publica binários. Por isso não foi instalado de forma automática.

**Decisão final (usuário, 2026-12-11): seguir sem Cheat Engine.** A validação em runtime (etapa 3) usa:

- **x32dbg** (`C:\tools\x64dbg\release\x32\x32dbg.exe`) para breakpoints de hardware/memória, rastrear quem
  escreve em posição/vida/câmera e confirmar xrefs encontrados no Ghidra;
- um **scanner de memória próprio** em `tools/` (Python + `ReadProcessMemory`/`VirtualQueryEx` via `ctypes`):
  busca por valor exato/float com tolerância, refinamento por "mudou/não mudou", varredura de ponteiros e
  verificação de AOB no processo vivo. Resultados viram texto em `research/`, reprodutíveis e versionados.

Implementado na etapa 3: `tools/lswmem.py` (leitor/scanner), `tools/hwbp.py` (breakpoint de hardware pela
API de depuração do Windows, sem x32dbg) e `tools/gamectl.py` (modo janela e entrada por script, só em
memória do processo).

Histórico: o usuário escolheu primeiro instalar manualmente, depois autorizou o download automático, que
foi recusado pelo motivo abaixo. Isso levou à decisão final.

### Instalador do site recusado (2026-12-11)

O usuário autorizou o download automático. O link de "Download Cheat Engine 7.7" da página oficial
(`d26wycat0wzxvu.cloudfront.net/…exe`, servido como `CheatEngine77.exe`, 6 881 488 bytes, SHA-256
`229a2f860e0b1930129f21b2c472fa379b6deb0793a05982d50248030389da60`) foi baixado e inspecionado **sem ser
executado**:

- assinatura Authenticode válida, mas de **"Plooto Inc"** (Sectigo EV), não do autor do Cheat Engine;
- `ProductName`/`FileDescription` escritos com **homóglifos Unicode** (U+1D5AF "𝖯" e U+1D5CD "𝗍" no lugar de
  "P" e "t"), técnica usada para escapar de detecção por string;
- é um wrapper Inno Setup de ofertas de terceiros em volta do instalador real.

Conclusão: tratado como fonte não confiável; o arquivo foi apagado e **não foi executado**. Alternativas
descartadas: instalador limpo do Patreon (pago) e compilação a partir do código-fonte oficial
(github.com/cheat-engine/cheat-engine, Lazarus/Free Pascal — trabalhosa e desnecessária para o que o
projeto precisa).

## D-010 — Script de instalação do Frida não executado · ADOTADA · 2026-12-11

O `npm` bloqueou o install script do `frida` (dependência opcional do REA para análise dinâmica). Não é
necessário para a análise estática; a instrumentação dinâmica deste projeto será feita pela nossa DLL e pelo
x32dbg. Reavaliar se algum fluxo do REA exigir Frida.

## D-011 — Dump complementar com Ghidra headless · ADOTADA · 2026-12-11

A análise automática do Ghidra via REA cobre ~61 % do `.text`: handlers referenciados só por tabelas
(condições/ações de script, chaves de `.txt`) não viram função. Para a etapa 2 foi usado um segundo
caminho, somente leitura: `analyzeHeadless` com `tools/ghidra/LswDump.java`, que cria funções nos
candidatos de `tools/ghidra/candidates.py` e exporta o pseudocódigo de todas (14 953 funções).
O REA continua sendo a ferramenta principal; o dump serve para busca textual em massa e fica fora do
repositório. No Windows, `XDG_CONFIG_HOME`/`XDG_CACHE_HOME` precisam apontar para pastas fora do
`%APPDATA%` virtualizado (erro do OSGi). Detalhes em `research/07-metodo-etapa2.md`.

