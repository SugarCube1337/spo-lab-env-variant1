#include "cfg_text.h"

#include <string.h>

/* Сначала тип элемента, затем скобки. */
static void print_type(FILE *out, const OperationNode *type)
{
    if (operation_kind(type) == OP_ARRAY_TYPE)
        print_type(out, operation_operand(type, 0));
    fputs(operation_text(type), out);
}

void cfg_print_signature(FILE *out, const CfgFunction *f)
{
    const CfgSignature *sig = cfg_function_signature(f);
    if (cfg_signature_return_type(sig)) {
        print_type(out, cfg_signature_return_type(sig));
        fputs(" ", out);
    }
    fprintf(out, "%s(", cfg_function_name(f));
    for (size_t i = 0; i < cfg_signature_parameter_count(sig); ++i) {
        if (i) fputs(", ", out);
        if (cfg_signature_parameter_type(sig, i)) {
            print_type(out, cfg_signature_parameter_type(sig, i));
            fputs(" ", out);
        }
        fputs(cfg_signature_parameter_name(sig, i), out);
    }
    fputs(")", out);
}

static const char *operation_name(OperationKind kind)
{
    switch (kind) {
        case OP_SEQUENCE:    return "OP_SEQUENCE";
        case OP_DECLARATION: return "OP_DECLARATION";
        case OP_VARIABLE:    return "OP_VARIABLE";
        case OP_ASSIGN:      return "OP_ASSIGN";
        case OP_BINARY:      return "OP_BINARY";
        case OP_UNARY:       return "OP_UNARY";
        case OP_CALL:        return "OP_CALL";
        case OP_INDEX:       return "OP_INDEX";
        case OP_IDENTIFIER:  return "OP_IDENTIFIER";
        case OP_INTEGER:     return "OP_INTEGER";
        case OP_HEX:         return "OP_HEX";
        case OP_BITS:        return "OP_BITS";
        case OP_BOOL:        return "OP_BOOL";
        case OP_STRING:      return "OP_STRING";
        case OP_CHAR:        return "OP_CHAR";
        case OP_TYPE:        return "OP_TYPE";
        case OP_ARRAY_TYPE:  return "OP_ARRAY_TYPE";
        case OP_BREAK:       return "OP_BREAK";
    }
    return "unknown";
}

/* Отступ показывает глубину операции. */
static void print_tree(FILE *out, const OperationNode *op, size_t depth)
{
    for (size_t i = 0; i < depth; ++i) fputs("  ", out);
    fputs(operation_name(operation_kind(op)), out);
    const char *text = operation_text(op);
    if (text) {
        fputs(" ", out);
        while (*text) {
            size_t n = strcspn(text, "\r\n");
            fwrite(text, 1, n, out);
            text += n;
            if (*text) fputs(*text++ == '\n' ? "\\n" : "\\r", out);
        }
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
