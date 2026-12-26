#include "cfg_text.h"

#include <string.h>

void cfg_print_signature(FILE *out, const CfgFunction *f)
{
    const CfgSignature *sig = cfg_function_signature(f);
    const OperationNode *result = cfg_signature_return_type(sig);
    if (result) fprintf(out, "%s ", operation_text(result));
    fprintf(out, "%s(", cfg_function_name(f));
    for (size_t i = 0; i < cfg_signature_parameter_count(sig); ++i) {
        if (i) fputs(", ", out);
        const OperationNode *type = cfg_signature_parameter_type(sig, i);
        if (type) fprintf(out, "%s ", operation_text(type));
        fputs(cfg_signature_parameter_name(sig, i), out);
    }
    fputs(")", out);
}

const char *operand_label(const OperationNode *op)
{
    switch (operation_node_kind(op)) {
        case NODE_IDENTIFIER: return "id";
        case NODE_LITERAL:    return "literal";
        case NODE_TYPE:       return "type";
        default:            return NULL;
    }
}

/* Отступ показывает глубину операции. */
static void print_tree(FILE *out, const OperationNode *op, size_t depth)
{
    for (size_t i = 0; i < depth; ++i) fputs("  ", out);
    const char *label = operand_label(op);
    if (label) fprintf(out, "%s ", label);
    const char *text = operation_text(op);
    while (*text) {
        size_t n = strcspn(text, "\r\n");
        fwrite(text, 1, n, out);
        text += n;
        if (*text) fputs(*text++ == '\n' ? "\\n" : "\\r", out);
    }
    fputs("\n", out);
    for (size_t i = 0; i < operation_operand_count(op); ++i)
        print_tree(out, operation_operand(op, i), depth + 1);
}

static void print_block(FILE *out, const CfgBlock *block)
{
    fprintf(out, "  B%zu ", cfg_block_id(block));
    switch (cfg_block_kind(block)) {
        case CFG_BLOCK_ENTRY:     fputs("ENTRY", out); break;
        case CFG_BLOCK_BASIC:     fputs("BASIC", out); break;
        case CFG_BLOCK_EXIT:      fputs("EXIT", out); break;
        case CFG_BLOCK_CONDITION:
            fprintf(out, "CONDITION  true -> B%zu  false -> B%zu",
                    cfg_block_id(cfg_block_true(block)), cfg_block_id(cfg_block_false(block)));
            break;
    }
    if (cfg_block_next(block)) fprintf(out, " -> B%zu", cfg_block_id(cfg_block_next(block)));
    fputs("\n", out);
    if (cfg_block_operations(block)) print_tree(out, cfg_block_operations(block), 2);
}

int cfg_write_text(FILE *out, const CfgProgram *program)
{
    if (!out || !program) return 0;
    for (size_t i = 0; i < cfg_program_function_count(program); ++i) {
        const CfgFunction *f = cfg_program_function(program, i);
        if (i) fputs("\n", out);
        fprintf(out, "%s  ", cfg_function_filename(f));
        cfg_print_signature(out, f);
        if (!cfg_function_has_body(f)) fputs("  [prototype]", out);
        fputs("\n", out);
        /* Обходим блоки по номерам, чтобы не зациклиться. */
        for (size_t j = 0; j < cfg_function_block_count(f); ++j)
            print_block(out, cfg_function_block(f, j));
    }
    return !ferror(out);
}
