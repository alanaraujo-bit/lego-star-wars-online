# src/ — DLL do mod

`mod/` gera a **`dinput8.dll`** do LSW Online: um proxy da `dinput8.dll` do sistema que o jogo carrega
sozinho da própria pasta (D-005). C puro, Win32/x86, compilado com `zig cc` (D-007).

| Arquivo | Papel |
|---|---|
| `mod/main.c` | `DllMain`, encaminhamento das 5 exportações para a `dinput8.dll` real, inicialização |
| `mod/dinput8.def` | exportações sem decoração (`DirectInput8Create`, `DllCanUnloadNow`, …) |
| `mod/log.c` | `lsw-online.log` ao lado do exe (hora, thread, mensagem; recriado a cada execução) |
| `mod/config.c` | `lsw-online.ini` ao lado do exe (`GetPrivateProfileInt`) |
| `mod/game.c` | identificação da build, busca AOB, patches do PoC da câmera, leitura de jogadores/câmera/fase (D-012) |
| `mod/net.c` | transporte UDP: handshake com hash do exe, snapshots, PING, reconexão, interpolação, canal confiável de eventos ([docs/rede.md](../docs/rede.md)) |
| `mod/sync.c` | ponte jogo ↔ rede: manda o P1 local, corrige o P2 boneco, P2 automático, segue a fase do host, avisos |
| `mod/actor.c` | personagem e vida do boneco: espelha a troca de personagem do remoto pelo pedido de troca do jogo, cliente cede quando os dois têm o mesmo, boneco imune ao dano local e golpes/morte do remoto repetidos nele (desvio de `FUN_00438230`) |
| `mod/puppet.c` | input do personagem: desvia `FUN_00416190` para capturar o P1 e injetar o input remoto no P2; entrada/saída automática do P2 ([research/10](../research/10-sincronizacao-etapa7.md)) |
| `mod/d3d9hook.c` | hook `Direct3DCreate9` (IAT) → `CreateDevice` → `Reset`/`Present` (vtable); overlay de debug e teclas |
| `mod/lsw-online.ini` | configuração padrão comentada |
| `build.ps1` | compila para `build/dinput8.dll` e copia o ini |

## Compilar e instalar

```powershell
powershell -File src\build.ps1
powershell -File tools\install-mod.ps1                  # na cópia de trabalho (padrão)
powershell -File tools\install-mod.ps1 -Uninstall
```

O instalador recusa a instalação original (D-002), confere o SHA-256 do exe e nunca sobrescreve uma
`dinput8.dll` que não seja a nossa (procura a marca `LSW-ONLINE-MOD`). O ini só é copiado se ainda não existir.

## No jogo

- **F9**: mostra/esconde o overlay (canto inferior esquerdo): versão, fps, fase, posição de P1 e P2,
  distância no plano XZ, posição e modo da câmera, estado dos patches, estado da rede (sala, conexão) e,
  conectado, a posição do remoto, o que foi feito com ela, buffer de interpolação, RTT e pacotes.
- **F10**: liga/desliga o PoC da câmera (câmera segue um só jogador + sem "parede invisível"; slot de
  `follow_slot`, ou P1 se estiver `-1`).
- As teclas só valem com a janela do jogo em foco.

## Configuração (`lsw-online.ini`)

| Seção / chave | Padrão | Efeito |
|---|---|---|
| `[mod] log` | 1 | grava o log |
| `[overlay] enabled` | 1 | overlay começa visível |
| `[camera] follow_slot` | -1 | -1 original; 0 segue P1; 1 segue P2 (aplicado na inicialização) |
| `[camera] screen_limit_off` | 0 | 1 desliga `FUN_00415770` na inicialização |
| `[window] keep_running_unfocused` | 1 | mantém `[0x2975C44] = 1` (como `-NoFocus_Process`): o jogo não pausa sem foco |
| `[net] mode` | off | `host` abre a sala, `client` entra; com rede, a câmera segue o P1 e a parede invisível sai |
| `[net] port` | 7777 | porta UDP do host |
| `[net] connect` | — | cliente: `IP[:porta]` ou código de sala |
| `[net] bind` | 0.0.0.0 | endereço local; `127.0.0.1` para teste no mesmo PC |
| `[net] name` | jogador | nome (15 caracteres) |
| `[net] send_hz` | 30 | snapshots por segundo (10–60) |
| `[net] interp_ms` | 100 | atraso de interpolação do remoto (0–500) |
| `[net] apply_remote` | 1 | o P2 local vira o boneco do remoto |

Sem o ini, valem os padrões: o jogo fica igual ao original, só com o overlay.

## O que a DLL faz ao carregar

1. Lê o ini e abre o log.
2. Confere a build (base, `TimeDateStamp`, `SizeOfImage`). Outra build → só proxy, nada mais (D-012).
3. Acha os 3 sítios de patch por AOB e confere os bytes originais; aplica o que o ini pedir.
4. Troca `Direct3DCreate9` na IAT do exe. No `CreateDevice` troca `Reset` e `Present` na vtable do
   dispositivo. O overlay é texto GDI copiado para uma textura `MANAGED` (sobrevive ao `Reset`), desenhado
   num quad com o estado do dispositivo salvo e restaurado por state block.
5. Com `[net] mode`, sobe a thread de rede (`net.c`); o `Present` chama `sync_frame()` a cada quadro.

Nada é escrito no exe em disco. Os patches são em memória e reversíveis (F10, ou `tools/poc_camera.py off`).

## Previsto

```
mod/          eventos confiáveis, animação/personagem do boneco, sincronização de mundo (etapa 7)
third_party/  ENet / MinHook, se necessários (vendorizados com licença)
```
