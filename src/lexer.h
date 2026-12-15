#ifndef CMINOR_LEXER_H
#define CMINOR_LEXER_H

#include "diagnostics.h"
#include <stddef.h>
#include <stdio.h>

typedef enum {
    TOK_EOF = 0,
    /* Keywords */
    TOK_KW_INT,
    TOK_KW_VOID,
    TOK_KW_IF,
    TOK_KW_ELSE,
    TOK_KW_WHILE,
    TOK_KW_FOR,
    TOK_KW_BREAK,
    TOK_KW_CONTINUE,
    TOK_KW_RETURN,
    /* Identifiers & literals */
    TOK_IDENT,
    TOK_INT_LIT,
    /* Punctuators */
    TOK_LPAREN,    /* ( */
    TOK_RPAREN,    /* ) */
    TOK_LBRACE,    /* { */
    TOK_RBRACE,    /* } */
    TOK_SEMI,      /* ; */
    TOK_COMMA,     /* , */
    /* Operators */
    TOK_PLUS,      /* + */
    TOK_MINUS,     /* - */
    TOK_STAR,      /* * */
    TOK_SLASH,     /* / */
    TOK_PERCENT,   /* % */
    TOK_LT,        /* < */
    TOK_LE,        /* <= */
    TOK_GT,        /* > */
    TOK_GE,        /* >= */
    TOK_EQ,        /* == */
    TOK_NE,        /* != */
    TOK_BANG,      /* ! */
    TOK_AND_AND,   /* && */
    TOK_OR_OR,     /* || */
    TOK_ASSIGN     /* = */
} TokenKind;

typedef struct {
    TokenKind kind;
    char *lexeme;
    int int_val;
    SourceLoc loc;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

const char *token_kind_name(TokenKind kind);
bool lex_source(const char *filename, const char *src, size_t len,
                TokenList *out, DiagContext *diag);
void token_list_free(TokenList *list);
void dump_tokens(const TokenList *list, FILE *out);

#endif