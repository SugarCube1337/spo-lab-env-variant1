#ifndef SPO_DOT_H
#define SPO_DOT_H

#include <stdio.h>
#include "ast.h"
#include "cfg.h"
#include "linear.h"

/* 1 — файл записан, 0 — ошибка записи. */
int ast_write_dot(FILE *out, const AstNode *root);
int cfg_write_dot(FILE *out, const CfgFunction *function);
int operations_write_dot(FILE *out, const CfgProgram *program);
int typed_operations_write_dot(FILE *out, const CfgProgram *program, const LinearImage *image);
int calls_write_dot(FILE *out, const CfgProgram *program);
void dot_write_escaped(FILE *out, const char *text);

#endif
