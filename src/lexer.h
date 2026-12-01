/*
 * lexer.h - analisador léxico (scanner escrito à mão, sem Lex/Flex).
 */
#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>
#include <stdio.h>

#include "hashtable.h"

/* Classes de token (seção 1 de analise_lexica_go.md). */
typedef enum {
    TK_KEYWORD,   /* PALAVRA_RESERVADA */
    TK_IDENT,     /* IDENTIFICADOR */
    TK_INT,       /* LIT_INT */
    TK_FLOAT,     /* LIT_FLOAT */
    TK_IMAG,      /* LIT_IMAGINARIO */
    TK_RUNE,      /* LIT_RUNA */
    TK_STRING,    /* LIT_STRING (interpretada ou crua) */
    TK_OPERATOR,  /* OPERADOR */
    TK_DELIMITER, /* DELIMITADOR */
    TK_EOF
} TokenType;

typedef struct {
    TokenType type;
    char *lexeme;
    int line, col;
    int implicit; /* 1 se for um ';' inserido automaticamente no fim da linha */
} Token;

typedef struct {
    Token *items;
    size_t count, cap;
} TokenList;

/* Entrada da tabela de símbolos inicial (léxica). A chave é o lexema. */
typedef struct {
    int line, col;   /* primeira ocorrência */
    int occurrences;
} LexSymbol;

/*
 * Varre src inteiro e preenche 'out' com os tokens (o último é sempre
 * TK_EOF). Cada identificador é registrado em 'symtab' (valores LexSymbol*).
 * Erros léxicos vão para a lista de erros e a leitura continua.
 */
void lexer_run(const char *src, size_t len, TokenList *out, HashTable *symtab);

int lexer_is_keyword(const char *s);
const char *token_type_name(TokenType type);
void token_list_print(const TokenList *list, FILE *out);
void lexer_print_symbols(const HashTable *symtab, FILE *out);
void token_list_free(TokenList *list);

#endif
