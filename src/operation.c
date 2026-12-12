#include "operation_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

char *copy_text(const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

size_t ast_list_length(const AstNode *list)
{
    size_t count = 0;
    for (; list; list = list->right) ++count;
    return count;
}

/* Узел и массив операндов занимают один участок памяти. */
static OperationNode *make_operation(OperationKind kind, const char *text, size_t count)
{
    OperationNode *node;
    if (count > (SIZE_MAX - sizeof(*node)) / sizeof(*node->operands)) return NULL;
    node = calloc(1, sizeof(*node) + count * sizeof(*node->operands));
    if (!node) return NULL;
    node->kind = kind;
    node->count = count;
    if (text) {
        node->text = copy_text(text);
        if (!node->text) { free(node); return NULL; }
    }
    return node;
}

void operation_free(OperationNode *node)
{
    if (!node) return;
    for (size_t i = 0; i < node->count; ++i) operation_free(node->operands[i]);
    free(node->text);
    free(node);
}

/* Разворачиваем AST_LIST в массив операндов. */
static OperationNode *convert(OperationKind kind, const char *text,
                              const AstNode *first, const AstNode *second,
                              const AstNode *list, size_t count)
{
    size_t index = 0;
    OperationNode *node = make_operation(kind, text, count + (first != NULL) + (second != NULL));
    if (!node) return NULL;
    if (first) node->operands[index++] = operation_from_ast(first);
    if (second) node->operands[index++] = operation_from_ast(second);
    for (; index < node->count; ++index, list = list->right)
        node->operands[index] = operation_from_ast(list->left);

    for (size_t i = 0; i < node->count; ++i) {
        if (!node->operands[i]) { operation_free(node); return NULL; }
    }
    return node;
}

OperationNode *operation_sequence(const AstNode *list, size_t count)
{
    return convert(OP_SEQUENCE, NULL, NULL, NULL, list, count);
}

OperationNode *operation_from_ast(const AstNode *node)
{
    OperationKind kind;
    switch (node->kind) {
        case AST_EXPRESSION_STMT: return operation_from_ast(node->left);
        case AST_DECLARATION: kind = OP_DECLARATION; break;
        case AST_VARIABLE:    kind = OP_VARIABLE; break;
        case AST_BINARY:
            kind = strcmp(node->text, "=") == 0 ? OP_ASSIGN : OP_BINARY;
            break;
        case AST_UNARY:       kind = OP_UNARY; break;
        case AST_CALL:        kind = OP_CALL; break;
        case AST_INDEX:       kind = OP_INDEX; break;
        case AST_IDENTIFIER:  kind = OP_IDENTIFIER; break;
        case AST_INTEGER:     kind = OP_INTEGER; break;
        case AST_HEX:         kind = OP_HEX; break;
        case AST_BITS:        kind = OP_BITS; break;
        case AST_BOOL:        kind = OP_BOOL; break;
        case AST_STRING:      kind = OP_STRING; break;
        case AST_CHAR:        kind = OP_CHAR; break;
        case AST_TYPE:        kind = OP_TYPE; break;
        case AST_ARRAY_TYPE:  kind = OP_ARRAY_TYPE; break;
        case AST_BREAK:       kind = OP_BREAK; break;
        default: return NULL;
    }
    if (node->right && node->right->kind == AST_LIST)
        return convert(kind, node->text, node->left, NULL, node->right, ast_list_length(node->right));
    return convert(kind, node->text, node->left, node->right, NULL, 0);
}

OperationKind operation_kind(const OperationNode *node) { return node->kind; }
const char *operation_text(const OperationNode *node) { return node->text; }
size_t operation_operand_count(const OperationNode *node) { return node->count; }

const OperationNode *operation_operand(const OperationNode *node, size_t index)
{
    return node && index < node->count ? node->operands[index] : NULL;
}
