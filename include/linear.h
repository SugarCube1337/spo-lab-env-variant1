#ifndef SPO_LINEAR_H
#define SPO_LINEAR_H

#include "cfg.h"
#include <stdio.h>

typedef struct LinearImage LinearImage;

/* Образ владеет листингом и диагностикой независимо от CFG. */
LinearImage *linear_build(const CfgProgram *program);
/* Тип выражения доступен при живом исходном CFG. */
const char *linear_type(const LinearImage *image, const OperationNode *node);
const char *linear_error(const LinearImage *image);
int linear_write(FILE *out, const LinearImage *image);
void linear_free(LinearImage *image);

#endif
