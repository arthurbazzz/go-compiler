# Etapa 3: Árvore sintática abstrata (AST)

## O que o enunciado exige

- Construir a AST e percorrê-la.
- Saída da AST em formato **indentado**.

## Como chegar lá

1. **AST ≠ árvore de derivação.** Não guarde parênteses, `;` ou regras intermediárias de precedência. Guarde só o que tem significado (operador e operandos, condição e blocos…).
2. **Defina os tipos de nó** num `enum` (`NODE_VAR_DECL`, `NODE_ASSIGN`, `NODE_BINOP`, `NODE_IF`, `NODE_FOR`, `NODE_CALL`, `NODE_IDENT`, `NODE_INT_LIT`…).
3. **Escolha a representação.** Duas opções comuns:
   - nó genérico com lista de filhos (mais simples);
   - `struct` com `union` por tipo de nó (mais tipado).
   ```c
   typedef struct Node {
       NodeKind kind;
       int line;
       /* filhos ou union... */
   } Node;
   ```
4. **Construtores** (`new_binop`, `new_if`…) chamados pelo parser.
5. **Impressão indentada:** uma função recursiva com parâmetro `depth`, que imprime `2*depth` espaços antes de cada nó.
6. **Liberação de memória:** um `ast_free` recursivo.

## Como validar

- `x := 1 + 2 * 3` imprime algo como:
  ```
  ShortVarDecl x
    BinOp +
      Int 1
      BinOp *
        Int 2
        Int 3
  ```
- Rodar com `valgrind` ou `-fsanitize=address` não acusa vazamentos.
