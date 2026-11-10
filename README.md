<p align="center">
  <img src="images/capa.png" alt="Go Compiler Built in C" width="600">
</p>

# go-compiler

Analisador léxico, sintático e semântico para um subconjunto da linguagem **Go**, implementado em **C (C99)**.

Trabalho da disciplina de **Compiladores** (Ciência da Computação), Atividade Autoinstrucional.
Profª Amanda Danielle Lima de Oliveira. Apresentação: **01/12/2026**.

## Integrantes

- Arthur Bazilio de Moraes
- Natalia Rocha Barreto
- Pedro Henrique Ferreira

## Estrutura

| Arquivo | Responsabilidade |
|---|---|
| `src/lexer.c/.h` | análise léxica (scanner manual, sem Flex) e tabela de símbolos inicial |
| `src/parser.c/.h` | análise sintática |
| `src/ast.c/.h` | árvore sintática abstrata |
| `src/semantic.c/.h` | análise semântica (escopos, tipos, aridade) |
| `src/main.c` | ponto de entrada |
| `tests/` | arquivos-fonte Go de teste |
| `docs/` | documentação e registro de uso de IA |
| `docs/etapas/` | roteiro de cada etapa do trabalho |
| `analise_lexica_go.md` | classes de tokens, ERs e AFDs |

## Compilação e execução

```sh
make            # compila
./go-compiler tests/valido.go
make clean      # remove os artefatos de build
```

> Seção a completar quando o Makefile estiver pronto.

## Etapas

O roteiro de cada fase está em [`docs/etapas/`](docs/etapas/README.md).

## Uso de IA generativa

O uso de IA neste projeto está registrado em [`docs/prompts.md`](docs/prompts.md).
