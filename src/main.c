#define _POSIX_C_SOURCE 200809L

#include "ast.h"
#include "diagnostics.h"
#include "ir.h"
#include "lexer.h"
#include "lower_qbe.h"
#include "parser.h"
#include "semantics.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef enum {
    ACTION_COMPILE = 0,
    ACTION_CHECK,
    ACTION_DUMP_TOKENS,
    ACTION_DUMP_AST,
    ACTION_DUMP_SYMBOLS,
    ACTION_DUMP_IR,
    ACTION_EMIT_BACKEND_IR,
    ACTION_CAPABILITIES,
    ACTION_HELP,
    ACTION_VERSION
} DriverAction;

static void print_help(void) {
    printf("Usage: cminorcc [options] <input.cm> [-o <output.s>]\n\n");
    printf("Modes (mutually exclusive):\n");
    printf("  (default)            Compile input to Linux x86-64 GNU assembly (.s)\n");
    printf("  --check              Run lexer, parser, and semantic analysis only\n");
    printf("  --dump-tokens        Print token stream to stdout\n");
    printf("  --dump-ast           Print AST to stdout\n");
    printf("  --dump-symbols       Print scopes, symbols, and resolutions to stdout\n");
    printf("  --dump-ir            Print student Three-Address Code IR to stdout\n");
    printf("  --emit-backend-ir    Emit QBE IL (.ssa) to stdout or -o PATH\n");
    printf("  --capabilities       Report supported language profile, backend, and limits\n");
    printf("  --version            Print compiler version\n");
    printf("  --help               Print this help message\n\n");
    printf("Other options:\n");
    printf("  -o <path>            Output path (.s in default mode, .ssa with --emit-backend-ir)\n");
    printf("  --backend=qbe        Select native backend (only 'qbe' is supported)\n");
}

static void print_capabilities(void) {
    printf("compiler: cminorcc 1.0.0\n");
    printf("language: C Minor (SRS 1.0 compulsory baseline)\n");
    printf("target: Linux x86-64 (System V AMD64 ABI, ELF)\n");
    printf("supported_backends: qbe\n");
    printf("default_backend: qbe (qbe -t amd64_sysv; reference version 1.3)\n");
    printf("preprocessing: disabled (directives '#' and '%%:' and backslash-newline splicing rejected)\n");
    printf("accepted_types: signed 32-bit int; void (return type and empty '(void)' parameter marker only)\n");
    printf("accepted_statements: blocks, local int declarations, expr/empty, if/else, while, for, break, continue, return\n");
    printf("accepted_expressions: decimal literals 0..2147483647, vars, (), calls (0..6 args), + - !, + - * / %%, < <= > >= == !=, && ||, =\n");
    printf("exclusions: char, bool, unsigned, float/double, pointers, arrays, structs, globals, strings, char literals, hex/oct/bin literals, ++/--, compound assignments, bitwise/shifts, ternary, comma operator, do-while, switch, goto, variadics, external libraries\n");
    printf("limits:\n");
    printf("  max_input_bytes: 16777216 (SRS min: 32768)\n");
    printf("  max_tokens: 1000000 (SRS min: 4000)\n");
    printf("  max_nesting_depth: 256 (SRS min: 16)\n");
    printf("  max_functions: dynamic (SRS min: 32)\n");
    printf("  max_params_per_function: 6\n");
    printf("  max_locals_per_block: dynamic (SRS min: 64)\n");
    printf("  max_line_length: 65536 (SRS min: 2048)\n");
    printf("optional_extensions: none\n");
}

static char *read_entire_file(const char *path, size_t *out_len, DiagContext *diag) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot open input file '%s': %s",
                         path, strerror(errno));
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot seek input file '%s'", path);
        return NULL;
    }
    long sz = ftell(fp);
    if (sz < 0) {
        fclose(fp);
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot read size of '%s'", path);
        return NULL;
    }
    rewind(fp);

    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(fp);
        diag_error_noloc(diag, DIAG_LIMIT_ERROR, "out of memory reading '%s'", path);
        return NULL;
    }
    size_t nread = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    if (nread != (size_t)sz) {
        free(buf);
        diag_error_noloc(diag, DIAG_IO_ERROR, "failed reading '%s'", path);
        return NULL;
    }
    buf[sz] = '\0';
    *out_len = (size_t)sz;
    return buf;
}

static char *derive_default_asm_path(const char *input_path) {
    const char *slash = strrchr(input_path, '/');
    const char *dot = strrchr(input_path, '.');
    size_t base_len = strlen(input_path);
    if (dot && (!slash || dot > slash)) {
        base_len = (size_t)(dot - input_path);
    }
    char *out = (char *)malloc(base_len + 3);
    if (!out) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }
    memcpy(out, input_path, base_len);
    out[base_len] = '.';
    out[base_len + 1] = 's';
    out[base_len + 2] = '\0';
    return out;
}

static char *make_sibling_temp_path(const char *target_path, const char *tag) {
    size_t n = strlen(target_path) + strlen(tag) + 32;
    char *buf = (char *)malloc(n);
    if (!buf) {
        fprintf(stderr, "error[LIMIT_ERROR]: out of memory\n");
        exit(1);
    }
    snprintf(buf, n, "%s.%s.%ld.tmp", target_path, tag, (long)getpid());
    return buf;
}

static bool write_qbe_atomic(const IRProgram *ir, const char *out_path, DiagContext *diag) {
    char *tmp_path = make_sibling_temp_path(out_path, "ssa");
    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) {
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot create output file '%s': %s",
                         out_path, strerror(errno));
        free(tmp_path);
        return false;
    }
    bool ok = emit_qbe_il(ir, fp);
    if (fclose(fp) != 0) ok = false;

    if (!ok) {
        unlink(tmp_path);
        free(tmp_path);
        diag_error_noloc(diag, DIAG_IO_ERROR, "failed writing QBE IL to '%s'", out_path);
        return false;
    }
    if (rename(tmp_path, out_path) != 0) {
        unlink(tmp_path);
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot write output file '%s': %s",
                         out_path, strerror(errno));
        free(tmp_path);
        return false;
    }
    free(tmp_path);
    return true;
}

static bool run_qbe_backend(const IRProgram *ir, const char *out_asm_path, DiagContext *diag) {
    /* 1. Prepare temporary .ssa file in /tmp */
    char ssa_template[] = "/tmp/cminor_ssa_XXXXXX";
    int ssa_fd = mkstemp(ssa_template);
    if (ssa_fd < 0) {
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot create temporary QBE IL file: %s",
                         strerror(errno));
        return false;
    }
    FILE *ssa_fp = fdopen(ssa_fd, "wb");
    if (!ssa_fp) {
        close(ssa_fd);
        unlink(ssa_template);
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot open temporary QBE IL stream");
        return false;
    }
    bool wrote_il = emit_qbe_il(ir, ssa_fp);
    if (fclose(ssa_fp) != 0) wrote_il = false;
    if (!wrote_il) {
        unlink(ssa_template);
        diag_error_noloc(diag, DIAG_IO_ERROR, "failed writing temporary QBE IL");
        return false;
    }

    /* 2. Verify destination directory is writable by creating sibling temp .s file */
    char *tmp_asm = make_sibling_temp_path(out_asm_path, "asm");
    int test_fd = open(tmp_asm, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (test_fd < 0) {
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot create output file '%s': %s",
                         out_asm_path, strerror(errno));
        unlink(ssa_template);
        free(tmp_asm);
        return false;
    }
    close(test_fd);

    /* 3. Invoke qbe safely using fork + execvp (SRS CM-NFR-005: no shell interpolation) */
    const char *qbe_bin = getenv("CMINOR_QBE_BIN");
    if (!qbe_bin || qbe_bin[0] == '\0') {
        qbe_bin = "qbe";
    }

    const char *qbe_target = getenv("CMINOR_QBE_TARGET");
    if (!qbe_target || qbe_target[0] == '\0') {
        qbe_target = "amd64_sysv";
    }

    pid_t pid = fork();
    if (pid < 0) {
        unlink(ssa_template);
        unlink(tmp_asm);
        free(tmp_asm);
        diag_error_noloc(diag, DIAG_BACKEND_ERROR, "fork() failed invoking '%s': %s",
                         qbe_bin, strerror(errno));
        return false;
    }

    if (pid == 0) {
        char *argv_exec[] = {
            (char *)qbe_bin,
            "-t", (char *)qbe_target,
            "-o", tmp_asm,
            ssa_template,
            NULL
        };
        execvp(qbe_bin, argv_exec);
        _exit(127);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            unlink(ssa_template);
            unlink(tmp_asm);
            free(tmp_asm);
            diag_error_noloc(diag, DIAG_BACKEND_ERROR, "waitpid() failed for '%s'", qbe_bin);
            return false;
        }
    }

    unlink(ssa_template);

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        unlink(tmp_asm);
        free(tmp_asm);
        diag_error_noloc(diag, DIAG_BACKEND_ERROR,
                         "backend '%s -t %s' failed with exit status %d",
                         qbe_bin, qbe_target, code);
        return false;
    }

    /* 4. Atomically replace destination .s only after backend succeeds (SRS CM-CG-007) */
    if (rename(tmp_asm, out_asm_path) != 0) {
        unlink(tmp_asm);
        diag_error_noloc(diag, DIAG_IO_ERROR, "cannot move assembly into '%s': %s",
                         out_asm_path, strerror(errno));
        free(tmp_asm);
        return false;
    }

    free(tmp_asm);
    return true;
}

static bool set_action(DriverAction *cur, DriverAction next, bool *has_mode) {
    if (*has_mode) return false;
    *cur = next;
    *has_mode = true;
    return true;
}

int main(int argc, char **argv) {
    DriverAction action = ACTION_COMPILE;
    bool has_mode = false;
    const char *input_path = NULL;
    const char *output_path = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            if (!set_action(&action, ACTION_HELP, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: incompatible option combination\n");
                return 2;
            }
        } else if (strcmp(arg, "--version") == 0) {
            if (!set_action(&action, ACTION_VERSION, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: incompatible option combination\n");
                return 2;
            }
        } else if (strcmp(arg, "--capabilities") == 0) {
            if (!set_action(&action, ACTION_CAPABILITIES, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: incompatible option combination\n");
                return 2;
            }
        } else if (strcmp(arg, "--check") == 0) {
            if (!set_action(&action, ACTION_CHECK, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: --check cannot be combined with other stage actions\n");
                return 2;
            }
        } else if (strcmp(arg, "--dump-tokens") == 0) {
            if (!set_action(&action, ACTION_DUMP_TOKENS, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: --dump-tokens cannot be combined with other stage actions\n");
                return 2;
            }
        } else if (strcmp(arg, "--dump-ast") == 0) {
            if (!set_action(&action, ACTION_DUMP_AST, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: --dump-ast cannot be combined with other stage actions\n");
                return 2;
            }
        } else if (strcmp(arg, "--dump-symbols") == 0) {
            if (!set_action(&action, ACTION_DUMP_SYMBOLS, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: --dump-symbols cannot be combined with other stage actions\n");
                return 2;
            }
        } else if (strcmp(arg, "--dump-ir") == 0) {
            if (!set_action(&action, ACTION_DUMP_IR, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: --dump-ir cannot be combined with other stage actions\n");
                return 2;
            }
        } else if (strcmp(arg, "--emit-backend-ir") == 0) {
            if (!set_action(&action, ACTION_EMIT_BACKEND_IR, &has_mode)) {
                fprintf(stderr, "error[COMMAND_ERROR]: --emit-backend-ir cannot be combined with other stage actions\n");
                return 2;
            }
        } else if (strncmp(arg, "--backend=", 10) == 0) {
            const char *be = arg + 10;
            if (strcmp(be, "qbe") != 0) {
                fprintf(stderr, "error[COMMAND_ERROR]: unsupported backend '%s' (supported: qbe)\n", be);
                return 2;
            }
        } else if (strcmp(arg, "-o") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "error[COMMAND_ERROR]: '-o' requires an output file path\n");
                return 2;
            }
            if (output_path != NULL) {
                fprintf(stderr, "error[COMMAND_ERROR]: duplicate '-o' option\n");
                return 2;
            }
            output_path = argv[++i];
        } else if (arg[0] == '-') {
            fprintf(stderr, "error[COMMAND_ERROR]: unknown option '%s'\n", arg);
            return 2;
        } else {
            if (input_path != NULL) {
                fprintf(stderr, "error[COMMAND_ERROR]: expected exactly one input file, got extra '%s'\n", arg);
                return 2;
            }
            input_path = arg;
        }
    }

    if (action == ACTION_HELP) {
        if (input_path || output_path) {
            fprintf(stderr, "error[COMMAND_ERROR]: --help takes no file arguments\n");
            return 2;
        }
        print_help();
        return 0;
    }

    if (action == ACTION_VERSION) {
        if (input_path || output_path) {
            fprintf(stderr, "error[COMMAND_ERROR]: --version takes no file arguments\n");
            return 2;
        }
        printf("cminorcc 1.0.0 (C Minor Compiler, backend: qbe)\n");
        return 0;
    }

    if (action == ACTION_CAPABILITIES) {
        if (input_path || output_path) {
            fprintf(stderr, "error[COMMAND_ERROR]: --capabilities takes no file arguments\n");
            return 2;
        }
        print_capabilities();
        return 0;
    }

    if (!input_path) {
        fprintf(stderr, "error[COMMAND_ERROR]: missing input source file. Try --help.\n");
        return 2;
    }

    if (output_path &&
        (action == ACTION_CHECK || action == ACTION_DUMP_TOKENS ||
         action == ACTION_DUMP_AST || action == ACTION_DUMP_SYMBOLS ||
         action == ACTION_DUMP_IR)) {
        fprintf(stderr, "error[COMMAND_ERROR]: '-o' cannot be used with --check or --dump-* actions\n");
        return 2;
    }

    /* Run pipeline */
    DiagContext diag;
    diag_init(&diag);

    size_t src_len = 0;
    char *src = read_entire_file(input_path, &src_len, &diag);
    if (!src) return 1;

    TokenList tokens;
    bool ok = lex_source(input_path, src, src_len, &tokens, &diag);
    if (!ok) {
        token_list_free(&tokens);
        free(src);
        return 1;
    }

    if (action == ACTION_DUMP_TOKENS) {
        dump_tokens(&tokens, stdout);
        token_list_free(&tokens);
        free(src);
        return 0;
    }

    Program *prog = parse_tokens(&tokens, &diag);
    if (diag_has_errors(&diag)) {
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return 1;
    }

    if (action == ACTION_DUMP_AST) {
        dump_ast(prog, stdout);
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return 0;
    }

    SymTable symtab;
    if (!analyze_program(prog, &symtab, &diag)) {
        symtab_free(&symtab);
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return 1;
    }

    if (action == ACTION_CHECK) {
        symtab_free(&symtab);
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return 0;
    }

    if (action == ACTION_DUMP_SYMBOLS) {
        dump_symbols(&symtab, stdout);
        symtab_free(&symtab);
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return 0;
    }

    IRProgram *ir = build_ir(prog, &symtab);

    if (action == ACTION_DUMP_IR) {
        dump_ir(ir, stdout);
        ir_program_free(ir);
        symtab_free(&symtab);
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return 0;
    }

    if (action == ACTION_EMIT_BACKEND_IR) {
        if (output_path) {
            ok = write_qbe_atomic(ir, output_path, &diag);
        } else {
            ok = emit_qbe_il(ir, stdout);
        }
        ir_program_free(ir);
        symtab_free(&symtab);
        program_free(prog);
        token_list_free(&tokens);
        free(src);
        return ok ? 0 : 1;
    }

    /* ACTION_COMPILE: emit QBE IL and invoke qbe to produce .s */
    char *default_out = NULL;
    const char *final_asm = output_path;
    if (!final_asm) {
        default_out = derive_default_asm_path(input_path);
        final_asm = default_out;
    }

    ok = run_qbe_backend(ir, final_asm, &diag);

    free(default_out);
    ir_program_free(ir);
    symtab_free(&symtab);
    program_free(prog);
    token_list_free(&tokens);
    free(src);
    return ok ? 0 : 1;
}