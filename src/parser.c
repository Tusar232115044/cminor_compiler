#include "parser.h"

#include <stdlib.h>
#include <string.h>

#define CM_MAX_NESTING 256

typedef struct {
    const TokenList *tokens;
    size_t pos;
    DiagContext *diag;
    int expr_depth;
    int stmt_depth;
} Parser;

static const Token *peek(const Parser *p) {
    if (p->pos >= p->tokens->count) {
        return &p->tokens->items[p->tokens->count - 1];
    }
    return &p->tokens->items[p->pos];
}

static const Token *peek_next(const Parser *p) {
    if (p->pos + 1 >= p->tokens->count) {
        return &p->tokens->items[p->tokens->count - 1];
    }
    return &p->tokens->items[p->pos + 1];
}

static bool at_eof(const Parser *p) {
    return peek(p)->kind == TOK_EOF;
}

static bool check(const Parser *p, TokenKind kind) {
    return peek(p)->kind == kind;
}

static const Token *advance_tok(Parser *p) {
    const Token *t = peek(p);
    if (!at_eof(p)) {
        p->pos++;
    }
    return t;
}

static bool match(Parser *p, TokenKind kind) {
    if (check(p, kind)) {
        advance_tok(p);
        return true;
    }
    return false;
}

static bool expect(Parser *p, TokenKind kind, const char *what) {
    if (check(p, kind)) {
        advance_tok(p);
        return true;
    }
    const Token *t = peek(p);
    diag_error(p->diag, DIAG_SYNTAX_ERROR, t->loc,
               "expected %s, got '%s'", what, t->lexeme);
    return false;
}

static void sync_to_stmt_end(Parser *p) {
    while (!at_eof(p)) {
        TokenKind k = peek(p)->kind;
        if (k == TOK_SEMI) {
            advance_tok(p);
            return;
        }
        if (k == TOK_RBRACE) {
            return;
        }
        advance_tok(p);
    }
}

static void sync_to_top_level(Parser *p) {
    if (!at_eof(p)) {
        advance_tok(p);
    }
    while (!at_eof(p)) {
        TokenKind k = peek(p)->kind;
        if (k == TOK_KW_INT || k == TOK_KW_VOID) {
            return;
        }
        advance_tok(p);
    }
}

/* Forward declarations */
static Expr *parse_assignment_expr(Parser *p);
static Stmt *parse_stmt(Parser *p);
static Stmt *parse_block(Parser *p);

/* primary = integer_literal
 *         | identifier [ "(" [ arg_list ] ")" ]
 *         | "(" assignment_expr ")" ; */
static Expr *parse_primary(Parser *p) {
    const Token *t = peek(p);

    if (t->kind == TOK_INT_LIT) {
        advance_tok(p);
        Expr *e = expr_new(EXPR_INT_LIT, t->loc);
        e->int_val = t->int_val;
        return e;
    }

    if (t->kind == TOK_IDENT) {
        advance_tok(p);
        if (match(p, TOK_LPAREN)) {
            Expr *call = expr_new(EXPR_CALL, t->loc);
            call->ident = cm_strdup(t->lexeme);
            size_t cap = 0;

            if (!check(p, TOK_RPAREN)) {
                while (true) {
                    Expr *arg = parse_assignment_expr(p);
                    if (!arg) {
                        expr_free(call);
                        return NULL;
                    }
                    if (call->arg_count == cap) {
                        cap = cap == 0 ? 4 : cap * 2;
                        call->args = (Expr **)realloc(call->args, cap * sizeof(Expr *));
                    }
                    call->args[call->arg_count++] = arg;

                    if (!match(p, TOK_COMMA)) {
                        break;
                    }
                }
            }
            if (!expect(p, TOK_RPAREN, "')' after call arguments")) {
                expr_free(call);
                return NULL;
            }
            return call;
        }

        Expr *var = expr_new(EXPR_VAR, t->loc);
        var->ident = cm_strdup(t->lexeme);
        return var;
    }

    if (t->kind == TOK_LPAREN) {
        SourceLoc loc = t->loc;
        advance_tok(p);
        Expr *inner = parse_assignment_expr(p);
        if (!inner) return NULL;
        if (!expect(p, TOK_RPAREN, "')'")) {
            expr_free(inner);
            return NULL;
        }
        Expr *par = expr_new(EXPR_PAREN, loc);
        par->left = inner;
        return par;
    }

    diag_error(p->diag, DIAG_SYNTAX_ERROR, t->loc,
               "expected expression, got '%s'", t->lexeme);
    return NULL;
}

/* unary = ("+" | "-" | "!") unary | primary ; */
static Expr *parse_unary(Parser *p) {
    if (p->expr_depth >= CM_MAX_NESTING) {
        diag_error(p->diag, DIAG_LIMIT_ERROR, peek(p)->loc,
                   "expression nesting limit (%d) exceeded", CM_MAX_NESTING);
        return NULL;
    }
    p->expr_depth++;

    Expr *res = NULL;
    TokenKind k = peek(p)->kind;
    if (k == TOK_PLUS || k == TOK_MINUS || k == TOK_BANG) {
        const Token *op = advance_tok(p);
        Expr *operand = parse_unary(p);
        if (operand) {
            res = expr_new(EXPR_UNARY, op->loc);
            res->op = op->kind;
            res->left = operand;
        }
    } else {
        res = parse_primary(p);
    }

    p->expr_depth--;
    return res;
}

/* multiplicative = unary { ("*" | "/" | "%") unary } ; */
static Expr *parse_multiplicative(Parser *p) {
    Expr *left = parse_unary(p);
    if (!left) return NULL;
    while (check(p, TOK_STAR) || check(p, TOK_SLASH) || check(p, TOK_PERCENT)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_unary(p);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        Expr *bin = expr_new(EXPR_BINARY, op->loc);
        bin->op = op->kind;
        bin->left = left;
        bin->right = right;
        left = bin;
    }
    return left;
}

/* additive = multiplicative { ("+" | "-") multiplicative } ; */
static Expr *parse_additive(Parser *p) {
    Expr *left = parse_multiplicative(p);
    if (!left) return NULL;
    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_multiplicative(p);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        Expr *bin = expr_new(EXPR_BINARY, op->loc);
        bin->op = op->kind;
        bin->left = left;
        bin->right = right;
        left = bin;
    }
    return left;
}

/* relational = additive { ("<" | "<=" | ">" | ">=") additive } ; */
static Expr *parse_relational(Parser *p) {
    Expr *left = parse_additive(p);
    if (!left) return NULL;
    while (check(p, TOK_LT) || check(p, TOK_LE) || check(p, TOK_GT) || check(p, TOK_GE)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_additive(p);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        Expr *bin = expr_new(EXPR_BINARY, op->loc);
        bin->op = op->kind;
        bin->left = left;
        bin->right = right;
        left = bin;
    }
    return left;
}

/* equality = relational { ("==" | "!=") relational } ; */
static Expr *parse_equality(Parser *p) {
    Expr *left = parse_relational(p);
    if (!left) return NULL;
    while (check(p, TOK_EQ) || check(p, TOK_NE)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_relational(p);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        Expr *bin = expr_new(EXPR_BINARY, op->loc);
        bin->op = op->kind;
        bin->left = left;
        bin->right = right;
        left = bin;
    }
    return left;
}

/* logical_and = equality { "&&" equality } ; */
static Expr *parse_logical_and(Parser *p) {
    Expr *left = parse_equality(p);
    if (!left) return NULL;
    while (check(p, TOK_AND_AND)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_equality(p);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        Expr *bin = expr_new(EXPR_BINARY, op->loc);
        bin->op = op->kind;
        bin->left = left;
        bin->right = right;
        left = bin;
    }
    return left;
}

/* logical_or = logical_and { "||" logical_and } ; */
static Expr *parse_logical_or(Parser *p) {
    Expr *left = parse_logical_and(p);
    if (!left) return NULL;
    while (check(p, TOK_OR_OR)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_logical_and(p);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        Expr *bin = expr_new(EXPR_BINARY, op->loc);
        bin->op = op->kind;
        bin->left = left;
        bin->right = right;
        left = bin;
    }
    return left;
}

/* assignment_expr = logical_or [ "=" assignment_expr ] ; */
static Expr *parse_assignment_expr(Parser *p) {
    if (p->expr_depth >= CM_MAX_NESTING) {
        diag_error(p->diag, DIAG_LIMIT_ERROR, peek(p)->loc,
                   "expression nesting limit (%d) exceeded", CM_MAX_NESTING);
        return NULL;
    }
    p->expr_depth++;

    Expr *left = parse_logical_or(p);
    if (left && check(p, TOK_ASSIGN)) {
        const Token *op = advance_tok(p);
        Expr *right = parse_assignment_expr(p);
        if (!right) {
            expr_free(left);
            p->expr_depth--;
            return NULL;
        }
        Expr *assign = expr_new(EXPR_ASSIGN, op->loc);
        assign->op = TOK_ASSIGN;
        assign->left = left;
        assign->right = right;
        left = assign;
    }

    p->expr_depth--;
    return left;
}

/* local_decl = "int" identifier [ "=" assignment_expr ] ";" ; */
static Stmt *parse_local_decl(Parser *p) {
    const Token *kw = advance_tok(p); /* consumes 'int' */
    if (!check(p, TOK_IDENT)) {
        const Token *t = peek(p);
        diag_error(p->diag, DIAG_SYNTAX_ERROR, t->loc,
                   "expected identifier in local declaration, got '%s'", t->lexeme);
        return NULL;
    }
    const Token *id = advance_tok(p);

    Expr *init = NULL;
    if (match(p, TOK_ASSIGN)) {
        init = parse_assignment_expr(p);
        if (!init) return NULL;
    }

    if (check(p, TOK_COMMA)) {
        diag_error(p->diag, DIAG_SYNTAX_ERROR, peek(p)->loc,
                   "only one variable may be declared per declaration in C Minor");
        expr_free(init);
        return NULL;
    }

    if (!expect(p, TOK_SEMI, "';' after local declaration")) {
        expr_free(init);
        return NULL;
    }

    Stmt *s = stmt_new(STMT_LOCAL_DECL, kw->loc);
    s->decl_name = cm_strdup(id->lexeme);
    s->decl_init = init;
    return s;
}

static Stmt *parse_if_stmt(Parser *p) {
    const Token *kw = advance_tok(p);
    if (!expect(p, TOK_LPAREN, "'(' after 'if'")) return NULL;
    Expr *cond = parse_assignment_expr(p);
    if (!cond) return NULL;
    if (!expect(p, TOK_RPAREN, "')' after 'if' condition")) {
        expr_free(cond);
        return NULL;
    }
    Stmt *then_br = parse_stmt(p);
    if (!then_br) {
        expr_free(cond);
        return NULL;
    }
    Stmt *else_br = NULL;
    if (match(p, TOK_KW_ELSE)) {
        else_br = parse_stmt(p);
        if (!else_br) {
            expr_free(cond);
            stmt_free(then_br);
            return NULL;
        }
    }
    Stmt *s = stmt_new(STMT_IF, kw->loc);
    s->cond = cond;
    s->then_branch = then_br;
    s->else_branch = else_br;
    return s;
}

static Stmt *parse_while_stmt(Parser *p) {
    const Token *kw = advance_tok(p);
    if (!expect(p, TOK_LPAREN, "'(' after 'while'")) return NULL;
    Expr *cond = parse_assignment_expr(p);
    if (!cond) return NULL;
    if (!expect(p, TOK_RPAREN, "')' after 'while' condition")) {
        expr_free(cond);
        return NULL;
    }
    Stmt *body = parse_stmt(p);
    if (!body) {
        expr_free(cond);
        return NULL;
    }
    Stmt *s = stmt_new(STMT_WHILE, kw->loc);
    s->cond = cond;
    s->body = body;
    return s;
}

static Stmt *parse_for_stmt(Parser *p) {
    const Token *kw = advance_tok(p);
    if (!expect(p, TOK_LPAREN, "'(' after 'for'")) return NULL;

    /* for_init = local_decl | [ assignment_expr ] ";" ; */
    Stmt *init = NULL;
    if (check(p, TOK_KW_INT)) {
        init = parse_local_decl(p);
        if (!init) return NULL;
    } else if (match(p, TOK_SEMI)) {
        init = NULL;
    } else {
        SourceLoc loc = peek(p)->loc;
        Expr *e = parse_assignment_expr(p);
        if (!e) return NULL;
        if (!expect(p, TOK_SEMI, "';' after 'for' initializer")) {
            expr_free(e);
            return NULL;
        }
        init = stmt_new(STMT_EXPR, loc);
        init->expr = e;
    }

    /* [ assignment_expr ] ";" */
    Expr *cond = NULL;
    if (!check(p, TOK_SEMI)) {
        cond = parse_assignment_expr(p);
        if (!cond) {
            stmt_free(init);
            return NULL;
        }
    }
    if (!expect(p, TOK_SEMI, "';' after 'for' condition")) {
        stmt_free(init);
        expr_free(cond);
        return NULL;
    }

    /* [ assignment_expr ] ")" */
    Expr *update = NULL;
    if (!check(p, TOK_RPAREN)) {
        update = parse_assignment_expr(p);
        if (!update) {
            stmt_free(init);
            expr_free(cond);
            return NULL;
        }
    }
    if (!expect(p, TOK_RPAREN, "')' after 'for' clauses")) {
        stmt_free(init);
        expr_free(cond);
        expr_free(update);
        return NULL;
    }

    Stmt *body = parse_stmt(p);
    if (!body) {
        stmt_free(init);
        expr_free(cond);
        expr_free(update);
        return NULL;
    }

    Stmt *s = stmt_new(STMT_FOR, kw->loc);
    s->for_init = init;
    s->cond = cond;
    s->for_update = update;
    s->body = body;
    return s;
}

static Stmt *parse_stmt(Parser *p) {
    if (p->stmt_depth >= CM_MAX_NESTING) {
        diag_error(p->diag, DIAG_LIMIT_ERROR, peek(p)->loc,
                   "statement nesting limit (%d) exceeded", CM_MAX_NESTING);
        return NULL;
    }
    p->stmt_depth++;

    Stmt *res = NULL;
    const Token *t = peek(p);

    if (t->kind == TOK_LBRACE) {
        res = parse_block(p);
    } else if (t->kind == TOK_KW_IF) {
        res = parse_if_stmt(p);
    } else if (t->kind == TOK_KW_WHILE) {
        res = parse_while_stmt(p);
    } else if (t->kind == TOK_KW_FOR) {
        res = parse_for_stmt(p);
    } else if (t->kind == TOK_KW_BREAK) {
        SourceLoc loc = advance_tok(p)->loc;
        if (expect(p, TOK_SEMI, "';' after 'break'")) {
            res = stmt_new(STMT_BREAK, loc);
        }
    } else if (t->kind == TOK_KW_CONTINUE) {
        SourceLoc loc = advance_tok(p)->loc;
        if (expect(p, TOK_SEMI, "';' after 'continue'")) {
            res = stmt_new(STMT_CONTINUE, loc);
        }
    } else if (t->kind == TOK_KW_RETURN) {
        SourceLoc loc = advance_tok(p)->loc;
        Expr *e = NULL;
        if (!check(p, TOK_SEMI)) {
            e = parse_assignment_expr(p);
            if (!e) {
                p->stmt_depth--;
                return NULL;
            }
        }
        if (expect(p, TOK_SEMI, "';' after 'return'")) {
            res = stmt_new(STMT_RETURN, loc);
            res->expr = e;
        } else {
            expr_free(e);
        }
    } else if (t->kind == TOK_SEMI) {
        SourceLoc loc = advance_tok(p)->loc;
        res = stmt_new(STMT_EXPR, loc);
        res->expr = NULL;
    } else if (t->kind == TOK_KW_INT) {
        diag_error(p->diag, DIAG_SYNTAX_ERROR, t->loc,
                   "a declaration is not allowed where a statement is expected; wrap in '{ ... }'");
    } else {
        SourceLoc loc = t->loc;
        Expr *e = parse_assignment_expr(p);
        if (e) {
            if (expect(p, TOK_SEMI, "';' after expression")) {
                res = stmt_new(STMT_EXPR, loc);
                res->expr = e;
            } else {
                expr_free(e);
            }
        }
    }

    p->stmt_depth--;
    return res;
}

static Stmt *parse_block(Parser *p) {
    if (p->stmt_depth >= CM_MAX_NESTING) {
        diag_error(p->diag, DIAG_LIMIT_ERROR, peek(p)->loc,
                   "block nesting limit (%d) exceeded", CM_MAX_NESTING);
        return NULL;
    }

    const Token *lbrace = peek(p);
    if (!expect(p, TOK_LBRACE, "'{'")) return NULL;

    p->stmt_depth++;
    Stmt *blk = stmt_new(STMT_BLOCK, lbrace->loc);
    size_t cap = 0;

    while (!at_eof(p) && !check(p, TOK_RBRACE)) {
        size_t before = p->pos;
        Stmt *item = NULL;
        if (check(p, TOK_KW_INT)) {
            item = parse_local_decl(p);
        } else {
            item = parse_stmt(p);
        }

        if (item) {
            if (blk->item_count == cap) {
                cap = cap == 0 ? 8 : cap * 2;
                blk->items = (Stmt **)realloc(blk->items, cap * sizeof(Stmt *));
            }
            blk->items[blk->item_count++] = item;
        } else {
            if (p->pos == before && !at_eof(p) && !check(p, TOK_RBRACE)) {
                advance_tok(p);
            }
            sync_to_stmt_end(p);
            if (p->diag->error_count > p->diag->max_errors) break;
        }
    }

    expect(p, TOK_RBRACE, "'}'");
    p->stmt_depth--;
    return blk;
}

static FuncDecl *parse_external(Parser *p) {
    const Token *ret_tok = peek(p);
    TypeKind ret_type = TYPE_UNKNOWN;
    if (match(p, TOK_KW_INT)) {
        ret_type = TYPE_INT;
    } else if (match(p, TOK_KW_VOID)) {
        ret_type = TYPE_VOID;
    } else {
        diag_error(p->diag, DIAG_SYNTAX_ERROR, ret_tok->loc,
                   "expected 'int' or 'void' at top level, got '%s'", ret_tok->lexeme);
        return NULL;
    }

    if (!check(p, TOK_IDENT)) {
        const Token *t = peek(p);
        diag_error(p->diag, DIAG_SYNTAX_ERROR, t->loc,
                   "expected function name, got '%s'", t->lexeme);
        return NULL;
    }
    const Token *name_tok = advance_tok(p);

    if (!check(p, TOK_LPAREN)) {
        if (check(p, TOK_SEMI) || check(p, TOK_ASSIGN)) {
            diag_error(p->diag, DIAG_UNSUPPORTED_FEATURE, name_tok->loc,
                       "global variable declarations are not supported in C Minor");
        } else {
            diag_error(p->diag, DIAG_SYNTAX_ERROR, peek(p)->loc,
                       "expected '(' after function name '%s', got '%s'",
                       name_tok->lexeme, peek(p)->lexeme);
        }
        return NULL;
    }
    advance_tok(p); /* consume '(' */

    FuncDecl *fn = func_decl_new(ret_tok->loc);
    fn->return_type = ret_type;
    fn->name = cm_strdup(name_tok->lexeme);

    /* Parameters: "void" | int [ident] { "," int [ident] } */
    if (check(p, TOK_RPAREN)) {
        diag_error(p->diag, DIAG_SYNTAX_ERROR, peek(p)->loc,
                   "empty parameter list '()' is not allowed in C Minor; use '(void)'");
        func_decl_free(fn);
        return NULL;
    }

    if (match(p, TOK_KW_VOID)) {
        if (!expect(p, TOK_RPAREN, "')' after 'void' parameter marker")) {
            func_decl_free(fn);
            return NULL;
        }
    } else {
        size_t cap = 0;
        while (true) {
            if (!expect(p, TOK_KW_INT, "'int' parameter type")) {
                func_decl_free(fn);
                return NULL;
            }
            Param param;
            param.name = NULL;
            param.loc = peek(p)->loc;
            param.sym_id = -1;

            if (check(p, TOK_IDENT)) {
                const Token *pid = advance_tok(p);
                param.name = cm_strdup(pid->lexeme);
                param.loc = pid->loc;
            }

            if (fn->param_count == cap) {
                cap = cap == 0 ? 4 : cap * 2;
                fn->params = (Param *)realloc(fn->params, cap * sizeof(Param));
            }
            fn->params[fn->param_count++] = param;

            if (!match(p, TOK_COMMA)) {
                break;
            }
        }
        if (!expect(p, TOK_RPAREN, "')' after parameter list")) {
            func_decl_free(fn);
            return NULL;
        }
    }

    if (match(p, TOK_SEMI)) {
        fn->is_def = false;
        fn->body = NULL;
        return fn;
    }

    if (check(p, TOK_LBRACE)) {
        fn->is_def = true;
        for (size_t i = 0; i < fn->param_count; i++) {
            if (!fn->params[i].name) {
                diag_error(p->diag, DIAG_SYNTAX_ERROR, fn->params[i].loc,
                           "function definition '%s' requires named parameters", fn->name);
            }
        }
        fn->body = parse_block(p);
        return fn;
    }

    diag_error(p->diag, DIAG_SYNTAX_ERROR, peek(p)->loc,
               "expected ';' or '{' after function header '%s', got '%s'",
               fn->name, peek(p)->lexeme);
    func_decl_free(fn);
    return NULL;
}

Program *parse_tokens(const TokenList *tokens, DiagContext *diag) {
    Parser p;
    p.tokens = tokens;
    p.pos = 0;
    p.diag = diag;
    p.expr_depth = 0;
    p.stmt_depth = 0;
    (void)peek_next;

    Program *prog = program_new();
    size_t cap = 0;

    while (!at_eof(&p)) {
        size_t before = p.pos;
        FuncDecl *fn = parse_external(&p);
        if (fn) {
            if (prog->func_count == cap) {
                cap = cap == 0 ? 8 : cap * 2;
                prog->funcs = (FuncDecl **)realloc(prog->funcs, cap * sizeof(FuncDecl *));
            }
            prog->funcs[prog->func_count++] = fn;
        } else {
            if (p.pos == before) {
                sync_to_top_level(&p);
            } else {
                sync_to_top_level(&p);
            }
            if (diag->error_count > diag->max_errors) break;
        }
    }

    return prog;
}