#ifndef CMINOR_IR_H
#define CMINOR_IR_H

#include "ast.h"
#include "semantics.h"
#include <stddef.h>
#include <stdio.h>

#define IR_MAX_CALL_ARGS 6

typedef enum {
    IR_CONST,       /* dst = const imm */
    IR_LOAD_VAR,    /* dst = load v<sym_id> */
    IR_STORE_VAR,   /* store v<sym_id>, src1 */
    IR_NEG,         /* dst = neg src1 */
    IR_LNOT,        /* dst = lnot src1 (1 if 0, else 0) */
    IR_NEZ,         /* dst = nez src1 (1 if != 0, else 0) */
    IR_ADD,
    IR_SUB,
    IR_MUL,
    IR_DIV,
    IR_MOD,
    IR_LT,
    IR_LE,
    IR_GT,
    IR_GE,
    IR_EQ,
    IR_NE,
    IR_LABEL,       /* L<label>: */
    IR_GOTO,        /* goto L<label> */
    IR_IFZ,         /* ifz src1 goto L<label> */
    IR_IFNZ,        /* ifnz src1 goto L<label> */
    IR_CALL,        /* dst = call callee(args...) */
    IR_CALL_VOID,   /* call_void callee(args...) */
    IR_RET,         /* ret src1 */
    IR_RET_VOID     /* ret_void */
} IROp;

typedef struct {
    IROp op;
    int dst;
    int src1;
    int src2;
    int imm;
    int var_id;
    int label;
    char *callee;
    int args[IR_MAX_CALL_ARGS];
    size_t arg_count;
} IRInst;

typedef struct {
    int sym_id;
    char *name;
} IRVar;

typedef struct {
    char *name;
    TypeKind return_type;

    IRVar *params;
    size_t param_count;

    IRVar *locals;
    size_t local_count;
    size_t local_cap;

    IRInst *insts;
    size_t inst_count;
    size_t inst_cap;

    int next_temp;
    int next_label;
} IRFunc;

typedef struct {
    IRFunc *funcs;
    size_t func_count;
    size_t func_cap;
} IRProgram;

IRProgram *build_ir(const Program *prog, const SymTable *symtab);
void ir_program_free(IRProgram *ir);
void dump_ir(const IRProgram *ir, FILE *out);

#endif