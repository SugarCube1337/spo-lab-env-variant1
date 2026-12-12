#include "cfg.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    return 0; \
} } while (0)

static int test_operations(void)
{
    char name[] = "api.spo";
    ParseResult a = parse_source("int[,] sum(int[] xs, n);");
    ParseResult b = parse_source("main(){int x=1,y; xs[0]=sum(x,2+3*4); } empty(){}");
    CfgInputFile files[] = {{name, a.root}, {"main.spo", b.root}};
    CfgResult r = cfg_build(files, 2);
    parse_result_free(&a);
    parse_result_free(&b);
    name[0] = 'X';
    CHECK(r.status == CFG_OK && cfg_program_function_count(r.program) == 3);
    const CfgFunction *f = cfg_program_function(r.program, 0);
    CHECK(!cfg_function_has_body(f) && !cfg_function_entry(f));
    CHECK(strcmp(cfg_function_filename(f), "api.spo") == 0);
    const CfgSignature *sig = cfg_function_signature(f);
    CHECK(strcmp(operation_text(cfg_signature_return_type(sig)), "[,]") == 0);
    CHECK(cfg_signature_parameter_count(sig) == 2);
    CHECK(operation_kind(cfg_signature_parameter_type(sig, 0)) == OP_ARRAY_TYPE);
    CHECK(strcmp(cfg_signature_parameter_name(sig, 1), "n") == 0);
    CHECK(!cfg_signature_parameter_type(sig, 1));

    f = cfg_program_function(r.program, 1);
    CHECK(cfg_function_block_count(f) == 3 && !cfg_function_block(f, 3));
    const CfgBlock *body = cfg_block_next(cfg_function_entry(f));
    CHECK(cfg_block_next(body) == cfg_function_exit(f));
    const OperationNode *seq = cfg_block_operations(body);
    CHECK(operation_kind(seq) == OP_SEQUENCE && operation_operand_count(seq) == 2);
    const OperationNode *decl = operation_operand(seq, 0);
    CHECK(operation_kind(decl) == OP_DECLARATION && operation_operand_count(decl) == 3);
    const OperationNode *assign = operation_operand(seq, 1);
    CHECK(operation_kind(assign) == OP_ASSIGN);
    CHECK(operation_kind(operation_operand(assign, 0)) == OP_INDEX);
    const OperationNode *call = operation_operand(assign, 1);
    CHECK(operation_kind(call) == OP_CALL && operation_operand_count(call) == 3);
    const OperationNode *add = operation_operand(call, 2);
    CHECK(strcmp(operation_text(add), "+") == 0);
    CHECK(strcmp(operation_text(operation_operand(add, 1)), "*") == 0);
    f = cfg_program_function(r.program, 2);
    CHECK(cfg_block_next(cfg_function_entry(f)) == cfg_function_exit(f));
    cfg_result_free(&r);
    cfg_result_free(&r);
    return 1;
}

static int test_flow(void)
{
    ParseResult ast = parse_source(
        "main(){while(a){ do { if(b) break; foo(); } while(c);"
        " if(d) break; else bar(); } done(); }"
        "other(){while(x){} do{}while(y);}");
    CfgInputFile file = {"flow.spo", ast.root};
    CfgResult r = cfg_build(&file, 1);
    parse_result_free(&ast);
    CHECK(r.status == CFG_OK);
    const CfgFunction *f = cfg_program_function(r.program, 0);
    const CfgBlock *outer = cfg_block_next(cfg_function_entry(f));
    const CfgBlock *branch = cfg_block_true(outer);
    const CfgBlock *inner = cfg_block_next(cfg_block_false(branch));
    const CfgBlock *after = cfg_block_false(inner);
    CHECK(cfg_block_kind(outer) == CFG_BLOCK_CONDITION && !cfg_block_next(outer));
    CHECK(strcmp(operation_text(cfg_block_operations(branch)), "b") == 0);
    CHECK(strcmp(operation_text(cfg_block_operations(inner)), "c") == 0);
    CHECK(cfg_block_true(inner) == branch);
    CHECK(cfg_block_next(cfg_block_true(branch)) == after);
    CHECK(cfg_block_next(cfg_block_true(after)) == cfg_block_false(outer));
    CHECK(cfg_block_next(cfg_block_false(after)) == outer);
    CHECK(cfg_block_next(cfg_block_false(outer)) == cfg_function_exit(f));
    f = cfg_program_function(r.program, 1);
    outer = cfg_block_next(cfg_function_entry(f));
    CHECK(cfg_block_true(outer) == outer);
    CHECK(cfg_block_true(cfg_block_false(outer)) == cfg_block_false(outer));
    cfg_result_free(&r);
    return 1;
}

/* Контекст break проверяет модуль CFG. */
static int test_break_context(void)
{
    ParseResult inside = parse_source("main(){while(x){break;} finish();}");
    ParseResult outside = parse_source("main(){break;}");
    CHECK(inside.status == PARSE_OK && outside.status == PARSE_OK);
    CfgInputFile file = {"inside.spo", inside.root};
    CfgResult r = cfg_build(&file, 1);
    CHECK(r.status == CFG_OK);
    const CfgFunction *f = cfg_program_function(r.program, 0);
    const CfgBlock *test = cfg_block_next(cfg_function_entry(f));
    const CfgBlock *stop = cfg_block_true(test);
    CHECK(operation_kind(cfg_block_operations(stop)) == OP_BREAK);
    CHECK(cfg_block_next(stop) == cfg_block_false(test));
    CHECK(cfg_block_next(cfg_block_false(test)) == cfg_function_exit(f));
    cfg_result_free(&r);

    file = (CfgInputFile){"outside.spo", outside.root};
    r = cfg_build(&file, 1);
    CHECK(r.status == CFG_INVALID_SOURCE && r.diagnostic_count == 1);
    CHECK(r.diagnostics[0].line == 1 && r.diagnostics[0].column == 8);
    CHECK(strcmp(r.diagnostics[0].message, "break outside loop") == 0);
    cfg_result_free(&r);
    parse_result_free(&inside);
    parse_result_free(&outside);
    return 1;
}

static int test_errors(void)
{
    ParseResult a = parse_source("f(){\r\n  break;\r\n  break; }");
    ParseResult b = parse_source("g(){3 = x;}");
    CfgInputFile files[] = {{"a.spo", a.root}, {"b.spo", b.root}};
    CfgResult r = cfg_build(files, 2);
    parse_result_free(&a);
    parse_result_free(&b);
    CHECK(r.status == CFG_INVALID_SOURCE && r.diagnostic_count == 3);
    CHECK(r.diagnostics[0].line == 2 && r.diagnostics[0].column == 3);
    CHECK(r.diagnostics[0].offset == 8 && r.diagnostics[1].line == 3);
    CHECK(strcmp(r.diagnostics[2].filename, "b.spo") == 0 && r.diagnostics[2].column == 7);
    cfg_result_free(&r);
    r = cfg_build(NULL, 0);
    CHECK(r.status == CFG_OK && !cfg_program_function_count(r.program));
    cfg_result_free(&r);
    return 1;
}

int main(void)
{
    if (!test_operations() || !test_flow() || !test_break_context() || !test_errors())
        return EXIT_FAILURE;
    puts("PASS: CFG ownership, operations, control flow and diagnostics");
    return EXIT_SUCCESS;
}
