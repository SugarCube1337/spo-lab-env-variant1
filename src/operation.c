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

/* Унарные и бинарные + и - различаются числом операндов. */
static const struct {
    const char *symbol;
    int arity; /* -1 для переменного числа операндов */
} operators[] = {
    [OP_CALL] = {"call", -1}, [OP_INDEX] = {"[]", -1},
    [OP_ASSIGN] = {"=", 2}, [OP_ADD] = {"+", 2}, [OP_SUB] = {"-", 2},
    [OP_MUL] = {"*", 2}, [OP_DIV] = {"/", 2}, [OP_MOD] = {"%", 2},
    [OP_SHL] = {"<<", 2}, [OP_SHR] = {">>", 2},
    [OP_BIT_AND] = {"&", 2}, [OP_BIT_OR] = {"|", 2}, [OP_BIT_XOR] = {"^", 2},
    [OP_EQ] = {"==", 2}, [OP_NE] = {"!=", 2},
    [OP_LT] = {"<", 2}, [OP_LE] = {"<=", 2}, [OP_GT] = {">", 2}, [OP_GE] = {">=", 2},
    [OP_AND] = {"&&", 2}, [OP_OR] = {"||", 2},
    [OP_POS] = {"+", 1}, [OP_NEG] = {"-", 1}, [OP_NOT] = {"!", 1},
    [OP_BIT_NOT] = {"~", 1}, [OP_INC] = {"++", 1}, [OP_DEC] = {"--", 1}
};

/* Узел и массив операндов занимают один участок памяти. */
static OperationNode *make_node(OperationNodeKind kind, size_t count)
{
    OperationNode *node;
    if (count > (SIZE_MAX - sizeof(*node)) / sizeof(*node->operands)) return NULL;
    node = calloc(1, sizeof(*node) + count * sizeof(*node->operands));
    if (!node) return NULL;
    node->kind = kind;
    node->count = count;
    return node;
}

/* В AST скобки массива идут от внешнего уровня к базовому типу. */
static char *copy_type(const AstNode *type)
{
    size_t length = 0;
    for (const AstNode *part = type; part; part = part->left) {
        size_t n = strlen(part->text);
        if (n > SIZE_MAX - 1 - length) return NULL;
        length += n;
    }
    char *text = malloc(length + 1);
    if (!text) return NULL;
    text[length] = '\0';
    for (const AstNode *part = type; part; part = part->left) {
        size_t n = strlen(part->text);
        length -= n;
        memcpy(text + length, part->text, n);
    }
    return text;
}

static OperationNode *make_operand(OperationNodeKind kind, const AstNode *source)
{
    OperationNode *node = make_node(kind, 0);
    if (!node) return NULL;
    node->text = kind == NODE_TYPE ? copy_type(source) : copy_text(source->text);
    if (!node->text) {
        free(node);
        return NULL;
    }
    return node;
}

void operation_free(OperationNode *node)
{
    if (!node) return;
    for (size_t i = 0; i < node->count; ++i) operation_free(node->operands[i]);
    if (node->kind == NODE_IDENTIFIER || node->kind == NODE_LITERAL || node->kind == NODE_TYPE)
        free(node->text);
    free(node);
}

/* Разворачиваем AST_LIST в массив операндов. */
static OperationNode *convert(OperationNodeKind kind, const AstNode *first, const AstNode *second,
                              const AstNode *list, size_t count)
{
    size_t index = 0;
    OperationNode *node = make_node(kind, count + (first != NULL) + (second != NULL));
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
    return convert(NODE_SEQ, NULL, NULL, list, count);
}

static OperationNode *make_operation(OperationKind op, const AstNode *source)
{
    OperationNode *node;
    if (op == OP_CALL || op == OP_INDEX)
        node = convert(NODE_OPERATION, source->left, NULL, source->right, ast_list_length(source->right));
    else
        node = convert(NODE_OPERATION, source->left, source->right, NULL, 0);
    if (node) node->op = op;
    return node;
}

OperationNode *operation_from_ast(const AstNode *node)
{
    switch (node->kind) {
        case AST_EXPRESSION_STMT: return operation_from_ast(node->left);
        case AST_VARIABLE:
            if (!node->right) return operation_from_ast(node->left);
            return make_operation(OP_ASSIGN, node);
        case AST_BINARY:
        case AST_UNARY: {
            int arity = node->kind == AST_UNARY ? 1 : 2;
            for (size_t i = 0; i < sizeof(operators) / sizeof(operators[0]); ++i) {
                if (operators[i].arity == arity && strcmp(operators[i].symbol, node->text) == 0)
                    return make_operation((OperationKind)i, node);
            }
            return NULL;
        }
        case AST_BREAK:       return make_node(NODE_BREAK, 0);
        case AST_IDENTIFIER:  return make_operand(NODE_IDENTIFIER, node);
        case AST_INTEGER:
        case AST_HEX:
        case AST_BITS:
        case AST_BOOL:
        case AST_STRING:
        case AST_CHAR:        return make_operand(NODE_LITERAL, node);
        case AST_TYPE:
        case AST_ARRAY_TYPE:  return make_operand(NODE_TYPE, node);
        case AST_DECLARATION:
            return convert(NODE_DECL, node->left, NULL, node->right, ast_list_length(node->right));
        case AST_CALL:        return make_operation(OP_CALL, node);
        case AST_INDEX:       return make_operation(OP_INDEX, node);
        default: return NULL;
    }
}

OperationNodeKind operation_node_kind(const OperationNode *node) { return node->kind; }

const OperationKind *operation_kind(const OperationNode *node)
{
    return node && node->kind == NODE_OPERATION ? &node->op : NULL;
}

int operation_is(const OperationNode *node, OperationKind kind)
{
    const OperationKind *op = operation_kind(node);
    return op && *op == kind;
}

const char *operation_text(const OperationNode *node)
{
    switch (node->kind) {
        case NODE_OPERATION: return operators[node->op].symbol;
        case NODE_SEQ:       return "seq";
        case NODE_DECL:      return "decl";
        case NODE_BREAK:     return "break";
        default:             return node->text;
    }
}

size_t operation_operand_count(const OperationNode *node) { return node->count; }

const OperationNode *operation_operand(const OperationNode *node, size_t index)
{
    return node && index < node->count ? node->operands[index] : NULL;
}
