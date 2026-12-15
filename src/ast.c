#include "ast.h"

#include <stdlib.h>

static void *xcalloc(size_t count, size_t size) {
    void *ptr = calloc(count, size);
    if (!ptr) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }
    return ptr;
}

const char *type_kind_name(TypeKind t) {
    switch (t) {
        case TYPE_INT: return "int";
        case TYPE_VOID: return "void";
        default: return "unknown";
    }
}

Expr *expr_new(ExprKind kind, SourceLoc loc) {
    Expr *e = (Expr *)xcalloc(1, sizeof(Expr));
    e->kind = kind;
    e->loc = loc;
    e->eval_type = TYPE_UNKNOWN;
    e->sym_id = -1;
    return e;
}

Stmt *stmt_new(StmtKind kind, SourceLoc loc) {
    Stmt *s = (Stmt *)xcalloc(1, sizeof(Stmt));
    s->kind = kind;
    s->loc = loc;
    s->sym_id = -1;
    return s;
}

FuncDecl *func_decl_new(SourceLoc loc) {
    FuncDecl *f = (FuncDecl *)xcalloc(1, sizeof(FuncDecl));
    f->loc = loc;
    f->sym_id = -1;
    return f;
}

Program *program_new(void) {
    return (Program *)xcalloc(1, sizeof(Program));
}

void expr_free(Expr *e) {
    if (!e) return;
    free(e->ident);
    expr_free(e->left);
    expr_free(e->right);
    for (size_t i = 0; i < e->arg_count; i++) {
        expr_free(e->args[i]);
    }
    free(e->args);
    free(e);
}

void stmt_free(Stmt *s) {
    if (!s) return;
    for (size_t i = 0; i < s->item_count; i++) {
        stmt_free(s->items[i]);
    }
    free(s->items);
    free(s->decl_name);
    expr_free(s->decl_init);
    expr_free(s->expr);
    expr_free(s->cond);
    stmt_free(s->then_branch);
    stmt_free(s->else_branch);
    stmt_free(s->for_init);
    expr_free(s->for_update);
    stmt_free(s->body);
    free(s);
}

void func_decl_free(FuncDecl *f) {
    if (!f) return;
    free(f->name);
    for (size_t i = 0; i < f->param_count; i++) {
        free(f->params[i].name);
    }
    free(f->params);
    stmt_free(f->body);
    free(f);
}

void program_free(Program *p) {
    if (!p) return;
    for (size_t i = 0; i < p->func_count; i++) {
        func_decl_free(p->funcs[i]);
    }
    free(p->funcs);
    free(p);
}

static void print_indent(FILE *out, int depth) {
    for (int i = 0; i < depth; i++) {
        fputs("  ", out);
    }
}

static const char *op_symbol(TokenKind op) {
    switch (op) {
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR: return "*";
        case TOK_SLASH: return "/";
        case TOK_PERCENT: return "%";
        case TOK_LT: return "<";
        case TOK_LE: return "<=";
        case TOK_GT: return ">";
        case TOK_GE: return ">=";
        case TOK_EQ: return "==";
        case TOK_NE: return "!=";
        case TOK_BANG: return "!";
        case TOK_AND_AND: return "&&";
        case TOK_OR_OR: return "||";
        case TOK_ASSIGN: return "=";
        default: return "?";
    }
}

static void dump_expr(const Expr *e, FILE *out, int depth) {
    if (!e) return;
    print_indent(out, depth);
    switch (e->kind) {
        case EXPR_INT_LIT:
            fprintf(out, "IntLit(%d) @%d:%d\n", e->int_val, e->loc.line, e->loc.col);
            break;
        case EXPR_VAR:
            fprintf(out, "Var(%s) @%d:%d\n", e->ident, e->loc.line, e->loc.col);
            break;
        case EXPR_PAREN:
            fprintf(out, "Paren @%d:%d\n", e->loc.line, e->loc.col);
            dump_expr(e->left, out, depth + 1);
            break;
        case EXPR_UNARY:
            fprintf(out, "Unary(%s) @%d:%d\n", op_symbol(e->op), e->loc.line, e->loc.col);
            dump_expr(e->left, out, depth + 1);
            break;
        case EXPR_BINARY:
            fprintf(out, "Binary(%s) @%d:%d\n", op_symbol(e->op), e->loc.line, e->loc.col);
            dump_expr(e->left, out, depth + 1);
            dump_expr(e->right, out, depth + 1);
            break;
        case EXPR_ASSIGN:
            fprintf(out, "Assign(=) @%d:%d\n", e->loc.line, e->loc.col);
            dump_expr(e->left, out, depth + 1);
            dump_expr(e->right, out, depth + 1);
            break;
        case EXPR_CALL:
            fprintf(out, "Call(%s) @%d:%d\n", e->ident, e->loc.line, e->loc.col);
            for (size_t i = 0; i < e->arg_count; i++) {
                dump_expr(e->args[i], out, depth + 1);
            }
            break;
    }
}

static void dump_stmt(const Stmt *s, FILE *out, int depth) {
    if (!s) return;
    print_indent(out, depth);
    switch (s->kind) {
        case STMT_BLOCK:
            fprintf(out, "Block @%d:%d\n", s->loc.line, s->loc.col);
            for (size_t i = 0; i < s->item_count; i++) {
                dump_stmt(s->items[i], out, depth + 1);
            }
            break;
        case STMT_LOCAL_DECL:
            fprintf(out, "LocalDecl(int %s) @%d:%d\n", s->decl_name, s->loc.line, s->loc.col);
            if (s->decl_init) {
                dump_expr(s->decl_init, out, depth + 1);
            }
            break;
        case STMT_EXPR:
            if (s->expr) {
                fprintf(out, "ExprStmt @%d:%d\n", s->loc.line, s->loc.col);
                dump_expr(s->expr, out, depth + 1);
            } else {
                fprintf(out, "EmptyStmt @%d:%d\n", s->loc.line, s->loc.col);
            }
            break;
        case STMT_IF:
            fprintf(out, "If @%d:%d\n", s->loc.line, s->loc.col);
            print_indent(out, depth + 1);
            fprintf(out, "Cond:\n");
            dump_expr(s->cond, out, depth + 2);
            print_indent(out, depth + 1);
            fprintf(out, "Then:\n");
            dump_stmt(s->then_branch, out, depth + 2);
            if (s->else_branch) {
                print_indent(out, depth + 1);
                fprintf(out, "Else:\n");
                dump_stmt(s->else_branch, out, depth + 2);
            }
            break;
        case STMT_WHILE:
            fprintf(out, "While @%d:%d\n", s->loc.line, s->loc.col);
            print_indent(out, depth + 1);
            fprintf(out, "Cond:\n");
            dump_expr(s->cond, out, depth + 2);
            print_indent(out, depth + 1);
            fprintf(out, "Body:\n");
            dump_stmt(s->body, out, depth + 2);
            break;
        case STMT_FOR:
            fprintf(out, "For @%d:%d\n", s->loc.line, s->loc.col);
            if (s->for_init) {
                print_indent(out, depth + 1);
                fprintf(out, "Init:\n");
                dump_stmt(s->for_init, out, depth + 2);
            }
            if (s->cond) {
                print_indent(out, depth + 1);
                fprintf(out, "Cond:\n");
                dump_expr(s->cond, out, depth + 2);
            }
            if (s->for_update) {
                print_indent(out, depth + 1);
                fprintf(out, "Update:\n");
                dump_expr(s->for_update, out, depth + 2);
            }
            print_indent(out, depth + 1);
            fprintf(out, "Body:\n");
            dump_stmt(s->body, out, depth + 2);
            break;
        case STMT_BREAK:
            fprintf(out, "Break @%d:%d\n", s->loc.line, s->loc.col);
            break;
        case STMT_CONTINUE:
            fprintf(out, "Continue @%d:%d\n", s->loc.line, s->loc.col);
            break;
        case STMT_RETURN:
            fprintf(out, "Return @%d:%d\n", s->loc.line, s->loc.col);
            if (s->expr) {
                dump_expr(s->expr, out, depth + 1);
            }
            break;
    }
}

void dump_ast(const Program *p, FILE *out) {
    fprintf(out, "Program\n");
    if (!p) return;
    for (size_t i = 0; i < p->func_count; i++) {
        const FuncDecl *f = p->funcs[i];
        print_indent(out, 1);
        fprintf(out, "%s(%s %s(",
                f->is_def ? "FuncDef" : "FuncProto",
                type_kind_name(f->return_type),
                f->name);
        if (f->param_count == 0) {
            fputs("void", out);
        } else {
            for (size_t j = 0; j < f->param_count; j++) {
                if (j > 0) fputs(", ", out);
                if (f->params[j].name) {
                    fprintf(out, "int %s", f->params[j].name);
                } else {
                    fputs("int", out);
                }
            }
        }
        fprintf(out, ")) @%d:%d\n", f->loc.line, f->loc.col);
        if (f->body) {
            dump_stmt(f->body, out, 2);
        }
    }
}