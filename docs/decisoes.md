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

## D-005 — Método de injeção da DLL: proxy `dinput8.dll` · ADOTADA · 2026-12-11

O exe importa `DINPUT8.dll` (`DirectInput8Create`) e o Windows procura DLLs primeiro na pasta do
executável. A DLL do mod se chama **`dinput8.dll`**, fica na pasta do jogo e encaminha as 5 exportações da
`dinput8.dll` real do sistema (carregada de `GetSystemDirectory`, que num processo 32 bits é o SysWOW64, na
primeira chamada e fora do `DllMain`). No `DLL_PROCESS_ATTACH` o mod inicializa antes do `WinMain` do jogo.

- Prós: sem injetor separado nem `CreateRemoteThread`; o mod sobe antes do loop do jogo; desinstalar =
  apagar o arquivo; nenhum byte do exe em disco é alterado.
- Contras: conflita com outros mods que usem o mesmo proxy (não é o caso aqui).
- Validado na cópia de trabalho (etapa 5): log mostra a ordem DllMain → `Direct3DCreate9` → `CreateDevice`
  → `DirectInput8Create` encaminhado; teclado e controles seguem funcionando.
- Segurança da instalação: `tools/install-mod.ps1` recusa `C:\Games\LEGO Star Wars` (D-002), confere o SHA-256
  do exe e só sobrescreve/apaga uma `dinput8.dll` que tenha a marca `LSW-ONLINE-MOD`.
- Plano B (não usado): launcher com `CreateProcess` suspenso + `LoadLibrary`.

## D-006 — Biblioteca de rede: UDP próprio sobre Winsock · ADOTADA · 2026-12-11

A proposta era ENet. Na etapa 6 adotamos um **protocolo UDP próprio sobre Winsock**: `src/mod/net.c`, cerca de
400 linhas de C. O protocolo está descrito em `docs/rede.md`.

- O que a etapa 6 precisa é pouco: handshake com o hash do exe, snapshots não confiáveis a 30 Hz, PING
  e detecção de queda. Tudo isso cabe em 6 tipos de pacote, sem dependência externa e sem baixar código de
  terceiros.
- Winsock (`ws2_32`) e CNG (`bcrypt`, para o SHA-256 do exe) já vêm no Windows. A DLL foi de 92 KB para 106 KB.
- O mesmo protocolo foi reimplementado em Python (`tools/netpeer.py`), o que permite testar perda, jitter
  e reconexão sem um segundo PC.
- NAT: sem servidor intermediário. O jogador usa a mesma rede, uma VPN de LAN (Tailscale, ZeroTier,
  Hamachi) ou encaminhamento de porta. O "código de sala" é só o IP:porta codificado (`docs/rede.md`).
- Reavaliar na etapa 7: os eventos de gameplay precisam de entrega confiável e ordenada. Se a camada de
  confirmação e reenvio própria ficar complexa, trocar por ENet (C, compila com o mesmo `zig cc`).

## D-007 — Toolchain 32 bits: `zig cc` (clang + mingw-w64) · ADOTADA (revisada) · 2026-12-11

Tudo que roda dentro do processo do jogo é compilado para **Win32 (x86)**. A proposta original era MSVC +
CMake, que não estão instalados. Revisão na etapa 5: usamos o **Zig 0.17.1** que já estava em
`C:\tools\zig\zig-x86_64-windows-0.17.1` (`zig.exe` SHA-256
`8d6f248cdb0fc2ecd5e17c5282ef3f8a4b614beac12e6d27d12462cde59fe56b`) como compilador C:
`zig cc -target x86-windows-gnu` (clang com headers/libs mingw-w64, que trazem `d3d9.h`). Um comando só,
sem instalador de vários GB nem projeto do Visual Studio (`src/build.ps1`).

- O mod é **C puro** por enquanto: os hooks atuais (IAT e vtable do D3D9) não precisam de MinHook.
  Se a etapa 6/7 precisar de detours em funções do jogo, MinHook (C) e ENet (C) compilam com o mesmo
  `zig cc`.
- A DLL depende só de KERNEL32/USER32/GDI32 e do UCRT do sistema (`api-ms-win-crt-*`, presente no Windows
  10+). Conferir com `python tools/peexports.py build/dinput8.dll`.
- Reversível: se surgir necessidade de MSVC (depurar com PDB no Visual Studio, por exemplo), o código não
  usa nada específico do clang.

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

## D-012 — Endereços na DLL: código por AOB, dados globais fixos atrás da identificação da build · ADOTADA · 2026-12-11

- **Sítios de patch** (código) são achados por AOB única no `.text` e conferidos byte a byte antes de
  escrever; se não baterem, o patch fica desativado e o log diz por quê (`research/09`).
- **Dados globais** (party `0x93D830`, câmera `0x925188`, mundo `0x802C54`, foco `0x2975C44`) são lidos por
  endereço fixo. Isso só é seguro porque a DLL **identifica a build** no `DllMain` (base `0x400000`,
  `TimeDateStamp 0x4A92FD8C`, `SizeOfImage 0x2636000` — o exe não tem ASLR) e, se não for a build-alvo
  (D-001), não instala patch nem hook nenhum: fica só como proxy transparente do `dinput8`.
- Leituras de ponteiros do jogo passam por `ReadProcessMemory` no próprio processo (`safe_read`): um
  ponteiro inválido durante carregamento de fase não derruba o jogo.
- Isto ajusta o "nunca por endereço fixo" do README: a regra vale para código; para dados, a garantia é a
  checagem da build. Se um dia suportarmos outra build (Steam), os dados também passam a AOB.

## D-013 — Tradução pt-BR: sobreposição de arquivos pela DLL, sem alterar nada do jogo · ADOTADA · 2026-12-11

**Problema.** O jogo não tem pt-BR: o texto vem de `STUFF\TEXT\ENGLISH.TXT` (1458 entradas) dentro do
`GAME.DAT`, a fonte (`STARWARS_FONT_PC.FNT`) não tem `õ Õ Â Ç Ô Ê` (e `ã` reaproveita o glifo de `Ã`), e os
créditos são `ENGLISH_CREDITS.TXT`. Os arquivos originais não podem ser modificados (D-002) nem copiados para o repositório.

**Escolha.** A DLL (`src/mod/text.c`) instala um gancho na entrada de `FUN_004FA3F0` (abertura genérica de
arquivo; prólogo `sub esp,0x104` conferido byte a byte, só roda após `game_identify`). Se existir
`<pasta do jogo>\ptbr\<mesmo caminho>`, o argumento "caminho" é trocado por `ptbr\<caminho>`; esse nome não
está no `.DAT`, então o motor cai no disco (é o comportamento normal dele para nomes ausentes do pak) e lê o
arquivo solto. Tudo que a tradução precisa fica em `ptbr\stuff\text\`:
`english.txt` (texto), `trc.csv` (mensagens de sistema, 8 idiomas em colunas; trocamos ENGLISH/AMERICAN),
`english_credits.txt`, `starwars_font_pc.fnt` (+ duas texturas `*.dds` da fonte por precaução). Dois ganchos:
`FUN_004FA3F0` (stream) e `FUN_004FD5D0` (carrega arquivo inteiro, usado pela fonte e pelo TRC). Os 39 textos fixos do exe
(menu de vídeo/sair) ficam em tabelas de idioma `{id, ponteiro}` em `.data`; a DLL troca só o ponteiro (ver `exe.tsv`).

**Por que assim e não outras opções.**
- *Trocar o idioma para um "ptbr" inexistente* (apontar `0x802340` para outro nome) exigiria patch de dados e
  não cobre créditos nem fonte; a sobreposição por caminho cobre os três com um único mecanismo.
- *Editar o `GAME.DAT`* viola D-002 e quebra a verificação por hash (D-001).
- *Substituir o `ENGLISH.TXT` no disco* não funciona: o motor procura primeiro no `.DAT`.
- O mecanismo é genérico: texturas com texto (telas legais, ícones) podem ser traduzidas depois só
  colocando o arquivo em `ptbr\` com o mesmo caminho.

**Geração dos arquivos** (reprodutível, nada disso entra no repositório além das ferramentas e do texto por ID):
`tools/lswtext.py extract` → `tools/lswtrans.py build|cbuild` (texto + créditos, a partir de
`translation/ptbr/*.tsv`) → `tools/lswfont.py build` (compõe os glifos faltantes a partir de letra base +
til/circunflexo/cedilha, reaproveitando células cirílicas do atlas; só blocos DXT5 tocados são reescritos) →
`tools/install-ptbr.ps1` monta uma pasta de jogo separada (hardlinks) com a DLL e `ptbr\`.

**Config.** `[text] ptbr=1` liga (padrão); `trace=1` registra no log cada caminho que o jogo abre (1× cada) e
cada redirecionamento — usado para descobrir que arquivos o motor realmente pede (fonte, texturas).
Sem a pasta `ptbr\` a sobreposição fica inativa e o jogo roda em inglês.
## D-014 — Jogador remoto movido pelo input, com correção de posição · ADOTADA · 2026-12-11

Na etapa 6 o P2 local recebia posição/velocidade/direção do remoto: suave (desvio rms 0,006 u), mas
deslizando, sem animação, pulo nem ataque. Sincronizar cada estado de animação (+0x7B5 e tabela de ações)
exigiria mapear dezenas de estados e efeitos.

Adotado: o P2 recebe o **input** do remoto (botões, recém-pressionados em lotes repetidos e analógico em
coordenadas de mundo) no mesmo ponto em que o jogo lê o input do personagem (`FUN_00416190`); o jogo
anima e executa as ações. A posição é puxada de volta à amostra interpolada (0,12 s no plano, 0,5 s na
altura, teleporte acima de 3 u), porque a física local diverge. Custo: o desvio rms subiu para ~0,06 u no
teste sintético e o P2 local interage com o mundo local (pega peças, aperta botões). Por isso o mundo terá
de ser decidido pelo host (etapa 7, parte 2). `puppet=pos` mantém o modo antigo para comparação.
