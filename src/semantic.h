/*
 * semantic.h - análise semântica sobre a AST.
 *
 * Verifica declaração antes do uso, redeclaração no mesmo escopo,
 * escopos aninhados, compatibilidade de tipos e aridade/tipos dos
 * argumentos em chamadas. Os erros vão para a lista de erros.
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include <stdio.h>

#include "ast.h"

typedef struct Sema Sema;

/* Analisa o programa. Só deve ser chamada se não houve erros sintáticos. */
Sema *semantic_check(const Node *program);
/* Imprime a tabela de símbolos com todos os símbolos declarados no programa. */
void semantic_print_symbols(const Sema *sema, FILE *out);
void semantic_free(Sema *sema);

#endif
