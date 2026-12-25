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
    [OP_SEQ] = {"seq", -1}, [OP_DECL] = {"decl", -1},
    [OP_BREAK] = {"break", 0}, [OP_CALL] = {"call", -1}, [OP_INDEX] = {"[]", -1},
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
static OperationNode *make_operation(OperationKind kind, size_t count)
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

static OperationNode *make_operand(OperationKind kind, const AstNode *source)
{
    OperationNode *node = make_operation(kind, 0);
    if (!node) return NULL;
    node->text = kind == OP_TYPE ? copy_type(source) : copy_text(source->text);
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
    free(node->text);
    free(node);
}

/* Разворачиваем AST_LIST в массив операндов. */
static OperationNode *convert(OperationKind kind, const AstNode *first, const AstNode *second,
                              const AstNode *list, size_t count)
{
    size_t index = 0;
    OperationNode *node = make_operation(kind, count + (first != NULL) + (second != NULL));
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
    return convert(OP_SEQ, NULL, NULL, list, count);
}

OperationNode *operation_from_ast(const AstNode *node)
{
    OperationKind kind;
    switch (node->kind) {
        case AST_EXPRESSION_STMT: return operation_from_ast(node->left);
        case AST_VARIABLE:
            if (!node->right) return operation_from_ast(node->left);
            return convert(OP_ASSIGN, node->left, node->right, NULL, 0);
        case AST_BINARY:
        case AST_UNARY: {
            int arity = node->kind == AST_UNARY ? 1 : 2;
            for (size_t i = 0; i < sizeof(operators) / sizeof(operators[0]); ++i) {
                if (operators[i].arity == arity && strcmp(operators[i].symbol, node->text) == 0)
                    return convert((OperationKind)i, node->left, node->right, NULL, 0);
            }
            return NULL;
        }
        case AST_BREAK:       return make_operation(OP_BREAK, 0);
        case AST_IDENTIFIER:  return make_operand(OP_IDENTIFIER, node);
        case AST_INTEGER:
        case AST_HEX:
        case AST_BITS:
        case AST_BOOL:
        case AST_STRING:
        case AST_CHAR:        return make_operand(OP_LITERAL, node);
        case AST_TYPE:
        case AST_ARRAY_TYPE:  return make_operand(OP_TYPE, node);
        case AST_DECLARATION: kind = OP_DECL; break;
        case AST_CALL:        kind = OP_CALL; break;
        case AST_INDEX:       kind = OP_INDEX; break;
        default: return NULL;
    }
    return convert(kind, node->left, NULL, node->right, ast_list_length(node->right));
}

OperationKind operation_kind(const OperationNode *node) { return node->kind; }
const char *operation_text(const OperationNode *node)
{
    return node->text ? node->text : operators[node->kind].symbol;
}
size_t operation_operand_count(const OperationNode *node) { return node->count; }

const OperationNode *operation_operand(const OperationNode *node, size_t index)
{
    return node && index < node->count ? node->operands[index] : NULL;
}
