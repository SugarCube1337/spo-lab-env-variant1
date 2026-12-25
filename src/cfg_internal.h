#ifndef SPO_CFG_INTERNAL_H
#define SPO_CFG_INTERNAL_H

#include "cfg.h"
#include "operation_internal.h"

typedef struct {
    char *name;
    OperationNode *type;
} CfgParameter;

struct CfgSignature {
    OperationNode *return_type;
    CfgParameter *parameters;
    size_t count;
};

struct CfgBlock {
    size_t id;
    CfgBlockKind kind;
    OperationNode *operations;
    /* Вид блока определяет доступные переходы. */
    union {
        CfgBlock *next;
        struct { CfgBlock *on_true, *on_false; };
    };
};

struct CfgFunction {
    char *name, *filename;
    CfgSignature signature;
    CfgBlock **blocks;
    size_t count, capacity;
    CfgBlock *entry, *exit;
};

struct CfgProgram {
    CfgFunction *functions;
    size_t count;
    CfgDiagnostic *errors;
    size_t error_count, error_capacity;
};

int cfg_build_body(CfgFunction *function, const AstNode *body);

#endif
