#include "semantics.h"

#include <stdlib.h>
#include <string.h>

#define CM_MAX_PARAMS 6

typedef struct {
    SymTable *tab;
    DiagContext *diag;
    int cur_scope;
    TypeKind cur_func_ret;
    const char *cur_func_name;
    int loop_depth;
} Sema;

static void *xrealloc(void *ptr, size_t size) {
    void *res = realloc(ptr, size);
    if (!res) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }
    return res;
}

static int push_scope(Sema *s, ScopeKind kind, const char *label, SourceLoc loc) {
    SymTable *t = s->tab;
    if (t->scope_count == t->scope_cap) {
        t->scope_cap = t->scope_cap == 0 ? 16 : t->scope_cap * 2;
        t->scopes = (Scope *)xrealloc(t->scopes, t->scope_cap * sizeof(Scope));
    }
    int id = (int)t->scope_count++;
    Scope *sc = &t->scopes[id];
    sc->id = id;
    sc->parent_id = s->cur_scope;
    sc->kind = kind;
    sc->label = cm_strdup(label ? label : "");
    sc->loc = loc;
    s->cur_scope = id;
    return id;
}

static void pop_scope(Sema *s) {
    if (s->cur_scope >= 0) {
        s->cur_scope = s->tab->scopes[s->cur_scope].parent_id;
    }
}

static int add_symbol(Sema *s, SymbolKind kind, const char *name, int scope_id, SourceLoc loc) {
    SymTable *t = s->tab;
    if (t->sym_count == t->sym_cap) {
        t->sym_cap = t->sym_cap == 0 ? 32 : t->sym_cap * 2;
        t->symbols = (Symbol *)xrealloc(t->symbols, t->sym_cap * sizeof(Symbol));
    }
    int id = (int)t->sym_count++;
    Symbol *sym = &t->symbols[id];
    memset(sym, 0, sizeof(Symbol));
    sym->id = id;
    sym->kind = kind;
    sym->name = cm_strdup(name);
    sym->scope_id = scope_id;
    sym->loc = loc;
    sym->return_type = (kind == SYM_FUNC) ? TYPE_UNKNOWN : TYPE_INT;
    return id;
}

static void add_ref(Sema *s, SourceLoc loc, const char *use_kind, int sym_id) {
    SymTable *t = s->tab;
    if (t->ref_count == t->ref_cap) {
        t->ref_cap = t->ref_cap == 0 ? 64 : t->ref_cap * 2;
        t->refs = (SymRef *)xrealloc(t->refs, t->ref_cap * sizeof(SymRef));
    }
    SymRef *r = &t->refs[t->ref_count++];
    r->loc = loc;
    r->use_kind = use_kind;
    r->sym_id = sym_id;
}

static int lookup_in_scope(const SymTable *t, int scope_id, const char *name) {
    for (size_t i = 0; i < t->sym_count; i++) {
        if (t->symbols[i].scope_id == scope_id &&
            strcmp(t->symbols[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int lookup_visible(const Sema *s, const char *name) {
    int sc = s->cur_scope;
    while (sc >= 0) {
        int found = lookup_in_scope(s->tab, sc, name);
        if (found >= 0) return found;
        sc = s->tab->scopes[sc].parent_id;
    }
    return -1;
}

static bool require_int_expr(Sema *s, const Expr *e, const char *context) {
    if (!e) return false;
    if (e->eval_type == TYPE_VOID) {
        diag_error(s->diag, DIAG_TYPE_ERROR, e->loc,
                   "void expression cannot be used %s", context);
        return false;
    }
    return e->eval_type == TYPE_INT;
}

/* Forward declarations */
static void check_expr(Sema *s, Expr *e, bool is_assign_lhs);
static void check_stmt(Sema *s, Stmt *st, bool new_block_scope);

static void check_expr(Sema *s, Expr *e, bool is_assign_lhs) {
    if (!e) return;
    e->eval_type = TYPE_UNKNOWN;
    e->is_lvalue = false;
    e->sym_id = -1;

    switch (e->kind) {
        case EXPR_INT_LIT:
            e->eval_type = TYPE_INT;
            e->is_lvalue = false;
            break;

        case EXPR_VAR: {
            int sid = lookup_visible(s, e->ident);
            if (sid < 0) {
                diag_error(s->diag, DIAG_NAME_ERROR, e->loc,
                           "use of undeclared identifier '%s'", e->ident);
                return;
            }
            const Symbol *sym = &s->tab->symbols[sid];
            e->sym_id = sid;
            add_ref(s, e->loc, is_assign_lhs ? "assign_target" : "var", sid);

            if (sym->kind == SYM_FUNC) {
                diag_error(s->diag, DIAG_TYPE_ERROR, e->loc,
                           "function '%s' cannot be used as a variable or value", e->ident);
                diag_note(sym->loc, "function '%s' declared here", sym->name);
                return;
            }
            e->eval_type = TYPE_INT;
            e->is_lvalue = true;
            break;
        }

        case EXPR_PAREN:
            check_expr(s, e->left, is_assign_lhs);
            e->eval_type = e->left->eval_type;
            /* SRS CM-EXP-002: parentheses do not change identifier lvalue identity */
            e->is_lvalue = e->left->is_lvalue;
            e->sym_id = e->left->sym_id;
            break;

        case EXPR_UNARY:
            check_expr(s, e->left, false);
            require_int_expr(s, e->left, "as operand of unary operator");
            e->eval_type = TYPE_INT;
            e->is_lvalue = false;
            break;

        case EXPR_BINARY:
            check_expr(s, e->left, false);
            check_expr(s, e->right, false);
            require_int_expr(s, e->left, "as left operand of binary operator");
            require_int_expr(s, e->right, "as right operand of binary operator");
            e->eval_type = TYPE_INT;
            e->is_lvalue = false;
            break;

        case EXPR_ASSIGN:
            check_expr(s, e->left, true);
            check_expr(s, e->right, false);
            if (e->left->eval_type != TYPE_UNKNOWN && !e->left->is_lvalue) {
                diag_error(s->diag, DIAG_TYPE_ERROR, e->loc,
                           "left operand of '=' must be a modifiable int variable");
            }
            require_int_expr(s, e->right, "as right operand of '='");
            e->eval_type = TYPE_INT;
            e->is_lvalue = false;
            break;

        case EXPR_CALL: {
            int sid = lookup_visible(s, e->ident);
            if (sid < 0) {
                diag_error(s->diag, DIAG_NAME_ERROR, e->loc,
                           "call to undeclared function '%s'", e->ident);
                for (size_t i = 0; i < e->arg_count; i++) {
                    check_expr(s, e->args[i], false);
                }
                return;
            }
            const Symbol *sym = &s->tab->symbols[sid];
            e->sym_id = sid;
            add_ref(s, e->loc, "call", sid);

            if (sym->kind != SYM_FUNC) {
                diag_error(s->diag, DIAG_CALL_ERROR, e->loc,
                           "'%s' is not a function and cannot be called", e->ident);
                diag_note(sym->loc, "'%s' declared here", sym->name);
                for (size_t i = 0; i < e->arg_count; i++) {
                    check_expr(s, e->args[i], false);
                }
                return;
            }

            if (e->arg_count > CM_MAX_PARAMS) {
                diag_error(s->diag, DIAG_CALL_ERROR, e->loc,
                           "call to '%s' passes %zu arguments; C Minor allows at most %d",
                           e->ident, e->arg_count, CM_MAX_PARAMS);
            } else if (e->arg_count != sym->param_count) {
                diag_error(s->diag, DIAG_CALL_ERROR, e->loc,
                           "function '%s' expects %zu argument(s), but %zu supplied",
                           e->ident, sym->param_count, e->arg_count);
                diag_note(sym->loc, "function '%s' declared here", sym->name);
            }

            for (size_t i = 0; i < e->arg_count; i++) {
                check_expr(s, e->args[i], false);
                require_int_expr(s, e->args[i], "as function call argument");
            }

            e->eval_type = sym->return_type;
            e->is_lvalue = false;
            break;
        }
    }
}

static void check_local_decl(Sema *s, Stmt *st) {
    /* Evaluate initializer before inserting variable so self-use is caught */
    if (st->decl_init) {
        check_expr(s, st->decl_init, false);
        require_int_expr(s, st->decl_init, "as variable initializer");
    }

    int existing = lookup_in_scope(s->tab, s->cur_scope, st->decl_name);
    if (existing >= 0) {
        diag_error(s->diag, DIAG_NAME_ERROR, st->loc,
                   "redeclaration of '%s' in the same scope", st->decl_name);
        diag_note(s->tab->symbols[existing].loc, "previous declaration of '%s' here",
                  st->decl_name);
        st->sym_id = existing;
        return;
    }

    st->sym_id = add_symbol(s, SYM_LOCAL, st->decl_name, s->cur_scope, st->loc);
}

static void check_stmt(Sema *s, Stmt *st, bool new_block_scope) {
    if (!st) return;

    switch (st->kind) {
        case STMT_BLOCK:
            if (new_block_scope) {
                push_scope(s, SCOPE_BLOCK, "block", st->loc);
            }
            for (size_t i = 0; i < st->item_count; i++) {
                check_stmt(s, st->items[i], true);
            }
            if (new_block_scope) {
                pop_scope(s);
            }
            break;

        case STMT_LOCAL_DECL:
            check_local_decl(s, st);
            break;

        case STMT_EXPR:
            if (st->expr) {
                /* Both int and void expressions are valid as expression statements */
                check_expr(s, st->expr, false);
            }
            break;

        case STMT_IF:
            check_expr(s, st->cond, false);
            require_int_expr(s, st->cond, "as 'if' condition");
            check_stmt(s, st->then_branch, true);
            if (st->else_branch) {
                check_stmt(s, st->else_branch, true);
            }
            break;

        case STMT_WHILE:
            check_expr(s, st->cond, false);
            require_int_expr(s, st->cond, "as 'while' condition");
            s->loop_depth++;
            check_stmt(s, st->body, true);
            s->loop_depth--;
            break;

        case STMT_FOR:
            push_scope(s, SCOPE_FOR, "for", st->loc);
            if (st->for_init) {
                check_stmt(s, st->for_init, true);
            }
            if (st->cond) {
                check_expr(s, st->cond, false);
                require_int_expr(s, st->cond, "as 'for' condition");
            }
            if (st->for_update) {
                check_expr(s, st->for_update, false);
            }
            s->loop_depth++;
            check_stmt(s, st->body, true);
            s->loop_depth--;
            pop_scope(s);
            break;

        case STMT_BREAK:
            if (s->loop_depth <= 0) {
                diag_error(s->diag, DIAG_CONTROL_FLOW_ERROR, st->loc,
                           "'break' statement is only allowed inside a loop");
            }
            break;

        case STMT_CONTINUE:
            if (s->loop_depth <= 0) {
                diag_error(s->diag, DIAG_CONTROL_FLOW_ERROR, st->loc,
                           "'continue' statement is only allowed inside a loop");
            }
            break;

        case STMT_RETURN:
            if (s->cur_func_ret == TYPE_VOID) {
                if (st->expr) {
                    check_expr(s, st->expr, false);
                    diag_error(s->diag, DIAG_RETURN_ERROR, st->loc,
                               "void function '%s' must not return a value",
                               s->cur_func_name);
                }
            } else {
                if (!st->expr) {
                    diag_error(s->diag, DIAG_RETURN_ERROR, st->loc,
                               "int function '%s' must return an int value",
                               s->cur_func_name);
                } else {
                    check_expr(s, st->expr, false);
                    if (st->expr->eval_type == TYPE_VOID) {
                        diag_error(s->diag, DIAG_RETURN_ERROR, st->loc,
                                   "int function '%s' cannot return a void expression",
                                   s->cur_func_name);
                    }
                }
            }
            break;
    }
}

static void check_function(Sema *s, FuncDecl *fn) {
    if (fn->param_count > CM_MAX_PARAMS) {
        diag_error(s->diag, DIAG_CALL_ERROR, fn->loc,
                   "function '%s' has %zu parameters; C Minor allows at most %d",
                   fn->name, fn->param_count, CM_MAX_PARAMS);
    }

    if (strcmp(fn->name, "main") == 0) {
        if (fn->return_type != TYPE_INT || fn->param_count != 0) {
            diag_error(s->diag, DIAG_TYPE_ERROR, fn->loc,
                       "'main' must have signature 'int main(void)'");
        }
    }

    /* Check duplicate parameter names if named */
    for (size_t i = 0; i < fn->param_count; i++) {
        if (!fn->params[i].name) continue;
        for (size_t j = 0; j < i; j++) {
            if (fn->params[j].name &&
                strcmp(fn->params[i].name, fn->params[j].name) == 0) {
                diag_error(s->diag, DIAG_NAME_ERROR, fn->params[i].loc,
                           "duplicate parameter name '%s' in function '%s'",
                           fn->params[i].name, fn->name);
                diag_note(fn->params[j].loc, "previous parameter '%s' here",
                          fn->params[j].name);
                break;
            }
        }
    }

    /* Register or match at file scope (scope 0) */
    int existing = lookup_in_scope(s->tab, 0, fn->name);
    int func_sym_id = existing;

    if (existing < 0) {
        func_sym_id = add_symbol(s, SYM_FUNC, fn->name, 0, fn->loc);
        Symbol *sym = &s->tab->symbols[func_sym_id];
        sym->return_type = fn->return_type;
        sym->param_count = fn->param_count;
        sym->is_defined = fn->is_def;
        if (fn->is_def) {
            sym->def_loc = fn->loc;
        }
    } else {
        Symbol *sym = &s->tab->symbols[existing];
        if (sym->return_type != fn->return_type || sym->param_count != fn->param_count) {
            diag_error(s->diag, DIAG_TYPE_ERROR, fn->loc,
                       "conflicting declaration for function '%s'", fn->name);
            diag_note(sym->loc, "previous declaration of '%s' here", sym->name);
        }
        if (fn->is_def) {
            if (sym->is_defined) {
                diag_error(s->diag, DIAG_NAME_ERROR, fn->loc,
                           "redefinition of function '%s'", fn->name);
                diag_note(sym->def_loc, "previous definition of '%s' here", sym->name);
            } else {
                sym->is_defined = true;
                sym->def_loc = fn->loc;
            }
        }
    }
    fn->sym_id = func_sym_id;

    if (!fn->is_def || !fn->body) {
        return;
    }

    /* Function parameter scope (shared with outermost body block) */
    push_scope(s, SCOPE_FUNC, fn->name, fn->loc);
    for (size_t i = 0; i < fn->param_count; i++) {
        if (!fn->params[i].name) continue;
        if (lookup_in_scope(s->tab, s->cur_scope, fn->params[i].name) < 0) {
            fn->params[i].sym_id = add_symbol(s, SYM_PARAM, fn->params[i].name,
                                              s->cur_scope, fn->params[i].loc);
        }
    }

    s->cur_func_ret = fn->return_type;
    s->cur_func_name = fn->name;
    s->loop_depth = 0;

    /* Check body without opening an extra scope so locals cannot clash with params */
    check_stmt(s, fn->body, false);

    /* SRS CM-STM-006: every int function must end with a top-level return <expr>; */
    if (fn->return_type == TYPE_INT) {
        bool has_final_return = false;
        if (fn->body->item_count > 0) {
            const Stmt *last = fn->body->items[fn->body->item_count - 1];
            if (last->kind == STMT_RETURN && last->expr != NULL) {
                has_final_return = true;
            }
        }
        if (!has_final_return) {
            diag_error(s->diag, DIAG_RETURN_ERROR, fn->loc,
                       "int function '%s' must end with a top-level 'return <expr>;' statement",
                       fn->name);
        }
    }

    pop_scope(s);
}

bool analyze_program(Program *prog, SymTable *table, DiagContext *diag) {
    memset(table, 0, sizeof(SymTable));

    Sema s;
    s.tab = table;
    s.diag = diag;
    s.cur_scope = -1;
    s.cur_func_ret = TYPE_UNKNOWN;
    s.cur_func_name = NULL;
    s.loop_depth = 0;

    SourceLoc file_loc = { "<file>", 1, 1 };
    if (prog && prog->func_count > 0) {
        file_loc.file = prog->funcs[0]->loc.file;
    }
    push_scope(&s, SCOPE_FILE, "file", file_loc);

    if (prog) {
        for (size_t i = 0; i < prog->func_count; i++) {
            check_function(&s, prog->funcs[i]);
        }
    }

    /* Verify every declared function is defined, and int main(void) exists */
    bool main_defined = false;
    for (size_t i = 0; i < table->sym_count; i++) {
        const Symbol *sym = &table->symbols[i];
        if (sym->kind != SYM_FUNC) continue;
        if (!sym->is_defined) {
            diag_error(diag, DIAG_NAME_ERROR, sym->loc,
                       "declared function '%s' has no definition in this file",
                       sym->name);
        }
        if (strcmp(sym->name, "main") == 0 && sym->is_defined) {
            main_defined = true;
        }
    }

    if (!main_defined) {
        int main_id = lookup_in_scope(table, 0, "main");
        if (main_id < 0) {
            diag_error(diag, DIAG_NAME_ERROR, file_loc,
                       "missing required function definition 'int main(void)'");
        }
    }

    return !diag_has_errors(diag);
}

void symtab_free(SymTable *table) {
    for (size_t i = 0; i < table->scope_count; i++) {
        free(table->scopes[i].label);
    }
    free(table->scopes);

    for (size_t i = 0; i < table->sym_count; i++) {
        free(table->symbols[i].name);
    }
    free(table->symbols);
    free(table->refs);
    memset(table, 0, sizeof(SymTable));
}

static const char *scope_kind_name(ScopeKind k) {
    switch (k) {
        case SCOPE_FILE: return "file";
        case SCOPE_FUNC: return "func";
        case SCOPE_BLOCK: return "block";
        case SCOPE_FOR: return "for";
    }
    return "unknown";
}

static const char *sym_kind_name(SymbolKind k) {
    switch (k) {
        case SYM_FUNC: return "func";
        case SYM_PARAM: return "param";
        case SYM_LOCAL: return "local";
    }
    return "unknown";
}

void dump_symbols(const SymTable *table, FILE *out) {
    fprintf(out, "=== Scopes ===\n");
    for (size_t i = 0; i < table->scope_count; i++) {
        const Scope *sc = &table->scopes[i];
        fprintf(out, "scope#%d parent=%d kind=%s label=%s @%d:%d\n",
                sc->id, sc->parent_id, scope_kind_name(sc->kind),
                sc->label, sc->loc.line, sc->loc.col);
    }

    fprintf(out, "\n=== Symbols ===\n");
    for (size_t i = 0; i < table->sym_count; i++) {
        const Symbol *sym = &table->symbols[i];
        if (sym->kind == SYM_FUNC) {
            fprintf(out, "sym#%d kind=%s name=%s scope=%d sig=%s(",
                    sym->id, sym_kind_name(sym->kind), sym->name,
                    sym->scope_id, type_kind_name(sym->return_type));
            if (sym->param_count == 0) {
                fputs("void", out);
            } else {
                for (size_t p = 0; p < sym->param_count; p++) {
                    if (p > 0) fputs(", ", out);
                    fputs("int", out);
                }
            }
            fprintf(out, ") defined=%s @%s:%d:%d\n",
                    sym->is_defined ? "yes" : "no",
                    sym->loc.file, sym->loc.line, sym->loc.col);
        } else {
            fprintf(out, "sym#%d kind=%s name=%s scope=%d type=int @%s:%d:%d\n",
                    sym->id, sym_kind_name(sym->kind), sym->name,
                    sym->scope_id, sym->loc.file, sym->loc.line, sym->loc.col);
        }
    }

    fprintf(out, "\n=== Resolutions ===\n");
    for (size_t i = 0; i < table->ref_count; i++) {
        const SymRef *r = &table->refs[i];
        const Symbol *sym = &table->symbols[r->sym_id];
        fprintf(out, "%s:%d:%d\t%s\t-> sym#%d (%s, %s @%d:%d)\n",
                r->loc.file, r->loc.line, r->loc.col,
                r->use_kind, sym->id, sym->name,
                sym_kind_name(sym->kind), sym->loc.line, sym->loc.col);
    }
}