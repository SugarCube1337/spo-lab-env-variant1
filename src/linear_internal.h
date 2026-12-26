#ifndef SPO_LINEAR_INTERNAL_H
#define SPO_LINEAR_INTERNAL_H

#include "linear.h"
#include <stdint.h>

enum { VM_WORD = 4, VM_OPERANDS = 3, VM_ADDRESS = 2, VM_BANK_BYTES = UINT16_MAX + 1 };

typedef struct Instruction {
    const char *mnemonic;
    const char *args[VM_OPERANDS];
    struct Instruction *next;
} Instruction;

typedef struct Group {
    const char *label;
    Instruction *first, *last;
    struct Group *next;
} Group;

typedef struct Data {
    const char *label;
    uint32_t value;
    const unsigned char *bytes;
    size_t length;
    struct Data *next;
} Data;

typedef struct TypedNode {
    const OperationNode *source;
    const char *type;
    struct TypedNode *next;
} TypedNode;

typedef struct Allocation Allocation;
struct LinearImage {
    Allocation *pool;
    Group *first, *last;
    Data *data;
    TypedNode *types;
    size_t data_count, size;
    const char *error;
};

void *image_alloc(LinearImage *image, size_t bytes);
const char *image_format(LinearImage *image, const char *fmt, ...);
void group(LinearImage *image, const char *label);
Instruction *emit(LinearImage *image, const char *name, const char *a, const char *b, const char *c);
const char *constant(LinearImage *image, uint32_t value);
const char *string_data(LinearImage *image, const unsigned char *bytes, size_t length);

#endif
