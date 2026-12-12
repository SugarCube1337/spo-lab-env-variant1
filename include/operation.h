#ifndef SPO_OPERATION_H
#define SPO_OPERATION_H
#include <stddef.h>
typedef enum {
    OP_SEQUENCE, OP_DECLARATION, OP_VARIABLE,
    OP_ASSIGN, OP_BINARY, OP_UNARY, OP_CALL, OP_INDEX,
    OP_IDENTIFIER, OP_INTEGER, OP_HEX, OP_BITS, OP_BOOL,
    OP_STRING, OP_CHAR, OP_TYPE, OP_ARRAY_TYPE, OP_BREAK
} OperationKind;
typedef struct OperationNode OperationNode;
OperationKind operation_kind(const OperationNode *node);
const char *operation_text(const OperationNode *node);
size_t operation_operand_count(const OperationNode *node);
const OperationNode *operation_operand(const OperationNode *node, size_t index);
#endif
