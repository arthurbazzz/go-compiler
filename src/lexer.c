/*
 * lexer.c - analisador léxico escrito à mão (sem Lex/Flex).
 *
 * Cada função scan_* implementa um dos AFDs de analise_lexica_go.md.
 * lexer_run() olha o caractere atual e despacha para o AFD certo.
 */
#include "lexer.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "util.h"

#define END_OF_INPUT (-1)

/* As 25 palavras reservadas de Go (seção 2). */
static const char *const KEYWORDS[] = {
    "break", "case", "chan", "const", "continue", "default", "defer",
    "else", "fallthrough", "for", "func", "go", "goto", "if", "import",
    "interface", "map", "package", "range", "return", "select", "struct",
    "switch", "type", "var", NULL
};

/*
 * Operadores e delimitadores, do mais longo para o mais curto.
 * Testar nessa ordem implementa o maximal munch (seção 3.9):
 * "<<=" é tentado antes de "<<", que é tentado antes de "<".
 */
static const char *const PUNCTUATION[] = {
    "<<=", ">>=", "&^=", "...",
    "&&", "||", "<-", "++", "--", "==", "!=", "<=", ">=", ":=",
    "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>", "&^",
    "+", "-", "*", "/", "%", "&", "|", "^", "<", ">", "=", "!", "~",
    "(", ")", "[", "]", "{", "}", ",", ";", ".", ":", NULL
};

/* Quais itens de PUNCTUATION são DELIMITADOR (seção 3.10). */
static const char *const DELIMITERS[] = {
    "(", ")", "[", "]", "{", "}", ",", ";", ".", ":", "...", NULL
};

typedef struct {
    const char *src;
    size_t len;
    size_t pos;
    int line, col;
    TokenList *out;
    HashTable *symtab;
    int semicolon_allowed; /* o último token permite inserir ';' (seção 4) */
} Lexer;

static int in_list(const char *s, const char *const *list) {
    for (; *list; list++)
        if (strcmp(s, *list) == 0) return 1;
    return 0;
}

int lexer_is_keyword(const char *s) {
    return in_list(s, KEYWORDS);
}

/* ---------- leitura de caracteres ---------- */

static int peek_at(const Lexer *L, size_t k) {
    size_t i = L->pos + k;
    return i < L->len ? (unsigned char)L->src[i] : END_OF_INPUT;
}

static int peek(const Lexer *L) {
    return peek_at(L, 0);
}

/* Consome um byte e atualiza linha e coluna. */
static int advance(Lexer *L) {
    int c = peek(L);
    if (c == END_OF_INPUT) return c;
    L->pos++;
    if (c == '\n') {
        L->line++;
        L->col = 1;
    } else if ((c & 0xC0) != 0x80) {
        L->col++; /* bytes de continuação UTF-8 não contam como coluna */
    }
    return c;
}

/* Consome um caractere UTF-8 inteiro (1 a 4 bytes). */
static void advance_char(Lexer *L) {
    int c = advance(L);
    if (c >= 0xC0)
        while ((peek(L) & 0xC0) == 0x80) advance(L);
}

static int is_letter(int c) { return c != END_OF_INPUT && (isalpha(c) || c == '_'); }
static int is_digit(int c) { return c != END_OF_INPUT && isdigit(c); }
static int is_hex(int c) { return c != END_OF_INPUT && isxdigit(c); }
static int is_octal(int c) { return c >= '0' && c <= '7'; }

/* ---------- emissão de tokens ---------- */

static void push_token(TokenList *list, Token tok) {
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 256;
        list->items = xrealloc(list->items, list->cap * sizeof *list->items);
    }
    list->items[list->count++] = tok;
}

/* Regra de inserção de ';' (seção 4): depende do último token emitido. */
static int allows_semicolon(const Token *t) {
    switch (t->type) {
    case TK_IDENT: case TK_INT: case TK_FLOAT: case TK_IMAG:
    case TK_RUNE: case TK_STRING:
        return 1;
    case TK_KEYWORD:
        return strcmp(t->lexeme, "break") == 0 || strcmp(t->lexeme, "continue") == 0 ||
               strcmp(t->lexeme, "fallthrough") == 0 || strcmp(t->lexeme, "return") == 0;
    case TK_OPERATOR:
        return strcmp(t->lexeme, "++") == 0 || strcmp(t->lexeme, "--") == 0;
    case TK_DELIMITER:
        return strcmp(t->lexeme, ")") == 0 || strcmp(t->lexeme, "]") == 0 ||
               strcmp(t->lexeme, "}") == 0;
    default:
        return 0;
    }
}

/* Cria o token com o texto de src[start .. pos). */
static Token *emit(Lexer *L, TokenType type, size_t start, int line, int col) {
    Token tok;
    tok.type = type;
    tok.lexeme = xstrndup(L->src + start, L->pos - start);
    tok.line = line;
    tok.col = col;
    tok.implicit = 0;
    push_token(L->out, tok);
    L->semicolon_allowed = allows_semicolon(&tok);
    return &L->out->items[L->out->count - 1];
}

static void emit_implicit_semicolon(Lexer *L, int line, int col) {
    Token tok;
    tok.type = TK_DELIMITER;
    tok.lexeme = xstrdup(";");
    tok.line = line;
    tok.col = col;
    tok.implicit = 1;
    push_token(L->out, tok);
    L->semicolon_allowed = 0;
}

/* Tabela de símbolos inicial: guarda a 1ª ocorrência e conta as demais. */
static void record_identifier(Lexer *L, const Token *t) {
    LexSymbol *s = ht_get(L->symtab, t->lexeme);
    if (s) {
        s->occurrences++;
        return;
    }
    s = xmalloc(sizeof *s);
    s->line = t->line;
    s->col = t->col;
    s->occurrences = 1;
    ht_put(L->symtab, t->lexeme, s);
}

/* ---------- AFDs ---------- */

/* IDENTIFICADOR: L(L|D)*. Depois consulta a tabela de palavras reservadas. */
static void scan_identifier(Lexer *L) {
    size_t start = L->pos;
    int line = L->line, col = L->col;
    while (is_letter(peek(L)) || is_digit(peek(L))) advance(L);

    Token *tok = emit(L, TK_IDENT, start, line, col);
    if (lexer_is_keyword(tok->lexeme)) {
        tok->type = TK_KEYWORD;
        L->semicolon_allowed = allows_semicolon(tok);
    } else {
        record_identifier(L, tok);
    }
}

/*
 * LIT_INT, LIT_FLOAT e LIT_IMAGINARIO combinados num só autômato
 * (seções 3.3 a 3.5). O tipo final depende de onde a leitura termina.
 */
static void scan_number(Lexer *L) {
    size_t start = L->pos;
    int line = L->line, col = L->col;
    TokenType type = TK_INT;
    int ok = 1;
    int c1 = peek_at(L, 1);

    if (peek(L) == '0' && (c1 == 'x' || c1 == 'X')) {
        /* q1 -x-> q3 -H-> q4 */
        advance(L);
        advance(L);
        if (!is_hex(peek(L))) {
            error_report(PHASE_LEXICAL, line, col, "literal hexadecimal sem dígitos após '0x'");
            ok = 0;
        }
        while (is_hex(peek(L))) advance(L);
    } else if (peek(L) == '0' && (c1 == 'b' || c1 == 'B' || c1 == 'o' || c1 == 'O')) {
        /* q1 -b-> q5 -[01]-> q6   |   q1 -o-> q7 -[0-7]-> q8 */
        int binary = (c1 == 'b' || c1 == 'B');
        int ndigits = 0, bad = 0;
        advance(L);
        advance(L);
        while (is_digit(peek(L))) {
            if (peek(L) > (binary ? '1' : '7')) bad = 1;
            advance(L);
            ndigits++;
        }
        if (ndigits == 0) {
            error_report(PHASE_LEXICAL, line, col, "literal %s sem dígitos após '0%c'",
                         binary ? "binário" : "octal", c1);
            ok = 0;
        } else if (bad) {
            error_report(PHASE_LEXICAL, line, col, "dígito inválido em literal %s '%.*s'",
                         binary ? "binário" : "octal", (int)(L->pos - start), L->src + start);
            ok = 0;
        }
    } else {
        int leading_zero = (peek(L) == '0');
        int bad_octal = 0;
        /* parte inteira (q1/q2 do inteiro, q1 do float) */
        while (is_digit(peek(L))) {
            if (peek(L) >= '8') bad_octal = 1;
            advance(L);
        }
        /* ponto e fração: q1 -.-> q2, ou q0 -.-> q6 -D-> q2 */
        if (peek(L) == '.') {
            type = TK_FLOAT;
            advance(L);
            while (is_digit(peek(L))) advance(L);
        }
        /* expoente: q3 -[+-]-> q4 -D-> q5 */
        if (peek(L) == 'e' || peek(L) == 'E') {
            type = TK_FLOAT;
            advance(L);
            if (peek(L) == '+' || peek(L) == '-') advance(L);
            if (!is_digit(peek(L))) {
                error_report(PHASE_LEXICAL, line, col, "expoente sem dígitos no literal float '%.*s'",
                             (int)(L->pos - start), L->src + start);
                ok = 0;
            }
            while (is_digit(peek(L))) advance(L);
        }
        /* "0" seguido de dígitos é octal no estilo antigo (052): 8 e 9 não valem */
        if (type == TK_INT && leading_zero && bad_octal && peek(L) != 'i') {
            error_report(PHASE_LEXICAL, line, col,
                         "dígito inválido em literal octal '%.*s' (8 e 9 não são octais)",
                         (int)(L->pos - start), L->src + start);
            ok = 0;
        }
    }

    /* sufixo imaginário: q1/q2/q5 -i-> q7 */
    if (peek(L) == 'i') {
        advance(L);
        type = TK_IMAG;
    }

    /* letras ou dígitos colados no número (12abc, 0x1g) */
    if (ok && (is_letter(peek(L)) || is_digit(peek(L)))) {
        while (is_letter(peek(L)) || is_digit(peek(L))) advance(L);
        error_report(PHASE_LEXICAL, line, col, "literal numérico malformado '%.*s'",
                     (int)(L->pos - start), L->src + start);
    }
    emit(L, type, start, line, col);
}

/*
 * Sequência de escape, chamada logo depois da '\' (estado q3 das seções
 * 3.6 e 3.7). 'quote' é a aspa que pode ser escapada (' ou ").
 * Devolve 1 se o escape for válido.
 */
static int scan_escape(Lexer *L, int quote, int line, int col) {
    int c = peek(L);
    int digits = 0, octal = 0;

    if (c == quote || (c > 0 && strchr("abfnrtv\\", c))) {
        advance(L);
        return 1;
    }
    switch (c) {
    case 'x': digits = 2; advance(L); break;
    case 'u': digits = 4; advance(L); break;
    case 'U': digits = 8; advance(L); break;
    default:
        if (is_octal(c)) {
            digits = 3; /* o primeiro dígito faz parte dos três */
            octal = 1;
        } else {
            if (c > ' ' && c < 127)
                error_report(PHASE_LEXICAL, line, col, "sequência de escape inválida '\\%c'", c);
            else
                error_report(PHASE_LEXICAL, line, col, "sequência de escape inválida");
            if (c != END_OF_INPUT && c != '\n') advance_char(L);
            return 0;
        }
    }
    /* um estado por dígito: H{2}, H{4}, H{8} ou [0-7]{3} */
    for (int i = 0; i < digits; i++) {
        int d = peek(L);
        if (octal ? !is_octal(d) : !is_hex(d)) {
            error_report(PHASE_LEXICAL, line, col,
                         "sequência de escape incompleta: esperados %d dígitos %s",
                         digits, octal ? "octais" : "hexadecimais");
            return 0;
        }
        advance(L);
    }
    return 1;
}

/* LIT_RUNA (seção 3.6): exatamente um caractere ou escape entre aspas simples. */
static void scan_rune(Lexer *L) {
    size_t start = L->pos;
    int line = L->line, col = L->col;
    int count = 0, ok = 1;
    advance(L); /* ' */
    for (;;) {
        int c = peek(L);
        if (c == END_OF_INPUT || c == '\n') {
            error_report(PHASE_LEXICAL, line, col, "literal de runa não terminado");
            ok = 0;
            break;
        }
        if (c == '\'') {
            advance(L);
            break;
        }
        if (c == '\\') {
            int el = L->line, ec = L->col;
            advance(L);
            if (!scan_escape(L, '\'', el, ec)) ok = 0;
        } else {
            advance_char(L);
        }
        count++;
    }
    if (ok && count == 0)
        error_report(PHASE_LEXICAL, line, col, "literal de runa vazio");
    else if (ok && count > 1)
        error_report(PHASE_LEXICAL, line, col, "literal de runa com mais de um caractere: %.*s",
                     (int)(L->pos - start), L->src + start);
    emit(L, TK_RUNE, start, line, col);
}

/* LIT_STRING interpretada (seção 3.7): não pode atravessar linhas. */
static void scan_string(Lexer *L) {
    size_t start = L->pos;
    int line = L->line, col = L->col;
    advance(L); /* " */
    for (;;) {
        int c = peek(L);
        if (c == END_OF_INPUT || c == '\n') {
            error_report(PHASE_LEXICAL, line, col, "string não terminada (falta '\"' antes do fim da linha)");
            break;
        }
        if (c == '"') {
            advance(L);
            break;
        }
        if (c == '\\') {
            int el = L->line, ec = L->col;
            advance(L);
            scan_escape(L, '"', el, ec);
        } else {
            advance_char(L);
        }
    }
    emit(L, TK_STRING, start, line, col);
}

/* LIT_STRING crua (seção 3.8): tudo até a próxima crase, inclusive '\n'. */
static void scan_raw_string(Lexer *L) {
    size_t start = L->pos;
    int line = L->line, col = L->col;
    advance(L); /* ` */
    while (peek(L) != '`' && peek(L) != END_OF_INPUT) advance(L);
    if (peek(L) == '`') advance(L);
    else error_report(PHASE_LEXICAL, line, col, "string crua não terminada (falta '`')");
    emit(L, TK_STRING, start, line, col);
}

/* COMENTARIO de bloco (seção 3.12). Devolve 1 se havia '\n' dentro dele. */
static int skip_block_comment(Lexer *L) {
    int line = L->line, col = L->col;
    int had_newline = 0;
    advance(L);
    advance(L); /* barra-asterisco */
    for (;;) {
        int c = peek(L);
        if (c == END_OF_INPUT) {
            error_report(PHASE_LEXICAL, line, col, "comentário de bloco não terminado (falta '*/')");
            return had_newline;
        }
        if (c == '*' && peek_at(L, 1) == '/') {
            advance(L);
            advance(L);
            return had_newline;
        }
        if (c == '\n') had_newline = 1;
        advance(L);
    }
}

/* OPERADOR e DELIMITADOR com maximal munch (seções 3.9 e 3.10). */
static int scan_punctuation(Lexer *L) {
    for (int i = 0; PUNCTUATION[i]; i++) {
        size_t n = strlen(PUNCTUATION[i]);
        if (L->pos + n <= L->len && strncmp(L->src + L->pos, PUNCTUATION[i], n) == 0) {
            size_t start = L->pos;
            int line = L->line, col = L->col;
            for (size_t k = 0; k < n; k++) advance(L);
            emit(L, in_list(PUNCTUATION[i], DELIMITERS) ? TK_DELIMITER : TK_OPERATOR, start, line, col);
            return 1;
        }
    }
    return 0;
}

static void report_invalid_char(Lexer *L) {
    size_t start = L->pos;
    int line = L->line, col = L->col;
    int c = peek(L);
    advance_char(L);
    if (c < 0x20 || c == 0x7F)
        error_report(PHASE_LEXICAL, line, col, "caractere de controle inválido (código %d)", c);
    else
        error_report(PHASE_LEXICAL, line, col, "caractere inválido '%.*s'",
                     (int)(L->pos - start), L->src + start);
}

/* ---------- laço principal ---------- */

void lexer_run(const char *src, size_t len, TokenList *out, HashTable *symtab) {
    Lexer lexer;
    Lexer *L = &lexer;
    L->src = src;
    L->len = len;
    L->pos = 0;
    L->line = 1;
    L->col = 1;
    L->out = out;
    L->symtab = symtab;
    L->semicolon_allowed = 0;

    for (;;) {
        int c = peek(L);

        if (c == END_OF_INPUT) {
            if (L->semicolon_allowed) emit_implicit_semicolon(L, L->line, L->col);
            Token eof;
            eof.type = TK_EOF;
            eof.lexeme = xstrdup("");
            eof.line = L->line;
            eof.col = L->col;
            eof.implicit = 0;
            push_token(out, eof);
            return;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            advance(L);
        } else if (c == '\n') {
            if (L->semicolon_allowed) emit_implicit_semicolon(L, L->line, L->col);
            advance(L);
        } else if (c == '/' && peek_at(L, 1) == '/') {
            /* comentário de linha: o '\n' fica para a próxima volta */
            while (peek(L) != END_OF_INPUT && peek(L) != '\n') advance(L);
        } else if (c == '/' && peek_at(L, 1) == '*') {
            int line = L->line, col = L->col;
            if (skip_block_comment(L) && L->semicolon_allowed)
                emit_implicit_semicolon(L, line, col); /* comentário com '\n' vale como quebra de linha */
        } else if (is_letter(c)) {
            scan_identifier(L);
        } else if (is_digit(c) || (c == '.' && is_digit(peek_at(L, 1)))) {
            scan_number(L);
        } else if (c == '"') {
            scan_string(L);
        } else if (c == '`') {
            scan_raw_string(L);
        } else if (c == '\'') {
            scan_rune(L);
        } else if (!scan_punctuation(L)) {
            report_invalid_char(L);
        }
    }
}

/* ---------- impressão e liberação ---------- */

const char *token_type_name(TokenType type) {
    static const char *const names[] = {
        "PALAVRA_RESERVADA", "IDENTIFICADOR", "LIT_INT", "LIT_FLOAT",
        "LIT_IMAGINARIO", "LIT_RUNA", "LIT_STRING", "OPERADOR",
        "DELIMITADOR", "EOF"
    };
    return names[type];
}

void token_list_print(const TokenList *list, FILE *out) {
    fprintf(out, "%-10s %-18s %s\n", "LINHA:COL", "CLASSE", "LEXEMA");
    for (size_t i = 0; i < list->count; i++) {
        const Token *t = &list->items[i];
        char pos[32];
        snprintf(pos, sizeof pos, "%d:%d", t->line, t->col);
        fprintf(out, "%-10s %-18s ", pos, token_type_name(t->type));
        if (t->implicit) fputs("; (inserido no fim da linha)", out);
        else print_escaped(out, t->lexeme);
        fputc('\n', out);
    }
}

void lexer_print_symbols(const HashTable *symtab, FILE *out) {
    print_padded(out, "IDENTIFICADOR", 20);
    print_padded(out, "1ª OCORRÊNCIA", 16);
    fputs("OCORRÊNCIAS\n", out);
    for (const HashEntry *e = ht_first(symtab); e; e = e->order_next) {
        const LexSymbol *s = e->value;
        char pos[32];
        snprintf(pos, sizeof pos, "%d:%d", s->line, s->col);
        print_padded(out, e->key, 20);
        print_padded(out, pos, 16);
        fprintf(out, "%d\n", s->occurrences);
    }
}

void token_list_free(TokenList *list) {
    for (size_t i = 0; i < list->count; i++) free(list->items[i].lexeme);
    free(list->items);
    list->items = NULL;
    list->count = list->cap = 0;
}
