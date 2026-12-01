/*
 * main.c - ponto de entrada do compilador.
 *
 * Fluxo: arquivo.go -> [lexer] -> tokens -> [parser] -> AST
 *        -> [semântica] -> tabela de símbolos + tabela de erros
 *
 * Código de saída: 0 = programa aceito, 1 = erros de compilação,
 * 2 = erro de uso (argumentos, arquivo inexistente).
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "error.h"
#include "hashtable.h"
#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "util.h"

static void usage(const char *prog) {
    fprintf(stderr,
            "uso: %s [opções] <arquivo.go>\n"
            "\n"
            "opções:\n"
            "  -n, --no-tokens  esconde a lista de tokens e a tabela de símbolos léxica\n"
            "  -q, --quiet      mostra apenas a tabela de erros e o resultado\n"
            "  -h, --help       mostra esta ajuda\n",
            prog);
}

static void section(const char *title) {
    printf("\n== %s ==\n", title);
}

int main(int argc, char **argv) {
    int show_tokens = 1, quiet = 0;
    const char *path = NULL;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-n") || !strcmp(a, "--no-tokens")) {
            show_tokens = 0;
        } else if (!strcmp(a, "-t") || !strcmp(a, "--tokens")) {
            show_tokens = 1; /* já é o padrão; aceito por compatibilidade */
        } else if (!strcmp(a, "-q") || !strcmp(a, "--quiet")) {
            quiet = 1;
        } else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            usage(argv[0]);
            return 0;
        } else if (a[0] == '-') {
            fprintf(stderr, "erro: opção desconhecida '%s'\n", a);
            usage(argv[0]);
            return 2;
        } else if (path) {
            fprintf(stderr, "erro: informe apenas um arquivo\n");
            return 2;
        } else {
            path = a;
        }
    }
    if (!path) {
        usage(argv[0]);
        return 2;
    }

    size_t len = 0;
    char *src = read_file(path, &len);
    if (!src) {
        fprintf(stderr, "erro: não foi possível ler '%s': %s\n", path, strerror(errno));
        return 2;
    }
    printf("Arquivo: %s\n", path);

    /* 1. análise léxica */
    TokenList tokens = {NULL, 0, 0};
    HashTable *lex_symbols = ht_create(64);
    lexer_run(src, len, &tokens, lex_symbols);
    if (show_tokens && !quiet) {
        section("Tokens");
        token_list_print(&tokens, stdout);
        section("Tabela de símbolos (léxica)");
        lexer_print_symbols(lex_symbols, stdout);
    }

    /* 2. análise sintática + AST */
    Node *ast = parse_program(&tokens);
    if (!quiet) {
        section("Árvore sintática abstrata (AST)");
        ast_print(stdout, ast);
    }

    /* 3. análise semântica (só se a AST estiver completa) */
    Sema *sema = NULL;
    if (error_count() == 0) {
        sema = semantic_check(ast);
        if (!quiet) {
            section("Tabela de símbolos");
            semantic_print_symbols(sema, stdout);
        }
    } else if (!quiet) {
        section("Tabela de símbolos");
        puts("(análise semântica não executada: corrija antes os erros léxicos e sintáticos)");
    }

    section("Tabela de erros");
    error_print_table(stdout);

    int total = error_count();
    if (total == 0)
        printf("\nResultado: programa aceito\n");
    else
        printf("\nResultado: programa rejeitado (%d erro(s): %d léxico(s), %d sintático(s), %d semântico(s))\n",
               total, error_count_phase(PHASE_LEXICAL), error_count_phase(PHASE_SYNTAX),
               error_count_phase(PHASE_SEMANTIC));

    semantic_free(sema);
    ast_free(ast);
    ht_free(lex_symbols, free);
    token_list_free(&tokens);
    free(src);
    error_free_all();
    return total == 0 ? 0 : 1;
}
