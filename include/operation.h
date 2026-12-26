#ifndef SPO_OPERATION_H
#define SPO_OPERATION_H
#include <stddef.h>

typedef enum {
    NODE_OPERATION,
    NODE_SEQ, NODE_DECL, NODE_BREAK,
    NODE_IDENTIFIER, NODE_LITERAL, NODE_TYPE
} OperationNodeKind;

typedef enum {
    OP_ASSIGN, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_SHL, OP_SHR, OP_BIT_AND, OP_BIT_OR, OP_BIT_XOR,
    OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_AND, OP_OR,
    OP_POS, OP_NEG, OP_NOT, OP_BIT_NOT, OP_INC, OP_DEC,
    OP_CALL, OP_INDEX
} OperationKind;

typedef struct OperationNode OperationNode;
OperationNodeKind operation_node_kind(const OperationNode *node);
/* Только у NODE_OPERATION есть код операции. У остальных узлов результат NULL. */
const OperationKind *operation_kind(const OperationNode *node);
int operation_is(const OperationNode *node, OperationKind kind);
/* Обозначение операции, имя, литерал или полный тип. */
const char *operation_text(const OperationNode *node);
size_t operation_operand_count(const OperationNode *node);
const OperationNode *operation_operand(const OperationNode *node, size_t index);
#endif
