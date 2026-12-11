# 00 — Executável da build-alvo

Status: **CONFIRMADO-ESTÁTICO** (leitura direta do cabeçalho PE com `tools/peinfo.py`, 2026-12-11).

## Identidade

| Campo | Valor |
|---|---|
| Arquivo | `LEGOStarWarsSaga.exe` |
| Distribuição | GOG (`goggame-1731318270.info`: gameId 1731318270, buildId 50738496078485180, idioma English) |
| Tamanho | 5 111 808 bytes |
| SHA-256 | `239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113` |
| MD5 | `E738B07DE7A5A1F12073A100C29ED6E5` |
| VersionInfo | ProductName "LEGO® Star Wars™ Saga", FileVersion 1.0.0.0, Traveller's Tales (UK) Ltd |
| Timestamp PE | 2009-08-24 20:52:28 UTC |

## Cabeçalho PE

| Campo | Valor | Consequência para o mod |
|---|---|---|
| Machine | `0x14C` (i386) | **Tudo do mod é 32 bits**: DLL, MinHook, biblioteca de rede, toolchain MSVC x86. |
| Optional header | PE32 (`0x10B`), linker 8.0 | Compilado com Visual Studio 2005 (MSVC 8.0). Convenções `__thiscall`/`__cdecl`/`__stdcall` típicas; sem CFG. |
| ImageBase | `0x400000` | Base fixa. |
| DllCharacteristics | `0x0` | **Sem ASLR, sem NX-compat**. Endereços estáveis entre execuções (ainda assim usaremos AOB). |
| LargeAddressAware | não | Processo limitado a 2 GB de espaço de usuário — a DLL do mod precisa ser enxuta. |
| Entry point | RVA `0x2E74A2` | |
| SizeOfImage | `0x2636000` | |
| Subsystem | 2 (GUI) | |

### Seções

| Nome | RVA | VirtualSize | RawSize | Entropia | Observação |
|---|---|---|---|---|---|
| `.text` | `0x1000` | `0x34F78E` | `0x350000` | 6,69 | Código normal; **sem sinal de packer/criptografia** (código x86 comum fica em ~6,2–6,8). |
| `.rdata` | `0x351000` | `0x9DE6E` | `0x9E000` | 5,06 | IAT em `0x351000` (`0x34C` bytes). |
| `.data` | `0x3EF000` | `0x21BBCA8` | `0x66000` | 5,56 | ~34 MB virtuais, só 408 KB no arquivo: grandes estruturas globais zeradas (BSS). Forte candidata a conter os slots de jogador/câmera estáticos. |
| `.rsrc` | `0x25AB000` | `0x8AB84` | `0x8B000` | 7,84 | Recursos (ícones/imagens comprimidos). |

Não há diretório de segurança (sem Authenticode) nem TLS callbacks. Há `load_config` (RVA `0x3EA3F8`)
e diretório de debug (RVA `0x351450`). Nenhuma seção com nome de protetor (SecuROM/SafeDisc/SteamStub):
a build GOG é livre de DRM, o que permite análise estática direta.

## Imports relevantes

| DLL | Nº de funções | Relevância |
|---|---|---|
| `DINPUT8.dll` | 1 (`DirectInput8Create`) | Teclado/joystick via DirectInput 8. **Candidata a ponto de injeção por proxy** (`dinput8.dll` na pasta do jogo) — ver D-005. |
| `XINPUT1_3.dll` | 3 | Controles Xbox; leitura de input por jogador (índice de controle). |
| `d3d9.dll` / `d3dx9_35.dll` | 3 / 14 | Render Direct3D 9 (`Direct3DCreate9`) — overlay de debug via hook de `EndScene`/`Present`. |
| `DSOUND.dll`, `WINMM.dll` | 1 / 3 | Áudio; `timeGetTime` como fonte de tempo. |
| `binkw32.dll` | 12 | Vídeos Bink (cutscenes pré-renderizadas). |
| `KERNEL32.dll` | 121 | Inclui `IsDebuggerPresent` (verificar se é só o CRT ou se há checagem anti-debug — HIPÓTESE: CRT/`__report_gsfailure`). |

Não há imports de rede (`WS2_32`/`WSOCK32`): toda a camada de rede será nossa.

## Próximos passos (etapa 2)

- Importar no Ghidra/REA e localizar o loop principal a partir do entry point e de `Direct3DCreate9`/`DirectInput8Create`/`XInputGetState`.
- Procurar strings de depuração/nomes de personagem em `.rdata` para ancorar as estruturas de jogador.
