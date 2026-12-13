# Roadmap

Ordem fixa. Cada etapa termina com README atualizado, commit e resumo (feito / provado / falta / próximo).

| # | Etapa | Critério de pronto | Status |
|---|---|---|---|
| 1 | **Setup** | Ferramentas instaladas e validadas (`rea doctor`), backup verificado por hash, cópia de trabalho, build-alvo registrada, repositório criado | ✅ concluída (sem Cheat Engine, ver D-009) |
| 2 | **Mapeamento estático** (REA + Ghidra) | Estruturas P1/P2 (posição, rotação, vida, personagem), update da câmera, restrição de distância, input por jogador, troca de personagem, carregamento de fase — cada um com RVA, xrefs e pseudocódigo em `research/`, separando fato de hipótese | ✅ concluída — restrição de distância não localizada no estático (vai para a etapa 3, ver `research/04-camera.md`) |
| 3 | **Validação em runtime** (x32dbg + scanner próprio) | Achados confirmados com o jogo rodando; pointer chains e AOBs estáveis entre reinicializações | ✅ concluída — "parede invisível" = `FUN_00415770` (limite de tela, planos de `FUN_00549a30`), provada desligando na memória; troca de fase, reinício e AOBs validados (`research/08`). Dano e troca de personagem ficam para a etapa 7 |
| 4 | **PoC da câmera** ⚑ | Patch reversível: sem restrição de distância, câmera segue só o jogador local com P2 longe. **Marco de validação do projeto** — se falhar, parar, documentar e propor alternativas | ✅ passou — 2 patches reversíveis em memória: `FUN_00415770` → `ret` e o laço de alvos de `FUN_0040ade0` preso a um slot (`research/09`, `tools/poc_camera.py`). Pendências para a etapa 7: gatilhos de dois jogadores, câmeras especiais |
| 5 | **DLL do mod** | Injeção limpa (32 bits), overlay de debug (posição, câmera, conexão), arquivo de configuração, logs | ✅ concluída — proxy `dinput8.dll` em C (D-005, D-007), overlay D3D9 (F9), `lsw-online.ini`, `lsw-online.log`, PoC da câmera no F10 e pelo ini; testada no hub (`src/README.md`) |
| 6 | **Rede** | Host/cliente UDP, IP/código de sala, handshake por hash do exe, snapshots 20–30 Hz, interpolação, reconexão | ✅ concluída — protocolo UDP próprio (D-006, `docs/rede.md`); testado no jogo contra `tools/netpeer.py` como host e como cliente, com perda/jitter, sala cheia, hash errado e reconexão. Pendente: teste jogo × jogo em 2 PCs (o jogo não abre 2 instâncias no mesmo PC) |
| 7 | **Sincronização de gameplay** | Dano, morte/respawn, troca de personagem, objetos quebrados, construção, Força, portas/triggers, cutscenes, troca de fase — eventos confirmados pelo host | 🔄 em andamento — parte 1 pronta: boneco movido pelo input remoto (anda, pula, ataca) com correção de posição, P2 entra/sai sozinho, canal confiável de eventos, cliente segue a fase do host, modo janela pela DLL. Parte 2 pronta: P2 com o personagem do remoto (troca espelhada, cliente cede quando os dois têm o mesmo), boneco imune ao dano local, golpes e morte do remoto repetidos nele (`research/10`, `docs/rede.md`). Troca entre os dois jogadores pela rede (`EV_SWAP`); golpes em inimigos (`EV_DMG`, quem bate manda); pausa junta; veículos conferidos (pod, caça, speeder, snowspeeder). Tradução pt-BR juntada (D-013). Falta: cutscenes, conferir o resto do mundo com dois jogadores |
| 8 | **Teste real e pacote** | Checklist de teste a dois, correção de desyncs, instalador simples, documentação de uso | 🔄 em andamento — pacote `.zip` com instalador interativo (`tools/pacote.ps1`) e checklist (`docs/teste-dois-pcs.md`) prontos para o teste em 2 PCs |

## Riscos conhecidos

- **Câmera única do engine (etapa 4)**: o jogo foi feito para uma câmera compartilhada (ou split-screen dinâmico). Se a
  restrição de distância estiver entrelaçada com a lógica de fase (zonas, triggers, streaming), pode ser preciso
  "teleportar" o jogador remoto ou mantê-lo como fantasma local. Alternativas serão listadas se o PoC falhar.
- **Estado do mundo não determinístico**: IA e física rodam localmente nos dois PCs; o host precisa ser autoritativo e o
  cliente suprimir/reconciliar a simulação local de inimigos e objetos.
- **Processo 32 bits sem LargeAddressAware**: limite de 2 GB; a DLL e a biblioteca de rede precisam ser leves.
