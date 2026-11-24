/**
 * @file main.c
 * @author Antonín Hrnčíř [xhrncia00]
 * @brief Main definition for the IFJ26 project
 * @date 2026-10-08
 *
 * @todo EVERYTHING
 */

#include "code_generator.h"
#include "semantic_analysis.h"
#include "syntactic_analysis.h"
#include <stdlib.h>

/** TODO */
int main(int argc, const char **argv)
{
    // TODO if even   needed
    (void)argc;
    (void)argv;
    node_AST_t *ast = Analysis(stdin);
    int sem_res     = semantic_analysis(ast);
    if (sem_res != 0)
        return (error_code_t)sem_res;
    bool gen_res = generate_code(ast, stdout);
    if (!gen_res)
    {
        fprintf(stderr, "Code gen didn't make it\n");
        return 99;
    }
    return 0;
}