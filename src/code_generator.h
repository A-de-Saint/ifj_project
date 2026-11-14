/**
 * @file code_generator.h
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
 * @brief 
 * 
 * @param program 
 * @param out 
 * @return true 
 * @return false 
 */
bool generate_code(node_AST_t *program, FILE *out);

// TODO add more functions here probably

#endif
