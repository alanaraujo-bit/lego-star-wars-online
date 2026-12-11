# 01 — REA + Ghidra no Windows com alvo x86

## Admissão do PE x86 — CONFIRMADO (2026-12-11)

A documentação do REA (`docs/providers/windows-ghidra-p0.md`) dizia que o suporte a PE x86 (32 bits) no
Windows estava só no `main` e que os pacotes npm "até 5.0.0" admitiam apenas x86-64. A versão instalada é
**rea-agents 7.1.0** (posterior), então o suporte precisava ser testado em vez de presumido.

Teste:

```powershell
. .\tools\rea-env.ps1
rea inspect "C:\Games\LEGO Star Wars - work\LEGOStarWarsSaga.exe" --provider ghidra --json
```

Resultado (exit 0, 2 min 14 s com importação e análise a frio):

| Campo da Evidence | Valor |
|---|---|
| `subject.identity.sha256` | `239f6c09…add259113` (bate com a build-alvo) |
| `subject.identity.format` / `architecture` | `pe` / `x86` |
| provider upstream | Ghidra 12.2, `import_mode: ephemeral-source-immutable` |
| `language_id` | `auto-from-header` (PE machine `0x14C`) |
| `image_base` | `0x400000` |
| segmentos | Headers, `.text` `0x401000–0x751000`, `.rdata` `0x751000–0x7EF000`, `.data` `0x7EF000–0x29AB000`, `.rsrc` `0x29AB000–0x2A36000` |
| funções / strings | 8 034 / 16 936 |

Conclusão: **não é necessário recorrer ao Ghidra headless direto nem ao REA dentro do WSL2** para a
análise estática. (O WSL2 também nem está instalado nesta máquina.)

## Limites que valem para a etapa 2

- **Somente leitura no Windows (P0)**: `annotate_native_function`, `set_address_name`,
  `set_addresses_names` e `define_native_data_types` retornam `capability_unavailable`. Não tentar.
  Toda nomeação de função/estrutura vai para `research/` com RVA e evidência.
- **Sessões efêmeras**: cada sessão do REA importa um snapshot imutável do exe; a análise a frio custa
  ~2 min. Agrupar consultas na mesma sessão.
- `REA_GHIDRA_STARTUP_TIMEOUT_MS=1800000` está configurado para não abortar a importação a frio.
- Analisadores padrão do Ghidra (`analyzer_preset: ghidra-default`); `no_return_repair` desativado no
  Windows P0 — funções `noreturn` podem gerar fluxo espúrio no pseudocódigo; conferir no disassembly.

## Registro como MCP

`rea setup --client claude_code --yes` (instalação global em `C:\AI\tools\npm`) adicionou o servidor `rea`
em `~/.claude.json` com `GHIDRA_INSTALL_DIR`, `JAVA_HOME` (JDK 25), `REA_ANALYSIS_PROVIDER=ghidra` e o
timeout acima, e instalou a skill `reverse-engineer-anything`. Backup automático:
`~/.claude.json.rea.backup`.

Tentativa anterior via `npx rea-agents@latest setup` foi **recusada pelo próprio REA**: o cache do npx
ficava no armazenamento privado do pacote MSIX do app Claude, invisível para outros processos. A
instalação global resolveu.

`rea doctor --client claude_code --provider ghidra --json` → `healthy: true`. Falhas restantes são
informativas (Hopper, IDA, JADX, Kuna e outros clientes não usados).
