# Etapa 1: Análise léxica

Base teórica: [`analise_lexica_go.md`](../../analise_lexica_go.md) (classes de tokens, ERs e AFDs).

## O que o enunciado exige

- Scanner **escrito à mão**, sem Lex/Flex.
- Reconhecer pelo menos: identificadores, palavras-chave, literais numéricos, literais de texto, operadores, delimitadores e comentários.
- Erros léxicos com **linha e coluna**.
- Tabela de símbolos inicial, com **tabela hash própria**.

## Como chegar lá

1. **Defina o token.** Um `enum` com as classes de token e uma `struct` com tipo, lexema, linha e coluna.
   ```c
   typedef struct {
       TokenType type;
       char     *lexeme;
       int       line, col;
   } Token;
   ```
2. **Leitor de caracteres.** Duas funções auxiliares, `peek()` (olha sem consumir) e `advance()` (consome e atualiza linha e coluna), resolvem quase todo o lookahead.
3. **Uma função por AFD.** `scan_identifier`, `scan_number`, `scan_string`, `scan_rune`, `scan_operator`… Cada estado do AFD vira um `if`/`switch` ou um laço. O estado final é onde a função retorna o token.
4. **Despacho pelo primeiro caractere.** Em `next_token()`, olhe o caractere atual e chame o AFD certo (letra → identificador, dígito ou `.` seguido de dígito → número, `"` → string…).
5. **Maximal munch.** Sempre tente o operador mais longo antes (`<<=` antes de `<<` antes de `<`).
6. **Palavra reservada × identificador.** Reconheça como identificador e depois consulte uma tabela com as 25 palavras.
7. **Inserção de `;`.** Guarde o último token emitido. Ao ler `\n`, decida se ele vira `;` (regras na seção 4 do `analise_lexica_go.md`).
8. **Erros.** Caractere inválido, string ou runa não fechada, comentário de bloco sem `*/`. Informe linha e coluna e **continue** a leitura.
9. **Tabela de símbolos.** Hash com encadeamento (pesquise *djb2* para a função de hash). Nesta etapa, basta guardar o lexema e onde ele apareceu pela primeira vez.

## Como validar

- Faça um modo que só imprime a lista de tokens (`tipo  lexema  linha:col`).
- Teste os casos de borda: `0x`, `1e`, `.5`, `..`, `a<<=b`, `/* ** */`, `'ab'`, string sem fechar.
- Compare os tokens de cada teste com o que você espera, escrito à mão.

## Perguntas para a arguição

- Como o AFD de `LIT_FLOAT` virou código?
- Por que a inserção de `;` não cabe numa ER?
