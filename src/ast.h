#ifndef CMINOR_AST_H
#define CMINOR_AST_H

#include "diagnostics.h"
#include "lexer.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef enum {
    TYPE_UNKNOWN = 0,
    TYPE_INT,
    TYPE_VOID
} TypeKind;

typedef enum {
    EXPR_INT_LIT,
    EXPR_VAR,
    EXPR_PAREN,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_ASSIGN,
    EXPR_CALL
} ExprKind;

typedef struct Expr Expr;
struct Expr {
    ExprKind kind;
    SourceLoc loc;

    int int_val;
    char *ident;
    TokenKind op;
    Expr *left;
    Expr *right;
    Expr **args;
    size_t arg_count;

    /* Semantic annotations (filled in Milestone 3) */
    TypeKind eval_type;
    bool is_lvalue;
    int sym_id;
};

typedef enum {
    STMT_BLOCK,
    STMT_LOCAL_DECL,
    STMT_EXPR,
    STMT_IF,
    STMT_WHILE,
    STMT_FOR,
    STMT_BREAK,
    STMT_CONTINUE,
    STMT_RETURN
} StmtKind;

typedef struct Stmt Stmt;
struct Stmt {
    StmtKind kind;
    SourceLoc loc;

    /* STMT_BLOCK */
    Stmt **items;
    size_t item_count;

    /* STMT_LOCAL_DECL */
    char *decl_name;
    Expr *decl_init;
    int sym_id;

    /* STMT_EXPR, STMT_RETURN */
    Expr *expr;

    /* STMT_IF, STMT_WHILE, STMT_FOR */
    Expr *cond;
    Stmt *then_branch;
    Stmt *else_branch;
    Stmt *for_init;
    Expr *for_update;
    Stmt *body;
};

typedef struct {
    char *name; /* NULL allowed in function prototypes */
    SourceLoc loc;
    int sym_id;
} Param;

typedef struct {
    bool is_def;
    TypeKind return_type;
    char *name;
    Param *params;
    size_t param_count;
    Stmt *body; /* NULL for prototype */
    SourceLoc loc;
    int sym_id;
} FuncDecl;

typedef struct {
    FuncDecl **funcs;
    size_t func_count;
} Program;

const char *type_kind_name(TypeKind t);

Expr *expr_new(ExprKind kind, SourceLoc loc);
Stmt *stmt_new(StmtKind kind, SourceLoc loc);
FuncDecl *func_decl_new(SourceLoc loc);
Program *program_new(void);

void expr_free(Expr *e);
void stmt_free(Stmt *s);
void func_decl_free(FuncDecl *f);
void program_free(Program *p);

void dump_ast(const Program *p, FILE *out);

#endif