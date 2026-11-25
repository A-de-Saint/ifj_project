/**
 * @file code_generator.h
 * @author Michal Česal [xcesalm00]
 * @author Michal Česal [xcesalm00]
 * @brief Header for the final compiled code generator
 * @date 2026-10-07
 */

#ifndef IFJ26_CODE_GENERATOR_H
#define IFJ26_CODE_GENERATOR_H

#include <stdbool.h>
#include <stdio.h>
#include "ast.h"

/**
 * @brief Generates the IFJcode26 code from it's abstract syntax tree
 * 
 * @param program root of the AST, after semantic analysis
 * @param out stream/file the generated code is written to
 * @return true if the code was generated
 * @return false on a missing @main function, invalid tree or allocation failure
 */
bool generate_code(node_AST_t *program, FILE *out);

#endif
