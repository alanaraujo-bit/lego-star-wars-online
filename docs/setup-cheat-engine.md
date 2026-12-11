# Instalação manual do Cheat Engine

Necessário a partir da etapa 3 (validação em runtime). Decisão em `decisoes.md`, D-009.

## Instalação

> **Atenção (2026-12-11):** o botão "Download Cheat Engine 7.7" do site entrega um wrapper de ofertas assinado
> por terceiros ("Plooto Inc") com nome de produto ofuscado por homóglifos — **não use** (detalhes em D-009).
> Use o instalador limpo do Patreon ou a compilação a partir do código-fonte oficial.

1. Use o link do Patreon indicado em <https://www.cheatengine.org/downloads.php> (instalador sem ofertas). Não
   use espelhos de terceiros. Confira que a assinatura do instalador é do autor do Cheat Engine, não de terceiros.
2. Durante a instalação, **recuse todas as ofertas de software extra**: em cada tela de "recomendação",
   escolha *Decline*/*Skip* ou desmarque a caixa antes de avançar.
3. Pode manter o caminho padrão (`C:\Program Files\Cheat Engine 7.7`).
4. Se o antivírus alertar, prefira **liberar só a pasta de instalação** do Cheat Engine em vez de desligar
   o antivírus.

## Uso neste projeto

- Sempre abrir **a cópia de trabalho** (`C:\Games\LEGO Star Wars - work\LEGOStarWarsSaga.exe`), nunca a
  instalação original.
- O jogo é 32 bits: anexe ao processo `LEGOStarWarsSaga.exe` normalmente; o CE trata x86 sozinho.
- Tabelas (`*.CT`) ficam **fora do repositório** (`.gitignore`). O que for descoberto vai para `research/`
  como texto: endereço RVA, pointer chain, assinatura AOB e como foi validado.

## Depois de instalar

Me avise a versão instalada (menu *Help → About*) para eu registrar em `decisoes.md` (D-003/D-009) e conferir
que o executável está onde esperado.
