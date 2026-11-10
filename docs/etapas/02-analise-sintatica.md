# Etapa 2: Análise sintática

## O que o enunciado exige

- Parser que consome os tokens do lexer.
- LL (descendente) ou LR (ascendente), com a **escolha justificada** no relatório.
- Gramática formal (BNF/EBNF) de um subconjunto de Go com pelo menos: declarações de variáveis, atribuições, expressões aritméticas e relacionais, condicionais, repetição e chamadas de função.
- Erros com mensagem clara. O programa não pode travar.

## Como chegar lá

1. **Defina o subconjunto.** Escreva primeiro programas Go de exemplo que vocês querem aceitar (`package`, `func`, `var`, `:=`, `if/else`, `for`, `return`, chamadas). A gramática sai deles.
2. **Escreva a gramática em EBNF** num arquivo (ex.: `docs/gramatica.md`). Exemplo de estilo:
   ```ebnf
   IfStmt = "if" Expression Block [ "else" ( IfStmt | Block ) ] .
   ```
3. **Para LL (descendente recursivo, recomendado para escrever à mão):**
   - elimine recursão à esquerda;
   - fatore prefixos comuns;
   - trate precedência com **um nível de regra por precedência** (`||` → `&&` → relacionais → `+ -` → `* /` → unário → primário).
   - Cada não-terminal vira uma função:
   ```c
   static Node *parse_if_stmt(Parser *p);
   ```
4. **Funções auxiliares:** `match(tipo)` consome o token se for o esperado. `expect(tipo, "mensagem")` faz o mesmo e, se não for, reporta o erro.
5. **Recuperação mínima (*panic mode*):** ao achar erro, descarte tokens até um ponto seguro (`;`, `}`) e continue.

## Como validar

- Um programa válido gera a AST (ou "programa aceito").
- `if x > 0 {` sem fechar gera uma mensagem com a linha, não um *segfault*.
- `a + b * c` agrupa como `a + (b * c)`.

## Perguntas para a arguição

- Por que LL e não LR (ou vice-versa)?
- Como a gramática garante a precedência de `*` sobre `+`?
