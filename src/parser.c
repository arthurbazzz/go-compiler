/*
 * parser.c - analisador sintático descendente recursivo (LL(1) na
 * maior parte, com um token de lookahead).
 *
 * Cada não-terminal da gramática (docs/gramatica.md) vira uma função
 * parse_*. A precedência dos operadores binários é tratada com um nível
 * de regra por precedência (parse_binary).
 *
 * Recuperação de erros (modo pânico): no primeiro erro o parser liga
 * p->panic, ignora novos erros e, no fim do comando/declaração, descarta
 * tokens até um ponto seguro (';' ou '}') antes de continuar.
 */
#include "parser.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "error.h"
#include "util.h"

typedef struct {
    const Token *toks;
    size_t count;
    size_t pos;
    int panic;
} Parser;

/* ---------- auxiliares ---------- */

static const Token *cur(const Parser *p) { return &p->toks[p->pos]; }
static int at_eof(const Parser *p) { return cur(p)->type == TK_EOF; }

static void advance_tok(Parser *p) {
    if (!at_eof(p)) p->pos++;
}

/* O token é a palavra reservada, operador ou delimitador s? */
static int tok_is(const Token *t, const char *s) {
    return (t->type == TK_KEYWORD || t->type == TK_OPERATOR || t->type == TK_DELIMITER) &&
           strcmp(t->lexeme, s) == 0;
}

static int is(const Parser *p, const char *s) { return tok_is(cur(p), s); }

/* Consome o token se ele for s. */
static int accept(Parser *p, const char *s) {
    if (is(p, s)) {
        advance_tok(p);
        return 1;
    }
    return 0;
}

/* Descrição do token para mensagens de erro. */
static const char *describe(const Token *t) {
    static char buf[128];
    if (t->type == TK_EOF) return "fim do arquivo";
    if (t->implicit) return "nova linha";
    snprintf(buf, sizeof buf, "'%.100s'", t->lexeme);
    return buf;
}

static void syntax_error(Parser *p, const Token *t, const char *fmt, ...) PRINTF_LIKE(3, 4);

static void syntax_error(Parser *p, const Token *t, const char *fmt, ...) {
    char msg[400];
    va_list ap;
    if (p->panic) return; /* em modo pânico, só o primeiro erro é reportado */
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    error_report(PHASE_SYNTAX, t->line, t->col, "%s", msg);
    p->panic = 1;
}

/* Exige o token s; 'context' completa a mensagem ("para fechar o bloco"). */
static int expect(Parser *p, const char *s, const char *context) {
    if (accept(p, s)) return 1;
    syntax_error(p, cur(p), "esperado '%s' %s, encontrado %s", s, context, describe(cur(p)));
    return 0;
}

static const Token *expect_ident(Parser *p, const char *context) {
    const Token *t = cur(p);
    if (t->type == TK_IDENT) {
        advance_tok(p);
        return t;
    }
    syntax_error(p, t, "esperado identificador %s, encontrado %s", context, describe(t));
    return NULL;
}

/* Fim de comando/declaração: ';' explícito ou inserido pelo lexer. */
static void expect_terminator(Parser *p, const char *context) {
    if (!accept(p, ";"))
        syntax_error(p, cur(p), "esperado ';' ou nova linha %s, encontrado %s", context, describe(cur(p)));
}

/* Modo pânico em blocos: descarta até um ';' (consumido) ou até o '}' do bloco atual. */
static void sync_statement(Parser *p) {
    int depth = 0;
    while (!at_eof(p)) {
        if (is(p, "{")) {
            depth++;
        } else if (is(p, "}")) {
            if (depth == 0) break;
            depth--;
        } else if (is(p, ";") && depth == 0) {
            advance_tok(p);
            break;
        }
        advance_tok(p);
    }
    p->panic = 0;
}

/* Modo pânico no nível do pacote: descarta até a próxima declaração. */
static void sync_top_level(Parser *p) {
    int depth = 0;
    while (!at_eof(p)) {
        if (depth == 0 && (is(p, "func") || is(p, "var") || is(p, "const") ||
                           is(p, "import") || is(p, "type")))
            break;
        if (is(p, "{")) depth++;
        else if (is(p, "}") && depth > 0) depth--;
        advance_tok(p);
    }
    p->panic = 0;
}

static Node *leaf(NodeKind kind, const Token *t) {
    return node_new(kind, t->lexeme, t->line, t->col);
}

/* ---------- expressões ---------- */

static Node *parse_expr(Parser *p);

/* ExprList = Expr { "," Expr } . */
static Node *parse_expr_list(Parser *p) {
    const Token *t = cur(p);
    Node *list = node_new(N_EXPR_LIST, NULL, t->line, t->col);
    do {
        node_add(list, parse_expr(p));
    } while (!p->panic && accept(p, ","));
    return list;
}

/* Operand = identifier | literal | "(" Expr ")" . */
static Node *parse_operand(Parser *p) {
    const Token *t = cur(p);
    NodeKind kind;

    switch (t->type) {
    case TK_IDENT: kind = N_IDENT; break;
    case TK_INT: kind = N_INT_LIT; break;
    case TK_FLOAT: kind = N_FLOAT_LIT; break;
    case TK_IMAG: kind = N_IMAG_LIT; break;
    case TK_RUNE: kind = N_RUNE_LIT; break;
    case TK_STRING: kind = N_STRING_LIT; break;
    default:
        if (accept(p, "(")) {
            Node *e = parse_expr(p);
            if (!p->panic) expect(p, ")", "para fechar a expressão entre parênteses");
            return e; /* os parênteses não aparecem na AST */
        }
        if (tok_is(t, "func"))
            syntax_error(p, t, "funções anônimas não são suportadas neste subconjunto");
        else if (t->type == TK_KEYWORD)
            syntax_error(p, t, "palavra reservada '%s' inesperada em uma expressão", t->lexeme);
        else
            syntax_error(p, t, "esperada expressão, encontrado %s", describe(t));
        return NULL;
    }
    advance_tok(p);
    return leaf(kind, t);
}

/* Primary = Operand { "(" [ ExprList [","] ] ")" | "." identifier } . */
static Node *parse_primary(Parser *p) {
    Node *x = parse_operand(p);
    while (x && !p->panic) {
        const Token *t = cur(p);
        if (accept(p, "(")) {
            Node *call = node_new(N_CALL, NULL, x->line, x->col);
            Node *args = node_new(N_EXPR_LIST, NULL, t->line, t->col);
            node_add(call, x);
            node_add(call, args);
            x = call;
            if (!is(p, ")")) {
                do {
                    node_add(args, parse_expr(p));
                } while (!p->panic && accept(p, ",") && !is(p, ")"));
            }
            if (!p->panic) expect(p, ")", "para fechar a chamada de função");
        } else if (accept(p, ".")) {
            const Token *sel = expect_ident(p, "após '.'");
            if (!sel) break;
            Node *s = node_new(N_SELECTOR, sel->lexeme, x->line, x->col);
            node_add(s, x);
            x = s;
        } else if (is(p, "[")) {
            syntax_error(p, t, "indexação e fatias ('[') não são suportadas neste subconjunto");
        } else {
            break;
        }
    }
    return x;
}

/* Unary = ( "+" | "-" | "!" | "^" ) Unary | Primary . */
static Node *parse_unary(Parser *p) {
    const Token *t = cur(p);
    if (t->type == TK_OPERATOR) {
        if (tok_is(t, "+") || tok_is(t, "-") || tok_is(t, "!") || tok_is(t, "^")) {
            advance_tok(p);
            Node *u = leaf(N_UNARY, t);
            node_add(u, parse_unary(p));
            return u;
        }
        if (tok_is(t, "&") || tok_is(t, "*") || tok_is(t, "<-")) {
            syntax_error(p, t, "operador unário '%s' (ponteiros/canais) não é suportado neste subconjunto",
                         t->lexeme);
            return NULL;
        }
    }
    return parse_primary(p);
}

/*
 * Operadores binários por nível de precedência (1 = menor), como em Go:
 *   1: ||    2: &&    3: == != < <= > >=    4: + - | ^    5: * / % << >> & &^
 */
static const char *const LEVEL_OPS[6][8] = {
    {NULL},
    {"||", NULL},
    {"&&", NULL},
    {"==", "!=", "<", "<=", ">", ">=", NULL},
    {"+", "-", "|", "^", NULL},
    {"*", "/", "%", "<<", ">>", "&", "&^", NULL},
};

static int level_has_op(int level, const Token *t) {
    if (t->type != TK_OPERATOR) return 0;
    for (int i = 0; LEVEL_OPS[level][i]; i++)
        if (strcmp(t->lexeme, LEVEL_OPS[level][i]) == 0) return 1;
    return 0;
}

/*
 * ExprN = ExprN+1 { opN ExprN+1 } .
 * O laço (em vez de recursão à esquerda) deixa os operadores associativos
 * à esquerda: a - b - c vira (a - b) - c.
 */
static Node *parse_binary(Parser *p, int level) {
    if (level > 5) return parse_unary(p);
    Node *left = parse_binary(p, level + 1);
    while (!p->panic && level_has_op(level, cur(p))) {
        const Token *op = cur(p);
        advance_tok(p);
        Node *right = parse_binary(p, level + 1);
        Node *bin = leaf(N_BINARY, op);
        node_add(bin, left);
        node_add(bin, right);
        left = bin;
    }
    return left;
}

static Node *parse_expr(Parser *p) {
    return parse_binary(p, 1);
}

/* ---------- tipos ---------- */

/* Type = identifier .  (int, float64, string, bool, rune) */
static Node *parse_type(Parser *p) {
    const Token *t = cur(p);
    if (t->type == TK_IDENT) {
        advance_tok(p);
        return leaf(N_TYPE, t);
    }
    if (is(p, "[") || is(p, "*") || is(p, "map") || is(p, "chan") || is(p, "func") ||
        is(p, "struct") || is(p, "interface"))
        syntax_error(p, t, "tipo composto '%s' não é suportado neste subconjunto "
                           "(use int, float64, string, bool ou rune)", t->lexeme);
    else
        syntax_error(p, t, "esperado tipo, encontrado %s", describe(t));
    return NULL;
}

/* ---------- declarações ---------- */

/* VarSpec = IdentList [ Type ] [ "=" ExprList ] . */
static void parse_var_spec(Parser *p, Node *parent, NodeKind kind) {
    const Token *first = cur(p);
    const char *what = kind == N_VAR_DECL ? "var" : "const";
    Node *d = node_new(kind, NULL, first->line, first->col);
    Node *names = node_new(N_IDENT_LIST, NULL, first->line, first->col);
    node_add(d, names);
    node_add(parent, d); /* pendurado já, para ser liberado mesmo com erro */

    do {
        const Token *id = expect_ident(p, kind == N_VAR_DECL ? "na declaração var" : "na declaração const");
        if (!id) return;
        node_add(names, leaf(N_IDENT, id));
    } while (accept(p, ","));

    Node *type = NULL, *values = NULL;
    if (!is(p, "=") && !is(p, ";") && !is(p, ")") && !is(p, "}") && !at_eof(p))
        type = parse_type(p);
    if (!p->panic && accept(p, "="))
        values = parse_expr_list(p);
    node_add(d, type);
    node_add(d, values);

    if (!p->panic && kind == N_CONST_DECL && !values)
        syntax_error(p, cur(p), "constante sem valor na declaração const");
    else if (!p->panic && !type && !values)
        syntax_error(p, cur(p), "declaração %s sem tipo e sem valor inicial", what);
}

/* VarDecl = ( "var" | "const" ) ( VarSpec | "(" { VarSpec ";" } ")" ) . */
static void parse_var_decl(Parser *p, Node *parent, NodeKind kind) {
    advance_tok(p); /* var | const */
    if (!accept(p, "(")) {
        parse_var_spec(p, parent, kind);
        return;
    }
    while (!is(p, ")") && !at_eof(p)) {
        parse_var_spec(p, parent, kind);
        if (!p->panic && !is(p, ")")) expect_terminator(p, "entre declarações do grupo");
        if (p->panic) {
            while (!at_eof(p) && !is(p, ";") && !is(p, ")")) advance_tok(p);
            accept(p, ";");
            p->panic = 0;
        }
    }
    expect(p, ")", kind == N_VAR_DECL ? "para fechar o grupo var" : "para fechar o grupo const");
}

/* ---------- comandos ---------- */

static Node *parse_block(Parser *p, const char *context);
static Node *parse_if(Parser *p);

static int is_assign_op(const Token *t) {
    static const char *const ops[] = {
        "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "&^=", NULL
    };
    if (t->type != TK_OPERATOR) return 0;
    for (int i = 0; ops[i]; i++)
        if (strcmp(t->lexeme, ops[i]) == 0) return 1;
    return 0;
}

/* Tira a única expressão de um ExprList/ExprStmt e libera o invólucro. */
static Node *take_first(Node *wrapper) {
    Node *e = wrapper->kids[0];
    wrapper->kids[0] = NULL;
    ast_free(wrapper);
    return e;
}

/*
 * SimpleStmt = ExprList ":=" ExprList       (declaração curta)
 *            | ExprList assign_op ExprList  (atribuição)
 *            | Expr ( "++" | "--" )
 *            | Expr .                       (chamada)
 * As quatro formas começam igual; o token depois da lista decide.
 */
static Node *parse_simple_stmt(Parser *p) {
    const Token *start = cur(p);
    Node *lhs = parse_expr_list(p);
    if (p->panic) {
        ast_free(lhs);
        return NULL;
    }
    const Token *t = cur(p);

    if (accept(p, ":=")) {
        for (int i = 0; i < lhs->nkids; i++) {
            if (!lhs->kids[i] || lhs->kids[i]->kind != N_IDENT) {
                syntax_error(p, t, "o lado esquerdo de ':=' deve conter apenas identificadores");
                break;
            }
        }
        Node *n = node_new(N_SHORT_VAR_DECL, NULL, start->line, start->col);
        lhs->kind = N_IDENT_LIST;
        node_add(n, lhs);
        node_add(n, p->panic ? NULL : parse_expr_list(p));
        return n;
    }
    if (is_assign_op(t)) {
        advance_tok(p);
        if (strcmp(t->lexeme, "=") != 0 && lhs->nkids != 1)
            syntax_error(p, t, "atribuição composta '%s' aceita apenas um alvo", t->lexeme);
        Node *n = leaf(N_ASSIGN, t);
        node_add(n, lhs);
        node_add(n, p->panic ? NULL : parse_expr_list(p));
        return n;
    }
    if (tok_is(t, "++") || tok_is(t, "--")) {
        advance_tok(p);
        if (lhs->nkids != 1)
            syntax_error(p, t, "'%s' aceita apenas um operando", t->lexeme);
        Node *n = node_new(N_INC_DEC, t->lexeme, start->line, start->col);
        node_add(n, take_first(lhs));
        return n;
    }
    if (lhs->nkids != 1)
        syntax_error(p, t, "esperado ':=' ou '=' depois da lista de expressões, encontrado %s", describe(t));
    Node *n = node_new(N_EXPR_STMT, NULL, start->line, start->col);
    node_add(n, take_first(lhs));
    return n;
}

/* Converte o comando simples lido no cabeçalho do if/for em condição. */
static Node *take_condition(Parser *p, Node *s, const Token *at, const char *what) {
    if (!s) return NULL;
    if (s->kind == N_EXPR_STMT) return take_first(s);
    syntax_error(p, at, "esperada expressão como condição do %s, encontrado %s", what,
                 s->kind == N_SHORT_VAR_DECL ? "declaração ':='" : "atribuição");
    ast_free(s);
    return NULL;
}

/* IfStmt = "if" [ SimpleStmt ";" ] Expr Block [ "else" ( IfStmt | Block ) ] . */
static Node *parse_if(Parser *p) {
    const Token *t = cur(p);
    advance_tok(p);
    Node *n = node_new(N_IF, NULL, t->line, t->col);
    Node *init = NULL, *cond = NULL;

    if (is(p, "{")) {
        syntax_error(p, cur(p), "condição ausente no if");
    } else {
        const Token *at = cur(p);
        Node *s = is(p, ";") ? NULL : parse_simple_stmt(p);
        if (!p->panic && accept(p, ";")) {
            init = s;
            if (is(p, "{")) syntax_error(p, cur(p), "condição ausente no if");
            else cond = parse_expr(p);
        } else {
            cond = take_condition(p, s, at, "if");
        }
    }
    node_add(n, init);
    node_add(n, cond);
    node_add(n, p->panic ? NULL : parse_block(p, "para abrir o bloco do if"));

    Node *els = NULL;
    if (!p->panic && accept(p, "else")) {
        if (is(p, "if")) els = parse_if(p);
        else if (is(p, "{")) els = parse_block(p, "para abrir o bloco do else");
        else syntax_error(p, cur(p), "esperado 'if' ou '{' depois de else, encontrado %s", describe(cur(p)));
    }
    node_add(n, els);
    return n;
}

/*
 * ForStmt = "for" [ Expr | SimpleStmt ";" [ Expr ] ";" [ SimpleStmt ] ] Block .
 * Cobre "for {}", "for cond {}" e "for init; cond; post {}".
 */
static Node *parse_for(Parser *p) {
    const Token *t = cur(p);
    advance_tok(p);
    Node *n = node_new(N_FOR, NULL, t->line, t->col);
    Node *init = NULL, *cond = NULL, *post = NULL;

    if (!is(p, "{")) {
        const Token *at = cur(p);
        Node *s = is(p, ";") ? NULL : parse_simple_stmt(p);
        if (!p->panic && accept(p, ";")) {
            init = s;
            if (!is(p, ";")) cond = parse_expr(p);
            if (!p->panic) expect(p, ";", "depois da condição do for");
            if (!p->panic && !is(p, "{")) {
                const Token *pt = cur(p);
                post = parse_simple_stmt(p);
                if (post && post->kind == N_SHORT_VAR_DECL)
                    syntax_error(p, pt, "declaração ':=' não é permitida no pós-comando do for");
            }
        } else {
            cond = take_condition(p, s, at, "for");
        }
    }
    node_add(n, init);
    node_add(n, cond);
    node_add(n, post);
    node_add(n, p->panic ? NULL : parse_block(p, "para abrir o corpo do for"));
    return n;
}

/* ReturnStmt = "return" [ ExprList ] . */
static Node *parse_return(Parser *p) {
    const Token *t = cur(p);
    advance_tok(p);
    Node *n = node_new(N_RETURN, NULL, t->line, t->col);
    if (!is(p, ";") && !is(p, "}") && !at_eof(p))
        node_add(n, parse_expr_list(p));
    else
        node_add(n, node_new(N_EXPR_LIST, NULL, t->line, t->col));
    return n;
}

/* Statement: lê um comando e o pendura em 'block'. */
static void parse_statement(Parser *p, Node *block) {
    const Token *t = cur(p);

    if (t->type == TK_KEYWORD) {
        const char *k = t->lexeme;
        if (strcmp(k, "var") == 0) { parse_var_decl(p, block, N_VAR_DECL); return; }
        if (strcmp(k, "const") == 0) { parse_var_decl(p, block, N_CONST_DECL); return; }
        if (strcmp(k, "if") == 0) { node_add(block, parse_if(p)); return; }
        if (strcmp(k, "for") == 0) { node_add(block, parse_for(p)); return; }
        if (strcmp(k, "return") == 0) { node_add(block, parse_return(p)); return; }
        if (strcmp(k, "break") == 0 || strcmp(k, "continue") == 0) {
            advance_tok(p);
            node_add(block, leaf(k[0] == 'b' ? N_BREAK : N_CONTINUE, t));
            return;
        }
        if (strcmp(k, "switch") == 0 || strcmp(k, "select") == 0 || strcmp(k, "go") == 0 ||
            strcmp(k, "defer") == 0 || strcmp(k, "goto") == 0 || strcmp(k, "fallthrough") == 0 ||
            strcmp(k, "type") == 0) {
            syntax_error(p, t, "comando '%s' não é suportado neste subconjunto de Go", k);
            return;
        }
        if (!tok_is(t, "func")) {
            syntax_error(p, t, "palavra reservada '%s' inesperada no início de um comando", k);
            return;
        }
    }
    if (is(p, "{")) {
        node_add(block, parse_block(p, ""));
        return;
    }
    if (is(p, ";")) return; /* comando vazio */
    node_add(block, parse_simple_stmt(p));
}

/* Block = "{" { Statement ";" } "}" .  O ';' antes de '}' é opcional. */
static Node *parse_block(Parser *p, const char *context) {
    const Token *t = cur(p);
    if (!expect(p, "{", context)) return NULL;
    Node *block = node_new(N_BLOCK, NULL, t->line, t->col);

    while (!is(p, "}") && !at_eof(p)) {
        size_t before = p->pos;
        parse_statement(p, block);
        if (!p->panic && !is(p, "}")) expect_terminator(p, "depois do comando");
        if (p->panic) sync_statement(p);
        if (p->pos == before && !is(p, "}")) advance_tok(p); /* garante progresso */
    }
    block->end_line = cur(p)->line;
    expect(p, "}", "para fechar o bloco");
    return block;
}

/* Params = [ ParamGroup { "," ParamGroup } ] .   ParamGroup = IdentList Type . */
static void parse_params(Parser *p, Node *params) {
    const Token *pending[64];
    int npending = 0;

    for (;;) {
        const Token *name = expect_ident(p, "como nome de parâmetro");
        if (!name) return;
        if (npending == 64) {
            syntax_error(p, name, "parâmetros demais");
            return;
        }
        pending[npending++] = name;
        if (accept(p, ",")) continue;  /* a, b int: o tipo vem depois */
        if (is(p, ")")) break;

        Node *type = parse_type(p);
        if (!type) return;
        for (int i = 0; i < npending; i++) {
            Node *prm = leaf(N_PARAM, pending[i]);
            node_add(prm, node_new(N_TYPE, type->text, type->line, type->col));
            node_add(params, prm);
        }
        ast_free(type);
        npending = 0;
        if (!accept(p, ",") || is(p, ")")) break;
    }
    if (npending > 0)
        syntax_error(p, pending[npending - 1],
                     "parâmetro '%s' sem tipo (todo parâmetro precisa de nome e tipo)",
                     pending[npending - 1]->lexeme);
}

/* FuncDecl = "func" identifier "(" Params ")" [ Type ] Block . */
static void parse_func_decl(Parser *p, Node *prog) {
    advance_tok(p); /* func */
    if (is(p, "(")) {
        syntax_error(p, cur(p), "métodos (func com receptor) não são suportados neste subconjunto");
        return;
    }
    const Token *name = expect_ident(p, "como nome da função");
    if (!name) return;
    Node *fn = leaf(N_FUNC_DECL, name);
    node_add(prog, fn);

    const Token *lp = cur(p);
    Node *params = node_new(N_PARAM_LIST, NULL, lp->line, lp->col);
    node_add(fn, params);
    if (!expect(p, "(", "depois do nome da função")) return;
    if (!is(p, ")")) parse_params(p, params);
    if (p->panic || !expect(p, ")", "para fechar a lista de parâmetros")) return;

    Node *result = NULL;
    if (is(p, ";") && cur(p)->implicit) {
        syntax_error(p, cur(p), "o '{' do corpo da função deve ficar na mesma linha da declaração");
        return;
    }
    if (!is(p, "{")) {
        if (is(p, "(")) {
            syntax_error(p, cur(p), "múltiplos valores de retorno não são suportados neste subconjunto");
            return;
        }
        result = parse_type(p);
        if (!result) return;
    }
    node_add(fn, result);
    node_add(fn, parse_block(p, "para abrir o corpo da função"));
}

/* ImportDecl = "import" ( string | "(" { string ";" } ")" ) . */
static void parse_import_spec(Parser *p, Node *prog) {
    const Token *t = cur(p);
    if (t->type == TK_IDENT || is(p, ".")) {
        syntax_error(p, t, "apelidos em import não são suportados neste subconjunto");
        return;
    }
    if (t->type != TK_STRING) {
        syntax_error(p, t, "esperado caminho do pacote entre aspas no import, encontrado %s", describe(t));
        return;
    }
    advance_tok(p);
    node_add(prog, leaf(N_IMPORT, t));
}

static void parse_import(Parser *p, Node *prog) {
    advance_tok(p); /* import */
    if (!accept(p, "(")) {
        parse_import_spec(p, prog);
        return;
    }
    while (!is(p, ")") && !at_eof(p)) {
        parse_import_spec(p, prog);
        if (p->panic) return;
        if (!is(p, ")")) expect_terminator(p, "entre os imports");
        if (p->panic) return;
    }
    expect(p, ")", "para fechar o grupo import");
}

/*
 * Program = "package" identifier ";" { ImportDecl ";" }
 *           { ( FuncDecl | VarDecl | ConstDecl ) ";" } .
 */
Node *parse_program(const TokenList *tokens) {
    Parser parser;
    Parser *p = &parser;
    p->toks = tokens->items;
    p->count = tokens->count;
    p->pos = 0;
    p->panic = 0;

    const Token *t = cur(p);
    Node *prog = node_new(N_PROGRAM, NULL, t->line, t->col);

    if (expect(p, "package", "no início do arquivo")) {
        const Token *name = expect_ident(p, "depois de 'package'");
        if (name) prog->text = xstrdup(name->lexeme);
        if (!p->panic) expect_terminator(p, "depois da cláusula package");
    }
    if (p->panic) sync_top_level(p);

    int seen_decl = 0;
    while (!at_eof(p)) {
        size_t before = p->pos;
        t = cur(p);

        if (accept(p, ";")) continue; /* ';' solto */
        if (tok_is(t, "import")) {
            if (seen_decl)
                error_report(PHASE_SYNTAX, t->line, t->col, "import deve vir antes das demais declarações");
            parse_import(p, prog);
        } else if (tok_is(t, "func")) {
            seen_decl = 1;
            parse_func_decl(p, prog);
        } else if (tok_is(t, "var")) {
            seen_decl = 1;
            parse_var_decl(p, prog, N_VAR_DECL);
        } else if (tok_is(t, "const")) {
            seen_decl = 1;
            parse_var_decl(p, prog, N_CONST_DECL);
        } else if (tok_is(t, "type")) {
            syntax_error(p, t, "declaração de tipos ('type') não é suportada neste subconjunto");
        } else {
            syntax_error(p, t, "esperada declaração (func, var, const ou import) no nível do pacote, "
                               "encontrado %s", describe(t));
        }

        if (!p->panic && !at_eof(p)) expect_terminator(p, "depois da declaração");
        if (p->panic) sync_top_level(p);
        if (p->pos == before) advance_tok(p); /* garante progresso */
    }
    return prog;
}
