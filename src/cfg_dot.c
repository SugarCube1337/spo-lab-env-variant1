#include "dot.h"
#include "cfg_text.h"

/* Скобки показывают вложенность операций. */
static void print_expr(FILE *out, const OperationNode *op);

static void print_list(FILE *out, const OperationNode *op, size_t start)
{
    for (size_t i = start; i < operation_operand_count(op); ++i) {
        if (i != start) fputs(", ", out);
        print_expr(out, operation_operand(op, i));
    }
}

static void print_expr(FILE *out, const OperationNode *op)
{
    const OperationNode *left = operation_operand(op, 0);
    const OperationNode *right = operation_operand(op, 1);
    const char *text = operation_text(op);
    switch (operation_kind(op)) {
        case OP_SEQUENCE:
            for (size_t i = 0; i < operation_operand_count(op); ++i) {
                fputs("\\l", out);
                print_expr(out, operation_operand(op, i));
                fputs(";", out);
            }
            fputs("\\l", out);
            break;
        case OP_DECLARATION:
            print_expr(out, left);
            fputs(" ", out);
            print_list(out, op, 1);
            break;
        case OP_VARIABLE:
            print_expr(out, left);
            if (right) { fputs(" = ", out); print_expr(out, right); }
            break;
        case OP_ASSIGN:
        case OP_BINARY:
            fputs("(", out);
            print_expr(out, left);
            fprintf(out, " %s ", text);
            print_expr(out, right);
            fputs(")", out);
            break;
        case OP_UNARY:
            fprintf(out, "%s(", text);
            print_expr(out, left);
            fputs(")", out);
            break;
        case OP_CALL:
        case OP_INDEX:
            print_expr(out, left);
            fputs(operation_kind(op) == OP_CALL ? "(" : "[", out);
            print_list(out, op, 1);
            fputs(operation_kind(op) == OP_CALL ? ")" : "]", out);
            break;
        case OP_ARRAY_TYPE:
            print_expr(out, left);
            fputs(text, out);
            break;
        case OP_BREAK: fputs("break", out); break;
        default: dot_write_escaped(out, text); break;
    }
}

int cfg_write_dot(FILE *out, const CfgFunction *f)
{
    if (!out || !f) return 0;
    fputs("digraph CFG {\n"
          "  graph [labelloc=t, fontname=\"DejaVu Sans\", ranksep=0.46, label=\"", out);
    cfg_print_signature(out, f);
    fputs("\"];\n  node [fontname=\"DejaVu Sans Mono\", fontsize=11, shape=box];\n"
          "  edge [fontname=\"DejaVu Sans\", fontsize=10];\n", out);
    if (!cfg_function_has_body(f)) fputs("  prototype [label=\"declaration only\"];\n", out);
    for (size_t i = 0; i < cfg_function_block_count(f); ++i) {
        const CfgBlock *b = cfg_function_block(f, i);
        const OperationNode *ops = cfg_block_operations(b);
        CfgBlockKind kind = cfg_block_kind(b);
        const char *shape = kind == CFG_BLOCK_CONDITION ? "diamond" :
                            kind == CFG_BLOCK_BASIC ? "box" : "ellipse";
        fprintf(out, "  B%zu [shape=%s, label=\"B%zu", i, shape, i);
        if (kind == CFG_BLOCK_ENTRY) fputs("  entry", out);
        if (kind == CFG_BLOCK_EXIT) fputs("  exit", out);
        if (ops) {
            if (operation_kind(ops) != OP_SEQUENCE) fputs("\\n", out);
            print_expr(out, ops);
        }
        fputs("\"];\n", out);
        if (cfg_block_next(b))
            fprintf(out, "  B%zu -> B%zu;\n", i, cfg_block_id(cfg_block_next(b)));
        if (kind == CFG_BLOCK_CONDITION) {
            fprintf(out, "  B%zu -> B%zu [label=\"true\"];\n", i, cfg_block_id(cfg_block_true(b)));
            fprintf(out, "  B%zu -> B%zu [label=\"false\"];\n", i, cfg_block_id(cfg_block_false(b)));
        }
    }
    fputs("}\n", out);
    return !ferror(out);
}

static void print_calls(FILE *out, const char *caller, const OperationNode *op)
{
    /* У прямого вызова операнд 0 содержит имя функции. */
    if (!op) return;
    if (operation_kind(op) == OP_CALL) {
        const OperationNode *callee = operation_operand(op, 0);
        if (operation_kind(callee) == OP_IDENTIFIER)
            fprintf(out, "  \"%s\" -> \"%s\";\n", caller, operation_text(callee));
    }
    for (size_t i = 0; i < operation_operand_count(op); ++i)
        print_calls(out, caller, operation_operand(op, i));
}

int calls_write_dot(FILE *out, const CfgProgram *program)
{
    if (!out || !program) return 0;
    /* strict объединяет повторные рёбра. */
    fputs("strict digraph Calls {\n  rankdir=LR;\n", out);
    for (size_t i = 0; i < cfg_program_function_count(program); ++i) {
        const CfgFunction *f = cfg_program_function(program, i);
        const char *name = cfg_function_name(f);
        fprintf(out, "  \"%s\";\n", name);
        for (size_t j = 0; j < cfg_function_block_count(f); ++j)
            print_calls(out, name, cfg_block_operations(cfg_function_block(f, j)));
    }
    fputs("}\n", out);
    return !ferror(out);
}
