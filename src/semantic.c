/*
 * semantic.c - análise semântica.
 *
 * Tabela de símbolos com escopos: uma pilha de tabelas hash.
 *   nível 0: universo (int, string, true, println...)
 *   nível 1: pacote (funções, variáveis globais, imports)
 *   nível 2: parâmetros e corpo de uma função
 *   nível 3+: blocos aninhados (if, for, { })
 * Declarar insere no topo (se já existe no topo: redeclaração).
 * Usar procura do topo até a base (se não acha: não declarado).
 *
 * Passadas sobre o pacote:
 *   1. imports e assinaturas de todas as funções (permite chamar uma
 *      função declarada mais abaixo, como Go permite);
 *   2. variáveis e constantes globais;
 *   3. corpos das funções.
 */
#include "semantic.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "hashtable.h"
#include "util.h"

/* ---------- tipos ---------- */

/*
 * Constantes literais começam "sem tipo" (untyped), como em Go: 1 pode
 * virar int ou float64 conforme o contexto. TY_ANY é o resultado de
 * funções de pacotes importados (fmt.Println...), que não verificamos.
 */
typedef enum {
    TY_INVALID,      /* erro já reportado: não gera erros em cascata */
    TY_VOID,         /* função sem retorno */
    TY_INT,
    TY_FLOAT64,
    TY_STRING,
    TY_BOOL,
    TY_RUNE,
    TY_UNTYPED_INT,  /* a ordem dos três untyped importa em unify() */
    TY_UNTYPED_RUNE,
    TY_UNTYPED_FLOAT,
    TY_NIL,
    TY_ANY
} Type;

static const char *type_name(Type t) {
    switch (t) {
    case TY_INVALID: return "inválido";
    case TY_VOID: return "sem valor";
    case TY_INT: return "int";
    case TY_FLOAT64: return "float64";
    case TY_STRING: return "string";
    case TY_BOOL: return "bool";
    case TY_RUNE: return "rune";
    case TY_UNTYPED_INT: return "untyped int";
    case TY_UNTYPED_RUNE: return "untyped rune";
    case TY_UNTYPED_FLOAT: return "untyped float";
    case TY_NIL: return "nil";
    case TY_ANY: return "externo";
    }
    return "?";
}

static int is_untyped(Type t) {
    return t == TY_UNTYPED_INT || t == TY_UNTYPED_RUNE || t == TY_UNTYPED_FLOAT;
}

static int is_integer(Type t) {
    return t == TY_INT || t == TY_RUNE || t == TY_UNTYPED_INT || t == TY_UNTYPED_RUNE;
}

static int is_numeric(Type t) {
    return is_integer(t) || t == TY_FLOAT64 || t == TY_UNTYPED_FLOAT;
}

/* Tipo que uma constante sem tipo recebe em "x := 1" ou "var x = 1.5". */
static Type default_type(Type t) {
    switch (t) {
    case TY_UNTYPED_INT: return TY_INT;
    case TY_UNTYPED_RUNE: return TY_RUNE;
    case TY_UNTYPED_FLOAT: return TY_FLOAT64;
    default: return t;
    }
}

/* Um valor do tipo src pode ser guardado numa variável do tipo dst? */
static int assignable(Type dst, Type src) {
    if (dst == TY_INVALID || src == TY_INVALID || dst == TY_ANY || src == TY_ANY) return 1;
    if (dst == src) return 1;
    if (src == TY_UNTYPED_INT || src == TY_UNTYPED_RUNE)
        return dst == TY_INT || dst == TY_FLOAT64 || dst == TY_RUNE;
    if (src == TY_UNTYPED_FLOAT) return dst == TY_FLOAT64;
    return 0;
}

/* Tipo comum dos dois operandos de uma operação binária. */
static Type unify(Type a, Type b, int *ok) {
    *ok = 1;
    if (a == TY_ANY || b == TY_ANY) return TY_ANY;
    if (a == b) return a;
    if (is_untyped(a) && is_untyped(b)) return a > b ? a : b; /* int < rune < float */
    if (is_untyped(a) && assignable(b, a)) return b;
    if (is_untyped(b) && assignable(a, b)) return a;
    *ok = 0;
    return TY_INVALID;
}

/* ---------- símbolos e escopos ---------- */

typedef enum {
    SYM_VAR, SYM_PARAM, SYM_CONST, SYM_FUNC, SYM_TYPE, SYM_PACKAGE, SYM_BUILTIN
} SymKind;

typedef struct Symbol {
    char *name;
    SymKind kind;
    Type type;          /* em funções: tipo de retorno */
    Type *params;       /* só funções */
    int nparams;
    int line, col;
    int level;          /* nível do escopo em que foi declarado */
    const char *owner;  /* função onde foi declarado (NULL = global) */
    int used;
} Symbol;

typedef struct Scope {
    HashTable *table;
    struct Scope *parent;
    int level;
} Scope;

struct Sema {
    Scope *scope;              /* topo da pilha */
    Symbol **owned;            /* todos os símbolos criados (para liberar) */
    size_t nowned, capowned;
    Symbol **visible;          /* declarados pelo programa (para imprimir) */
    size_t nvisible, capvisible;
    Symbol *cur_func;          /* função sendo analisada */
    int loop_depth;            /* quantos for envolvem o comando atual */
};

static void push_symbol(Symbol ***arr, size_t *n, size_t *cap, Symbol *s) {
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 32;
        *arr = xrealloc(*arr, *cap * sizeof **arr);
    }
    (*arr)[(*n)++] = s;
}

static void sem_error(const Node *at, const char *fmt, ...) PRINTF_LIKE(2, 3);

static void sem_error(const Node *at, const char *fmt, ...) {
    char msg[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    error_report(PHASE_SEMANTIC, at ? at->line : 0, at ? at->col : 0, "%s", msg);
}

static void push_scope(Sema *s) {
    Scope *sc = xmalloc(sizeof *sc);
    sc->table = ht_create(16);
    sc->parent = s->scope;
    sc->level = s->scope ? s->scope->level + 1 : 0;
    s->scope = sc;
}

/* Desempilha o escopo; antes, reporta variáveis locais e imports não usados. */
static void pop_scope(Sema *s) {
    Scope *sc = s->scope;
    for (const HashEntry *e = ht_first(sc->table); e; e = e->order_next) {
        const Symbol *sym = e->value;
        if (sym->used) continue;
        if (sym->kind == SYM_VAR && sym->level >= 2)
            error_report(PHASE_SEMANTIC, sym->line, sym->col,
                         "variável '%s' declarada e não usada", sym->name);
        else if (sym->kind == SYM_PACKAGE)
            error_report(PHASE_SEMANTIC, sym->line, sym->col,
                         "pacote '%s' importado e não usado", sym->name);
    }
    s->scope = sc->parent;
    ht_free(sc->table, NULL); /* os símbolos pertencem a s->owned */
    free(sc);
}

/*
 * Declara name no escopo do topo. Sempre devolve um símbolo; se o nome já
 * existia neste escopo, reporta redeclaração e o novo símbolo fica fora
 * da tabela. O identificador '_' nunca entra na tabela.
 */
static Symbol *declare(Sema *s, const char *name, SymKind kind, Type type, int line, int col) {
    Symbol *sym = xcalloc(1, sizeof *sym);
    sym->name = xstrdup(name);
    sym->kind = kind;
    sym->type = type;
    sym->line = line;
    sym->col = col;
    sym->level = s->scope->level;
    sym->owner = s->cur_func ? s->cur_func->name : NULL;
    push_symbol(&s->owned, &s->nowned, &s->capowned, sym);

    if (strcmp(name, "_") == 0) return sym;

    const Symbol *prev = ht_get(s->scope->table, name);
    if (prev) {
        error_report(PHASE_SEMANTIC, line, col,
                     "'%s' redeclarado neste escopo (declaração anterior na linha %d)",
                     name, prev->line);
        return sym;
    }
    ht_put(s->scope->table, name, sym);
    if (sym->level > 0) push_symbol(&s->visible, &s->nvisible, &s->capvisible, sym);
    return sym;
}

static Symbol *lookup(const Sema *s, const char *name) {
    for (const Scope *sc = s->scope; sc; sc = sc->parent) {
        Symbol *sym = ht_get(sc->table, name);
        if (sym) return sym;
    }
    return NULL;
}

static void setup_universe(Sema *s) {
    static const struct { const char *name; Type type; } types[] = {
        {"int", TY_INT}, {"float64", TY_FLOAT64}, {"string", TY_STRING},
        {"bool", TY_BOOL}, {"rune", TY_RUNE}
    };
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++)
        declare(s, types[i].name, SYM_TYPE, types[i].type, 0, 0);
    declare(s, "true", SYM_CONST, TY_BOOL, 0, 0);
    declare(s, "false", SYM_CONST, TY_BOOL, 0, 0);
    declare(s, "nil", SYM_CONST, TY_NIL, 0, 0);
    declare(s, "println", SYM_BUILTIN, TY_VOID, 0, 0);
    declare(s, "print", SYM_BUILTIN, TY_VOID, 0, 0);
    declare(s, "len", SYM_BUILTIN, TY_INT, 0, 0);
}

static Type resolve_type(Sema *s, const Node *tn) {
    if (!tn) return TY_VOID;
    const Symbol *sym = lookup(s, tn->text);
    if (!sym) {
        sem_error(tn, "tipo '%s' não declarado", tn->text);
        return TY_INVALID;
    }
    if (sym->kind != SYM_TYPE) {
        sem_error(tn, "'%s' não é um tipo", tn->text);
        return TY_INVALID;
    }
    return sym->type;
}

/* ---------- expressões ---------- */

static Type check_expr(Sema *s, const Node *n);

/* Como check_expr, mas exige que a expressão produza um valor. */
static Type check_value(Sema *s, const Node *n) {
    Type t = check_expr(s, n);
    if (t == TY_VOID) {
        const Node *fn = node_kid(n, 0);
        if (n->kind == N_CALL && fn && fn->kind == N_IDENT)
            sem_error(n, "chamada de '%s' não retorna valor e foi usada como valor", fn->text);
        else
            sem_error(n, "expressão sem valor usada como valor");
        return TY_INVALID;
    }
    return t;
}

static Type check_ident(Sema *s, const Node *n) {
    if (strcmp(n->text, "_") == 0) {
        sem_error(n, "'_' não pode ser usado como valor");
        return TY_INVALID;
    }
    Symbol *sym = lookup(s, n->text);
    if (!sym) {
        sem_error(n, "'%s' não declarado", n->text);
        return TY_INVALID;
    }
    sym->used = 1;
    switch (sym->kind) {
    case SYM_VAR: case SYM_PARAM: case SYM_CONST:
        return sym->type;
    case SYM_FUNC:
        sem_error(n, "função '%s' usada como valor (neste subconjunto funções só podem ser chamadas)", n->text);
        break;
    case SYM_TYPE:
        sem_error(n, "'%s' é um tipo e não pode ser usado como valor", n->text);
        break;
    case SYM_PACKAGE:
        sem_error(n, "pacote '%s' usado sem seletor (ex.: %s.Nome)", n->text, n->text);
        break;
    case SYM_BUILTIN:
        sem_error(n, "função embutida '%s' precisa ser chamada", n->text);
        break;
    }
    return TY_INVALID;
}

/* Literal inteiro que vale zero (0, 00, 0x0...). */
static int is_zero_literal(const Node *n) {
    if (!n || n->kind != N_INT_LIT) return 0;
    const char *t = n->text;
    if (t[0] == '0' && t[1] && strchr("xXbBoO", t[1])) t += 2;
    for (; *t; t++)
        if (*t != '0') return 0;
    return 1;
}

static int is_comparison(const char *op) {
    return !strcmp(op, "==") || !strcmp(op, "!=") || !strcmp(op, "<") ||
           !strcmp(op, "<=") || !strcmp(op, ">") || !strcmp(op, ">=");
}

/* Tipo do resultado de "l op r". 'at' é onde reportar e 'right' o operando direito. */
static Type check_binary(const char *op, const Node *at, const Node *right, Type l, Type r) {
    if (l == TY_INVALID || r == TY_INVALID) return TY_INVALID;

    if (!strcmp(op, "&&") || !strcmp(op, "||")) {
        if ((l == TY_BOOL || l == TY_ANY) && (r == TY_BOOL || r == TY_ANY)) return TY_BOOL;
        sem_error(at, "operador '%s' exige operandos bool (recebeu %s e %s)", op, type_name(l), type_name(r));
        return TY_INVALID;
    }
    if (!strcmp(op, "<<") || !strcmp(op, ">>")) {
        if ((is_integer(l) || l == TY_ANY) && (is_integer(r) || r == TY_ANY)) return l;
        sem_error(at, "deslocamento '%s' exige operandos inteiros (recebeu %s e %s)", op, type_name(l), type_name(r));
        return TY_INVALID;
    }

    int ok;
    Type u = unify(l, r, &ok);
    if (!ok) {
        sem_error(at, "tipos incompatíveis na operação '%s': %s e %s", op, type_name(l), type_name(r));
        return TY_INVALID;
    }
    if ((!strcmp(op, "/") || !strcmp(op, "%")) && is_zero_literal(right))
        sem_error(at, "divisão por zero");

    if (u == TY_ANY) return is_comparison(op) ? TY_BOOL : TY_ANY;
    if (!strcmp(op, "==") || !strcmp(op, "!=")) return TY_BOOL;
    if (is_comparison(op)) {
        if (is_numeric(u) || u == TY_STRING) return TY_BOOL;
    } else if (!strcmp(op, "+")) {
        if (is_numeric(u) || u == TY_STRING) return u;
    } else if (!strcmp(op, "-") || !strcmp(op, "*") || !strcmp(op, "/")) {
        if (is_numeric(u)) return u;
    } else { /* % & | ^ &^ */
        if (is_integer(u)) return u;
    }
    sem_error(at, "operador '%s' não definido para o tipo %s", op, type_name(u));
    return TY_INVALID;
}

static Type check_unary(Sema *s, const Node *n) {
    Type t = check_value(s, node_kid(n, 0));
    const char *op = n->text;
    if (t == TY_INVALID || t == TY_ANY) return t;
    if ((!strcmp(op, "-") || !strcmp(op, "+")) && is_numeric(t)) return t;
    if (!strcmp(op, "!") && t == TY_BOOL) return TY_BOOL;
    if (!strcmp(op, "^") && is_integer(t)) return t;
    sem_error(n, "operador unário '%s' não definido para o tipo %s", op, type_name(t));
    return TY_INVALID;
}

/* pacote.Nome: só seletores sobre pacotes importados. */
static Type check_selector(Sema *s, const Node *n) {
    const Node *x = node_kid(n, 0);
    if (x && x->kind == N_IDENT) {
        Symbol *sym = lookup(s, x->text);
        if (!sym) {
            sem_error(x, "'%s' não declarado", x->text);
            return TY_INVALID;
        }
        if (sym->kind == SYM_PACKAGE) {
            sym->used = 1;
            if (n->text[0] < 'A' || n->text[0] > 'Z') {
                sem_error(n, "'%s.%s' não é exportado (nomes exportados começam com maiúscula)",
                          x->text, n->text);
                return TY_INVALID;
            }
            return TY_ANY;
        }
    }
    sem_error(n, "seletor '.%s' só é suportado sobre pacotes importados (ex.: fmt.Println)", n->text);
    return TY_INVALID;
}

static void check_all_args(Sema *s, const Node *args) {
    for (int i = 0; args && i < args->nkids; i++) check_value(s, args->kids[i]);
}

/* Conversão T(x) entre tipos básicos. */
static int convertible(Type target, Type src) {
    if (src == TY_INVALID || src == TY_ANY) return 1;
    if (assignable(target, src)) return 1;
    if (is_numeric(target) && is_numeric(src)) return 1;
    if (target == TY_STRING && is_integer(src)) return 1; /* string(rune) */
    return 0;
}

static Type check_call(Sema *s, const Node *n) {
    const Node *fn = node_kid(n, 0), *args = node_kid(n, 1);
    int nargs = args ? args->nkids : 0;

    if (fn->kind == N_SELECTOR) { /* fmt.Println(...): argumentos não verificados */
        Type t = check_selector(s, fn);
        check_all_args(s, args);
        return t;
    }
    if (fn->kind != N_IDENT) {
        sem_error(fn, "só chamadas de funções pelo nome são suportadas");
        check_all_args(s, args);
        return TY_INVALID;
    }

    Symbol *sym = lookup(s, fn->text);
    if (!sym) {
        sem_error(fn, "função '%s' não declarada", fn->text);
        check_all_args(s, args);
        return TY_INVALID;
    }
    sym->used = 1;

    switch (sym->kind) {
    case SYM_FUNC:
        if (nargs != sym->nparams)
            sem_error(n, "número errado de argumentos na chamada de '%s': esperado %d, recebido %d",
                      sym->name, sym->nparams, nargs);
        for (int i = 0; i < nargs; i++) {
            Type at = check_value(s, args->kids[i]);
            if (i < sym->nparams && !assignable(sym->params[i], at))
                sem_error(args->kids[i], "argumento %d de '%s': não é possível usar %s como %s",
                          i + 1, sym->name, type_name(at), type_name(sym->params[i]));
        }
        return sym->type;

    case SYM_BUILTIN:
        if (strcmp(sym->name, "len") == 0) {
            if (nargs != 1) {
                sem_error(n, "len espera 1 argumento, recebido %d", nargs);
                check_all_args(s, args);
            } else {
                Type at = check_value(s, args->kids[0]);
                if (at != TY_STRING && at != TY_INVALID && at != TY_ANY)
                    sem_error(args->kids[0], "argumento inválido para len: %s (esperado string)", type_name(at));
            }
            return TY_INT;
        }
        check_all_args(s, args); /* println e print aceitam qualquer coisa */
        return TY_VOID;

    case SYM_TYPE:
        if (nargs != 1) {
            sem_error(n, "conversão para %s espera 1 argumento, recebido %d", sym->name, nargs);
            check_all_args(s, args);
        } else {
            Type at = check_value(s, args->kids[0]);
            if (!convertible(sym->type, at))
                sem_error(n, "não é possível converter %s para %s", type_name(at), sym->name);
        }
        return sym->type;

    default:
        sem_error(fn, "'%s' não é uma função", fn->text);
        check_all_args(s, args);
        return TY_INVALID;
    }
}

static Type check_expr(Sema *s, const Node *n) {
    if (!n) return TY_INVALID;
    switch (n->kind) {
    case N_INT_LIT: return TY_UNTYPED_INT;
    case N_FLOAT_LIT: return TY_UNTYPED_FLOAT;
    case N_RUNE_LIT: return TY_UNTYPED_RUNE;
    case N_STRING_LIT: return TY_STRING;
    case N_IMAG_LIT:
        sem_error(n, "números complexos (literal %s) não são suportados neste subconjunto", n->text);
        return TY_INVALID;
    case N_IDENT: return check_ident(s, n);
    case N_UNARY: return check_unary(s, n);
    case N_BINARY: {
        Type l = check_value(s, node_kid(n, 0));
        Type r = check_value(s, node_kid(n, 1));
        return check_binary(n->text, n, node_kid(n, 1), l, r);
    }
    case N_CALL: return check_call(s, n);
    case N_SELECTOR: return check_selector(s, n);
    default:
        sem_error(n, "expressão inválida");
        return TY_INVALID;
    }
}

/* Alvo de atribuição: precisa ser variável. Não conta como "uso". */
static Type check_lvalue(Sema *s, const Node *n) {
    if (n->kind != N_IDENT) {
        sem_error(n, "o lado esquerdo da atribuição precisa ser uma variável");
        return TY_INVALID;
    }
    if (strcmp(n->text, "_") == 0) return TY_ANY;
    const Symbol *sym = lookup(s, n->text);
    if (!sym) {
        sem_error(n, "'%s' não declarado", n->text);
        return TY_INVALID;
    }
    if (sym->kind == SYM_VAR || sym->kind == SYM_PARAM) return sym->type;
    if (sym->kind == SYM_CONST) sem_error(n, "não é possível atribuir à constante '%s'", n->text);
    else sem_error(n, "não é possível atribuir a '%s' (não é uma variável)", n->text);
    return TY_INVALID;
}

/* ---------- comandos ---------- */

static void check_stmt(Sema *s, const Node *n);

static void check_block(Sema *s, const Node *block, int new_scope) {
    if (!block) return;
    if (new_scope) push_scope(s);
    for (int i = 0; i < block->nkids; i++) check_stmt(s, block->kids[i]);
    if (new_scope) pop_scope(s);
}

/* var/const, local ou global. */
static void check_var_decl(Sema *s, const Node *d) {
    const Node *names = node_kid(d, 0), *tnode = node_kid(d, 1), *values = node_kid(d, 2);
    int is_const = d->kind == N_CONST_DECL;
    int nnames = names->nkids, nvals = values ? values->nkids : 0;
    Type declared = tnode ? resolve_type(s, tnode) : TY_INVALID;

    /* os valores são avaliados antes de os nomes existirem: em "var x = x" o x da direita é o de fora */
    Type *vt = xmalloc(sizeof(Type) * (size_t)(nvals ? nvals : 1));
    for (int i = 0; i < nvals; i++) vt[i] = check_value(s, values->kids[i]);
    if (values && nvals != nnames)
        sem_error(d, "quantidade incompatível na declaração: %d nome(s) e %d valor(es)", nnames, nvals);

    for (int i = 0; i < nnames; i++) {
        const Node *id = names->kids[i];
        Type t = TY_INVALID;
        if (tnode) {
            t = declared;
            if (i < nvals && !assignable(declared, vt[i]))
                sem_error(values->kids[i], "não é possível usar %s como %s na declaração de '%s'",
                          type_name(vt[i]), type_name(declared), id->text);
        } else if (i < nvals) {
            if (vt[i] == TY_NIL) sem_error(id, "uso de nil sem tipo na declaração de '%s'", id->text);
            else t = is_const ? vt[i] : default_type(vt[i]);
        }
        declare(s, id->text, is_const ? SYM_CONST : SYM_VAR, t, id->line, id->col);
    }
    free(vt);
}

/* a, b := x, y  — declara os nomes novos e atribui aos que já existem no escopo. */
static void check_short_var_decl(Sema *s, const Node *n) {
    const Node *names = node_kid(n, 0), *values = node_kid(n, 1);
    int nn = names->nkids, nv = values->nkids, fresh = 0;
    Type *vt = xmalloc(sizeof(Type) * (size_t)(nv ? nv : 1));
    for (int i = 0; i < nv; i++) vt[i] = check_value(s, values->kids[i]);
    if (nn != nv)
        sem_error(n, "quantidade incompatível em ':=': %d variável(is) e %d valor(es)", nn, nv);

    for (int i = 0; i < nn; i++) {
        const Node *id = names->kids[i];
        Type t = i < nv ? vt[i] : TY_INVALID;
        if (strcmp(id->text, "_") == 0) continue;

        const Symbol *existing = ht_get(s->scope->table, id->text);
        if (existing) {
            if (existing->kind != SYM_VAR && existing->kind != SYM_PARAM)
                sem_error(id, "não é possível atribuir a '%s' (não é uma variável)", id->text);
            else if (!assignable(existing->type, t))
                sem_error(id, "não é possível atribuir %s a '%s' (tipo %s)",
                          type_name(t), id->text, type_name(existing->type));
            continue;
        }
        if (t == TY_NIL) {
            sem_error(id, "uso de nil sem tipo em ':='");
            t = TY_INVALID;
        }
        declare(s, id->text, SYM_VAR, default_type(t), id->line, id->col);
        fresh++;
    }
    if (fresh == 0) sem_error(n, "nenhuma variável nova à esquerda de ':='");
    free(vt);
}

static void check_assign(Sema *s, const Node *n) {
    const Node *lhs = node_kid(n, 0), *rhs = node_kid(n, 1);
    const char *op = n->text;

    if (strcmp(op, "=") == 0) {
        int nl = lhs->nkids, nr = rhs->nkids;
        Type *rt = xmalloc(sizeof(Type) * (size_t)(nr ? nr : 1));
        for (int i = 0; i < nr; i++) rt[i] = check_value(s, rhs->kids[i]);
        if (nl != nr)
            sem_error(n, "quantidade incompatível na atribuição: %d alvo(s) e %d valor(es)", nl, nr);
        for (int i = 0; i < nl; i++) {
            const Node *target = lhs->kids[i];
            Type lt = check_lvalue(s, target);
            if (i < nr && !assignable(lt, rt[i]))
                sem_error(rhs->kids[i], "não é possível atribuir %s a '%s' (tipo %s)",
                          type_name(rt[i]), target->text, type_name(lt));
        }
        free(rt);
        return;
    }

    /* x op= y  equivale a  x = x op y */
    char binop[4] = {0};
    strncpy(binop, op, strlen(op) - 1);
    Type lt = check_lvalue(s, lhs->kids[0]);
    Type rt = check_value(s, rhs->kids[0]);
    Type res = check_binary(binop, n, rhs->kids[0], lt, rt);
    if (res != TY_INVALID && !assignable(lt, res))
        sem_error(n, "não é possível atribuir %s a '%s' (tipo %s)",
                  type_name(res), lhs->kids[0]->text, type_name(lt));
}

static void check_condition(Sema *s, const Node *cond, const char *what) {
    Type t = check_value(s, cond);
    if (t != TY_BOOL && t != TY_INVALID && t != TY_ANY)
        sem_error(cond, "condição do %s deve ser bool, mas é %s", what, type_name(t));
}

static void check_return(Sema *s, const Node *n) {
    const Node *vals = node_kid(n, 0);
    int nv = vals ? vals->nkids : 0;
    Type want = s->cur_func ? s->cur_func->type : TY_VOID;
    const char *fname = s->cur_func ? s->cur_func->name : "?";

    if (want == TY_VOID && nv > 0)
        sem_error(n, "função '%s' não retorna valor, mas o return tem %d valor(es)", fname, nv);
    else if (want != TY_VOID && nv == 0)
        sem_error(n, "return sem valor na função '%s' (esperado %s)", fname, type_name(want));
    else if (nv > 1)
        sem_error(n, "valores demais no return: esperado 1, recebido %d", nv);

    for (int i = 0; i < nv; i++) {
        Type t = check_value(s, vals->kids[i]);
        if (i == 0 && want != TY_VOID && !assignable(want, t))
            sem_error(vals->kids[i], "não é possível retornar %s como %s na função '%s'",
                      type_name(t), type_name(want), fname);
    }
}

static void check_stmt(Sema *s, const Node *n) {
    if (!n) return;
    switch (n->kind) {
    case N_VAR_DECL:
    case N_CONST_DECL:
        check_var_decl(s, n);
        break;
    case N_SHORT_VAR_DECL:
        check_short_var_decl(s, n);
        break;
    case N_ASSIGN:
        check_assign(s, n);
        break;
    case N_INC_DEC: {
        Type t = check_lvalue(s, node_kid(n, 0));
        if (t != TY_INVALID && t != TY_ANY && !is_numeric(t))
            sem_error(n, "operador '%s' exige variável numérica (recebeu %s)", n->text, type_name(t));
        break;
    }
    case N_IF: /* o init do if tem escopo próprio, que envolve os dois ramos */
        push_scope(s);
        check_stmt(s, node_kid(n, 0));
        check_condition(s, node_kid(n, 1), "if");
        check_block(s, node_kid(n, 2), 1);
        if (node_kid(n, 3)) {
            if (node_kid(n, 3)->kind == N_IF) check_stmt(s, node_kid(n, 3));
            else check_block(s, node_kid(n, 3), 1);
        }
        pop_scope(s);
        break;
    case N_FOR:
        push_scope(s);
        check_stmt(s, node_kid(n, 0));
        if (node_kid(n, 1)) check_condition(s, node_kid(n, 1), "for");
        check_stmt(s, node_kid(n, 2));
        s->loop_depth++;
        check_block(s, node_kid(n, 3), 1);
        s->loop_depth--;
        pop_scope(s);
        break;
    case N_BLOCK:
        check_block(s, n, 1);
        break;
    case N_RETURN:
        check_return(s, n);
        break;
    case N_BREAK:
    case N_CONTINUE:
        if (s->loop_depth == 0)
            sem_error(n, "'%s' fora de um laço for", n->kind == N_BREAK ? "break" : "continue");
        break;
    case N_EXPR_STMT: {
        const Node *e = node_kid(n, 0);
        check_expr(s, e);
        if (e && e->kind != N_CALL) sem_error(e, "expressão avaliada mas não usada");
        break;
    }
    default:
        sem_error(n, "comando inválido");
        break;
    }
}

/* ---------- funções e programa ---------- */

/* O corpo sempre termina em return? (versão simplificada da regra de Go) */
static int has_break(const Node *n) {
    if (!n) return 0;
    if (n->kind == N_BREAK) return 1;
    if (n->kind == N_FOR) return 0; /* break de um for interno não sai deste */
    for (int i = 0; i < n->nkids; i++)
        if (has_break(n->kids[i])) return 1;
    return 0;
}

static int is_terminating(const Node *n) {
    if (!n) return 0;
    switch (n->kind) {
    case N_RETURN: return 1;
    case N_BLOCK: return n->nkids > 0 && is_terminating(n->kids[n->nkids - 1]);
    case N_IF: return node_kid(n, 3) && is_terminating(node_kid(n, 2)) && is_terminating(node_kid(n, 3));
    case N_FOR: return node_kid(n, 1) == NULL && !has_break(node_kid(n, 3)); /* for { } sem break */
    default: return 0;
    }
}

static Symbol *declare_function(Sema *s, const Node *fn) {
    const Node *params = node_kid(fn, 0), *result = node_kid(fn, 1);
    Symbol *sym = declare(s, fn->text, SYM_FUNC, TY_VOID, fn->line, fn->col);
    sym->nparams = params->nkids;
    sym->params = xmalloc(sizeof(Type) * (size_t)(sym->nparams ? sym->nparams : 1));
    for (int i = 0; i < sym->nparams; i++)
        sym->params[i] = resolve_type(s, node_kid(params->kids[i], 0));
    sym->type = result ? resolve_type(s, result) : TY_VOID;
    return sym;
}

static void check_function(Sema *s, const Node *fn, Symbol *fsym) {
    const Node *params = node_kid(fn, 0), *body = node_kid(fn, 2);
    s->cur_func = fsym;
    s->loop_depth = 0;

    /* parâmetros e corpo compartilham o mesmo escopo, como em Go */
    push_scope(s);
    for (int i = 0; i < params->nkids; i++) {
        const Node *prm = params->kids[i];
        declare(s, prm->text, SYM_PARAM, fsym->params[i], prm->line, prm->col);
    }
    check_block(s, body, 0);
    if (fsym->type != TY_VOID && fsym->type != TY_INVALID && !is_terminating(body))
        error_report(PHASE_SEMANTIC, body->end_line, 1,
                     "função '%s' termina sem 'return'", fsym->name);
    pop_scope(s);
    s->cur_func = NULL;
}

static void declare_import(Sema *s, const Node *imp) {
    /* "fmt" -> fmt ; "math/rand" -> rand */
    size_t len = strlen(imp->text);
    char *path = xstrndup(imp->text + 1, len >= 2 ? len - 2 : 0);
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    if (*name == '\0') sem_error(imp, "caminho de import vazio");
    else declare(s, name, SYM_PACKAGE, TY_VOID, imp->line, imp->col);
    free(path);
}

Sema *semantic_check(const Node *prog) {
    Sema *s = xcalloc(1, sizeof *s);
    push_scope(s); /* universo */
    setup_universe(s);
    push_scope(s); /* pacote */

    Symbol **fsyms = xcalloc((size_t)(prog->nkids ? prog->nkids : 1), sizeof *fsyms);

    /* passada 1: imports e assinaturas das funções */
    for (int i = 0; i < prog->nkids; i++) {
        const Node *d = prog->kids[i];
        if (d->kind == N_IMPORT) declare_import(s, d);
        else if (d->kind == N_FUNC_DECL) fsyms[i] = declare_function(s, d);
    }
    /* passada 2: variáveis e constantes globais */
    for (int i = 0; i < prog->nkids; i++)
        if (prog->kids[i]->kind == N_VAR_DECL || prog->kids[i]->kind == N_CONST_DECL)
            check_var_decl(s, prog->kids[i]);
    /* passada 3: corpos das funções */
    for (int i = 0; i < prog->nkids; i++)
        if (prog->kids[i]->kind == N_FUNC_DECL) check_function(s, prog->kids[i], fsyms[i]);

    if (prog->text && strcmp(prog->text, "main") == 0) {
        const Symbol *m = ht_get(s->scope->table, "main");
        if (!m || m->kind != SYM_FUNC)
            sem_error(prog, "função main não declarada no pacote main");
        else if (m->nparams != 0 || m->type != TY_VOID)
            error_report(PHASE_SEMANTIC, m->line, m->col,
                         "func main não deve ter parâmetros nem valor de retorno");
    }

    free(fsyms);
    pop_scope(s); /* pacote: reporta imports não usados */
    pop_scope(s); /* universo */
    return s;
}

/* ---------- impressão ---------- */

static const char *kind_name(SymKind k) {
    switch (k) {
    case SYM_VAR: return "variável";
    case SYM_PARAM: return "parâmetro";
    case SYM_CONST: return "constante";
    case SYM_FUNC: return "função";
    case SYM_TYPE: return "tipo";
    case SYM_PACKAGE: return "pacote";
    case SYM_BUILTIN: return "embutida";
    }
    return "?";
}

static void format_type(const Symbol *sym, char *buf, size_t size) {
    if (sym->kind == SYM_PACKAGE) {
        snprintf(buf, size, "-");
    } else if (sym->kind == SYM_FUNC) {
        size_t n = (size_t)snprintf(buf, size, "func(");
        for (int i = 0; i < sym->nparams && n < size; i++)
            n += (size_t)snprintf(buf + n, size - n, "%s%s", i ? ", " : "", type_name(sym->params[i]));
        if (n < size)
            snprintf(buf + n, size - n, ")%s%s", sym->type == TY_VOID ? "" : " ",
                     sym->type == TY_VOID ? "" : type_name(sym->type));
    } else {
        snprintf(buf, size, "%s", type_name(sym->type));
    }
}

void semantic_print_symbols(const Sema *s, FILE *out) {
    print_padded(out, "NOME", 16);
    print_padded(out, "CATEGORIA", 12);
    print_padded(out, "TIPO", 28);
    print_padded(out, "ESCOPO", 24);
    fputs("LINHA:COL\n", out);
    for (size_t i = 0; i < s->nvisible; i++) {
        const Symbol *sym = s->visible[i];
        char type[128], scope[96], pos[32];
        format_type(sym, type, sizeof type);
        if (sym->level <= 1) snprintf(scope, sizeof scope, "global");
        else snprintf(scope, sizeof scope, "%s (nível %d)", sym->owner ? sym->owner : "?", sym->level);
        snprintf(pos, sizeof pos, "%d:%d", sym->line, sym->col);
        print_padded(out, sym->name, 16);
        print_padded(out, kind_name(sym->kind), 12);
        print_padded(out, type, 28);
        print_padded(out, scope, 24);
        fprintf(out, "%s\n", pos);
    }
}

void semantic_free(Sema *s) {
    if (!s) return;
    for (size_t i = 0; i < s->nowned; i++) {
        free(s->owned[i]->name);
        free(s->owned[i]->params);
        free(s->owned[i]);
    }
    free(s->owned);
    free(s->visible);
    free(s);
}
