#ifndef SPO_SOURCE_IO_H
#define SPO_SOURCE_IO_H
#include "parser.h"

/* Ошибки чтения и разбора идут в stderr. */
int parse_file(const char *path, ParseResult *result);
#endif
