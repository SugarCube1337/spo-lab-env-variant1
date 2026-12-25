#include "cfg_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int add_error(CfgProgram *p, const char *filename, const AstNode *node, const char *message)
{
    if (p->error_count == p->error_capacity) {
        size_t capacity = p->error_capacity ? p->error_capacity * 2 : 1;
        if (capacity < p->error_capacity || capacity > SIZE_MAX / sizeof(*p->errors)) return 0;
        CfgDiagnostic *errors = realloc(p->errors, capacity * sizeof(*errors));
        if (!errors) return 0;
        p->errors = errors;
        p->error_capacity = capacity;
    }
    char *name = copy_text(filename ? filename : "<input>");
    if (!name) return 0;
    p->errors[p->error_count++] = (CfgDiagnostic){
        name, node ? node->offset : 0, node ? node->line : 0, node ? node->column : 0, message
    };
    return 1;
}

/* Проверяем весь AST до удаления недостижимого кода. */
static int validate(CfgProgram *p, const char *file, const AstNode *node, int in_loop)
{
    if (!node) return 1;
    if (node->kind == AST_LIST) {
        for (; node; node = node->right)
            if (!validate(p, file, node->left, in_loop)) return 0;
        return 1;
    }
    if (node->kind == AST_BREAK && !in_loop)
        return add_error(p, file, node, "break outside loop");
    if (node->kind == AST_WHILE || node->kind == AST_DO_WHILE) in_loop = 1;
    if (!validate(p, file, node->left, in_loop)) return 0;
    if (node->kind == AST_BINARY && strcmp(node->text, "=") == 0 &&
        node->left->kind != AST_IDENTIFIER && node->left->kind != AST_INDEX) {
        if (!add_error(p, file, node, "invalid assignment target")) return 0;
    }
    return validate(p, file, node->right, in_loop);
}

static int build_function(CfgProgram *p, const char *file, const AstNode *node)
{
    CfgFunction *f = &p->functions[p->count++];
    const AstNode *parts = node->right;
    f->filename = copy_text(file);
    f->name = copy_text(node->text);
    if (!f->filename || !f->name) return 0;

    CfgSignature *sig = &f->signature;
    if (node->left) {
        sig->return_type = operation_from_ast(node->left);
        if (!sig->return_type) return 0;
    }
    if (parts->left) {
        sig->parameters = calloc(ast_list_length(parts->left), sizeof(*sig->parameters));
        if (!sig->parameters) return 0;
    }
    for (const AstNode *item = parts->left; item; item = item->right) {
        const AstNode *arg = item->left;
        CfgParameter *param = &sig->parameters[sig->count++];
        param->name = copy_text(arg->right->text);
        if (!param->name) return 0;
        if (arg->left) {
            param->type = operation_from_ast(arg->left);
            if (!param->type) return 0;
        }
    }

    const AstNode *body = parts->right;
    if (!body) return 1; /* Прототип хранит только сигнатуру. */
    size_t before = p->error_count;
    if (!validate(p, file, body, 0)) return 0;
    if (p->error_count != before) return 1;
    return cfg_build_body(f, body);
}

CfgResult cfg_build(const CfgInputFile *files, size_t file_count)
{
    CfgResult result = {0};
    CfgProgram *p = calloc(1, sizeof(*p));
    if (!p) goto failed;
    result.program = p;
    size_t count = 0;
    if (!files && file_count) {
        if (!add_error(p, NULL, NULL, "missing input files")) goto failed;
        file_count = 0;
    }
    for (size_t i = 0; i < file_count; ++i) {
        const AstNode *root = files[i].root;
        if (!root || root->kind != AST_PROGRAM) continue;
        size_t n = ast_list_length(root->left);
        if (n > SIZE_MAX - count) goto failed;
        count += n;
    }
    if (count) {
        p->functions = calloc(count, sizeof(*p->functions));
        if (!p->functions) goto failed;
    }
    for (size_t i = 0; i < file_count; ++i) {
        const AstNode *root = files[i].root;
        const char *file = files[i].filename;
        if (!file || !root || root->kind != AST_PROGRAM) {
            if (!add_error(p, file, root, "expected filename and program AST")) goto failed;
            continue;
        }
        for (const AstNode *item = root->left; item; item = item->right) {
            if (!build_function(p, file, item->left)) goto failed;
        }
    }
    result.status = p->error_count ? CFG_INVALID_SOURCE : CFG_OK;
    result.diagnostics = p->errors;
    result.diagnostic_count = p->error_count;
    return result;

failed:
    cfg_result_free(&result);
    result.status = CFG_OUT_OF_MEMORY;
    return result;
}

void cfg_result_free(CfgResult *result)
{
    if (!result || !result->program) return;
    CfgProgram *p = result->program;
    for (size_t i = 0; i < p->count; ++i) {
        CfgFunction *f = &p->functions[i];
        free(f->name);
        free(f->filename);
        operation_free(f->signature.return_type);
        for (size_t j = 0; j < f->signature.count; ++j) {
            free(f->signature.parameters[j].name);
            operation_free(f->signature.parameters[j].type);
        }
        free(f->signature.parameters);
        /* Каждый блок освобождаем один раз. */
        for (size_t j = 0; j < f->count; ++j) {
            operation_free(f->blocks[j]->operations);
            free(f->blocks[j]);
        }
        free(f->blocks);
    }
    free(p->functions);
    for (size_t i = 0; i < p->error_count; ++i) free((void *)p->errors[i].filename);
    free(p->errors);
    free(p);
    *result = (CfgResult){0};
}

size_t cfg_program_function_count(const CfgProgram *p) { return p->count; }
const CfgFunction *cfg_program_function(const CfgProgram *p, size_t i)
{
    return i < p->count ? &p->functions[i] : NULL;
}

const char *cfg_function_name(const CfgFunction *f) { return f->name; }
const char *cfg_function_filename(const CfgFunction *f) { return f->filename; }
const CfgSignature *cfg_function_signature(const CfgFunction *f) { return &f->signature; }
int cfg_function_has_body(const CfgFunction *f) { return f->entry != NULL; }
size_t cfg_function_block_count(const CfgFunction *f) { return f->count; }
const CfgBlock *cfg_function_block(const CfgFunction *f, size_t i)
{
    return i < f->count ? f->blocks[i] : NULL;
}
const CfgBlock *cfg_function_entry(const CfgFunction *f) { return f->entry; }
const CfgBlock *cfg_function_exit(const CfgFunction *f) { return f->exit; }

const OperationNode *cfg_signature_return_type(const CfgSignature *s) { return s->return_type; }
size_t cfg_signature_parameter_count(const CfgSignature *s) { return s->count; }
const char *cfg_signature_parameter_name(const CfgSignature *s, size_t i)
{
    return i < s->count ? s->parameters[i].name : NULL;
}
const OperationNode *cfg_signature_parameter_type(const CfgSignature *s, size_t i)
{
    return i < s->count ? s->parameters[i].type : NULL;
}

size_t cfg_block_id(const CfgBlock *b) { return b->id; }
CfgBlockKind cfg_block_kind(const CfgBlock *b) { return b->kind; }
const OperationNode *cfg_block_operations(const CfgBlock *b) { return b->operations; }
const CfgBlock *cfg_block_next(const CfgBlock *b)
{
    return b->kind == CFG_BLOCK_ENTRY || b->kind == CFG_BLOCK_BASIC ? b->next : NULL;
}
const CfgBlock *cfg_block_true(const CfgBlock *b)
{
    return b->kind == CFG_BLOCK_CONDITION ? b->on_true : NULL;
}
const CfgBlock *cfg_block_false(const CfgBlock *b)
{
    return b->kind == CFG_BLOCK_CONDITION ? b->on_false : NULL;
}
