#include "cfg_internal.h"

#include <stdint.h>
#include <stdlib.h>

/* Расширяем массив, сохраняя адреса блоков. */
static CfgBlock *new_block(CfgFunction *f, CfgBlockKind kind)
{
    if (f->count == f->capacity) {
        size_t capacity = f->capacity ? f->capacity * 2 : 1;
        if (capacity < f->capacity || capacity > SIZE_MAX / sizeof(*f->blocks)) return NULL;
        CfgBlock **blocks = realloc(f->blocks, capacity * sizeof(*blocks));
        if (!blocks) return NULL;
        f->blocks = blocks;
        f->capacity = capacity;
    }
    CfgBlock *block = calloc(1, sizeof(*block));
    if (!block) return NULL;
    block->id = SIZE_MAX;
    block->kind = kind;
    f->blocks[f->count++] = block;
    return block;
}

static CfgBlock *build_statement(CfgFunction *f, const AstNode *stmt,
                                 CfgBlock *next, CfgBlock *loop_exit);

static int is_linear(const AstNode *stmt)
{
    return stmt->kind == AST_DECLARATION || stmt->kind == AST_EXPRESSION_STMT;
}

/* Строим с конца, чтобы сразу знать следующий блок. */
static CfgBlock *build_list(CfgFunction *f, const AstNode *list,
                            CfgBlock *next, CfgBlock *loop_exit)
{
    if (!list) return next;
    const AstNode **items = calloc(ast_list_length(list), sizeof(*items));
    if (!items) return NULL;
    size_t end = 0;
    for (; list; list = list->right) {
        items[end++] = list;
        if (list->left->kind == AST_BREAK) break;
    }
    while (end && next) {
        size_t start = end - 1;
        const AstNode *stmt = items[start]->left;
        if (is_linear(stmt)) {
            /* Объединяем соседние объявления и выражения. */
            while (start && is_linear(items[start - 1]->left)) --start;
            CfgBlock *block = new_block(f, CFG_BLOCK_BASIC);
            if (!block) { next = NULL; break; }
            block->operations = operation_sequence(items[start], end - start);
            block->next = next;
            next = block->operations ? block : NULL;
        } else {
            next = build_statement(f, stmt, next, loop_exit);
        }
        end = start;
    }
    free(items);
    return next;
}

/* next — продолжение, loop_exit — выход из ближайшего цикла. */
static CfgBlock *build_statement(CfgFunction *f, const AstNode *stmt,
                                 CfgBlock *next, CfgBlock *loop_exit)
{
    if (!stmt) return next; /* отсутствующая ветка else */
    if (stmt->kind == AST_BLOCK) return build_list(f, stmt->left, next, loop_exit);
    if (is_linear(stmt) || stmt->kind == AST_BREAK) {
        CfgBlock *block = new_block(f, CFG_BLOCK_BASIC);
        if (!block) return NULL;
        block->operations = operation_from_ast(stmt);
        block->next = stmt->kind == AST_BREAK ? loop_exit : next;
        return block->operations ? block : NULL;
    }

    CfgBlock *test = new_block(f, CFG_BLOCK_CONDITION);
    if (!test) return NULL;
    int post_test = stmt->kind == AST_DO_WHILE;
    test->operations = operation_from_ast(post_test ? stmt->right : stmt->left);
    if (!test->operations) return NULL;
    if (stmt->kind == AST_IF) {
        /* Обе ветки получают общее продолжение. */
        const AstNode *branches = stmt->right;
        test->on_false = build_statement(f, branches->right, next, loop_exit);
        test->on_true = build_statement(f, branches->left, next, loop_exit);
    } else {
        /* После тела снова проверяем условие. */
        test->on_false = next;
        test->on_true = build_statement(f, post_test ? stmt->left : stmt->right, test, next);
    }
    if (!test->on_true || !test->on_false) return NULL;
    return post_test ? test->on_true : test; /* do начинается с тела */
}

/* Обратный порядок завершения обхода в глубину. */
static void visit(CfgBlock *block, CfgBlock **order, size_t *start)
{
    if (!block || block->id != SIZE_MAX) return;
    block->id = 0; /* Отметка до обхода обратных рёбер. */
    if (block->kind == CFG_BLOCK_CONDITION) {
        visit(block->on_false, order, start);
        visit(block->on_true, order, start);
    } else if (block->kind != CFG_BLOCK_EXIT) {
        visit(block->next, order, start);
    }
    order[--*start] = block;
}

int cfg_build_body(CfgFunction *f, const AstNode *body)
{
    f->exit = new_block(f, CFG_BLOCK_EXIT);
    if (!f->exit) return 0;
    CfgBlock *first = build_list(f, body->left, f->exit, NULL);
    if (!first) return 0;
    f->entry = new_block(f, CFG_BLOCK_ENTRY);
    if (!f->entry) return 0;
    f->entry->next = first;

    CfgBlock **order = calloc(f->count, sizeof(*order));
    if (!order) return 0;
    size_t start = f->count;
    visit(f->entry, order, &start);
    /* Убираем недостижимые блоки. */
    for (size_t i = 0; i < f->count; ++i) {
        if (f->blocks[i]->id == SIZE_MAX) {
            operation_free(f->blocks[i]->operations);
            free(f->blocks[i]);
        }
    }
    f->count -= start;
    for (size_t i = 0; i < f->count; ++i) {
        f->blocks[i] = order[start + i];
        f->blocks[i]->id = i;
    }
    free(order);
    return 1;
}
