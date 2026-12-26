#ifndef SPO_OPERATION_INTERNAL_H
#define SPO_OPERATION_INTERNAL_H

#include "operation.h"
#include "ast.h"

struct OperationNode {
    OperationNodeKind kind;
    union {
        OperationKind op;
        char *text;
    };
    size_t count;
    OperationNode *operands[];
};

OperationNode *operation_from_ast(const AstNode *node);
OperationNode *operation_sequence(const AstNode *list, size_t count);
void operation_free(OperationNode *node);
size_t ast_list_length(const AstNode *list);
char *copy_text(const char *text);

#endif
