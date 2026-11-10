# Etapa 4: Análise semântica

## O que o enunciado exige

Percorrer a AST verificando:

- declaração antes do uso;
- compatibilidade de tipos em atribuições e expressões;
- redeclaração no mesmo escopo;
- escopos aninhados;
- aridade e tipos dos argumentos em chamadas de função.

Erros com **linha e descrição**. Saída: tabela de símbolos e tabela de erros.

## Como chegar lá

1. **Tabela de símbolos com escopos:** uma **pilha** de tabelas hash. Entrar num bloco empilha uma tabela; sair desempilha.
   - Declarar: insere só no topo. Se já existe **no topo**, é redeclaração.
   - Usar: procura do topo até a base. Se não achar em nenhuma, a variável não foi declarada.
2. **Símbolo:** nome, categoria (variável/função), tipo, linha. Para funções, guarde também a lista de tipos dos parâmetros e o tipo de retorno.
3. **Duas passadas** (ideia útil): a primeira registra todas as funções do pacote, a segunda verifica os corpos. Assim uma função pode chamar outra declarada depois dela, como Go permite.
4. **Tipos de expressão:** uma função recursiva `Type check_expr(Node *n)` que devolve o tipo do nó. Em `BinOp`, compare os tipos dos dois lados. Em relacionais, o resultado é `bool`.
5. **Chamadas:** compare a quantidade de argumentos e o tipo de cada um com os parâmetros guardados.
6. **Predeclarados:** cadastre `int`, `float64`, `string`, `bool`, `true`, `false`, `nil` e, se usarem, `len`/`println` no escopo global (universo).
7. **Erros:** acumule numa lista em vez de abortar no primeiro.

## Como validar

Cada verificação precisa de um teste próprio:

```go
y = 1            // y não declarado
var a int = "x"  // tipos incompatíveis
var b int; var b int  // redeclaração
f(1, 2)          // f espera 1 argumento
```

## Perguntas para a arguição

- Por que a tabela de símbolos é uma pilha de hashes?
- Como vocês tratam o `:=`, que declara e infere o tipo?
