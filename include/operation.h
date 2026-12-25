#ifndef SPO_OPERATION_H
#define SPO_OPERATION_H
#include <stddef.h>

typedef enum {
        /* Структура */
    OP_SEQ, OP_DECL, OP_BREAK,

        /* Операции */
    OP_ASSIGN, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_SHL, OP_SHR, OP_BIT_AND, OP_BIT_OR, OP_BIT_XOR,
    OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_AND, OP_OR,
    OP_POS, OP_NEG, OP_NOT, OP_BIT_NOT, OP_INC, OP_DEC,
    OP_CALL, OP_INDEX,

        /* Операнды */
    OP_IDENTIFIER, OP_LITERAL, OP_TYPE
} OperationKind;

typedef struct OperationNode OperationNode;
OperationKind operation_kind(const OperationNode *node);
/* Обозначение операции, имя, литерал или полный тип. */
const char *operation_text(const OperationNode *node);
size_t operation_operand_count(const OperationNode *node);
const OperationNode *operation_operand(const OperationNode *node, size_t index);
#endif
