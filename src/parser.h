/*
 * parser.h - analisador sintático descendente recursivo (LL).
 * A gramática (EBNF) está em docs/gramatica.md.
 */
#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "lexer.h"

/*
 * Constrói a AST a partir dos tokens. Erros sintáticos vão para a lista
 * de erros; o parser se recupera em modo pânico e continua. Sempre
 * devolve um nó Program (possivelmente incompleto se houve erros).
 */
Node *parse_program(const TokenList *tokens);

#endif
