# 07 — Método da etapa 2 (mapeamento estático)

Como os achados de 02–06 foram obtidos, para que possam ser refeitos. Tudo é leitura do exe da
cópia de trabalho; nada foi executado.

## 1. REA (Ghidra 12.2 via MCP)

- `open_binary` no `LEGOStarWarsSaga.exe` da cópia de trabalho, provedor Ghidra (ver
  [01-ferramentas-rea.md](01-ferramentas-rea.md), `tools/rea-env.ps1`). Sessão somente leitura:
  renomear/comentar não está disponível no Windows.
- `decompile_all` → 7 840 arquivos `.c` (inventário da análise automática: **8 034 funções**).
- `search_strings` / inventário de strings (8 207 strings) e `xrefs` para chegar às funções a
  partir de nomes de arquivo (`levels\levels.txt`, `chars\chars.txt`…) e de chaves de script.
- `batch_decompile` + `export_evidence_bundle` para funções que o inventário não tinha
  (exportar o pacote e extrair localmente sai mais barato que ler as respostas inline).

Limite encontrado: o inventário cobre só **~61 % do `.text`**. Muitos handlers (condições e ações
de script, chaves de `.txt`) só são referenciados por tabelas de ponteiros e não viram função na
análise automática; o `batch_decompile` de alguns deles falha (`procedure_not_found`).

## 2. Complemento: Ghidra headless com `tools/ghidra/LswDump.java`

1. `tools/ghidra/candidates.py <exe> cand.txt` — inícios de função candidatos: destinos de `CALL`
   (E8), dwords em seções de dados que apontam para `.text` (tabelas de handlers) e endereços
   alinhados em 16 após preenchimento `CC`/`90`. (Na sessão foi usada uma versão filtrada pela
   cobertura do REA, 7 755 candidatos; o script do repositório gera o superconjunto.)
2. `analyzeHeadless` importando o exe num projeto temporário, com `-postScript LswDump.java
   cand.txt all.c`: cria as funções que faltam, reanalisa e escreve o pseudocódigo de **todas** as
   funções num único arquivo com cabeçalho `//### 0xVA nome [min-max]`.
   Resultado: **7 195 funções criadas**, **14 953 decompiladas, 3 falhas**.
3. Busca no arquivo com scripts pequenos (funções que contêm *todas* as regex dadas; extrair uma
   função por endereço). O arquivo (~17 MB) fica fora do repositório.

Problema de ambiente resolvido: no Windows com o app em MSIX, o OSGi do Ghidra falhava com
`Bundle org.apache.felix.framework … data file must be inside the data dir` (NPE). Solução:
apontar `XDG_CONFIG_HOME` e `XDG_CACHE_HOME` para pastas próprias fora de `%APPDATA%` virtualizado
antes de chamar `analyzeHeadless.bat` (e alimentar o "pressione qualquer tecla" com `echo |`).

```powershell
. .\tools\rea-env.ps1
$env:XDG_CONFIG_HOME = "$env:TEMP\lsw-gh\xdg\config"
$env:XDG_CACHE_HOME  = "$env:TEMP\lsw-gh\xdg\cache"
New-Item -ItemType Directory -Force "$env:TEMP\lsw-gh\proj" | Out-Null
python tools\ghidra\candidates.py "C:\Games\LEGO Star Wars - work\LEGOStarWarsSaga.exe" "$env:TEMP\lsw-gh\cand.txt"
& "$env:GHIDRA_INSTALL_DIR\support\analyzeHeadless.bat" "$env:TEMP\lsw-gh\proj" lsw `
  -import "C:\Games\LEGO Star Wars - work\LEGOStarWarsSaga.exe" -overwrite `
  -scriptPath "$PWD\tools\ghidra" -postScript LswDump.java "$env:TEMP\lsw-gh\cand.txt" "$env:TEMP\lsw-gh\all.c"
```

Leva dezenas de minutos (análise automática + decompilação de ~15 mil funções); rode em segundo plano.

## 3. Leitura direta do exe

Constantes (`float`/`double` em `.rdata`), tabelas `{nome, handler}` e strings que o Ghidra não
listou foram lidas do arquivo com Python (`struct`), convertendo VA ↔ offset pelas seções do PE.

## 4. Regras seguidas

- Cada afirmação tem status (`CONFIRMADO-ESTÁTICO`, `HIPÓTESE`, `REFUTADO`); nada é
  `CONFIRMADO-RUNTIME` ainda.
- Trechos de pseudocódigo nas notas são resumidos/reescritos, nunca dumps.
- Ponto em aberto mais importante para a etapa 3: **onde está a restrição de distância**
  ([04-camera.md](04-camera.md)).
