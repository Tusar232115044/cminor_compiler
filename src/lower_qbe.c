#include "lower_qbe.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    FILE *out;
    int next_reg;
    int next_synth_lbl;
    bool block_terminated;
} QbeEmitter;

static int new_reg(QbeEmitter *q) {
    return q->next_reg++;
}

static int new_synth_lbl(QbeEmitter *q) {
    return q->next_synth_lbl++;
}

static void ensure_live_block(QbeEmitter *q) {
    if (q->block_terminated) {
        int id = new_synth_lbl(q);
        fprintf(q->out, "@dead_%d\n", id);
        q->block_terminated = false;
    }
}

static int load_temp(QbeEmitter *q, int tmp_id) {
    int r = new_reg(q);
    fprintf(q->out, "    %%r%d =w loadw %%ts_%d\n", r, tmp_id);
    return r;
}

static void store_temp(QbeEmitter *q, int tmp_id, int reg) {
    fprintf(q->out, "    storew %%r%d, %%ts_%d\n", reg, tmp_id);
}

static const char *qbe_binop(IROp op) {
    switch (op) {
        case IR_ADD: return "add";
        case IR_SUB: return "sub";
        case IR_MUL: return "mul";
        case IR_DIV: return "div";
        case IR_MOD: return "rem";
        case IR_LT:  return "csltw";
        case IR_LE:  return "cslew";
        case IR_GT:  return "csgtw";
        case IR_GE:  return "csgew";
        case IR_EQ:  return "ceqw";
        case IR_NE:  return "cnew";
        default:     return "add";
    }
}

static void emit_qbe_func(const IRFunc *fn, FILE *out) {
    QbeEmitter q;
    q.out = out;
    q.next_reg = 0;
    q.next_synth_lbl = 0;
    q.block_terminated = false;

    /* Export main (and keep helper functions file-local) */
    if (strcmp(fn->name, "main") == 0) {
        fputs("export ", out);
    }

    if (fn->return_type == TYPE_INT) {
        fprintf(out, "function w $%s(", fn->name);
    } else {
        fprintf(out, "function $%s(", fn->name);
    }

    for (size_t p = 0; p < fn->param_count; p++) {
        if (p > 0) fputs(", ", out);
        fprintf(out, "w %%p_%d", fn->params[p].sym_id);
    }
    fputs(") {\n", out);
    fputs("@start\n", out);

    /* Allocate stack slots in entry block for parameters, locals, and IR temps */
    for (size_t p = 0; p < fn->param_count; p++) {
        int sid = fn->params[p].sym_id;
        fprintf(out, "    %%v_%d =l alloc4 4\n", sid);
        fprintf(out, "    storew %%p_%d, %%v_%d\n", sid, sid);
    }
    for (size_t l = 0; l < fn->local_count; l++) {
        int sid = fn->locals[l].sym_id;
        fprintf(out, "    %%v_%d =l alloc4 4\n", sid);
    }
    for (int t = 0; t < fn->next_temp; t++) {
        fprintf(out, "    %%ts_%d =l alloc4 4\n", t);
    }

    /* Translate each student IR instruction to QBE IL */
    for (size_t i = 0; i < fn->inst_count; i++) {
        const IRInst *in = &fn->insts[i];

        if (in->op == IR_LABEL) {
            if (!q.block_terminated) {
                fprintf(out, "    jmp @L%d\n", in->label);
            }
            fprintf(out, "@L%d\n", in->label);
            q.block_terminated = false;
            continue;
        }

        ensure_live_block(&q);

        switch (in->op) {
            case IR_CONST: {
                int r = new_reg(&q);
                fprintf(out, "    %%r%d =w copy %d\n", r, in->imm);
                store_temp(&q, in->dst, r);
                break;
            }

            case IR_LOAD_VAR: {
                int r = new_reg(&q);
                fprintf(out, "    %%r%d =w loadw %%v_%d\n", r, in->var_id);
                store_temp(&q, in->dst, r);
                break;
            }

            case IR_STORE_VAR: {
                int r = load_temp(&q, in->src1);
                fprintf(out, "    storew %%r%d, %%v_%d\n", r, in->var_id);
                break;
            }

            case IR_NEG: {
                int s1 = load_temp(&q, in->src1);
                int dst = new_reg(&q);
                fprintf(out, "    %%r%d =w sub 0, %%r%d\n", dst, s1);
                store_temp(&q, in->dst, dst);
                break;
            }

            case IR_LNOT: {
                int s1 = load_temp(&q, in->src1);
                int dst = new_reg(&q);
                fprintf(out, "    %%r%d =w ceqw %%r%d, 0\n", dst, s1);
                store_temp(&q, in->dst, dst);
                break;
            }

            case IR_NEZ: {
                int s1 = load_temp(&q, in->src1);
                int dst = new_reg(&q);
                fprintf(out, "    %%r%d =w cnew %%r%d, 0\n", dst, s1);
                store_temp(&q, in->dst, dst);
                break;
            }

            case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
            case IR_LT:  case IR_LE:  case IR_GT:  case IR_GE:
            case IR_EQ:  case IR_NE: {
                int s1 = load_temp(&q, in->src1);
                int s2 = load_temp(&q, in->src2);
                int dst = new_reg(&q);
                fprintf(out, "    %%r%d =w %s %%r%d, %%r%d\n",
                        dst, qbe_binop(in->op), s1, s2);
                store_temp(&q, in->dst, dst);
                break;
            }

            case IR_GOTO:
                fprintf(out, "    jmp @L%d\n", in->label);
                q.block_terminated = true;
                break;

            case IR_IFZ: {
                int cond = load_temp(&q, in->src1);
                int fall = new_synth_lbl(&q);
                fprintf(out, "    jnz %%r%d, @fall_%d, @L%d\n", cond, fall, in->label);
                fprintf(out, "@fall_%d\n", fall);
                q.block_terminated = false;
                break;
            }

            case IR_IFNZ: {
                int cond = load_temp(&q, in->src1);
                int fall = new_synth_lbl(&q);
                fprintf(out, "    jnz %%r%d, @L%d, @fall_%d\n", cond, in->label, fall);
                fprintf(out, "@fall_%d\n", fall);
                q.block_terminated = false;
                break;
            }

            case IR_CALL: {
                int arg_regs[IR_MAX_CALL_ARGS];
                for (size_t a = 0; a < in->arg_count; a++) {
                    arg_regs[a] = load_temp(&q, in->args[a]);
                }
                int dst = new_reg(&q);
                fprintf(out, "    %%r%d =w call $%s(", dst, in->callee);
                for (size_t a = 0; a < in->arg_count; a++) {
                    if (a > 0) fputs(", ", out);
                    fprintf(out, "w %%r%d", arg_regs[a]);
                }
                fputs(")\n", out);
                store_temp(&q, in->dst, dst);
                break;
            }

            case IR_CALL_VOID: {
                int arg_regs[IR_MAX_CALL_ARGS];
                for (size_t a = 0; a < in->arg_count; a++) {
                    arg_regs[a] = load_temp(&q, in->args[a]);
                }
                fprintf(out, "    call $%s(", in->callee);
                for (size_t a = 0; a < in->arg_count; a++) {
                    if (a > 0) fputs(", ", out);
                    fprintf(out, "w %%r%d", arg_regs[a]);
                }
                fputs(")\n", out);
                break;
            }

            case IR_RET: {
                int val = load_temp(&q, in->src1);
                fprintf(out, "    ret %%r%d\n", val);
                q.block_terminated = true;
                break;
            }

            case IR_RET_VOID:
                fputs("    ret\n", out);
                q.block_terminated = true;
                break;

            case IR_LABEL:
                break;
        }
    }

    if (!q.block_terminated) {
        if (fn->return_type == TYPE_INT) {
            fputs("    ret 0\n", out);
        } else {
            fputs("    ret\n", out);
        }
    }

    fputs("}\n\n", out);
}

bool emit_qbe_il(const IRProgram *ir, FILE *out) {
    if (!ir || !out) return false;
    for (size_t i = 0; i < ir->func_count; i++) {
        emit_qbe_func(&ir->funcs[i], out);
    }
    return ferror(out) == 0;
}