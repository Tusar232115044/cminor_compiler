#ifndef CMINOR_DIAGNOSTICS_H
#define CMINOR_DIAGNOSTICS_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    DIAG_LEXICAL_ERROR,
    DIAG_SYNTAX_ERROR,
    DIAG_NAME_ERROR,
    DIAG_TYPE_ERROR,
    DIAG_CALL_ERROR,
    DIAG_RETURN_ERROR,
    DIAG_CONTROL_FLOW_ERROR,
    DIAG_UNSUPPORTED_FEATURE,
    DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
    DIAG_UNSUPPORTED_LINE_SPLICING,
    DIAG_LIMIT_ERROR,
    DIAG_IO_ERROR,
    DIAG_BACKEND_ERROR,
    DIAG_COMMAND_ERROR
} DiagCode;

typedef struct {
    const char *file;
    int line;
    int col;
} SourceLoc;

typedef struct {
    int error_count;
    int max_errors;
} DiagContext;

void diag_init(DiagContext *ctx);
const char *diag_code_name(DiagCode code);
void diag_error(DiagContext *ctx, DiagCode code, SourceLoc loc, const char *fmt, ...);
void diag_error_noloc(DiagContext *ctx, DiagCode code, const char *fmt, ...);
void diag_note(SourceLoc loc, const char *fmt, ...);
bool diag_has_errors(const DiagContext *ctx);

char *cm_strndup(const char *s, size_t n);
char *cm_strdup(const char *s);

#endif