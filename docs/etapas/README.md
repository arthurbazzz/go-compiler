# Etapas do projeto

Roteiro das etapas do trabalho, na ordem sugerida. Cada arquivo diz **o que** o enunciado exige, **como** chegar lá e **como validar**. O código fica por conta do grupo (ver `AGENTS.MD`).

| # | Etapa | Arquivo |
|---|---|---|
| 0 | Estrutura do projeto e Makefile | [00-estrutura-makefile.md](00-estrutura-makefile.md) |
| 1 | Análise léxica | [01-analise-lexica.md](01-analise-lexica.md) |
| 2 | Análise sintática | [02-analise-sintatica.md](02-analise-sintatica.md) |
| 3 | AST | [03-ast.md](03-ast.md) |
| 4 | Análise semântica | [04-analise-semantica.md](04-analise-semantica.md) |
| 5 | Testes | [05-testes.md](05-testes.md) |
| 6 | Relatório e apresentação | [06-relatorio-apresentacao.md](06-relatorio-apresentacao.md) |

Fluxo do compilador:

```
arquivo.go → [lexer] → tokens → [parser] → AST → [semântica] → erros + tabela de símbolos
```
