# Gramática do subconjunto de Go (EBNF)

Notação: `=` define uma regra, `|` separa alternativas, `[ x ]` é opcional, `{ x }` repete zero ou mais vezes, `"x"` é um terminal e `.` termina a regra. Terminais em minúsculas sem aspas (`identifier`, `int_lit`…) são classes de token do lexer ([`analise_lexica_go.md`](../analise_lexica_go.md)).

O `;` que aparece na gramática quase nunca é digitado: o lexer o insere no fim da linha (seção 4 de `analise_lexica_go.md`). Antes de `)` e `}` ele é opcional.

## Programa e declarações

```ebnf
Program     = "package" identifier ";"
              { ImportDecl ";" }
              { TopDecl ";" } .

ImportDecl  = "import" ( string_lit | "(" { string_lit ";" } ")" ) .

TopDecl     = FuncDecl | VarDecl | ConstDecl .

FuncDecl    = "func" identifier "(" [ Params ] ")" [ Type ] Block .
Params      = ParamGroup { "," ParamGroup } .
ParamGroup  = identifier { "," identifier } Type .        (* a, b int *)

VarDecl     = "var"   ( VarSpec | "(" { VarSpec ";" } ")" ) .
ConstDecl   = "const" ( VarSpec | "(" { VarSpec ";" } ")" ) .
VarSpec     = IdentList [ Type ] [ "=" ExprList ] .         (* tipo ou valor: pelo menos um *)
IdentList   = identifier { "," identifier } .

Type        = identifier .                                  (* int, float64, string, bool, rune *)
```

## Comandos

```ebnf
Block       = "{" { Statement ";" } "}" .

Statement   = VarDecl | ConstDecl
            | IfStmt | ForStmt | ReturnStmt
            | "break" | "continue"
            | Block
            | SimpleStmt
            | (* vazio *) .

SimpleStmt  = ExprList ":=" ExprList                        (* declaração curta *)
            | ExprList AssignOp ExprList                    (* atribuição *)
            | Expr ( "++" | "--" )
            | Expr .                                        (* chamada de função *)

AssignOp    = "=" | "+=" | "-=" | "*=" | "/=" | "%="
            | "&=" | "|=" | "^=" | "<<=" | ">>=" | "&^=" .

IfStmt      = "if" [ SimpleStmt ";" ] Expr Block
              [ "else" ( IfStmt | Block ) ] .

ForStmt     = "for" [ ForHeader ] Block .
ForHeader   = Expr                                          (* for cond { } *)
            | [ SimpleStmt ] ";" [ Expr ] ";" [ SimpleStmt ] . (* for init; cond; post { } *)

ReturnStmt  = "return" [ ExprList ] .
```

As quatro formas de `SimpleStmt` começam do mesmo jeito (uma lista de expressões). O parser lê a lista primeiro e decide pelo token seguinte (`:=`, operador de atribuição, `++`/`--` ou nenhum), o que equivale a fatorar o prefixo comum.

## Expressões

Um não-terminal por nível de precedência, do menor para o maior. A repetição `{ }` no lugar da recursão à esquerda deixa os operadores associativos à esquerda (`a - b - c` = `(a - b) - c`).

```ebnf
Expr        = AndExpr  { "||" AndExpr } .                              (* nível 1 *)
AndExpr     = RelExpr  { "&&" RelExpr } .                              (* nível 2 *)
RelExpr     = AddExpr  { ( "==" | "!=" | "<" | "<=" | ">" | ">=" ) AddExpr } .  (* nível 3 *)
AddExpr     = MulExpr  { ( "+" | "-" | "|" | "^" ) MulExpr } .        (* nível 4 *)
MulExpr     = UnaryExpr { ( "*" | "/" | "%" | "<<" | ">>" | "&" | "&^" ) UnaryExpr } . (* nível 5 *)

UnaryExpr   = ( "+" | "-" | "!" | "^" ) UnaryExpr
            | PrimaryExpr .

PrimaryExpr = Operand { Call | Selector } .
Call        = "(" [ ExprList [ "," ] ] ")" .
Selector    = "." identifier .                              (* só pacote.Nome, ex.: fmt.Println *)

Operand     = identifier
            | int_lit | float_lit | imaginary_lit | rune_lit | string_lit
            | "(" Expr ")" .

ExprList    = Expr { "," Expr } .
```

Como `MulExpr` fica abaixo de `AddExpr`, `a + b * c` só pode ser derivado como `a + (b * c)`: a gramática garante a precedência sem regra extra.

## Por que LL (descendente recursivo)

- A gramática acima é LL(1) depois de duas transformações: eliminar a recursão à esquerda das expressões (trocada por `{ }`) e fatorar o prefixo comum de `SimpleStmt`.
- Cada regra vira uma função C (`parse_if`, `parse_for`, `parse_binary`…). O código segue a gramática linha por linha, o que facilita escrever à mão, depurar e explicar.
- As mensagens de erro saem naturais, porque o parser sabe exatamente o que esperava em cada ponto ("esperado '{' para abrir o bloco do if").
- Um parser LR exigiria montar tabelas ACTION/GOTO à mão ou usar um gerador (Bison), que o enunciado não permite.

## Fora do subconjunto

Ponteiros, arrays, slices, maps, structs, interfaces, métodos, funções anônimas, múltiplos valores de retorno, `switch`, `select`, `go`, `defer`, `goto`, `range`, declarações `type` e apelidos em `import`. O parser reconhece a maioria desses casos e reporta "não é suportado neste subconjunto" em vez de um erro genérico.
