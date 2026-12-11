# src/

Código do mod. Vazio até a etapa 4 (PoC da câmera) / 5 (DLL).

Layout previsto:

```
src/
  CMakeLists.txt        alvo Win32 (x86) obrigatório — o jogo é 32 bits
  proxy/                dinput8.dll proxy (D-005)
  core/                 inicialização, config, log, scanner AOB
  game/                 acesso às estruturas do jogo (jogadores, câmera, fase)
  hooks/                MinHook: câmera, input, update de jogador, D3D9 EndScene (overlay)
  net/                  transporte UDP, handshake por hash, snapshots, eventos
  overlay/              overlay de debug
third_party/            MinHook, ENet (submódulos ou vendorizados com licença)
```
