---
title: "Analisador léxico, sintático e semântico para um subconjunto de Go"
subtitle: "Compiladores — Atividade Autoinstrucional — Profª Amanda Danielle Lima de Oliveira"
author:
  - Arthur Bazilio de Moraes
  - Natalia Rocha Barreto
  - Pedro Henrique Ferreira
date: "Dezembro de 2026"
---

# 1. Introdução

Este relatório descreve um analisador para um subconjunto da linguagem Go, escrito em C99. O programa recebe um arquivo `.go` pela linha de comando e executa as três primeiras fases de um compilador:

1. **Análise léxica:** produz a lista de tokens e uma tabela de símbolos inicial.
2. **Análise sintática:** valida o programa contra uma gramática EBNF e constrói a árvore sintática abstrata (AST).
3. **Análise semântica:** percorre a AST e verifica escopos, tipos e chamadas de função.

A saída tem a lista de tokens, a AST indentada, a tabela de símbolos, a tabela de erros (com fase, linha e coluna) e o resultado final (programa aceito ou rejeitado).

```
arquivo.go → [lexer] → tokens → [parser] → AST → [semântica] → tabela de símbolos + tabela de erros
```

O código tem cerca de 2.900 linhas em oito módulos, um `Makefile` e 33 casos de teste.

# 2. A linguagem Go e o subconjunto adotado

Go é uma linguagem compilada e estaticamente tipada, criada no Google em 2009. Três características dela afetaram diretamente o projeto:

- **Ponto e vírgula automático.** O programador quase nunca escreve `;`. O lexer insere o token no fim de uma linha quando o último token pode terminar um comando (identificador, literal, `return`, `)`, `}` etc.). Por isso o `else` precisa ficar na mesma linha do `}`.
- **Constantes sem tipo.** Um literal como `1` não tem tipo fixo: ele vira `int` ou `float64` conforme o contexto (`var f float64 = 1` é válido).
- **Rigor do compilador oficial.** Go rejeita variáveis locais e imports não usados e exige `return` em todos os caminhos de uma função que retorna valor.

## 2.1 O que o subconjunto aceita

| Categoria | Recursos |
|---|---|
| Estrutura | `package`, `import` (simples e em grupo), funções com parâmetros (`a, b int`) e um retorno opcional |
| Declarações | `var` e `const` (globais, locais e em grupo), declaração curta `:=` |
| Atribuições | simples, múltipla (`a, b = b, a`), compostas (`+=`, `<<=`, `&^=`…), `++` e `--` |
| Controle | `if` / `else if` / `else` com comando inicial, `for` nas três formas (`for {}`, `for cond {}`, `for init; cond; post {}`), `break`, `continue`, `return`, blocos aninhados |
| Expressões | aritméticas, relacionais, lógicas e bit a bit, com as 5 precedências de Go; chamadas de função; `pacote.Nome(...)` |
| Tipos | `int`, `float64`, `string`, `bool`, `rune`; conversões `int(x)`, `float64(x)`, `string(r)` |
| Embutidas | `println`, `print`, `len` |

Todos os programas da pasta `tests/validos/` também compilam com o Go oficial (`make gocheck`). Isso garante que o subconjunto é Go de verdade, e não uma linguagem parecida.

# 3. Gramática (EBNF)

Notação: `[ x ]` é opcional, `{ x }` repete zero ou mais vezes, `"x"` é terminal. Os terminais sem aspas (`identifier`, `int_lit`…) são classes de token do lexer. O `;` vem da inserção automática feita pelo lexer e é opcional antes de `)` e `}`.

```ebnf
Program     = "package" identifier ";" { ImportDecl ";" } { TopDecl ";" } .
ImportDecl  = "import" ( string_lit | "(" { string_lit ";" } ")" ) .
TopDecl     = FuncDecl | VarDecl | ConstDecl .

FuncDecl    = "func" identifier "(" [ Params ] ")" [ Type ] Block .
Params      = ParamGroup { "," ParamGroup } .
ParamGroup  = identifier { "," identifier } Type .
VarDecl     = "var"   ( VarSpec | "(" { VarSpec ";" } ")" ) .
ConstDecl   = "const" ( VarSpec | "(" { VarSpec ";" } ")" ) .
VarSpec     = IdentList [ Type ] [ "=" ExprList ] .
IdentList   = identifier { "," identifier } .
Type        = identifier .

Block       = "{" { Statement ";" } "}" .
Statement   = VarDecl | ConstDecl | IfStmt | ForStmt | ReturnStmt
            | "break" | "continue" | Block | SimpleStmt | (* vazio *) .
SimpleStmt  = ExprList ":=" ExprList
            | ExprList AssignOp ExprList
            | Expr ( "++" | "--" )
            | Expr .
AssignOp    = "=" | "+=" | "-=" | "*=" | "/=" | "%=" | "&=" | "|="
            | "^=" | "<<=" | ">>=" | "&^=" .
IfStmt      = "if" [ SimpleStmt ";" ] Expr Block [ "else" ( IfStmt | Block ) ] .
ForStmt     = "for" [ Expr | [ SimpleStmt ] ";" [ Expr ] ";" [ SimpleStmt ] ] Block .
ReturnStmt  = "return" [ ExprList ] .

Expr        = AndExpr   { "||" AndExpr } .
AndExpr     = RelExpr   { "&&" RelExpr } .
RelExpr     = AddExpr   { ( "==" | "!=" | "<" | "<=" | ">" | ">=" ) AddExpr } .
AddExpr     = MulExpr   { ( "+" | "-" | "|" | "^" ) MulExpr } .
MulExpr     = UnaryExpr { ( "*" | "/" | "%" | "<<" | ">>" | "&" | "&^" ) UnaryExpr } .
UnaryExpr   = ( "+" | "-" | "!" | "^" ) UnaryExpr | PrimaryExpr .
PrimaryExpr = Operand { "(" [ ExprList [ "," ] ] ")" | "." identifier } .
Operand     = identifier | int_lit | float_lit | imaginary_lit | rune_lit
            | string_lit | "(" Expr ")" .
ExprList    = Expr { "," Expr } .
```

Cada nível de precedência é um não-terminal. Como `MulExpr` fica abaixo de `AddExpr`, a expressão `a + b * c` só pode ser derivada como `a + (b * c)`. A repetição `{ }` no lugar da recursão à esquerda deixa os operadores associativos à esquerda: `a - b - c` é `(a - b) - c`.

# 4. Decisões de projeto

## 4.1 Organização em módulos

| Módulo | Responsabilidade |
|---|---|
| `lexer.c/.h` | scanner manual, uma função por AFD, inserção de `;`, tabela de símbolos inicial |
| `parser.c/.h` | parser descendente recursivo com recuperação de erros |
| `ast.c/.h` | nós da AST, impressão indentada, liberação de memória |
| `semantic.c/.h` | pilha de escopos, verificação de tipos e chamadas |
| `hashtable.c/.h` | tabela hash própria, usada pelo lexer e pela semântica |
| `error.c/.h` | lista única de erros das três fases |
| `util.c/.h` | alocação com verificação, leitura de arquivo, impressão |
| `main.c` | linha de comando e encadeamento das fases |

O `Makefile` compila cada `.c` em `build/` e usa `-MMD -MP` para gerar as dependências dos `.h`: quando um cabeçalho muda, só os arquivos que o incluem são recompilados. A compilação usa `-std=c99 -Wall -Wextra -pedantic` e não gera nenhum aviso no gcc nem no clang.

## 4.2 Análise léxica

O scanner foi escrito à mão a partir dos AFDs documentados em `analise_lexica_go.md`. As decisões principais foram:

- **Despacho pelo primeiro caractere.** Letra ou `_` chama o AFD de identificador; dígito, ou `.` seguido de dígito, chama o de número; `"`, `` ` `` e `'` chamam os de string, string crua e runa.
- **Um único autômato para números.** Inteiro, float e imaginário compartilham o começo (`3`, `3.5`, `3i`), então são reconhecidos juntos. O tipo final depende de onde a leitura parou.
- **Maximal munch.** A tabela de operadores está ordenada do mais longo para o mais curto, de modo que `<<=` é testado antes de `<<` e de `<`.
- **Palavras reservadas.** O lexer reconhece um identificador e depois consulta a tabela das 25 palavras reservadas, em vez de implementar a trie.
- **Inserção de `;`.** O lexer guarda se o último token permite o `;` e decide ao encontrar `\n`. Isso não cabe numa expressão regular porque depende do token anterior.
- **Tabela de símbolos inicial.** Guarda cada identificador com a primeira ocorrência (linha e coluna) e o número de ocorrências.
- **Colunas em UTF-8.** Bytes de continuação não contam como coluna, então `'é'` ocupa uma coluna.

Os erros léxicos (caractere inválido, string, runa ou comentário não terminados, número malformado, escape inválido) são registrados com linha e coluna, e a leitura continua.

## 4.3 Análise sintática: por que LL

Escolhemos um **parser descendente recursivo (LL)**, escrito à mão, pelos seguintes motivos:

1. A gramática fica LL(1) com duas transformações: trocar a recursão à esquerda das expressões por repetição e fatorar o prefixo comum dos comandos simples. As quatro formas de `SimpleStmt` começam com uma lista de expressões, e o token seguinte (`:=`, `=`, `++` ou nenhum) decide qual delas é.
2. Cada regra da gramática vira uma função C (`parse_if`, `parse_for`, `parse_binary`…). O código acompanha a gramática regra por regra, o que facilita escrever, depurar e explicar.
3. As mensagens de erro saem precisas, porque em cada ponto o parser sabe o que esperava: "esperado '{' para abrir o bloco do if, encontrado 'println'".
4. Um parser LR exigiria montar as tabelas ACTION/GOTO à mão ou usar um gerador como o Bison, que o enunciado não permite.

**Recuperação de erros (modo pânico).** No primeiro erro, o parser liga uma flag que silencia os erros seguintes, evitando cascatas. No fim do comando, ele descarta tokens até um ponto seguro (`;` ou o `}` do bloco, contando chaves aninhadas) e volta ao normal. No nível do pacote, o ponto seguro é a próxima declaração (`func`, `var`, `const`). Todos os laços garantem progresso, então o parser nunca trava, mesmo com entradas sem sentido (testamos com um executável binário como entrada).

## 4.4 AST

Todos os nós usam a mesma `struct`: um tipo (`NodeKind`), um texto opcional (nome, operador ou lexema) e uma lista ordenada de filhos. Cada posição de filho tem significado fixo. Num `If`, por exemplo, o filho 0 é o init, o 1 a condição, o 2 o bloco e o 3 o else, e filhos ausentes ficam como `NULL`. A representação é simples de construir no parser e permite uma única função recursiva de impressão e uma única de liberação.

A AST guarda só o que tem significado: parênteses, `;` e os níveis intermediários de precedência não aparecem. A impressão usa dois espaços por nível e rótulos nos filhos posicionais:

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

## 4.5 Análise semântica

**Tabela de símbolos com escopos.** É uma pilha de tabelas hash:

| Nível | Conteúdo |
|---|---|
| 0, universo | `int`, `float64`, `string`, `bool`, `rune`, `true`, `false`, `nil`, `println`, `print`, `len` |
| 1, pacote | funções, variáveis e constantes globais, imports |
| 2, função | parâmetros e corpo, no mesmo escopo, como em Go |
| 3 em diante | blocos aninhados (`if`, `for`, `{ }`) |

Declarar insere só no topo da pilha, e se o nome já existe no topo o erro é de redeclaração. Usar procura do topo até a base, e se o nome não aparece em nenhum nível o erro é de símbolo não declarado. Entrar num bloco empilha uma tabela, e sair desempilha.

**Três passadas sobre o pacote:**

1. imports e assinaturas de todas as funções, para que uma função possa chamar outra declarada mais abaixo, como Go permite;
2. variáveis e constantes globais;
3. corpos das funções.

**Tipos.** A função `check_expr` devolve o tipo de cada expressão. Literais começam sem tipo (`untyped int`, `untyped float`, `untyped rune`) e se ajustam ao outro operando ou ao destino. Um tipo especial `inválido` marca expressões que já geraram erro, para que um único erro não gere outros em cascata.

**Verificações implementadas:**

| Obrigatórias (enunciado) | Extras (fiéis ao Go) |
|---|---|
| declaração antes do uso | variável local declarada e não usada |
| compatibilidade de tipos em atribuições e expressões | import não usado |
| redeclaração no mesmo escopo | função com retorno que termina sem `return` |
| escopos aninhados (sombreamento) | tipo e quantidade de valores no `return` |
| aridade e tipos dos argumentos | condição de `if`/`for` precisa ser `bool` |
| | `break`/`continue` fora de laço |
| | atribuição a constante, `++` em não numérico |
| | divisão por zero literal, ausência de `func main` |

## 4.6 Estruturas de dados próprias

- **Tabela hash:** função de hash djb2 (`h = h × 33 + c`), encadeamento separado e redimensionamento quando a ocupação passa de 75%. As entradas também formam uma lista na ordem de inserção, para imprimir as tabelas numa ordem previsível.
- **Listas dinâmicas:** vetores que dobram de capacidade, usados para tokens, filhos da AST, erros e símbolos.
- **Pilha:** os escopos são uma lista ligada pelo campo `parent`.

Nenhuma biblioteca externa é usada, só a biblioteca padrão de C.

# 5. Validação

| Verificação | Como | Resultado |
|---|---|---|
| Casos de teste | `make test`: 33 arquivos em `validos`, `erro_lexico`, `erro_sintatico`, `erro_semantico`, `demo` | 33/33 |
| Testes válidos são Go de verdade | `make gocheck` (Go 1.25 oficial) | todos aceitos |
| Testes de erro também falham no Go | `go vet` / `go build` em cada arquivo de erro | todos rejeitados |
| Avisos de compilação | `-std=c99 -Wall -Wextra -pedantic`, gcc e clang | nenhum |
| Comportamento indefinido | UBSan (`make sanitize SAN=undefined`) | nenhum |
| Vazamento de memória | `leaks` do macOS (`make leaks`) | 0 bytes |
| Entradas inválidas | arquivo vazio, diretório, executável binário, arquivo inexistente | sem travar, com mensagem |

Cada arquivo de erro tem linhas `// ESPERADO: <mensagem>`. O script `tests/run_tests.sh` confere o código de saída, se há erro da fase certa e se cada mensagem esperada apareceu.

# 6. Dificuldades encontradas

<!-- Revisem esta seção com as dificuldades reais do grupo. -->

- **Inserção automática de `;`.** Foi o ponto mais delicado do lexer, porque depende do token anterior e não do lexema atual. Um erro aqui quebra o parser inteiro: o `else` em nova linha, por exemplo, precisa virar erro sintático, como no Go.
- **Literais numéricos.** Inteiro, float, imaginário, hexadecimal, binário e octal compartilham prefixos (`0`, `0x`, `09.5` válido e `09` inválido). Juntá-los num só autômato exigiu cuidado com os estados finais.
- **Recuperação de erros sem cascata.** Depois de um erro sintático, continuar a análise do ponto exato do erro gera vários erros falsos. A solução foi o modo pânico: silenciar erros até um ponto seguro, contando chaves para não sair do bloco errado.
- **Constantes sem tipo.** Sem esse conceito, programas Go válidos como `var r float64 = 2` ou `pi * raio` (com `pi` constante e `raio` float64) seriam rejeitados por tipos incompatíveis.
- **Variáveis não usadas.** Para que os testes válidos também compilassem no Go oficial, foi preciso implementar essa regra, que o enunciado não pede.
- **Ferramentas no macOS.** O AddressSanitizer trava ao iniciar na versão atual do macOS, então a verificação de memória foi feita com UBSan e com a ferramenta `leaks`.

# 7. Limitações

- **Tipos:** só `int`, `float64`, `string`, `bool` e `rune`. Não há ponteiros, arrays, slices, maps, structs, interfaces, canais nem declarações `type`.
- **Funções:** um único valor de retorno, sem funções anônimas, sem métodos e sem funções usadas como valor.
- **Comandos:** não há `switch`, `select`, `go`, `defer`, `goto`, `fallthrough` nem `range`.
- **Pacotes:** chamadas `pacote.Nome(...)` (como `fmt.Println`) são aceitas, mas os argumentos e o retorno não são verificados, porque não lemos as definições dos pacotes. Não há apelidos em `import`.
- **Constantes:** os valores não são calculados. Por isso `int(2.5)` não é rejeitado e a divisão por zero só é detectada com o literal `0`.
- **Lexer:** não aceita `_` dentro de números (`1_000`), letras Unicode em identificadores nem floats hexadecimais (`0x1p-2`).
- **Regra de terminação** (`return` ausente): versão simplificada da regra de Go, que considera `return`, `if/else` com os dois ramos terminando e `for` sem condição e sem `break`.

O parser reconhece a maioria desses recursos e informa "não é suportado neste subconjunto" em vez de um erro genérico.

# 8. Como compilar e executar

```sh
make                                      # gera bin/go-compiler
./bin/go-compiler tests/demo/1_valido.go  # saída completa
./bin/go-compiler -n arquivo.go           # sem a lista de tokens
./bin/go-compiler -q arquivo.go           # só erros e resultado
make test                                 # todos os casos de teste
```

Código de saída: 0 para programa aceito, 1 para erros de compilação e 2 para erro de uso.

# 9. Declaração de uso de IA generativa

<!-- Completem com o registro de docs/prompts.md. -->

**Ferramentas:** Claude Code e Kiro (assistentes de programação baseados em modelos da Anthropic).

**Finalidades:**

- converter o PDF da análise léxica em Markdown, com os AFDs em diagramas;
- escrever os roteiros das etapas (`docs/etapas/`);
- gerar a implementação dos módulos em C, o `Makefile` e os casos de teste;
- revisar e redigir a documentação (README, gramática, este relatório).

Todos os prompts estão registrados em `docs/prompts.md`.

**Como o código foi validado:** pelos testes automatizados e pela comparação com o compilador Go oficial descritos na seção 5, por ferramentas de análise de memória e pela leitura e revisão do código por todos os integrantes. Cada integrante estudou o módulo que apresenta (léxico, sintático ou semântico) para poder explicá-lo na arguição.

# Referências

- *The Go Programming Language Specification*. https://go.dev/ref/spec
- AHO, A. V.; LAM, M. S.; SETHI, R.; ULLMAN, J. D. *Compiladores: princípios, técnicas e ferramentas*. 2. ed. Pearson, 2008.
- BERNSTEIN, D. J. Função de hash djb2. http://www.cse.yorku.ca/~oz/hash.html
