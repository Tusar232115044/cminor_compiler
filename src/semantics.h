#ifndef CMINOR_SEMANTICS_H
#define CMINOR_SEMANTICS_H

#include "ast.h"
#include "diagnostics.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef enum {
    SYM_FUNC,
    SYM_PARAM,
    SYM_LOCAL
} SymbolKind;

typedef enum {
    SCOPE_FILE,
    SCOPE_FUNC,
    SCOPE_BLOCK,
    SCOPE_FOR
} ScopeKind;

typedef struct {
    int id;
    int parent_id;
    ScopeKind kind;
    char *label;
    SourceLoc loc;
} Scope;

typedef struct {
    int id;
    SymbolKind kind;
    char *name;
    int scope_id;
    SourceLoc loc;

    /* Function metadata (for SYM_FUNC) */
    TypeKind return_type;
    size_t param_count;
    bool is_defined;
    SourceLoc def_loc;
} Symbol;

typedef struct {
    SourceLoc loc;
    const char *use_kind; /* "var", "assign_target", "call" */
    int sym_id;
} SymRef;

typedef struct {
    Scope *scopes;
    size_t scope_count;
    size_t scope_cap;

    Symbol *symbols;
    size_t sym_count;
    size_t sym_cap;

    SymRef *refs;
    size_t ref_count;
    size_t ref_cap;
} SymTable;

bool analyze_program(Program *prog, SymTable *table, DiagContext *diag);
void symtab_free(SymTable *table);
void dump_symbols(const SymTable *table, FILE *out);

#endif