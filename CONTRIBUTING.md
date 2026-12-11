# Contribuindo com o LEGO Star Wars Online

Valeu por querer ajudar! O projeto é feito de engenharia reversa, então todo tipo de ajuda conta: testar com
um amigo, notas de pesquisa, código, tradução, documentação e capturas.

## Boas primeiras contribuições

- **Teste com um amigo, em dois PCs.** É o que mais falta: até agora tudo foi testado num PC só, contra o par
  simulado `tools/netpeer.py`. Abra uma issue contando a fase, o que funcionou e o que não funcionou, como vocês
  se conectaram (rede local, Tailscale, ZeroTier, Radmin) e anexe o `lsw-online.log` dos dois PCs.
- **Pegue um item dos próximos passos** do [README](README.md#-3-próximos-passos): mundo controlado pelo host
  (inimigos, objetos, portas, peças), cutscenes, contador de peças, instalador.
- **Versão Steam.** O mod só reconhece o executável da GOG (SHA-256 no README). Mapear as diferenças da versão
  Steam abre o projeto para muito mais gente.
- **Tradução.** Jogue em português e aponte texto estranho, cortado ou em inglês. Siga o
  [glossário](translation/glossario.md) e o [guia de estilo](translation/guia-de-estilo.md).

## Regras básicas

1. **Nada de arquivos do jogo no repositório**: executável, assets, dumps ou texto original em inglês. Só
   código próprio, notas e trechos mínimos de bytes para assinaturas. Nenhuma ajuda com pirataria.
2. **Fato × hipótese.** Toda nota de pesquisa diz o endereço (VA), como foi achado e o status:
   `CONFIRMADO-ESTÁTICO`, `CONFIRMADO-RUNTIME`, `HIPÓTESE` ou `REFUTADO`. Veja as notas em [research/](research/README.md).
3. **O mod nunca pode derrubar o jogo.** Código do jogo é achado por assinatura (`aob_unique`). Quando a
   assinatura não bate, a função correspondente desliga e registra no log; ela não tenta adivinhar.
   Chamadas a funções do jogo acontecem na thread do jogo.
4. **Tudo que vem da rede é não confiável**: confira tamanho e valores antes de usar.
5. **Teste antes do PR.** No mínimo, rode contra o `tools/netpeer.py` (veja [docs/rede.md](docs/rede.md)) e diga
   no PR o que testou: fase, papel (host/cliente), o que viu no overlay e no log.
6. Mudanças pequenas e focadas. Explique o *porquê* no PR, com evidências (log, capturas, antes/depois).

## Ambiente

- Compilar: `powershell -File src\build.ps1 -Zig <zig.exe>` (Zig 0.17 como compilador C, veja D-007 em
  [docs/decisoes.md](docs/decisoes.md)).
- Instalar numa **cópia** da pasta do jogo: `powershell -File tools\install-mod.ps1 -GameDir <pasta>`.
- Par de rede simulado: `python tools/netpeer.py host|client ...` (opções no topo do arquivo).
- Engenharia reversa: Ghidra e o REA ([research/01-ferramentas-rea.md](research/01-ferramentas-rea.md)).

Documentação e mensagens de commit em português (issues e PRs em inglês também são bem-vindos). Mensagem de
commit: uma linha curta com a área (`rede:`, `gameplay:`, `traducao:`…), depois os detalhes.
