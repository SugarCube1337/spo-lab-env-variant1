#ifndef SPO_CFG_TEXT_H
#define SPO_CFG_TEXT_H

#include "cfg.h"
#include <stdio.h>

void cfg_print_signature(FILE *out, const CfgFunction *function);
const char *operand_label(const OperationNode *op);
int cfg_write_text(FILE *out, const CfgProgram *program);

#endif
