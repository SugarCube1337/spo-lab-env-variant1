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
    ParseResult a = parse_source("int[,] sum(int[][,] xs, n);");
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
    CHECK(operation_node_kind(cfg_signature_return_type(sig)) == NODE_TYPE);
    CHECK(strcmp(operation_text(cfg_signature_return_type(sig)), "int[,]") == 0);
    CHECK(cfg_signature_parameter_count(sig) == 2);
    const OperationNode *type = cfg_signature_parameter_type(sig, 0);
    CHECK(operation_node_kind(type) == NODE_TYPE && operation_operand_count(type) == 0);
    CHECK(strcmp(operation_text(type), "int[][,]") == 0);
    CHECK(strcmp(cfg_signature_parameter_name(sig, 1), "n") == 0);
    CHECK(!cfg_signature_parameter_type(sig, 1));

    f = cfg_program_function(r.program, 1);
    CHECK(cfg_function_block_count(f) == 3 && !cfg_function_block(f, 3));
    const CfgBlock *body = cfg_block_next(cfg_function_entry(f));
    CHECK(cfg_block_next(body) == cfg_function_exit(f));
    CHECK(!cfg_block_true(cfg_function_entry(f)) && !cfg_block_false(cfg_function_entry(f)));
    CHECK(!cfg_block_true(body) && !cfg_block_false(body));
    const CfgBlock *exit_block = cfg_function_exit(f);
    CHECK(!cfg_block_next(exit_block) && !cfg_block_true(exit_block) && !cfg_block_false(exit_block));
    const OperationNode *seq = cfg_block_operations(body);
    CHECK(operation_node_kind(seq) == NODE_SEQ && operation_operand_count(seq) == 2);
    const OperationNode *decl = operation_operand(seq, 0);
    CHECK(operation_node_kind(decl) == NODE_DECL && operation_operand_count(decl) == 3);
    CHECK(operation_node_kind(operation_operand(decl, 0)) == NODE_TYPE);
    CHECK(operation_is(operation_operand(decl, 1), OP_ASSIGN));
    const OperationNode *value = operation_operand(operation_operand(decl, 1), 1);
    CHECK(operation_node_kind(value) == NODE_LITERAL && strcmp(operation_text(value), "1") == 0);
    CHECK(operation_node_kind(operation_operand(decl, 2)) == NODE_IDENTIFIER);
    const OperationNode *assign = operation_operand(seq, 1);
    CHECK(!operation_kind(seq) && !operation_kind(decl) && !operation_kind(value));
    CHECK(!operation_is(decl, OP_ASSIGN));
    CHECK(operation_node_kind(assign) == NODE_OPERATION);
    CHECK(operation_is(assign, OP_ASSIGN));
    CHECK(operation_is(operation_operand(assign, 0), OP_INDEX));
    const OperationNode *call = operation_operand(assign, 1);
    CHECK(operation_is(call, OP_CALL) && operation_operand_count(call) == 3);
    const OperationNode *add = operation_operand(call, 2);
    CHECK(operation_kind(add) && *operation_kind(add) == OP_ADD);
    CHECK(operation_is(add, OP_ADD) && operation_is(operation_operand(add, 1), OP_MUL));
    CHECK(strcmp(operation_text(add), "+") == 0);
    CHECK(strcmp(operation_text(operation_operand(add, 1)), "*") == 0);
    f = cfg_program_function(r.program, 2);
    CHECK(cfg_block_next(cfg_function_entry(f)) == cfg_function_exit(f));
    cfg_result_free(&r);
    cfg_result_free(&r);
    return 1;
}

static int test_operators(void)
{
    static const struct {
        const char *symbol;
        OperationKind kind;
        size_t arity;
    } cases[] = {
        {"=", OP_ASSIGN, 2}, {"+", OP_ADD, 2}, {"-", OP_SUB, 2},
        {"*", OP_MUL, 2}, {"/", OP_DIV, 2}, {"%", OP_MOD, 2},
        {"<<", OP_SHL, 2}, {">>", OP_SHR, 2}, {"&", OP_BIT_AND, 2},
        {"|", OP_BIT_OR, 2}, {"^", OP_BIT_XOR, 2}, {"==", OP_EQ, 2},
        {"!=", OP_NE, 2}, {"<", OP_LT, 2}, {"<=", OP_LE, 2},
        {">", OP_GT, 2}, {">=", OP_GE, 2}, {"&&", OP_AND, 2}, {"||", OP_OR, 2},
        {"+", OP_POS, 1}, {"-", OP_NEG, 1}, {"!", OP_NOT, 1},
        {"~", OP_BIT_NOT, 1}, {"++", OP_INC, 1}, {"--", OP_DEC, 1}
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char source[32];
        snprintf(source, sizeof(source), "f(){ %s%s y; }",
                 cases[i].arity == 2 ? "x " : "", cases[i].symbol);
        ParseResult ast = parse_source(source);
        CHECK(ast.status == PARSE_OK);
        CfgInputFile file = {"ops.spo", ast.root};
        CfgResult r = cfg_build(&file, 1);
        parse_result_free(&ast);
        CHECK(r.status == CFG_OK);
        const CfgFunction *f = cfg_program_function(r.program, 0);
        const CfgBlock *body = cfg_block_next(cfg_function_entry(f));
        const OperationNode *op = operation_operand(cfg_block_operations(body), 0);
        CHECK(op && operation_is(op, cases[i].kind));
        CHECK(operation_operand_count(op) == cases[i].arity);
        CHECK(strcmp(operation_text(op), cases[i].symbol) == 0);
        cfg_result_free(&r);
    }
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
    CHECK(operation_node_kind(cfg_block_operations(stop)) == NODE_BREAK);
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
    if (!test_operations() || !test_operators() || !test_flow() ||
        !test_break_context() || !test_errors())
        return EXIT_FAILURE;
    puts("PASS: CFG ownership, operations, control flow and diagnostics");
    return EXIT_SUCCESS;
}
