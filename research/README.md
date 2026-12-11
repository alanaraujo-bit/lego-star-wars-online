# research/

Notas de engenharia reversa da build-alvo (ver `docs/build-alvo/`). Cada descoberta fica num arquivo
numerado por tema e traz a evidência que a sustenta.

## Convenções

- **Endereços**: sempre como **RVA** (relativo à base da imagem), com o VA entre parênteses quando ajudar.
  O executável não tem ASLR e carrega na base fixa `0x400000`, então `VA = 0x400000 + RVA`.
  Mesmo assim o mod vai localizar tudo por **assinatura AOB**, nunca por endereço fixo.
- **Status de cada achado** (obrigatório):
  - `CONFIRMADO-ESTÁTICO` — sustentado por xrefs/pseudocódigo no Ghidra/REA.
  - `CONFIRMADO-RUNTIME` — validado com o jogo rodando (x32dbg / scanner próprio em `tools/`), com a sessão descrita.
  - `HIPÓTESE` — plausível, ainda sem prova. Dizer o que falta para confirmar.
  - `REFUTADO` — testado e falso; manter a nota para ninguém repetir o caminho.
- **Evidência**: RVA, xrefs (quem chama / quem é chamado), trecho de pseudocódigo ou disassembly
  curto (só o necessário — nunca dumps grandes do binário), strings de referência e, para AOB,
  a assinatura com wildcards e quantas ocorrências ela tem no `.text`.
- Nada de bytes do jogo além de trechos mínimos para assinaturas. Dumps, bancos do Ghidra e tabelas
  de scanner ficam fora do repositório (`.gitignore`).

## Índice

| Arquivo | Tema | Status |
|---|---|---|
| [00-executavel.md](00-executavel.md) | Identificação do executável, PE, imports | CONFIRMADO-ESTÁTICO |
| [00-imports.json](00-imports.json) | Lista completa de imports por DLL (gerada por `tools/peinfo.py`) | CONFIRMADO-ESTÁTICO |
| [01-ferramentas-rea.md](01-ferramentas-rea.md) | Admissão do alvo x86 no REA/Ghidra | ver arquivo |
| [02-jogadores.md](02-jogadores.md) | P1/P2, slots do grupo, campos de `GameObj` (posição, yaw, vida, personagem) | CONFIRMADO-ESTÁTICO + HIPÓTESES |
| [03-entrada.md](03-entrada.md) | Dispositivos, mapa jogador↔controle, bloco de controle por jogador, input→movimento | CONFIRMADO-ESTÁTICO + HIPÓTESES |
| [04-camera.md](04-camera.md) | Objeto e update da câmera, solver de trilho com 2 jogadores; limite de tela entre jogadores achado (ver 08) | CONFIRMADO-ESTÁTICO + HIPÓTESES |
| [05-troca-personagem.md](05-troca-personagem.md) | Troca entre P1/P2 (tag), Freeplay, entrada/saída do P2 | CONFIRMADO-ESTÁTICO + HIPÓTESES |
| [06-fase.md](06-fase.md) | Tabelas de dados, carga e troca de fase | CONFIRMADO-ESTÁTICO |
| [07-metodo-etapa2.md](07-metodo-etapa2.md) | Como refazer o mapeamento (REA + Ghidra headless) | — |
| [08-runtime-etapa3.md](08-runtime-etapa3.md) | Validação com o jogo rodando: campos, controles, a "parede invisível" (`FUN_00415770`), troca de fase, reinício, AOBs | CONFIRMADO-RUNTIME |
| [09-poc-camera.md](09-poc-camera.md) | PoC da etapa 4: câmera num só jogador e sem o limite de tela, patches e AOBs | CONFIRMADO-RUNTIME |
| [10-sincronizacao-etapa7.md](10-sincronizacao-etapa7.md) | Etapa 7: botões, boneco pelo input (hook de `FUN_00416190`), entrada/saída do P2, saída por ficar fora da tela, troca de fase pelo mod, troca de personagem (`[0x87A7E8..F4]`), dano/morte (`FUN_00438230`) | CONFIRMADO-RUNTIME |
