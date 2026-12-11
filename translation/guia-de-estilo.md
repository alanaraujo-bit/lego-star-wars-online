# Guia de estilo pt-BR — LEGO Star Wars: A Saga Completa

Objetivo: o jogo deve soar como se tivesse sido escrito em português do Brasil por quem conhece Star Wars e os
jogos LEGO. **Nada de tradução palavra por palavra, nada de português de Portugal, nada de "traduzês".**

## 1. Tom e voz

- Leve, bem-humorado e direto, como a TT Games escreve: frases curtas, verbos de ação, zero formalidade.
- Público: jogadores de todas as idades, inclusive crianças. Nada de gíria pesada, mas pode ser coloquial.
- Dicas e tutoriais: instrução clara no imperativo ("Segure [SPECIAL] para usar a Força…").
- Textos de abertura (crawls): tom épico e cinematográfico, parágrafos como nos filmes dublados; manter o
  ritmo e as reticências do original.
- Piadas e nomes divertidos (ex.: "Poo Money", "Beep Beep", "Stranger"): **adaptar** a graça, não traduzir
  literalmente. Ver §7.

## 2. Tratamento

- **Você** (nunca "tu", nunca "o jogador deve"). Imperativo na 3ª pessoa do singular: "Aperte", "Segure", "Pule",
  "Colete", "Escolha". Nunca "Aperta", "Pressiona" (imperativo do tu).
- Plural/coletivo: "vocês" só quando o original fala com duas pessoas (raro).
- Gerúndio e ênclise: preferir a ordem brasileira ("me ajude", "vou fazer"), evitar "ajuda-me".

## 3. Ortografia e gramática

- Acordo Ortográfico de 1990, norma brasileira. Trema só em palavras estrangeiras ("Müller"). Sem trema em
  "frequência", "tranquilo", "linguiça".
- Gênero e número: concordar com o objeto. "Personagem" é feminino ("Personagem desbloqueada" quando o
  substantivo é "personagem"; "Personagens desbloqueados" quando o rótulo fala de um grupo de heróis ⚠ — usar o
  gênero do substantivo que está no rótulo: *Character unlocked* → "Personagem desbloqueado" é aceito por
  convenção em menus; **padrão adotado: "Personagem desbloqueado/a" no masculino genérico de UI**).
  Para itens: "Tijolo Dourado desbloqueado", "Fase concluída", "Peça coletada".
- Evitar anglicismos desnecessários. Aceitos (estabelecidos no mundo dos games/Star Wars): *minikit*, *blaster*,
  *droide* (e não "robô"), *speeder*, *Jogo Livre*. Não aceitos: "stud", "gold brick", "free play", "level"
  (→ "fase"), "score" (→ "pontuação"), "checkpoint" (→ "ponto de controle").
- "Droide" (grafia usada pela Disney/Lucasfilm no Brasil), não "andróide" nem "droid".

## 4. Maiúsculas e pontuação

- Títulos de menu e botões: seguem o original — se está em MAIÚSCULAS (menus de teclas, nomes de fase, rótulos de
  menu em caixa alta), traduzir em MAIÚSCULAS **com acentos** (`ESPAÇO`, `FASE CONCLUÍDA`, `UMA NOVA ESPERANÇA`).
- Texto corrido e rótulos em caixa mista: capitalização de **frase** (só a primeira palavra e nomes próprios
  em maiúscula), diferente do inglês que capitaliza cada palavra. Ex.: *Save And Exit* → "Salvar e sair";
  *Level complete* → "Fase concluída". Nomes de itens/personagens/títulos do universo mantêm iniciais maiúsculas
  ("Tijolo Dourado", "Jogo Livre", "Verdadeiro Jedi" — termos de jogo fixos do glossário).
- Aspas: " " retas (o texto de origem já usa). Apóstrofo curvo ’ pode ser mantido; **não** usar ‘ ’ (o arquivo de
  fonte não tem).
- Reticências: `...` como no original (3 pontos) ou `…`; manter o mesmo que a string de origem.
- Exclamação/interrogação: só no fim (nunca ¡ ¿).
- Números: 1 000 → `1.000` (ponto de milhar), decimais com vírgula quando forem texto (`%.1f` é placeholder, não mexer).
- Horas e pesos de arquivo: manter `KB`.

## 5. Placeholders e códigos (INTOCÁVEIS)

Preservar **byte a byte** e na ordem que a gramática permitir:

- `%s`, `%i`, `%d`, `%.1f`, `%c` — mesmo número e mesmo tipo. Pode mudar a posição na frase, mas **não** a quantidade.
- `[TAG] [SPECIAL] [JUMP] [ACTION] [TOGGLELEFT] [TOGGLERIGHT] [X] [O] [T] [S] [SQUARE] [CIRCLE] [UP] [DOWN]` etc.:
  ícones de botão; copiar idêntico (maiúsculas/minúsculas inclusive).
- `[[padleft]]`, `[[cross]]`… idem.
- `~0` e qualquer `~N`: código de formatação; manter.
- Sequências de escape (`\n`) e espaços duplos de formatação: manter.
- **Nunca** deixar placeholder fora das aspas ou remover.

## 6. Limites de tamanho (UI)

O jogo não quebra todo texto sozinho; títulos e botões estouram a tela. Regras:

| Tipo de string | Limite pt-BR |
|---|---|
| Botão/rótulo curto (menu, ≤ 16 caracteres no original) | até **+25 %** do original; preferir ≤ 20 caracteres |
| Títulos de fase em MAIÚSCULAS | até **+20 %** do original |
| Nomes de personagens/naves | igual ao original, no máximo **+30 %** |
| Frases de tutorial/dicas (1 linha ou 2) | até **+15 %** do original, no máximo ≈ 110 caracteres |
| Crawls de abertura (3 parágrafos) | até **256 caracteres por parágrafo** (limite do original) e ≤ original +10 % |
| Mensagens de sistema (memory card, erros) | até **+20 %** |
| Nomes de teclas | ≤ 14 caracteres |

Se a tradução natural estourar, **reescrever mais curto** (sinônimo, cortar adjetivo) em vez de abreviar com ponto.
Abreviar só como último recurso (ex.: `ALT ESQ.`).

## 7. Piadas e nomes especiais

- Nomes de bônus/cheats (ex.: *Poo Money, Beep Beep, Stud Magnet, Daisy Chains, Fertilizer*): mantêm o espírito
  jocoso. Exemplos adotados: *Stud Magnet* → "Ímã de Peças"; *Power Up* → "Super Poder"; *Poo Money* → "Dinheiro do
  Cocô"; *Beep Beep* → "Bip Bip"; *Fertilizer* → "Adubo"; *Daisy Chains* → "Correntes de Margaridas";
  *Tow Death Star* → "Rebocar a Estrela da Morte"; *Self destruct* → "Autodestruição".
- Frases icônicas do filme: usar a **fala da dublagem brasileira** quando houver. Ex.: "Que a Força esteja com você".
- Códigos secretos como `NAH118`: **não** alterar (são dados).

## 8. Convenções de revisão (checklist)

1. Soa natural para um brasileiro? Leria assim num jogo comercial?
2. Segue o glossário (nomes, termos fixos)?
3. Concordância de gênero e número ok?
4. Nenhum "stud", "level", "score" etc. solto; nenhum "tu".
5. Placeholders idênticos aos do original (mesma quantidade, mesmos códigos)?
6. Cabe nos limites do §6?
7. Só usa caracteres da fonte: A–Z a–z 0–9, `áàâãçéêíóôõú ÁÀÂÃÇÉÊÍÓÔÕÚ ªº “ ” ’ … ™ ® ©` e a pontuação ASCII (ver `translation/README.md`).
8. Maiúsculas do original preservadas (TÍTULO → TÍTULO).
