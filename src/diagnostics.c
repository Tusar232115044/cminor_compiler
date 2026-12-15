#include "diagnostics.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void diag_init(DiagContext *ctx) {
    ctx->error_count = 0;
    ctx->max_errors = 50;
}

const char *diag_code_name(DiagCode code) {
    switch (code) {
        case DIAG_LEXICAL_ERROR: return "LEXICAL_ERROR";
        case DIAG_SYNTAX_ERROR: return "SYNTAX_ERROR";
        case DIAG_NAME_ERROR: return "NAME_ERROR";
        case DIAG_TYPE_ERROR: return "TYPE_ERROR";
        case DIAG_CALL_ERROR: return "CALL_ERROR";
        case DIAG_RETURN_ERROR: return "RETURN_ERROR";
        case DIAG_CONTROL_FLOW_ERROR: return "CONTROL_FLOW_ERROR";
        case DIAG_UNSUPPORTED_FEATURE: return "UNSUPPORTED_FEATURE";
        case DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE: return "UNSUPPORTED_PREPROCESSING_DIRECTIVE";
        case DIAG_UNSUPPORTED_LINE_SPLICING: return "UNSUPPORTED_LINE_SPLICING";
        case DIAG_LIMIT_ERROR: return "LIMIT_ERROR";
        case DIAG_IO_ERROR: return "IO_ERROR";
        case DIAG_BACKEND_ERROR: return "BACKEND_ERROR";
        case DIAG_COMMAND_ERROR: return "COMMAND_ERROR";
    }
    return "UNKNOWN_ERROR";
}

void diag_error(DiagContext *ctx, DiagCode code, SourceLoc loc, const char *fmt, ...) {
    ctx->error_count++;
    if (ctx->error_count > ctx->max_errors) {
        if (ctx->error_count == ctx->max_errors + 1) {
            fprintf(stderr, "error[LIMIT_ERROR]: too many errors, suppressing further diagnostics\n");
        }
        return;
    }

    const char *fname = loc.file ? loc.file : "<input>";
    fprintf(stderr, "%s:%d:%d: error[%s]: ", fname, loc.line, loc.col, diag_code_name(code));

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fprintf(stderr, "\n");
}

void diag_error_noloc(DiagContext *ctx, DiagCode code, const char *fmt, ...) {
    ctx->error_count++;
    fprintf(stderr, "error[%s]: ", diag_code_name(code));

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fprintf(stderr, "\n");
}

void diag_note(SourceLoc loc, const char *fmt, ...) {
    const char *fname = loc.file ? loc.file : "<input>";
    fprintf(stderr, "%s:%d:%d: note: ", fname, loc.line, loc.col);

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fprintf(stderr, "\n");
}

bool diag_has_errors(const DiagContext *ctx) {
    return ctx->error_count > 0;
}

char *cm_strndup(const char *s, size_t n) {
    char *copy = (char *)malloc(n + 1);
    if (!copy) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }
    memcpy(copy, s, n);
    copy[n] = '\0';
    return copy;
}

char *cm_strdup(const char *s) {
    return cm_strndup(s, strlen(s));
}