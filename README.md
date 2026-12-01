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

## Compilação e execução

Requisitos: `gcc` ou `clang` (C99) e `make`. Nenhuma biblioteca externa.

```sh
make                                   # compila para bin/go-compiler
./bin/go-compiler tests/demo/1_valido.go
./bin/go-compiler -n arquivo.go        # esconde a lista de tokens (saída mais curta)
./bin/go-compiler -q arquivo.go        # só a tabela de erros e o resultado
make test                              # roda todos os casos de teste
make clean                             # remove build/ e bin/
```

Outros alvos:

| Alvo | O que faz |
|---|---|
| `make run FILE=x.go` | compila e roda sobre `x.go` (padrão: `tests/demo/1_valido.go`) |
| `make gocheck` | confere com o Go oficial (`go vet`) que os testes válidos são Go de verdade |
| `make sanitize` | recompila com `-fsanitize=address,undefined` e roda os testes. No macOS recente o ASan trava ao iniciar; use `make sanitize SAN=undefined` |
| `make leaks` | procura vazamentos de memória em todos os testes com a ferramenta `leaks` do macOS |

Código de saída: `0` programa aceito, `1` erros de compilação, `2` erro de uso (sem argumento, arquivo inexistente).

## Saída

Para cada arquivo o compilador imprime:

1. **Lista de tokens** e **tabela de símbolos léxica** (escondidas com `-n`).
2. **AST** indentada, com `[linha:coluna]` de cada nó.
3. **Tabela de símbolos** da análise semântica: nome, categoria, tipo, escopo e posição.
4. **Tabela de erros**, ordenada por linha, com a fase (`lexico`, `sintatico`, `semantico`) e a mensagem.
5. **Resultado**: aceito ou rejeitado, com a contagem de erros por fase.

Exemplo (`x := 1 + 2 * 3`):

```
ShortVarDecl  [10:2]
  names: Names  [10:2]
    Ident x  [10:2]
  values: Exprs  [10:7]
    BinOp +  [10:9]
      Int 1  [10:7]
      BinOp *  [10:12]
        Int 2  [10:11]
        Int 3  [10:13]
```

A análise semântica só roda se não houver erros léxicos nem sintáticos, porque ela precisa de uma AST completa.

## Estrutura

| Arquivo | Responsabilidade |
|---|---|
| `src/lexer.c/.h` | análise léxica: scanner manual, uma função por AFD, inserção automática de `;` e tabela de símbolos inicial |
| `src/parser.c/.h` | análise sintática descendente recursiva (LL), com recuperação de erros em modo pânico |
| `src/ast.c/.h` | nós da AST, impressão indentada e liberação |
| `src/semantic.c/.h` | análise semântica: pilha de escopos, tipos, aridade, retorno, variáveis não usadas |
| `src/hashtable.c/.h` | tabela hash própria (djb2 + encadeamento), usada pelo lexer e pela semântica |
| `src/error.c/.h` | lista de erros de todas as fases |
| `src/util.c/.h` | alocação, leitura de arquivo e impressão |
| `src/main.c` | ponto de entrada e opções de linha de comando |
| `tests/` | casos de teste (ver abaixo) e `run_tests.sh` |
| `docs/gramatica.md` | gramática EBNF do subconjunto e justificativa do LL |
| `analise_lexica_go.md` | classes de tokens, ERs e AFDs |
| `docs/etapas/` | roteiro de cada etapa do trabalho |
| `go-compiler/` | projeto Eclipse antigo (não é usado pelo Makefile) |

## Subconjunto de Go suportado

- `package`, `import` (simples ou em grupo).
- Funções com parâmetros (`a, b int`) e um valor de retorno opcional; recursão e chamada de funções declaradas mais abaixo.
- `var` e `const` (globais, locais e em grupo), `:=`, atribuição simples, múltipla (`a, b = b, a`) e composta (`+=`, `<<=`…), `++` e `--`.
- `if` / `else if` / `else` com comando inicial (`if x := f(); x > 0`), as três formas de `for`, `break`, `continue`, `return` e blocos `{ }` aninhados.
- Expressões aritméticas, relacionais, lógicas e bit a bit com a precedência de Go.
- Tipos `int`, `float64`, `string`, `bool` e `rune`, constantes sem tipo (`1` vira `int` ou `float64` conforme o contexto) e conversões `int(x)`, `float64(x)`, `string(r)`.
- Embutidas `println`, `print` e `len`. Chamadas `pacote.Nome(...)` são aceitas sem verificar os argumentos.

Verificações semânticas: declaração antes do uso, redeclaração no mesmo escopo, escopos aninhados e sombreamento, tipos em declarações, atribuições, operações e condições, número e tipo dos argumentos, tipo e presença do `return`, atribuição a constante, `break`/`continue` fora de laço, variável local e import não usados, divisão por zero literal e ausência de `func main`.

O que ficou de fora está listado no fim de [`docs/gramatica.md`](docs/gramatica.md).

## Testes

```
tests/validos/         aceitos pelo compilador e pelo Go oficial
tests/erro_lexico/     um arquivo por tipo de erro léxico
tests/erro_sintatico/  um arquivo por tipo de erro sintático
tests/erro_semantico/  um arquivo por verificação semântica
tests/demo/            os 3 arquivos da apresentação ao vivo
```

Cada arquivo de erro tem linhas `// ESPERADO: <mensagem>`. O `run_tests.sh` confere o código de saída, a fase do erro e se cada mensagem esperada apareceu.

Demonstração ao vivo:

```sh
./bin/go-compiler tests/demo/1_valido.go
./bin/go-compiler tests/demo/2_erro_lexico_sintatico.go
./bin/go-compiler tests/demo/3_erro_semantico.go
```

## Etapas

O roteiro de cada fase está em [`docs/etapas/`](docs/etapas/README.md).

## Uso de IA generativa

O uso de IA neste projeto está registrado em [`docs/prompts.md`](docs/prompts.md).
