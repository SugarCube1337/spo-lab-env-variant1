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
    switch (operation_node_kind(op)) {
        case NODE_SEQ:
            for (size_t i = 0; i < operation_operand_count(op); ++i) {
                fputs("\\l", out);
                print_expr(out, operation_operand(op, i));
                fputs(";", out);
            }
            fputs("\\l", out);
            break;
        case NODE_DECL:
            print_expr(out, left);
            fputs(" ", out);
            for (size_t i = 1; i < operation_operand_count(op); ++i) {
                const OperationNode *var = operation_operand(op, i);
                if (i != 1) fputs(", ", out);
                if (operation_is(var, OP_ASSIGN)) {
                    print_expr(out, operation_operand(var, 0));
                    fputs(" = ", out);
                    print_expr(out, operation_operand(var, 1));
                } else {
                    print_expr(out, var);
                }
            }
            break;
        case NODE_IDENTIFIER:
        case NODE_LITERAL:
        case NODE_TYPE:
        case NODE_BREAK:
            dot_write_escaped(out, text);
            break;
        case NODE_OPERATION: {
            int call = operation_is(op, OP_CALL);
            if (call || operation_is(op, OP_INDEX)) {
                print_expr(out, left);
                fputs(call ? "(" : "[", out);
                print_list(out, op, 1);
                fputs(call ? ")" : "]", out);
                break;
            }
            if (!right) fputs(text, out);
            fputs("(", out);
            print_expr(out, left);
            if (right) {
                fprintf(out, " %s ", text);
                print_expr(out, right);
            }
            fputs(")", out);
            break;
        }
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
            if (operation_node_kind(ops) != NODE_SEQ) fputs("\\n", out);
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

/* Нумерация общая для всех деревьев на листе. */
static size_t write_operation(FILE *out, const OperationNode *op, size_t *next_id,
                              const LinearImage *image)
{
    size_t id = (*next_id)++;
    fprintf(out, "    n%zu [label=\"", id);
    const char *type = linear_type(image, op);
    if (type) fprintf(out, "[%s]\\n", type);
    const char *label = operand_label(op);
    if (label) fprintf(out, "%s\\n", label);
    dot_write_escaped(out, operation_text(op));
    size_t count = operation_operand_count(op);
    fputs(count ? "\", fillcolor=\"#e7edf1\"];\n" : "\"];\n", out);
    for (size_t i = 0; i < count; ++i) {
        size_t child = write_operation(out, operation_operand(op, i), next_id, image);
        fprintf(out, "    n%zu -> n%zu [tooltip=\"operand %zu\"];\n", id, child, i);
    }
    return id;
}

int operations_write_dot(FILE *out, const CfgProgram *program)
{
    return typed_operations_write_dot(out, program, NULL);
}

int typed_operations_write_dot(FILE *out, const CfgProgram *program, const LinearImage *image)
{
    if (!out || !program) return 0;
    fputs("digraph Operations {\n"
          "  graph [pack=14, packmode=\"array_u\", ordering=out, nodesep=0.25,"
          " ranksep=0.38, fontname=\"DejaVu Sans\", labelloc=t, pad=0.15];\n"
          "  node [shape=box, style=\"rounded,filled\", fillcolor=white,"
          " fontname=\"DejaVu Sans Mono\", fontsize=11];\n"
          "  edge [arrowsize=0.7];\n", out);
    size_t next_id = 0;
    size_t group = 0;
    for (size_t i = 0; i < cfg_program_function_count(program); ++i) {
        const CfgFunction *f = cfg_program_function(program, i);
        for (size_t j = 0; j < cfg_function_block_count(f); ++j) {
            const CfgBlock *block = cfg_function_block(f, j);
            const OperationNode *op = cfg_block_operations(block);
            if (!op) continue;
            ++group;
            fprintf(out, "  subgraph cluster_%zu {\n"
                         "    graph [sortv=%zu, style=rounded, margin=14, label=\"",
                    group, group);
            cfg_print_signature(out, f);
            fprintf(out, "   /   B%zu   %s\"];\n", cfg_block_id(block),
                    cfg_block_kind(block) == CFG_BLOCK_CONDITION ? "CONDITION" : "BASIC");
            write_operation(out, op, &next_id, image);
            fputs("  }\n", out);
        }
    }
    if (!group) fputs("  empty [shape=plaintext, label=\"No operations\"];\n", out);
    fputs("}\n", out);
    return !ferror(out);
}

static void print_calls(FILE *out, const char *caller, const OperationNode *op)
{
    /* У прямого вызова операнд 0 содержит имя функции. */
    if (!op) return;
    if (operation_is(op, OP_CALL)) {
        const OperationNode *callee = operation_operand(op, 0);
        if (operation_node_kind(callee) == NODE_IDENTIFIER)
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
