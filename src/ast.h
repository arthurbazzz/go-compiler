/*
 * ast.h - árvore sintática abstrata.
 *
 * Todos os nós usam a mesma struct: um tipo (kind), um texto opcional
 * (nome, operador ou lexema do literal) e uma lista ordenada de filhos.
 * Filhos opcionais ficam como NULL, para que cada posição tenha um
 * significado fixo. Convenção de filhos por tipo de nó:
 *
 *   Program       text=pacote   filhos: Import*, FuncDecl*, VarDecl*, ConstDecl*
 *   Import        text=caminho
 *   FuncDecl      text=nome     [0]=Params [1]=Type|NULL (retorno) [2]=Block
 *   Params                      filhos: Param*
 *   Param         text=nome     [0]=Type
 *   Type          text=nome do tipo
 *   VarDecl/ConstDecl           [0]=Names [1]=Type|NULL [2]=Exprs|NULL
 *   Names                       filhos: Ident*
 *   Exprs                       filhos: expressões
 *   Block                       filhos: comandos
 *   ShortVarDecl                [0]=Names [1]=Exprs          (a, b := 1, 2)
 *   Assign        text=op       [0]=Exprs (alvos) [1]=Exprs   (=, +=, ...)
 *   IncDec        text=++|--    [0]=expressão
 *   If                          [0]=init|NULL [1]=cond [2]=Block [3]=If|Block|NULL
 *   For                         [0]=init|NULL [1]=cond|NULL [2]=post|NULL [3]=Block
 *   Return                      [0]=Exprs (pode estar vazia)
 *   Break, Continue
 *   ExprStmt                    [0]=expressão (uma chamada)
 *   BinOp         text=op       [0]=esq [1]=dir
 *   UnaryOp       text=op       [0]=operando
 *   Call                        [0]=função [1]=Exprs (argumentos)
 *   Selector      text=campo    [0]=expressão (pacote)         (fmt.Println)
 *   Ident, Int, Float, Imag, Rune, String   text=lexema
 */
#ifndef AST_H
#define AST_H

#include <stdio.h>

typedef enum {
    N_PROGRAM, N_IMPORT, N_FUNC_DECL, N_PARAM_LIST, N_PARAM, N_TYPE,
    N_VAR_DECL, N_CONST_DECL, N_IDENT_LIST, N_EXPR_LIST,
    N_BLOCK, N_SHORT_VAR_DECL, N_ASSIGN, N_INC_DEC, N_IF, N_FOR,
    N_RETURN, N_BREAK, N_CONTINUE, N_EXPR_STMT,
    N_BINARY, N_UNARY, N_CALL, N_SELECTOR,
    N_IDENT, N_INT_LIT, N_FLOAT_LIT, N_IMAG_LIT, N_RUNE_LIT, N_STRING_LIT
} NodeKind;

typedef struct Node {
    NodeKind kind;
    char *text;      /* pode ser NULL */
    int line, col;
    int end_line;    /* em Block: linha do '}' */
    struct Node **kids;
    int nkids, cap;
} Node;

Node *node_new(NodeKind kind, const char *text, int line, int col);
/* Acrescenta um filho (NULL é permitido e ocupa a posição). */
void node_add(Node *parent, Node *child);
/* Filho i, ou NULL se não existir. */
Node *node_kid(const Node *n, int i);
const char *node_kind_name(NodeKind kind);
/* Imprime a árvore indentada, dois espaços por nível. */
void ast_print(FILE *out, const Node *root);
void ast_free(Node *n);

#endif
