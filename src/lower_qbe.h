#ifndef CMINOR_LOWER_QBE_H
#define CMINOR_LOWER_QBE_H

#include "ir.h"
#include <stdbool.h>
#include <stdio.h>

bool emit_qbe_il(const IRProgram *ir, FILE *out);

#endif