/*
 * error.c - lista global de erros de compilação.
 */
#include "error.h"

#include <stdarg.h>
#include <stdlib.h>

#include "util.h"

typedef struct {
    Phase phase;
    int line, col;
    char *msg;
    size_t seq; /* ordem de chegada, para desempate na ordenação */
} CompileError;

static CompileError *errors = NULL;
static size_t nerrors = 0, caperrors = 0;

void error_report(Phase phase, int line, int col, const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);

    if (nerrors == caperrors) {
        caperrors = caperrors ? caperrors * 2 : 16;
        errors = xrealloc(errors, caperrors * sizeof *errors);
    }
    errors[nerrors].phase = phase;
    errors[nerrors].line = line;
    errors[nerrors].col = col;
    errors[nerrors].msg = xstrdup(buf);
    errors[nerrors].seq = nerrors;
    nerrors++;
}

int error_count(void) {
    return (int)nerrors;
}

int error_count_phase(Phase phase) {
    int n = 0;
    for (size_t i = 0; i < nerrors; i++)
        if (errors[i].phase == phase) n++;
    return n;
}

static const char *phase_name(Phase phase) {
    switch (phase) {
    case PHASE_LEXICAL: return "lexico";
    case PHASE_SYNTAX: return "sintatico";
    case PHASE_SEMANTIC: return "semantico";
    }
    return "?";
}

static int compare_errors(const void *a, const void *b) {
    const CompileError *x = a, *y = b;
    if (x->line != y->line) return x->line < y->line ? -1 : 1;
    if (x->col != y->col) return x->col < y->col ? -1 : 1;
    return x->seq < y->seq ? -1 : (x->seq > y->seq);
}

void error_print_table(FILE *out) {
    if (nerrors == 0) {
        fputs("Nenhum erro encontrado.\n", out);
        return;
    }
    qsort(errors, nerrors, sizeof *errors, compare_errors);
    fprintf(out, "%-10s %-10s %s\n", "LINHA:COL", "FASE", "MENSAGEM");
    for (size_t i = 0; i < nerrors; i++) {
        char pos[32];
        snprintf(pos, sizeof pos, "%d:%d", errors[i].line, errors[i].col);
        fprintf(out, "%-10s %-10s %s\n", pos, phase_name(errors[i].phase), errors[i].msg);
    }
}

void error_free_all(void) {
    for (size_t i = 0; i < nerrors; i++) free(errors[i].msg);
    free(errors);
    errors = NULL;
    nerrors = caperrors = 0;
}
