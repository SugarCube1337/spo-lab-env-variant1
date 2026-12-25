#ifndef SPO_CFG_H
#define SPO_CFG_H
#include <stddef.h>
#include "ast.h"
#include "operation.h"
typedef struct {
    const char *filename;
    const AstNode *root;
} CfgInputFile;
typedef struct CfgProgram CfgProgram;
typedef struct CfgFunction CfgFunction;
typedef struct CfgSignature CfgSignature;
typedef struct CfgBlock CfgBlock;
typedef enum { CFG_OK, CFG_INVALID_SOURCE, CFG_OUT_OF_MEMORY } CfgStatus;
typedef enum {
    CFG_BLOCK_ENTRY, CFG_BLOCK_BASIC, CFG_BLOCK_CONDITION, CFG_BLOCK_EXIT
} CfgBlockKind;
typedef struct {
    const char *filename;
    size_t offset, line, column;
    const char *message;
} CfgDiagnostic;
typedef struct {
    CfgStatus status;
    CfgProgram *program;
    const CfgDiagnostic *diagnostics;
    size_t diagnostic_count;
} CfgResult;
/* После cfg_build входные деревья можно освободить. */
CfgResult cfg_build(const CfgInputFile *files, size_t file_count);
void cfg_result_free(CfgResult *result);
/* Указатели действуют до cfg_result_free. */
size_t cfg_program_function_count(const CfgProgram *program);
const CfgFunction *cfg_program_function(const CfgProgram *program, size_t index);
const char *cfg_function_name(const CfgFunction *function);
const char *cfg_function_filename(const CfgFunction *function);
const CfgSignature *cfg_function_signature(const CfgFunction *function);
int cfg_function_has_body(const CfgFunction *function);
size_t cfg_function_block_count(const CfgFunction *function);
const CfgBlock *cfg_function_block(const CfgFunction *function, size_t index);
const CfgBlock *cfg_function_entry(const CfgFunction *function);
const CfgBlock *cfg_function_exit(const CfgFunction *function);
const OperationNode *cfg_signature_return_type(const CfgSignature *signature);
size_t cfg_signature_parameter_count(const CfgSignature *signature);
const char *cfg_signature_parameter_name(const CfgSignature *signature, size_t index);
const OperationNode *cfg_signature_parameter_type(const CfgSignature *signature, size_t index);
size_t cfg_block_id(const CfgBlock *block);
CfgBlockKind cfg_block_kind(const CfgBlock *block);
const OperationNode *cfg_block_operations(const CfgBlock *block);
/* Для отсутствующего перехода возвращается NULL. */
const CfgBlock *cfg_block_next(const CfgBlock *block);
const CfgBlock *cfg_block_true(const CfgBlock *block);
const CfgBlock *cfg_block_false(const CfgBlock *block);
#endif
