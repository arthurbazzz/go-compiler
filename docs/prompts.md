# Registro de prompts (uso de IA generativa)

Ferramenta: Claude Code (Anthropic). Este registro existe para a declaração de uso de IA exigida no relatório.

## Sessão 1 (2026-11-10)

1. **Prompt:** "Dentro do go-compiler existe um arquivo de analise_lexica_go.pdf, eu queria transformar o mesmo em MARKDOWN com explição dos AFDS etc.."
   - **O que foi feito:** conversão do PDF para `analise_lexica_go.md`, com ERs, AFDs em diagramas Mermaid e explicação dos estados.

2. **Prompt:** "Náo precisa ficou bom! Agora o que eu preciso, no AGENTS.MD preciso que você popule ele com 1 regra no qual você não pode me passar toda a resposta mas me mostrar como chegar lá (pode ter snippets de codigo), cada sessão nossa deve ter uma sessão dos prompts dentro da pagina docs e no README.md atualize de acordo com meu grupo Arthur Bazilio de Moraes, Pedro Henrique Ferreira, Natalia Rocha Barreto e vamos preparar o MAKEFILE, mas me diga os requisitos iniciais do projeto neste documento AAI - COM - 22026 1.pdf"
   - **O que foi feito:** criação das regras em `AGENTS.MD` (modo tutor e registro de prompts), do `README.md` com os integrantes, deste registro e um resumo dos requisitos do enunciado. Para o Makefile, foi dado só um roteiro com snippets, seguindo o modo tutor.

3. **Prompt:** "Escreva minis mardowns dentro da pasta docs chamada etapas, sobre cada uma das etapas que precisamo fazer. Dentro da pasta images/ possui uma imagem para colocar no README.md use ela como "capa""
   - **O que foi feito:** criação de `docs/etapas/` com um índice e um roteiro por etapa (estrutura/Makefile, léxica, sintática, AST, semântica, testes, relatório/apresentação). Os roteiros seguem o modo tutor: o que fazer, como fazer, como validar, sem código completo. A imagem virou `images/capa.png` e foi colocada como capa no README.
