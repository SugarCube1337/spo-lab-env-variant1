#include "linear_internal.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

typedef struct Local {
    const char *name, *type, *offset;
    struct Local *next;
} Local;

typedef struct {
    LinearImage *image;
    const CfgProgram *program;
    const CfgFunction *function;
    Local *locals;
    size_t frame, block, serial;
} Builder;

static int same(const char *a, const char *b) { return a && b && strcmp(a, b) == 0; }

static const char *fail(Builder *b, const char *message, const char *detail)
{
    LinearImage *im = b->image;
    if (!im->error) {
        const char *text = image_format(im, "%s: %s B%zu: %s %s",
            cfg_function_filename(b->function), cfg_function_name(b->function),
            b->block, message, detail ? detail : "");
        if (text) im->error = text;
    }
    return NULL;
}

static const char *type_name(const OperationNode *type)
{
    return type ? operation_text(type) : NULL;
}

static int numeric(const char *t)
{
    return same(t, "int") || same(t, "uint") || same(t, "byte") ||
           same(t, "char") || same(t, "long") || same(t, "ulong");
}

static int supported(const char *t)
{
    return numeric(t) || same(t, "bool") || same(t, "string");
}

static int compatible(const char *dst, const char *src)
{
    return same(dst, src) || (numeric(dst) && numeric(src));
}

static int unsigned_type(const char *t)
{
    return same(t, "uint") || same(t, "ulong");
}

static const CfgFunction *definition(const CfgProgram *program, const char *name)
{
    const CfgFunction *found = NULL;
    for (size_t i = 0; i < cfg_program_function_count(program); ++i) {
        const CfgFunction *f = cfg_program_function(program, i);
        if (same(cfg_function_name(f), name)) {
            if (cfg_function_has_body(f)) return f;
            found = f;
        }
    }
    return found;
}

static const char *result_type(const CfgFunction *f)
{
    return type_name(cfg_signature_return_type(cfg_function_signature(f)));
}

static void check_signature(Builder *b, size_t index)
{
    const CfgFunction *f = b->function;
    const char *name = cfg_function_name(f);
    const CfgSignature *sig = cfg_function_signature(f);
    size_t n = cfg_signature_parameter_count(sig);
    if (n > (VM_BANK_BYTES - 1) / VM_WORD - 2) { fail(b, "too many parameters", name); return; }
    if (!result_type(f)) { fail(b, "missing return type for", name); return; }
    if (!supported(result_type(f))) { fail(b, "unsupported result type", result_type(f)); return; }
    for (size_t i = 0; i < n; ++i) {
        const char *param = cfg_signature_parameter_name(sig, i);
        const char *type = type_name(cfg_signature_parameter_type(sig, i));
        if (!type) { fail(b, "missing parameter type for", param); return; }
        if (!supported(type)) { fail(b, "unsupported parameter type", type); return; }
        for (size_t j = 0; j < i; ++j) {
            if (same(param, cfg_signature_parameter_name(sig, j))) {
                fail(b, "duplicate parameter", param);
                return;
            }
        }
    }
    if (same(name, "main") && (n || !same(result_type(f), "int"))) {
        fail(b, "expected int main()", "");
        return;
    }
    if (same(name, "readByte") || same(name, "writeByte")) {
        size_t count = same(name, "readByte") ? 0u : 1u;
        if (cfg_function_has_body(f) || n != count || !same(result_type(f), "int") ||
            (n && !same(type_name(cfg_signature_parameter_type(sig, 0)), "int"))) {
            fail(b, "invalid I/O prototype", name);
            return;
        }
    }
    for (size_t i = 0; i < index; ++i) {
        const CfgFunction *prev = cfg_program_function(b->program, i);
        if (!same(name, cfg_function_name(prev))) continue;
        if (cfg_function_has_body(f) && cfg_function_has_body(prev)) {
            fail(b, "duplicate definition", name);
            return;
        }
        const CfgSignature *other = cfg_function_signature(prev);
        int match = same(result_type(f), result_type(prev)) && n == cfg_signature_parameter_count(other);
        for (size_t j = 0; match && j < n; ++j)
            match = same(type_name(cfg_signature_parameter_type(sig, j)),
                         type_name(cfg_signature_parameter_type(other, j)));
        if (!match) { fail(b, "conflicting signature", name); return; }
    }
}

static Local *find_local(Builder *b, const char *name)
{
    for (Local *v = b->locals; v; v = v->next)
        if (same(name, v->name)) return v;
    return NULL;
}

static Local *declare(Builder *b, const char *name, const char *type)
{
    if (!supported(type)) { fail(b, "unsupported type", type); return NULL; }
    if (find_local(b, name)) { fail(b, "duplicate variable", name); return NULL; }
    if (b->frame + VM_WORD >= VM_BANK_BYTES) { fail(b, "frame too large", name); return NULL; }
    Local *v = image_alloc(b->image, sizeof(*v));
    if (!v) return NULL;
    *v = (Local){name, type, image_format(b->image, "%zu", b->frame), b->locals};
    b->frame += VM_WORD;
    b->locals = v;
    return v;
}

static const char *literal(Builder *b, const char *s)
{
    LinearImage *im = b->image;
    const char *type = "int";
    uint32_t value;
    if (same(s, "true") || same(s, "false")) {
        value = same(s, "true") ? 1u : 0u;
        type = "bool";
    } else if (*s == '\'') {
        value = (unsigned char)s[1];
        type = "char";
    } else if (*s == '"') {
        unsigned char *bytes = image_alloc(im, strlen(s));
        if (!bytes) return NULL;
        size_t len = 0;
        for (size_t i = 1; s[i] != '"'; ++i) {
            char ch = s[i];
            if (ch == '\\') {
                ch = s[++i];
                if (ch == 'n') ch = '\n';
                else if (ch == 'r') ch = '\r';
                else if (ch == 't') ch = '\t';
                else if (ch == '0') ch = '\0';
                else if (ch != '"' && ch != '\\') return fail(b, "invalid escape", s);
            }
            bytes[len++] = (unsigned char)ch;
        }
        const char *label = string_data(im, bytes, len + 1);
        emit(im, "li", "r0", label, NULL);
        return "string";
    } else {
        int base = 10;
        if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) { base = 2; s += 2; }
        else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) base = 16;
        errno = 0;
        char *end;
        uintmax_t n = strtoumax(s, &end, base);
        if (*end || errno || n > UINT32_MAX) return fail(b, "literal outside 32 bits", s);
        value = (uint32_t)n;
        if (value > INT32_MAX) type = "uint";
    }
    emit(im, "load", "r0", constant(im, value), NULL);
    return type;
}

static const char *expression_code(Builder *b, const OperationNode *node);

static const char *mark_type(LinearImage *im, const OperationNode *node, const char *type)
{
    if (!type) return NULL;
    TypedNode *entry = image_alloc(im, sizeof(*entry));
    if (!entry) return NULL;
    *entry = (TypedNode){node, type, im->types};
    im->types = entry;
    return type;
}

const char *linear_type(const LinearImage *im, const OperationNode *node)
{
    for (const TypedNode *t = im ? im->types : NULL; t; t = t->next)
        if (t->source == node) return t->type;
    return NULL;
}

static const char *expr(Builder *b, const OperationNode *node)
{
    return mark_type(b->image, node, expression_code(b, node));
}

static const char *call(Builder *b, const OperationNode *node)
{
    const OperationNode *callee = operation_operand(node, 0);
    if (operation_node_kind(callee) != NODE_IDENTIFIER) return fail(b, "expected function name", "");
    const char *name = operation_text(callee);
    const CfgFunction *f = definition(b->program, name);
    if (!f) return fail(b, "unknown function", name);
    mark_type(b->image, callee, result_type(f));
    const CfgSignature *sig = cfg_function_signature(f);
    size_t n = operation_operand_count(node) - 1;
    if (n != cfg_signature_parameter_count(sig)) return fail(b, "wrong argument count for", name);
    LinearImage *im = b->image;
    for (size_t i = 0; i < n; ++i) {
        const char *type = expr(b, operation_operand(node, i + 1));
        if (!compatible(type_name(cfg_signature_parameter_type(sig, i)), type))
            return fail(b, "invalid argument type for", name);
        if (!same(name, "writeByte")) emit(im, "push", "r0", NULL, NULL);
    }
    if (same(name, "readByte")) emit(im, "rb", "r0", NULL, NULL);
    else if (same(name, "writeByte")) emit(im, "wb", "r0", NULL, NULL);
    else if (!cfg_function_has_body(f)) return fail(b, "undefined function", name);
    else emit(im, "call", image_format(im, "fn_%s", name), NULL, NULL);
    return result_type(f);
}

static const char *binary_name(OperationKind kind, int uns)
{
    switch (kind) {
        case OP_ADD: return "add";
        case OP_SUB: return "sub";
        case OP_MUL: return "mul";
        case OP_DIV: return uns ? "udiv" : "div";
        case OP_MOD: return uns ? "umod" : "mod";
        case OP_SHL: return "shl";
        case OP_SHR: return "shr";
        case OP_BIT_AND: return "band";
        case OP_BIT_OR: return "bor";
        case OP_BIT_XOR: return "bxor";
        case OP_EQ: return "eq";
        case OP_NE: return "ne";
        case OP_LT: return uns ? "ult" : "lt";
        case OP_LE: return uns ? "ule" : "le";
        case OP_GT: return uns ? "ugt" : "gt";
        case OP_GE: return uns ? "uge" : "ge";
        default: return NULL;
    }
}

static void narrow(LinearImage *im, const char *type)
{
    if (same(type, "byte") || same(type, "char")) {
        emit(im, "li", "r2", image_format(im, "%u", (unsigned)UINT8_MAX), NULL);
        emit(im, "band", "r0", "r0", "r2");
    }
}

static const char *assign(Builder *b, const OperationNode *left, const OperationNode *right)
{
    if (operation_node_kind(left) != NODE_IDENTIFIER) return fail(b, "expected writable variable", "");
    const char *name = operation_text(left);
    Local *v = find_local(b, name);
    if (!v) return fail(b, "unknown variable", name);
    if (!compatible(v->type, expr(b, right))) return fail(b, "incompatible assignment to", name);
    mark_type(b->image, left, v->type);
    narrow(b->image, v->type);
    emit(b->image, "lset", "r0", v->offset, NULL);
    return v->type;
}

/* Результат выражения в r0. Левый операнд переживает вложенные вызовы в стеке. */
static const char *expression_code(Builder *b, const OperationNode *node)
{
    LinearImage *im = b->image;
    if (im->error) return NULL;
    OperationNodeKind role = operation_node_kind(node);
    const char *text = operation_text(node);
    if (role == NODE_LITERAL) return literal(b, text);
    if (role == NODE_IDENTIFIER) {
        Local *v = find_local(b, text);
        if (!v) return fail(b, "unknown variable", text);
        emit(im, "lget", "r0", v->offset, NULL);
        return v->type;
    }
    const OperationKind *op = operation_kind(node);
    if (!op) return fail(b, "expected expression", text);
    OperationKind kind = *op;
    if (kind == OP_CALL) return call(b, node);
    const OperationNode *left = operation_operand(node, 0);
    const OperationNode *right = operation_operand(node, 1);
    if (kind == OP_ASSIGN) return assign(b, left, right);
    if (!left) return fail(b, "missing operand", text);
    const char *a = expr(b, left);
    if (!a) return NULL;
    if (kind == OP_AND || kind == OP_OR) {
        if (!same(a, "bool")) return fail(b, "expected bool for", text);
        const char *end = image_format(im, "logic_%zu", b->serial++);
        emit(im, kind == OP_AND ? "jz" : "jnz", "r0", end, NULL);
        if (!same(expr(b, right), "bool")) return fail(b, "expected bool for", text);
        group(im, end);
        return "bool";
    }
    if (kind == OP_INDEX && (operation_operand_count(node) != 2 || !same(a, "string")))
        return fail(b, "expected string and one index", "");
    if (!right) {
        if (kind == OP_NOT) {
            if (!same(a, "bool")) return fail(b, "expected bool for", text);
            emit(im, "lnot", "r0", "r0", NULL);
            return "bool";
        }
        if (!numeric(a)) return fail(b, "expected number for", text);
        if (kind == OP_NEG) {
            emit(im, "li", "r1", "0", NULL);
            emit(im, "sub", "r0", "r1", "r0");
        } else if (kind == OP_BIT_NOT) {
            emit(im, "bnot", "r0", "r0", NULL);
        } else if (kind == OP_INC || kind == OP_DEC) {
            if (operation_node_kind(left) != NODE_IDENTIFIER) return fail(b, "expected variable for", text);
            Local *v = find_local(b, operation_text(left));
            emit(im, "li", "r1", "1", NULL);
            emit(im, kind == OP_INC ? "add" : "sub", "r0", "r0", "r1");
            narrow(im, a);
            emit(im, "lset", "r0", v->offset, NULL);
        }
        return a;
    }
    emit(im, "push", "r0", NULL, NULL);
    const char *other = expr(b, right);
    if (!other) return NULL;
    emit(im, "pop", "r1", NULL, NULL);
    if (kind == OP_INDEX) {
        if (!numeric(other)) return fail(b, "expected numeric index", "");
        emit(im, "add", "r1", "r1", "r0");
        emit(im, "ldbyte", "r0", "r1", NULL);
        return "char";
    }
    int equality = kind == OP_EQ || kind == OP_NE;
    if (!(numeric(a) && numeric(other)) && !(equality && same(a, "bool") && same(other, "bool")))
        return fail(b, "incompatible operands for", text);
    int uns = unsigned_type(a) || unsigned_type(other);
    const char *name = binary_name(kind, uns);
    if (!name) return fail(b, "unknown operator", text);
    emit(im, name, "r0", "r1", "r0");
    if (equality || kind == OP_LT || kind == OP_LE || kind == OP_GT || kind == OP_GE)
        return "bool";
    return uns ? "uint" : "int";
}

static void statement(Builder *b, const OperationNode *node)
{
    if (!node || b->image->error) return;
    size_t n = operation_operand_count(node);
    switch (operation_node_kind(node)) {
        case NODE_SEQ:
            for (size_t i = 0; i < n; ++i) statement(b, operation_operand(node, i));
            break;
        case NODE_DECL: {
            const char *type = operation_text(operation_operand(node, 0));
            for (size_t i = 1; i < n; ++i) {
                const OperationNode *v = operation_operand(node, i);
                int init = operation_is(v, OP_ASSIGN);
                const char *name = operation_text(init ? operation_operand(v, 0) : v);
                Local *local = declare(b, name, type);
                if (!local) return;
                if (init) expr(b, v);
                else mark_type(b->image, v, type);
            }
            break;
        }
        case NODE_BREAK: break; /* Цель уже задана ребром CFG. */
        default: expr(b, node); break;
    }
}

static const char *label(Builder *b, const CfgBlock *block)
{
    return image_format(b->image, "B%zu_%s", cfg_block_id(block), cfg_function_name(b->function));
}

static void function_code(Builder *b)
{
    LinearImage *im = b->image;
    const CfgFunction *f = b->function;
    const CfgSignature *sig = cfg_function_signature(f);
    size_t n = cfg_signature_parameter_count(sig);
    const char *name = cfg_function_name(f);
    group(im, image_format(im, "fn_%s", name));
    Instruction *enter = emit(im, "enter", NULL, NULL, NULL);
    if (!enter) return;
    Local *result = declare(b, name, result_type(f));
    if (!result) return;
    /* Под fp лежат старый fp, адрес возврата и аргументы. */
    for (size_t i = 0; i < n; ++i) {
        const char *type = type_name(cfg_signature_parameter_type(sig, i));
        Local *v = declare(b, cfg_signature_parameter_name(sig, i), type);
        if (!v) return;
        emit(im, "arg", "r0", image_format(im, "%zu", (n - i + 2) * VM_WORD), NULL);
        narrow(im, type);
        emit(im, "lset", "r0", v->offset, NULL);
    }
    /* В ЛР2 блоки уже пронумерованы в обратном порядке завершения DFS. */
    for (size_t i = 0; i < cfg_function_block_count(f) && !im->error; ++i) {
        const CfgBlock *block = cfg_function_block(f, i);
        const OperationNode *ops = cfg_block_operations(block);
        b->block = cfg_block_id(block);
        group(im, label(b, block));
        switch (cfg_block_kind(block)) {
            case CFG_BLOCK_ENTRY:
            case CFG_BLOCK_BASIC:
                statement(b, ops);
                emit(im, "jmp", label(b, cfg_block_next(block)), NULL, NULL);
                break;
            case CFG_BLOCK_CONDITION:
                if (!same(expr(b, ops), "bool")) { fail(b, "condition must be bool", ""); return; }
                emit(im, "jnz", "r0", label(b, cfg_block_true(block)), NULL);
                emit(im, "jmp", label(b, cfg_block_false(block)), NULL, NULL);
                break;
            case CFG_BLOCK_EXIT:
                emit(im, "lget", "r0", result->offset, NULL);
                emit(im, "leave", NULL, NULL, NULL);
                emit(im, "ret", image_format(im, "%zu", n * VM_WORD), NULL, NULL);
                break;
        }
    }
    enter->args[0] = image_format(im, "%zu", b->frame);
}

LinearImage *linear_build(const CfgProgram *program)
{
    LinearImage *im = calloc(1, sizeof(*im));
    if (!im) return NULL;
    Builder b = {.image = im, .program = program};
    if (!program) { im->error = "missing CFG"; return im; }
    for (size_t i = 0; i < cfg_program_function_count(program); ++i) {
        b.function = cfg_program_function(program, i);
        check_signature(&b, i);
        if (im->error) return im;
    }
    const CfgFunction *entry = definition(program, "main");
    if (!entry || !cfg_function_has_body(entry)) { im->error = "missing int main()"; return im; }
    group(im, "start");
    emit(im, "call", "fn_main", NULL, NULL);
    emit(im, "hlt", NULL, NULL, NULL);
    for (size_t i = 0; i < cfg_program_function_count(program) && !im->error; ++i) {
        b.function = cfg_program_function(program, i);
        b.locals = NULL;
        b.frame = b.block = 0;
        if (cfg_function_has_body(b.function)) function_code(&b);
    }
    return im;
}
