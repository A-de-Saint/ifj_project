/**
 * @file main.c
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Main for the IFJ26 project
 * @date 2026-11-25
 *
 */

#include "code_generator.h"
#include "semantic_analysis.h"
#include "syntactic_analysis.h"
#include <stdlib.h>

int main(void)
{
    // syntactic analysis manages scanner itself (aproach driven by syntax)
    node_AST_t *ast = analysis(stdin);

    // semantic analysis returns 0 or in equivalent of enum error_code
    int sem_res = semantic_analysis(ast);
    if (sem_res != 0)
    {
        error_code_t error = (error_code_t)sem_res;
        if (error == INTERNAL_ERROR) // not reported direcly by semantics
            error_report(error, "Allocation failed during semantic analysis");
        return (error_code_t)sem_res;
    }

    // code gen only returns false if alloc fail
    bool gen_res = generate_code(ast, stdout);
    if (!gen_res)
    {
        error_code_t error = INTERNAL_ERROR;
        error_report(error, "Allocation failed during code generation");
        return error;
    }

    ast_node_free(ast);

    return 0;
}