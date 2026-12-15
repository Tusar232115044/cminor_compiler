#ifndef CMINOR_PARSER_H
#define CMINOR_PARSER_H

#include "ast.h"
#include "diagnostics.h"
#include "lexer.h"

Program *parse_tokens(const TokenList *tokens, DiagContext *diag);

#endif