#include "lexer.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define CM_MAX_INPUT_BYTES (16 * 1024 * 1024)
#define CM_MAX_TOKENS      1000000
#define CM_MAX_LINE_LEN    65536

static bool is_ident_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool is_ident_cont(unsigned char c) {
    return is_ident_start(c) || (c >= '0' && c <= '9');
}

static bool is_ascii_digit(unsigned char c) {
    return c >= '0' && c <= '9';
}

static bool is_unsupported_c23_keyword(const char *s) {
    static const char *const kw[] = {
        "alignas", "alignof", "auto", "bool", "case", "char", "const",
        "constexpr", "default", "do", "double", "enum", "extern", "false",
        "float", "goto", "inline", "long", "nullptr", "register", "restrict",
        "short", "signed", "sizeof", "static", "static_assert", "struct",
        "switch", "thread_local", "true", "typedef", "typeof", "typeof_unqual",
        "union", "unsigned", "volatile", "_Alignas", "_Alignof", "_Atomic",
        "_BitInt", "_Bool", "_Complex", "_Decimal128", "_Decimal32",
        "_Decimal64", "_Generic", "_Imaginary", "_Noreturn", "_Static_assert",
        "_Thread_local", NULL
    };
    for (int i = 0; kw[i] != NULL; i++) {
        if (strcmp(s, kw[i]) == 0) return true;
    }
    return false;
}

static TokenKind lookup_keyword(const char *s) {
    if (strcmp(s, "int") == 0) return TOK_KW_INT;
    if (strcmp(s, "void") == 0) return TOK_KW_VOID;
    if (strcmp(s, "if") == 0) return TOK_KW_IF;
    if (strcmp(s, "else") == 0) return TOK_KW_ELSE;
    if (strcmp(s, "while") == 0) return TOK_KW_WHILE;
    if (strcmp(s, "for") == 0) return TOK_KW_FOR;
    if (strcmp(s, "break") == 0) return TOK_KW_BREAK;
    if (strcmp(s, "continue") == 0) return TOK_KW_CONTINUE;
    if (strcmp(s, "return") == 0) return TOK_KW_RETURN;
    return TOK_IDENT;
}

const char *token_kind_name(TokenKind kind) {
    switch (kind) {
        case TOK_EOF: return "EOF";
        case TOK_KW_INT: return "KW_INT";
        case TOK_KW_VOID: return "KW_VOID";
        case TOK_KW_IF: return "KW_IF";
        case TOK_KW_ELSE: return "KW_ELSE";
        case TOK_KW_WHILE: return "KW_WHILE";
        case TOK_KW_FOR: return "KW_FOR";
        case TOK_KW_BREAK: return "KW_BREAK";
        case TOK_KW_CONTINUE: return "KW_CONTINUE";
        case TOK_KW_RETURN: return "KW_RETURN";
        case TOK_IDENT: return "IDENT";
        case TOK_INT_LIT: return "INT_LIT";
        case TOK_LPAREN: return "LPAREN";
        case TOK_RPAREN: return "RPAREN";
        case TOK_LBRACE: return "LBRACE";
        case TOK_RBRACE: return "RBRACE";
        case TOK_SEMI: return "SEMI";
        case TOK_COMMA: return "COMMA";
        case TOK_PLUS: return "PLUS";
        case TOK_MINUS: return "MINUS";
        case TOK_STAR: return "STAR";
        case TOK_SLASH: return "SLASH";
        case TOK_PERCENT: return "PERCENT";
        case TOK_LT: return "LT";
        case TOK_LE: return "LE";
        case TOK_GT: return "GT";
        case TOK_GE: return "GE";
        case TOK_EQ: return "EQ";
        case TOK_NE: return "NE";
        case TOK_BANG: return "BANG";
        case TOK_AND_AND: return "AND_AND";
        case TOK_OR_OR: return "OR_OR";
        case TOK_ASSIGN: return "ASSIGN";
    }
    return "UNKNOWN";
}

static bool token_list_push(TokenList *list, Token tok, DiagContext *diag) {
    if (list->count >= CM_MAX_TOKENS) {
        diag_error(diag, DIAG_LIMIT_ERROR, tok.loc,
                   "token limit (%d) exceeded", CM_MAX_TOKENS);
        free(tok.lexeme);
        return false;
    }
    if (list->count == list->capacity) {
        size_t next_cap = list->capacity == 0 ? 128 : list->capacity * 2;
        Token *grown = (Token *)realloc(list->items, next_cap * sizeof(Token));
        if (!grown) {
            diag_error(diag, DIAG_LIMIT_ERROR, tok.loc, "out of memory");
            free(tok.lexeme);
            return false;
        }
        list->items = grown;
        list->capacity = next_cap;
    }
    list->items[list->count++] = tok;
    return true;
}

typedef struct {
    const char *filename;
    const char *src;
    size_t len;
    size_t pos;
    int line;
    int col;
    bool line_has_code;
    bool line_limit_reported;
    DiagContext *diag;
} Lexer;

static unsigned char peek_at(const Lexer *lx, size_t offset) {
    if (lx->pos + offset >= lx->len) return 0;
    return (unsigned char)lx->src[lx->pos + offset];
}

static SourceLoc cur_loc(const Lexer *lx) {
    SourceLoc loc = { lx->filename, lx->line, lx->col };
    return loc;
}

static void advance_char(Lexer *lx) {
    if (lx->pos >= lx->len) return;
    unsigned char c = (unsigned char)lx->src[lx->pos];
    if (c == '\r' && lx->pos + 1 < lx->len && lx->src[lx->pos + 1] == '\n') {
        lx->pos += 2;
        lx->line++;
        lx->col = 1;
        lx->line_has_code = false;
        lx->line_limit_reported = false;
    } else if (c == '\n') {
        lx->pos += 1;
        lx->line++;
        lx->col = 1;
        lx->line_has_code = false;
        lx->line_limit_reported = false;
    } else {
        lx->pos += 1;
        lx->col++;
        if (lx->col > CM_MAX_LINE_LEN && !lx->line_limit_reported) {
            lx->line_limit_reported = true;
            diag_error(lx->diag, DIAG_LIMIT_ERROR, cur_loc(lx),
                       "line length limit (%d) exceeded", CM_MAX_LINE_LEN);
        }
    }
}

static void skip_to_eol(Lexer *lx) {
    while (lx->pos < lx->len) {
        unsigned char c = peek_at(lx, 0);
        if (c == '\n' || (c == '\r' && peek_at(lx, 1) == '\n')) {
            break;
        }
        advance_char(lx);
    }
}

bool lex_source(const char *filename, const char *src, size_t len,
                TokenList *out, DiagContext *diag) {
    out->items = NULL;
    out->count = 0;
    out->capacity = 0;

    if (len > CM_MAX_INPUT_BYTES) {
        SourceLoc loc = { filename, 1, 1 };
        diag_error(diag, DIAG_LIMIT_ERROR, loc,
                   "input size (%zu bytes) exceeds limit (%d bytes)",
                   len, CM_MAX_INPUT_BYTES);
        return false;
    }

    Lexer lx;
    lx.filename = filename;
    lx.src = src;
    lx.len = len;
    lx.pos = 0;
    lx.line = 1;
    lx.col = 1;
    lx.line_has_code = false;
    lx.line_limit_reported = false;
    lx.diag = diag;

    while (lx.pos < lx.len) {
        unsigned char c = peek_at(&lx, 0);

        /* Whitespace: space, tab, vtab, formfeed, LF, CRLF */
        if (c == ' ' || c == '\t' || c == '\v' || c == '\f' || c == '\n' ||
            (c == '\r' && peek_at(&lx, 1) == '\n')) {
            advance_char(&lx);
            continue;
        }

        /* Single-line comment // */
        if (c == '/' && peek_at(&lx, 1) == '/') {
            advance_char(&lx);
            advance_char(&lx);
            skip_to_eol(&lx);
            continue;
        }

        /* Block comment (non-nested) */
        if (c == '/' && peek_at(&lx, 1) == '*') {
            SourceLoc start = cur_loc(&lx);
            advance_char(&lx);
            advance_char(&lx);
            bool closed = false;
            while (lx.pos < lx.len) {
                if (peek_at(&lx, 0) == '*' && peek_at(&lx, 1) == '/') {
                    advance_char(&lx);
                    advance_char(&lx);
                    closed = true;
                    break;
                }
                advance_char(&lx);
            }
            if (!closed) {
                diag_error(diag, DIAG_LEXICAL_ERROR, start,
                           "unterminated block comment");
            }
            continue;
        }

        /* Backslash line splicing check */
        if (c == '\\') {
            SourceLoc loc = cur_loc(&lx);
            unsigned char n1 = peek_at(&lx, 1);
            unsigned char n2 = peek_at(&lx, 2);
            if (n1 == '\n' || (n1 == '\r' && n2 == '\n')) {
                diag_error(diag, DIAG_UNSUPPORTED_LINE_SPLICING, loc,
                           "backslash-newline line splicing is not supported in C Minor");
                advance_char(&lx);
                lx.line_has_code = true;
                continue;
            }
            diag_error(diag, DIAG_LEXICAL_ERROR, loc,
                       "unexpected character '\\'");
            advance_char(&lx);
            lx.line_has_code = true;
            continue;
        }

        /* Preprocessing directives: # or %: at line start */
        if (c == '#') {
            SourceLoc loc = cur_loc(&lx);
            if (!lx.line_has_code) {
                diag_error(diag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE, loc,
                           "preprocessing directives ('#') are not supported in C Minor");
                skip_to_eol(&lx);
            } else if (peek_at(&lx, 1) == '#') {
                diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                           "unsupported operator '##'");
                advance_char(&lx);
                advance_char(&lx);
            } else {
                diag_error(diag, DIAG_LEXICAL_ERROR, loc,
                           "stray '#' outside preprocessing directive position");
                advance_char(&lx);
            }
            lx.line_has_code = true;
            continue;
        }

        if (c == '%' && peek_at(&lx, 1) == ':') {
            SourceLoc loc = cur_loc(&lx);
            if (!lx.line_has_code) {
                diag_error(diag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE, loc,
                           "preprocessing directives ('%%:') are not supported in C Minor");
                skip_to_eol(&lx);
            } else {
                diag_error(diag, DIAG_LEXICAL_ERROR, loc,
                           "stray '%%:' outside preprocessing directive position");
                advance_char(&lx);
                advance_char(&lx);
            }
            lx.line_has_code = true;
            continue;
        }

        /* Non-ASCII or control characters */
        if (c < 0x20 || c >= 0x7f) {
            SourceLoc loc = cur_loc(&lx);
            diag_error(diag, DIAG_LEXICAL_ERROR, loc,
                       "invalid or non-ASCII byte 0x%02x in source", c);
            advance_char(&lx);
            lx.line_has_code = true;
            continue;
        }

        /* Identifiers & keywords */
        if (is_ident_start(c)) {
            SourceLoc loc = cur_loc(&lx);
            size_t start = lx.pos;
            while (lx.pos < lx.len && is_ident_cont(peek_at(&lx, 0))) {
                advance_char(&lx);
            }
            lx.line_has_code = true;
            char *text = cm_strndup(lx.src + start, lx.pos - start);

            if (is_unsupported_c23_keyword(text)) {
                diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                           "C23 keyword '%s' is not supported in C Minor", text);
                free(text);
                continue;
            }

            Token tok;
            tok.kind = lookup_keyword(text);
            tok.lexeme = text;
            tok.int_val = 0;
            tok.loc = loc;
            if (!token_list_push(out, tok, diag)) return false;
            continue;
        }

        /* Integer literals (and malformed/unsupported numeric forms) */
        if (is_ascii_digit(c)) {
            SourceLoc loc = cur_loc(&lx);
            size_t start = lx.pos;
            bool saw_dot = false;
            bool is_hex_like = (c == '0' && (peek_at(&lx, 1) == 'x' || peek_at(&lx, 1) == 'X'));

            while (lx.pos < lx.len) {
                unsigned char ch = peek_at(&lx, 0);
                if (is_ident_cont(ch)) {
                    advance_char(&lx);
                } else if (ch == '.') {
                    saw_dot = true;
                    advance_char(&lx);
                } else if ((ch == '+' || ch == '-') && lx.pos > start) {
                    char prev = lx.src[lx.pos - 1];
                    if ((prev == 'e' || prev == 'E') ||
                        (is_hex_like && (prev == 'p' || prev == 'P'))) {
                        advance_char(&lx);
                    } else {
                        break;
                    }
                } else {
                    break;
                }
            }
            (void)saw_dot;
            lx.line_has_code = true;

            size_t n = lx.pos - start;
            char *text = cm_strndup(lx.src + start, n);

            bool all_digits = true;
            for (size_t i = 0; i < n; i++) {
                if (!is_ascii_digit((unsigned char)text[i])) {
                    all_digits = false;
                    break;
                }
            }

            if (!all_digits) {
                diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                           "unsupported numeric literal '%s' in C Minor", text);
                free(text);
                continue;
            }

            if (n > 1 && text[0] == '0') {
                diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                           "leading-zero integer literal '%s' is not supported in C Minor", text);
                free(text);
                continue;
            }

            unsigned long long val = 0;
            bool overflow = false;
            for (size_t i = 0; i < n; i++) {
                val = val * 10ULL + (unsigned long long)(text[i] - '0');
                if (val > 2147483647ULL) {
                    overflow = true;
                    break;
                }
            }

            if (overflow) {
                diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                           "integer literal '%s' exceeds maximum value 2147483647", text);
                free(text);
                continue;
            }

            Token tok;
            tok.kind = TOK_INT_LIT;
            tok.lexeme = text;
            tok.int_val = (int)val;
            tok.loc = loc;
            if (!token_list_push(out, tok, diag)) return false;
            continue;
        }

        /* Unsupported string / character literals */
        if (c == '"' || c == '\'') {
            SourceLoc loc = cur_loc(&lx);
            unsigned char quote = c;
            advance_char(&lx);
            lx.line_has_code = true;
            bool closed = false;
            while (lx.pos < lx.len) {
                unsigned char ch = peek_at(&lx, 0);
                if (ch == '\n' || (ch == '\r' && peek_at(&lx, 1) == '\n')) {
                    break;
                }
                if (ch == '\\' && lx.pos + 1 < lx.len) {
                    advance_char(&lx);
                    advance_char(&lx);
                    continue;
                }
                if (ch == quote) {
                    advance_char(&lx);
                    closed = true;
                    break;
                }
                advance_char(&lx);
            }
            if (!closed) {
                diag_error(diag, DIAG_LEXICAL_ERROR, loc,
                           "unterminated %s literal",
                           quote == '"' ? "string" : "character");
            } else {
                diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                           "%s literals are not supported in C Minor",
                           quote == '"' ? "string" : "character");
            }
            continue;
        }

        /* Operators and punctuators (longest-match) */
        SourceLoc loc = cur_loc(&lx);
        unsigned char c1 = peek_at(&lx, 1);
        unsigned char c2 = peek_at(&lx, 2);
        lx.line_has_code = true;

        /* 3-char unsupported operators */
        if ((c == '<' && c1 == '<' && c2 == '=') ||
            (c == '>' && c1 == '>' && c2 == '=') ||
            (c == '.' && c1 == '.' && c2 == '.')) {
            char buf[4] = { (char)c, (char)c1, (char)c2, '\0' };
            diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                       "unsupported operator '%s' in C Minor", buf);
            advance_char(&lx);
            advance_char(&lx);
            advance_char(&lx);
            continue;
        }

        /* 2-char supported operators */
        TokenKind kind2 = TOK_EOF;
        if (c == '<' && c1 == '=') kind2 = TOK_LE;
        else if (c == '>' && c1 == '=') kind2 = TOK_GE;
        else if (c == '=' && c1 == '=') kind2 = TOK_EQ;
        else if (c == '!' && c1 == '=') kind2 = TOK_NE;
        else if (c == '&' && c1 == '&') kind2 = TOK_AND_AND;
        else if (c == '|' && c1 == '|') kind2 = TOK_OR_OR;

        if (kind2 != TOK_EOF) {
            char buf[3] = { (char)c, (char)c1, '\0' };
            advance_char(&lx);
            advance_char(&lx);
            Token tok = { kind2, cm_strdup(buf), 0, loc };
            if (!token_list_push(out, tok, diag)) return false;
            continue;
        }

        /* 2-char unsupported operators */
        if ((c == '+' && (c1 == '+' || c1 == '=')) ||
            (c == '-' && (c1 == '-' || c1 == '=' || c1 == '>')) ||
            (c == '*' && c1 == '=') ||
            (c == '/' && c1 == '=') ||
            (c == '%' && (c1 == '=' || c1 == '>')) ||
            (c == '<' && (c1 == '<' || c1 == ':' || c1 == '%')) ||
            (c == '>' && c1 == '>') ||
            (c == '&' && c1 == '=') ||
            (c == '|' && c1 == '=') ||
            (c == '^' && c1 == '=') ||
            (c == ':' && c1 == '>')) {
            char buf[3] = { (char)c, (char)c1, '\0' };
            diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                       "unsupported operator '%s' in C Minor", buf);
            advance_char(&lx);
            advance_char(&lx);
            continue;
        }

        /* 1-char supported tokens */
        TokenKind kind1 = TOK_EOF;
        switch (c) {
            case '(': kind1 = TOK_LPAREN; break;
            case ')': kind1 = TOK_RPAREN; break;
            case '{': kind1 = TOK_LBRACE; break;
            case '}': kind1 = TOK_RBRACE; break;
            case ';': kind1 = TOK_SEMI; break;
            case ',': kind1 = TOK_COMMA; break;
            case '+': kind1 = TOK_PLUS; break;
            case '-': kind1 = TOK_MINUS; break;
            case '*': kind1 = TOK_STAR; break;
            case '/': kind1 = TOK_SLASH; break;
            case '%': kind1 = TOK_PERCENT; break;
            case '<': kind1 = TOK_LT; break;
            case '>': kind1 = TOK_GT; break;
            case '!': kind1 = TOK_BANG; break;
            case '=': kind1 = TOK_ASSIGN; break;
            default: break;
        }

        if (kind1 != TOK_EOF) {
            char buf[2] = { (char)c, '\0' };
            advance_char(&lx);
            Token tok = { kind1, cm_strdup(buf), 0, loc };
            if (!token_list_push(out, tok, diag)) return false;
            continue;
        }

        /* 1-char unsupported recognizable C operators/punctuators */
        if (c == '?' || c == ':' || c == '~' || c == '^' || c == '&' ||
            c == '|' || c == '[' || c == ']' || c == '.') {
            diag_error(diag, DIAG_UNSUPPORTED_FEATURE, loc,
                       "unsupported operator or punctuator '%c' in C Minor", c);
            advance_char(&lx);
            continue;
        }

        /* Unknown character */
        diag_error(diag, DIAG_LEXICAL_ERROR, loc,
                   "unexpected character '%c'", c);
        advance_char(&lx);
    }

    Token eof_tok = { TOK_EOF, cm_strdup("<EOF>"), 0, cur_loc(&lx) };
    if (!token_list_push(out, eof_tok, diag)) return false;

    return !diag_has_errors(diag);
}

void token_list_free(TokenList *list) {
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].lexeme);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void dump_tokens(const TokenList *list, FILE *out) {
    for (size_t i = 0; i < list->count; i++) {
        const Token *t = &list->items[i];
        fprintf(out, "%s:%d:%d\t%s\t%s\n",
                t->loc.file, t->loc.line, t->loc.col,
                token_kind_name(t->kind), t->lexeme);
    }
}