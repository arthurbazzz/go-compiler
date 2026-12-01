/*
 * error.h - lista global de erros de compilação (léxicos, sintáticos e
 * semânticos). Os erros são acumulados em vez de abortar no primeiro.
 */
#ifndef ERROR_H
#define ERROR_H

#include <stdio.h>

typedef enum {
    PHASE_LEXICAL,
    PHASE_SYNTAX,
    PHASE_SEMANTIC
} Phase;

#ifdef __GNUC__
#define PRINTF_LIKE(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define PRINTF_LIKE(fmt, args)
#endif

void error_report(Phase phase, int line, int col, const char *fmt, ...) PRINTF_LIKE(4, 5);
int error_count(void);
int error_count_phase(Phase phase);
/* Imprime a tabela de erros ordenada por linha e coluna. */
void error_print_table(FILE *out);
void error_free_all(void);

#endif
