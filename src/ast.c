/*
 * ast.c - construção, impressão e liberação da AST.
 */
#include "ast.h"

#include <stdlib.h>

#include "util.h"

Node *node_new(NodeKind kind, const char *text, int line, int col) {
    Node *n = xcalloc(1, sizeof *n);
    n->kind = kind;
    n->text = text ? xstrdup(text) : NULL;
    n->line = line;
    n->col = col;
    n->end_line = line;
    return n;
}

void node_add(Node *parent, Node *child) {
    if (parent->nkids == parent->cap) {
        parent->cap = parent->cap ? parent->cap * 2 : 4;
        parent->kids = xrealloc(parent->kids, (size_t)parent->cap * sizeof *parent->kids);
    }
    parent->kids[parent->nkids++] = child;
}

Node *node_kid(const Node *n, int i) {
    return (n && i >= 0 && i < n->nkids) ? n->kids[i] : NULL;
}

const char *node_kind_name(NodeKind kind) {
    static const char *const names[] = {
        [N_PROGRAM] = "Program", [N_IMPORT] = "Import", [N_FUNC_DECL] = "FuncDecl",
        [N_PARAM_LIST] = "Params", [N_PARAM] = "Param", [N_TYPE] = "Type",
        [N_VAR_DECL] = "VarDecl", [N_CONST_DECL] = "ConstDecl",
        [N_IDENT_LIST] = "Names", [N_EXPR_LIST] = "Exprs", [N_BLOCK] = "Block",
        [N_SHORT_VAR_DECL] = "ShortVarDecl", [N_ASSIGN] = "Assign",
        [N_INC_DEC] = "IncDec", [N_IF] = "If", [N_FOR] = "For",
        [N_RETURN] = "Return", [N_BREAK] = "Break", [N_CONTINUE] = "Continue",
        [N_EXPR_STMT] = "ExprStmt", [N_BINARY] = "BinOp", [N_UNARY] = "UnaryOp",
        [N_CALL] = "Call", [N_SELECTOR] = "Selector", [N_IDENT] = "Ident",
        [N_INT_LIT] = "Int", [N_FLOAT_LIT] = "Float", [N_IMAG_LIT] = "Imag",
        [N_RUNE_LIT] = "Rune", [N_STRING_LIT] = "String"
    };
    return names[kind];
}

/* Rótulo do filho i, para os nós em que a posição tem significado. */
static const char *child_label(NodeKind kind, int i) {
    static const char *const if_labels[] = {"init", "cond", "then", "else"};
    static const char *const for_labels[] = {"init", "cond", "post", "body"};
    static const char *const func_labels[] = {"params", "result", "body"};
    static const char *const decl_labels[] = {"names", "type", "values"};
    static const char *const short_labels[] = {"names", "values"};
    static const char *const assign_labels[] = {"lhs", "rhs"};
    static const char *const call_labels[] = {"func", "args"};

    switch (kind) {
    case N_IF: return i < 4 ? if_labels[i] : NULL;
    case N_FOR: return i < 4 ? for_labels[i] : NULL;
    case N_FUNC_DECL: return i < 3 ? func_labels[i] : NULL;
    case N_VAR_DECL:
    case N_CONST_DECL: return i < 3 ? decl_labels[i] : NULL;
    case N_SHORT_VAR_DECL: return i < 2 ? short_labels[i] : NULL;
    case N_ASSIGN: return i < 2 ? assign_labels[i] : NULL;
    case N_CALL: return i < 2 ? call_labels[i] : NULL;
    default: return NULL;
    }
}

static void print_node(FILE *out, const Node *n, int depth, const char *label) {
    for (int i = 0; i < depth; i++) fputs("  ", out);
    if (label) fprintf(out, "%s: ", label);
    fputs(node_kind_name(n->kind), out);
    if (n->text) {
        fputc(' ', out);
        print_escaped(out, n->text);
    }
    fprintf(out, "  [%d:%d]\n", n->line, n->col);

    for (int i = 0; i < n->nkids; i++)
        if (n->kids[i]) print_node(out, n->kids[i], depth + 1, child_label(n->kind, i));
}

void ast_print(FILE *out, const Node *root) {
    if (root) print_node(out, root, 0, NULL);
}

void ast_free(Node *n) {
    if (!n) return;
    for (int i = 0; i < n->nkids; i++) ast_free(n->kids[i]);
    free(n->kids);
    free(n->text);
    free(n);
}
