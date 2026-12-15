#include "ir.h"

#include "diagnostics.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    int break_label;
    int continue_label;
} LoopTarget;

typedef struct {
    IRFunc *fn;
    const SymTable *symtab;

    LoopTarget *loops;
    size_t loop_count;
    size_t loop_cap;
} IRBuilder;

static void *xrealloc(void *ptr, size_t size) {
    void *res = realloc(ptr, size);
    if (!res) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }
    return res;
}

static int new_temp(IRBuilder *b) {
    return b->fn->next_temp++;
}

static int new_label(IRBuilder *b) {
    return b->fn->next_label++;
}

static void push_loop(IRBuilder *b, int break_lbl, int cont_lbl) {
    if (b->loop_count == b->loop_cap) {
        b->loop_cap = b->loop_cap == 0 ? 8 : b->loop_cap * 2;
        b->loops = (LoopTarget *)xrealloc(b->loops, b->loop_cap * sizeof(LoopTarget));
    }
    b->loops[b->loop_count].break_label = break_lbl;
    b->loops[b->loop_count].continue_label = cont_lbl;
    b->loop_count++;
}

static void pop_loop(IRBuilder *b) {
    if (b->loop_count > 0) {
        b->loop_count--;
    }
}

static void add_local_var(IRFunc *fn, int sym_id, const char *name) {
    for (size_t i = 0; i < fn->local_count; i++) {
        if (fn->locals[i].sym_id == sym_id) return;
    }
    if (fn->local_count == fn->local_cap) {
        fn->local_cap = fn->local_cap == 0 ? 16 : fn->local_cap * 2;
        fn->locals = (IRVar *)xrealloc(fn->locals, fn->local_cap * sizeof(IRVar));
    }
    fn->locals[fn->local_count].sym_id = sym_id;
    fn->locals[fn->local_count].name = cm_strdup(name);
    fn->local_count++;
}

static IRInst *emit(IRBuilder *b, IROp op) {
    IRFunc *fn = b->fn;
    if (fn->inst_count == fn->inst_cap) {
        fn->inst_cap = fn->inst_cap == 0 ? 32 : fn->inst_cap * 2;
        fn->insts = (IRInst *)xrealloc(fn->insts, fn->inst_cap * sizeof(IRInst));
    }
    IRInst *in = &fn->insts[fn->inst_count++];
    memset(in, 0, sizeof(IRInst));
    in->op = op;
    in->dst = -1;
    in->src1 = -1;
    in->src2 = -1;
    in->var_id = -1;
    in->label = -1;
    return in;
}

static void emit_const(IRBuilder *b, int dst, int val) {
    IRInst *in = emit(b, IR_CONST);
    in->dst = dst;
    in->imm = val;
}

static void emit_label(IRBuilder *b, int lbl) {
    IRInst *in = emit(b, IR_LABEL);
    in->label = lbl;
}

static void emit_goto(IRBuilder *b, int lbl) {
    IRInst *in = emit(b, IR_GOTO);
    in->label = lbl;
}

static void emit_ifz(IRBuilder *b, int cond_tmp, int lbl) {
    IRInst *in = emit(b, IR_IFZ);
    in->src1 = cond_tmp;
    in->label = lbl;
}

static void emit_ifnz(IRBuilder *b, int cond_tmp, int lbl) {
    IRInst *in = emit(b, IR_IFNZ);
    in->src1 = cond_tmp;
    in->label = lbl;
}

static int gen_expr(IRBuilder *b, const Expr *e);
static void gen_stmt(IRBuilder *b, const Stmt *st);

static int gen_expr(IRBuilder *b, const Expr *e) {
    if (!e) return -1;

    switch (e->kind) {
        case EXPR_INT_LIT: {
            int dst = new_temp(b);
            emit_const(b, dst, e->int_val);
            return dst;
        }

        case EXPR_VAR: {
            int dst = new_temp(b);
            IRInst *in = emit(b, IR_LOAD_VAR);
            in->dst = dst;
            in->var_id = e->sym_id;
            return dst;
        }

        case EXPR_PAREN:
            return gen_expr(b, e->left);

        case EXPR_UNARY: {
            int val = gen_expr(b, e->left);
            if (e->op == TOK_PLUS) {
                return val;
            }
            int dst = new_temp(b);
            IRInst *in = emit(b, e->op == TOK_MINUS ? IR_NEG : IR_LNOT);
            in->dst = dst;
            in->src1 = val;
            return dst;
        }

        case EXPR_BINARY: {
            /* Short-circuit logical AND */
            if (e->op == TOK_AND_AND) {
                int l_val = gen_expr(b, e->left);
                int dst = new_temp(b);
                int lbl_end = new_label(b);
                emit_const(b, dst, 0);
                emit_ifz(b, l_val, lbl_end);
                int r_val = gen_expr(b, e->right);
                IRInst *norm = emit(b, IR_NEZ);
                norm->dst = dst;
                norm->src1 = r_val;
                emit_label(b, lbl_end);
                return dst;
            }

            /* Short-circuit logical OR */
            if (e->op == TOK_OR_OR) {
                int l_val = gen_expr(b, e->left);
                int dst = new_temp(b);
                int lbl_end = new_label(b);
                emit_const(b, dst, 1);
                emit_ifnz(b, l_val, lbl_end);
                int r_val = gen_expr(b, e->right);
                IRInst *norm = emit(b, IR_NEZ);
                norm->dst = dst;
                norm->src1 = r_val;
                emit_label(b, lbl_end);
                return dst;
            }

            /* Strictly left-to-right operand evaluation (SRS CM-EXP-006) */
            int lhs = gen_expr(b, e->left);
            int rhs = gen_expr(b, e->right);
            int dst = new_temp(b);

            IROp op = IR_ADD;
            switch (e->op) {
                case TOK_PLUS:    op = IR_ADD; break;
                case TOK_MINUS:   op = IR_SUB; break;
                case TOK_STAR:    op = IR_MUL; break;
                case TOK_SLASH:   op = IR_DIV; break;
                case TOK_PERCENT: op = IR_MOD; break;
                case TOK_LT:      op = IR_LT;  break;
                case TOK_LE:      op = IR_LE;  break;
                case TOK_GT:      op = IR_GT;  break;
                case TOK_GE:      op = IR_GE;  break;
                case TOK_EQ:      op = IR_EQ;  break;
                case TOK_NE:      op = IR_NE;  break;
                default: break;
            }
            IRInst *in = emit(b, op);
            in->dst = dst;
            in->src1 = lhs;
            in->src2 = rhs;
            return dst;
        }

        case EXPR_ASSIGN: {
            /* Evaluate RHS before storing into LHS variable (SRS CM-EXP-006) */
            int rhs = gen_expr(b, e->right);
            IRInst *st = emit(b, IR_STORE_VAR);
            st->var_id = e->left->sym_id;
            st->src1 = rhs;
            return rhs;
        }

        case EXPR_CALL: {
            /* Evaluate arguments strictly left-to-right before issuing call */
            int arg_tmps[IR_MAX_CALL_ARGS];
            size_t n = e->arg_count;
            if (n > IR_MAX_CALL_ARGS) n = IR_MAX_CALL_ARGS;
            for (size_t i = 0; i < n; i++) {
                arg_tmps[i] = gen_expr(b, e->args[i]);
            }

            if (e->eval_type == TYPE_VOID) {
                IRInst *in = emit(b, IR_CALL_VOID);
                in->callee = cm_strdup(e->ident);
                in->arg_count = n;
                for (size_t i = 0; i < n; i++) {
                    in->args[i] = arg_tmps[i];
                }
                return -1;
            } else {
                int dst = new_temp(b);
                IRInst *in = emit(b, IR_CALL);
                in->dst = dst;
                in->callee = cm_strdup(e->ident);
                in->arg_count = n;
                for (size_t i = 0; i < n; i++) {
                    in->args[i] = arg_tmps[i];
                }
                return dst;
            }
        }
    }
    return -1;
}

static void gen_stmt(IRBuilder *b, const Stmt *st) {
    if (!st) return;

    switch (st->kind) {
        case STMT_BLOCK:
            for (size_t i = 0; i < st->item_count; i++) {
                gen_stmt(b, st->items[i]);
            }
            break;

        case STMT_LOCAL_DECL:
            add_local_var(b->fn, st->sym_id, st->decl_name);
            if (st->decl_init) {
                int val = gen_expr(b, st->decl_init);
                IRInst *in = emit(b, IR_STORE_VAR);
                in->var_id = st->sym_id;
                in->src1 = val;
            }
            break;

        case STMT_EXPR:
            if (st->expr) {
                (void)gen_expr(b, st->expr);
            }
            break;

        case STMT_IF: {
            int cond = gen_expr(b, st->cond);
            if (st->else_branch) {
                int lbl_else = new_label(b);
                int lbl_end = new_label(b);
                emit_ifz(b, cond, lbl_else);
                gen_stmt(b, st->then_branch);
                emit_goto(b, lbl_end);
                emit_label(b, lbl_else);
                gen_stmt(b, st->else_branch);
                emit_label(b, lbl_end);
            } else {
                int lbl_end = new_label(b);
                emit_ifz(b, cond, lbl_end);
                gen_stmt(b, st->then_branch);
                emit_label(b, lbl_end);
            }
            break;
        }

        case STMT_WHILE: {
            int lbl_cond = new_label(b);
            int lbl_end = new_label(b);
            emit_label(b, lbl_cond);
            int cond = gen_expr(b, st->cond);
            emit_ifz(b, cond, lbl_end);
            push_loop(b, lbl_end, lbl_cond);
            gen_stmt(b, st->body);
            pop_loop(b);
            emit_goto(b, lbl_cond);
            emit_label(b, lbl_end);
            break;
        }

        case STMT_FOR: {
            if (st->for_init) {
                gen_stmt(b, st->for_init);
            }
            int lbl_cond = new_label(b);
            int lbl_cont = new_label(b);
            int lbl_end = new_label(b);

            emit_label(b, lbl_cond);
            if (st->cond) {
                int cond = gen_expr(b, st->cond);
                emit_ifz(b, cond, lbl_end);
            }

            push_loop(b, lbl_end, lbl_cont);
            gen_stmt(b, st->body);
            pop_loop(b);

            emit_label(b, lbl_cont);
            if (st->for_update) {
                (void)gen_expr(b, st->for_update);
            }
            emit_goto(b, lbl_cond);
            emit_label(b, lbl_end);
            break;
        }

        case STMT_BREAK:
            if (b->loop_count > 0) {
                emit_goto(b, b->loops[b->loop_count - 1].break_label);
            }
            break;

        case STMT_CONTINUE:
            if (b->loop_count > 0) {
                emit_goto(b, b->loops[b->loop_count - 1].continue_label);
            }
            break;

        case STMT_RETURN:
            if (st->expr) {
                int val = gen_expr(b, st->expr);
                IRInst *in = emit(b, IR_RET);
                in->src1 = val;
            } else {
                emit(b, IR_RET_VOID);
            }
            break;
    }
}

IRProgram *build_ir(const Program *prog, const SymTable *symtab) {
    IRProgram *ir = (IRProgram *)calloc(1, sizeof(IRProgram));
    if (!ir) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }

    if (!prog) return ir;

    for (size_t i = 0; i < prog->func_count; i++) {
        const FuncDecl *f = prog->funcs[i];
        if (!f->is_def || !f->body) continue;

        if (ir->func_count == ir->func_cap) {
            ir->func_cap = ir->func_cap == 0 ? 8 : ir->func_cap * 2;
            ir->funcs = (IRFunc *)xrealloc(ir->funcs, ir->func_cap * sizeof(IRFunc));
        }

        IRFunc *fn = &ir->funcs[ir->func_count++];
        memset(fn, 0, sizeof(IRFunc));
        fn->name = cm_strdup(f->name);
        fn->return_type = f->return_type;
        fn->param_count = f->param_count;
        if (f->param_count > 0) {
            fn->params = (IRVar *)calloc(f->param_count, sizeof(IRVar));
            for (size_t p = 0; p < f->param_count; p++) {
                fn->params[p].sym_id = f->params[p].sym_id;
                fn->params[p].name = cm_strdup(f->params[p].name);
            }
        }

        IRBuilder b;
        memset(&b, 0, sizeof(IRBuilder));
        b.fn = fn;
        b.symtab = symtab;

        gen_stmt(&b, f->body);

        /* Ensure void functions always terminate cleanly with ret_void */
        if (fn->return_type == TYPE_VOID) {
            if (fn->inst_count == 0 || fn->insts[fn->inst_count - 1].op != IR_RET_VOID) {
                emit(&b, IR_RET_VOID);
            }
        }

        free(b.loops);
    }

    return ir;
}

void ir_program_free(IRProgram *ir) {
    if (!ir) return;
    for (size_t i = 0; i < ir->func_count; i++) {
        IRFunc *fn = &ir->funcs[i];
        free(fn->name);
        for (size_t p = 0; p < fn->param_count; p++) {
            free(fn->params[p].name);
        }
        free(fn->params);
        for (size_t l = 0; l < fn->local_count; l++) {
            free(fn->locals[l].name);
        }
        free(fn->locals);
        for (size_t k = 0; k < fn->inst_count; k++) {
            free(fn->insts[k].callee);
        }
        free(fn->insts);
    }
    free(ir->funcs);
    free(ir);
}

static const char *ir_binop_name(IROp op) {
    switch (op) {
        case IR_ADD: return "add";
        case IR_SUB: return "sub";
        case IR_MUL: return "mul";
        case IR_DIV: return "div";
        case IR_MOD: return "mod";
        case IR_LT:  return "cmplt";
        case IR_LE:  return "cmple";
        case IR_GT:  return "cmpgt";
        case IR_GE:  return "cmpge";
        case IR_EQ:  return "cmpeq";
        case IR_NE:  return "cmpne";
        default:     return "?";
    }
}

static const char *find_var_name(const IRFunc *fn, int sym_id) {
    for (size_t i = 0; i < fn->param_count; i++) {
        if (fn->params[i].sym_id == sym_id) return fn->params[i].name;
    }
    for (size_t i = 0; i < fn->local_count; i++) {
        if (fn->locals[i].sym_id == sym_id) return fn->locals[i].name;
    }
    return "?";
}

void dump_ir(const IRProgram *ir, FILE *out) {
    if (!ir) return;
    for (size_t i = 0; i < ir->func_count; i++) {
        const IRFunc *fn = &ir->funcs[i];
        fprintf(out, "func %s %s(", type_kind_name(fn->return_type), fn->name);
        if (fn->param_count == 0) {
            fputs("void", out);
        } else {
            for (size_t p = 0; p < fn->param_count; p++) {
                if (p > 0) fputs(", ", out);
                fprintf(out, "v%d(%s)", fn->params[p].sym_id, fn->params[p].name);
            }
        }
        fprintf(out, ")\n");

        if (fn->local_count > 0) {
            fputs("  locals:", out);
            for (size_t l = 0; l < fn->local_count; l++) {
                fprintf(out, " v%d(%s)", fn->locals[l].sym_id, fn->locals[l].name);
            }
            fputc('\n', out);
        }

        for (size_t k = 0; k < fn->inst_count; k++) {
            const IRInst *in = &fn->insts[k];
            switch (in->op) {
                case IR_CONST:
                    fprintf(out, "  t%d = const %d\n", in->dst, in->imm);
                    break;
                case IR_LOAD_VAR:
                    fprintf(out, "  t%d = load v%d(%s)\n", in->dst, in->var_id,
                            find_var_name(fn, in->var_id));
                    break;
                case IR_STORE_VAR:
                    fprintf(out, "  store v%d(%s), t%d\n", in->var_id,
                            find_var_name(fn, in->var_id), in->src1);
                    break;
                case IR_NEG:
                    fprintf(out, "  t%d = neg t%d\n", in->dst, in->src1);
                    break;
                case IR_LNOT:
                    fprintf(out, "  t%d = lnot t%d\n", in->dst, in->src1);
                    break;
                case IR_NEZ:
                    fprintf(out, "  t%d = nez t%d\n", in->dst, in->src1);
                    break;
                case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
                case IR_LT:  case IR_LE:  case IR_GT:  case IR_GE:
                case IR_EQ:  case IR_NE:
                    fprintf(out, "  t%d = %s t%d, t%d\n", in->dst,
                            ir_binop_name(in->op), in->src1, in->src2);
                    break;
                case IR_LABEL:
                    fprintf(out, "L%d:\n", in->label);
                    break;
                case IR_GOTO:
                    fprintf(out, "  goto L%d\n", in->label);
                    break;
                case IR_IFZ:
                    fprintf(out, "  ifz t%d goto L%d\n", in->src1, in->label);
                    break;
                case IR_IFNZ:
                    fprintf(out, "  ifnz t%d goto L%d\n", in->src1, in->label);
                    break;
                case IR_CALL:
                    fprintf(out, "  t%d = call %s(", in->dst, in->callee);
                    for (size_t a = 0; a < in->arg_count; a++) {
                        if (a > 0) fputs(", ", out);
                        fprintf(out, "t%d", in->args[a]);
                    }
                    fprintf(out, ")\n");
                    break;
                case IR_CALL_VOID:
                    fprintf(out, "  call_void %s(", in->callee);
                    for (size_t a = 0; a < in->arg_count; a++) {
                        if (a > 0) fputs(", ", out);
                        fprintf(out, "t%d", in->args[a]);
                    }
                    fprintf(out, ")\n");
                    break;
                case IR_RET:
                    fprintf(out, "  ret t%d\n", in->src1);
                    break;
                case IR_RET_VOID:
                    fprintf(out, "  ret_void\n");
                    break;
            }
        }
        fprintf(out, "endfunc\n\n");
    }
}