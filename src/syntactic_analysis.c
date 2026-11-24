/**
 * @file syntactic_analysis.c
 * @author Jindrich Sedlacek
 * @brief File with definitions of functions for syntactic analysis
 * @date 2026-10-07
 */

#include "syntactic_analysis.h"
#include "expression.h"
#include "util.h"

// PARAMS seem OK
#define PARAMS(out_param_list)                         \
    do                                                 \
    {                                                  \
        NoSemicolon(report, Token);                    \
        if (Token->type != TT_IDENTIFIER)              \
        {                                              \
            if (Token->type != TT_BRACKET_CLOSE)       \
            {                                          \
                syntax_error("missing \")\"");         \
                DIE(SYNTAX_ERROR);                     \
            }                                          \
            out_param_list = NULL;                     \
            NoSemicolon(report, Token);                \
        }                                              \
        else                                           \
        {                                              \
            out_param_list = Parameter(report, Token); \
            NoSemicolon(report, Token);                \
        }                                              \
    }                                                  \
    while (0)

/// This is wrong as well Where is my bracket when no expression appears. FIXED
#define ARGUMENTS(out_arg_list)                                                                           \
    do                                                                                                    \
    {                                                                                                     \
        NoSemicolon(report, Token);                                                                       \
        if ((Token->type == TT_KEYWORD && Token->value.keyword == K_IF) || is_standard_expression(Token)) \
        {                                                                                                 \
            out_arg_list = argument(report, Token);                                                       \
        }                                                                                                 \
        else                                                                                              \
        {                                                                                                 \
            if (Token->type != TT_BRACKET_CLOSE)                                                          \
            {                                                                                             \
                syntax_error("Missing \")\"");                                                            \
                DIE(SYNTAX_ERROR);                                                                        \
            }                                                                                             \
            out_arg_list = NULL;                                                                          \
        }                                                                                                 \
    }                                                                                                     \
    while (0)

/*
AI (LLM) usage:
    * prompt: [this file inserted] "
Ahoj, Predelej funkce v tomto kodu tak aby vsechny měly deklaraci navrchu, A nad nimi i ty doxygen komentare. Neplati
pro funkci analyze, ta ma definici v headeru Definice funkce nech jak jsou. Nesahej na nic jineho nez deklarace tech
funkci. " [Google Gemini Argon Nejvyšší]
*/

/**
 * @brief Datatype or identif are accepted ,identif due to algebdt.
 * @param Token A variable to store current token
 * @return true if matches any datatype keyword or is identifier, else false
 */
bool Is_Data_Type(token_t *Token);

/**
 * @brief PSA table insides
 * @param Token A variable to store current token
 * @return true if matches
 */
bool is_PSA_no_identif(token_t *Token);

/**
 * @brief What can be inside of body on line
 * @param Token A variable to store current token
 * @return true if matches
 */
bool is_body_on_line(token_t *Token);

/**
 * @brief TOKENS inside expression.
 * @param Token A variable to store current token
 * @return true if matches
 */
bool is_standard_expression(token_t *Token);

/**
 * @brief Loop of possible sequences before main function definition
 * @attention never call get_token after this function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @param program_node root of the program All top level constructs are in the list that he is holding
 */
void Phase_1(scan_report_t *report, token_t *Token, node_AST_t *program_node);

/**
 * @brief Multiplication of Types declaration
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *case_class(scan_report_t *report, token_t *Token);

/**
 * @brief Unified Type declaration
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *Type(scan_report_t *report, token_t *Token);

/**
 * @brief Extensions declaration
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *Extension(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension with indents
 * @attention Expects new Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *Extension_Multiple_NL(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension all on the same line With semicolons
 * @attention Doesnt expect Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *extension_multiple_one_line_SEMI(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension without indents
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @attention Is expecting new Token
 */
node_AST_t *Extension_One_Line(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension without indents
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @pre DEF Token
 * @attention Is not expecting new Token
 */
node_AST_t *Extension_One_Line_no_DEF(scan_report_t *report, token_t *Token);

/**
 * @brief Represents declaration of a function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *Fun_Decl(scan_report_t *report, token_t *Token);

/**
 * @brief Parameters of normal function continuation 1
 * @attention Gets its own first token. Is providing read token after its end
 * @attention Consumes the last bracket after last parameter.
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *Parameter(scan_report_t *report, token_t *Token);

/**
 * @brief Type handling for extensions of ifj. ALGEBDT
 * @attention Gets its own Token
 * @attention After Of_Type dont ask for token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
semantic_datatype_t *Of_Type(scan_report_t *report, token_t *Token);

/**
 * @attention Before calling we have to know we have datatype token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @param sem_type item in which all other datatypes are stored. |int |sring
 */
void Data_Type(scan_report_t *report, token_t *Token, semantic_datatype_t *sem_type);

/**
 * @brief Function representing possible insides of Every Function or of every IF FOR WHILE ... etc.
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *body(scan_report_t *report, token_t *Token);

/**
 * @brief Function representing Body of function with indentation
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *body_normal(scan_report_t *report, token_t *Token);

/**
 * @brief Function representing possible insides of Every Function or of every IF FOR WHILE ... etc.
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *body_on_line(scan_report_t *report, token_t *Token);

/**
 * @brief Value is assign into variable
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *expression(scan_report_t *report, token_t *Token);

/**
 * @brief If that can be used in expression. Must have a else branch
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *if_forced_else(scan_report_t *report, token_t *Token);

/**
 * @brief Body to solve dangling else issue in if_forced_else
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *body_forced(scan_report_t *report, token_t *Token);

/**
 * @brief Dot function and function calls in Expressions
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @param name of variable that is going to have the dotfunctions added
 * @param node to become a target of member acces
 */
node_AST_t *identif_tail(scan_report_t *report, token_t *Token, dynamic_buffer_t name, node_AST_t *node);

/**
 * @brief Parameters inside of a call of a function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *argument(scan_report_t *report, token_t *Token);

/**
 * @brief function for looping inside of match for infinite amount of cases.
 * @attention expects Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *case_loop(scan_report_t *report, token_t *Token);

/**
 * @brief Insides of for
 * @attention Expects a token, Body(rep, TOk) is required after this function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *for_function(scan_report_t *report, token_t *Token);

/**
 * @brief WHILE
 * @attention Body(rep, TOk) is required after this function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *while_function(scan_report_t *report, token_t *Token);

/**
 * @brief Interpolated string from extension INTERPOLATEDS
 * @attention expects a Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *IPS_string(scan_report_t *report, token_t *Token);

/**
 * @brief Belongs to match case and case class datatype
 * @attention Consumes the ending bracket, expects Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *guts(scan_report_t *report, token_t *Token);

/**
 * @brief Dot function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @param base_node Node to be nested deeper into the Tree depending on how many dot functions will appear
 */
node_AST_t *dot_func_call_part(scan_report_t *report, token_t *Token, node_AST_t *base_node);

/**
 * @brief Function to avoid repetition in atom
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
node_AST_t *atom2(scan_report_t *report, token_t *Token);

/**
 * @brief how many brackets deep i am nested
 */
int how_deep_in_brackets = 0;

bool have_seen_main = false;
/// CHECK ME
bool in_on_line_function = false;

/// @brief if i am in the for header
bool for_expression = false;

bool hanging_token = false;
bool in_brackets   = false;
bool forced_body   = false;

/// @brief To check that do in for is on the same level as for is.
bool indent_after_for_appeared = false;
/// @brief fixes an issue when newline was consumed by previous Token dedent, and body of a function wouldnt know it was
/// there.
bool just_dedented = false;

/// definitions
//-------------------------------------------------------------------------------------------------------//

void DIE(error_code_t A)
{
    scanner_end();
    exit(A);
}
// FREE insides of TOKEN before asking for next WHO is supposed to do it?

void NoSemicolon(scan_report_t *report, token_t *Token)
{
    if (!hanging_token)
    {
        *(report) = get_token(Token, OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_FORBIDDEN);

        if (just_dedented)
        {
            *(report) |= REPORT_NEWLINE_READ;
            just_dedented = false;
        }
    }
    if (!REPORT_IS_OK(*report))
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_ALLOC_FAIL))
        {
            DIE(INTERNAL_ERROR);
        }
        else if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
            DIE(SYNTAX_ERROR);
        else if (REPORT_CONTAINS_FLAG(*report,REPORT_LEXICAL_ERROR))
            DIE(LEXICAL_ERROR);
        else 
            DIE(SYNTAX_ERROR);
    }

    hanging_token = false;
}
/// Create branhces to track what was the problem and. Then decide what error it was.
void All_Allowed(scan_report_t *report, token_t *Token)
{
    if (!hanging_token)
    {
        *(report) = get_token(Token, OPT_ALL_ALLOWED);
        if (just_dedented)
        {
            *(report) |= REPORT_NEWLINE_READ;
            just_dedented = false;
        }
    }

    if (!REPORT_IS_OK(*report))
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_ALLOC_FAIL))
        {
            DIE(INTERNAL_ERROR);
        }
        else if (REPORT_CONTAINS_FLAG(*report,REPORT_LEXICAL_ERROR))
            DIE(LEXICAL_ERROR);
        else 
            DIE(SYNTAX_ERROR);
    }
    
    hanging_token = false;
}

void Nothing_Allowed(scan_report_t *report, token_t *Token)
{
    if (!hanging_token)
    {
        *(report) = get_token(Token, OPT_NEWLINE_FORBIDDEN | OPT_SEMICOLON_FORBIDDEN);
        if (just_dedented)
        {
            *(report) |= REPORT_NEWLINE_READ;
            just_dedented = false;
        }
    }
    if (!REPORT_IS_OK(*report))
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_ALLOC_FAIL))
        {
            DIE(INTERNAL_ERROR);
        }
        else if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
        {
            DIE(SYNTAX_ERROR);
        }
        else if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            DIE(SYNTAX_ERROR);
        }
        else if (REPORT_CONTAINS_FLAG(*report,REPORT_LEXICAL_ERROR))
            DIE(LEXICAL_ERROR);
        else 
            DIE(SYNTAX_ERROR);
    }
    
    if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
    {
        DIE(SYNTAX_ERROR);
    }
    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
    {
        DIE(SYNTAX_ERROR);
    }
    hanging_token = false;
}

bool Is_Data_Type(token_t *Token)
{
    if ((Token->type == TT_KEYWORD &&
         (Token->value.keyword == K_INT || Token->value.keyword == K_BOOLEAN || Token->value.keyword == K_DOUBLE ||
          Token->value.keyword == K_STRING || Token->value.keyword == K_UNIT)) ||
        (Token->type == TT_IDENTIFIER))
        return true;
    else
        return false;
}

bool is_PSA_no_identif(token_t *Token)
{
    if (Token->type == TT_BRACKET_OPEN || Token->type == TT_IPS_START || Token->type == TT_LITERAL ||
        (Token->type == TT_OPERATOR && (Token->value.op == OP_PLUS || Token->value.op == OP_MINUS)) ||
        (Token->type == TT_BOOL_OPERATOR && Token->value.bool_op == BOP_NOT))
        return true;
    else
        return false;
}

bool is_standard_expression(token_t *Token)
{
    if (is_PSA_no_identif(Token) || Token->type == TT_IDENTIFIER)
        return true;
    else
        return false;
}

bool is_body_on_line(token_t *Token)
{
    return (Token->type == TT_IDENTIFIER ||
            ((Token->type == TT_KEYWORD) &&
             (Token->value.keyword == K_VAL || Token->value.keyword == K_VAR || Token->value.keyword == K_RETURN)) ||
            (Token->type == TT_KEYWORD && Token->value.keyword == K_FOR) ||
            (Token->type == TT_KEYWORD && Token->value.keyword == K_WHILE) ||
            (Token->type == TT_KEYWORD && Token->value.keyword == K_IF) || is_PSA_no_identif(Token));
}

void Phase_1(scan_report_t *report, token_t *Token, node_AST_t *program_node)
{
    All_Allowed(report, Token);
    /// Phase2
    if (have_seen_main && Token->type == TT_AT_MAIN)
    {
        error_report(SEMANTIC_ERROR_INVALID_REDEFINITION, "Too many \"@main\" \n");
        DIE(SEMANTIC_ERROR_INVALID_REDEFINITION);
    }
    if (Token->type == TT_EOF)
        return;

    if (Token->value.keyword == K_DEF && Token->type == TT_KEYWORD)
        ast_append_node(&program_node->as.program.first_decl, Fun_Decl(report, Token));
    else if (Token->value.keyword == K_EXTENSION && Token->type == TT_KEYWORD)
        ast_append_node(&program_node->as.program.first_decl, Extension(report, Token));
    else if (Token->value.keyword == K_TYPE && Token->type == TT_KEYWORD)
        ast_append_node(&program_node->as.program.first_decl, Type(report, Token));
    /// This should hopefully break me out of recursion
    else if (Token->type == TT_AT_MAIN)
        return;
    else if (Token->value.keyword == K_CASE && Token->type == TT_KEYWORD)
    {
        ast_append_node(&program_node->as.program.first_decl, case_class(report, Token));
    }
    else
    {
        syntax_error("Not allowed token sequence");
        DIE(SYNTAX_ERROR);
    }

    Phase_1(report, Token, program_node);
}

node_AST_t *case_class(scan_report_t *report, token_t *Token)
{

    NoSemicolon(report, Token);
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_CLASS))
    {
        syntax_error("Missing \"class\"");
        DIE(SYNTAX_ERROR);
    }

    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("An identifier expected after \"class\"");
        DIE(SYNTAX_ERROR);
    }
    node_AST_t *friend         = ast_node_create(AST_CASE_CLASS);
    friend->as.case_class.name = string_pointer_provider(Token);

    // CHeck ME
    Nothing_Allowed(report, Token);
    if (Token->type != TT_BRACKET_OPEN)
    {
        syntax_error("Missing \"(\"");
        DIE(SYNTAX_ERROR);
    }

    PARAMS(friend->as.case_class.first_field);
    hanging_token = true;
    return friend;
}

node_AST_t *Type(scan_report_t *report, token_t *Token)
{
    semantic_datatype_t *au = ast_type_create();

    node_AST_t *nnodek = ast_node_create(AST_TYPE_ALIAS);

    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("An identifier was expected");
        DIE(SYNTAX_ERROR);
    }
    nnodek->as.type_alias.alias_name = string_pointer_provider(Token);

    NoSemicolon(report, Token);
    if (Token->type != TT_ASSIGNMENT)
    {
        syntax_error("A \"=\" must follow");
        DIE(SYNTAX_ERROR);
    }

    NoSemicolon(report, Token);
    if (Is_Data_Type(Token))
    {
        Data_Type(report, Token, au);
        // because data type without unification can occur and token is not
        hanging_token = true;
    }
    else
    {
        syntax_error("name of Data type must follow");
        DIE(SYNTAX_ERROR);
    }
    nnodek->as.type_alias.target_type = au;
    return nnodek;
}

node_AST_t *Extension(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type != TT_BRACKET_OPEN)
    {
        syntax_error("A \"(\"should follow ");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("An identifier should follow");
        DIE(SYNTAX_ERROR);
    }

    node_AST_t *ext_node             = ast_node_create(AST_EXTENSION);
    ext_node->as.extension.recv_name = string_pointer_provider(Token);
    /// OF TYPE
    NoSemicolon(report, Token);
    if (Token->type != TT_COLON)
    {
        syntax_error("A \":\" was expected");
        DIE(SYNTAX_ERROR);
    }
    else
        ext_node->as.extension.recv_type = Of_Type(report, Token);

    if (Token->type != TT_BRACKET_CLOSE)
    {
        syntax_error("A \")\" should follow");
        DIE(SYNTAX_ERROR);
    }

    /// Body of extension
    // CHECK ME
    NoSemicolon(report, Token);
    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
    {
        if (Token->type != TT_INDENT)
        {
            syntax_error("Missing indentation");
            DIE(SYNTAX_ERROR);
        }
        else
        {
            /// EXTENSION_BODY - indent
            NoSemicolon(report, Token);
            ext_node->as.extension.first_method = Extension_Multiple_NL(report, Token);
        }
    }
    else
    {
        /// Not def token
        if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_DEF))
        {
            syntax_error("Expected def keyword");
            DIE(SYNTAX_ERROR);
        }
        ext_node->as.extension.first_method = extension_multiple_one_line_SEMI(report, Token);
    }
    return ext_node;
}

node_AST_t *Extension_Multiple_NL(scan_report_t *report, token_t *Token)
{
    node_AST_t *first_extension_def;
    first_extension_def = Extension_One_Line(report, Token);

    All_Allowed(report, Token);

    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) && !(Token->type == TT_DEDENT))
    {
        first_extension_def->next = Extension_Multiple_NL(report, Token);
        return first_extension_def;
    }
    else if (Token->type == TT_DEDENT)
        return first_extension_def;
    else
    {
        syntax_error("Expected an end of indentation");
        DIE(SYNTAX_ERROR);
    }
    return first_extension_def;
}

node_AST_t *extension_multiple_one_line_SEMI(scan_report_t *report, token_t *Token)
{
    node_AST_t *first_extension_def;

    first_extension_def = Extension_One_Line_no_DEF(report, Token);

    All_Allowed(report, Token);

    if (Token->type == TT_KEYWORD && Token->value.keyword == K_DEF &&
        !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) && REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
    {
        first_extension_def->next = extension_multiple_one_line_SEMI(report, Token);
    }
    hanging_token = true;
    return first_extension_def;
}

node_AST_t *Extension_One_Line(scan_report_t *report, token_t *Token)
{
    /// Not def token
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_DEF))
    {
        syntax_error("Not allowed token sequence");
        DIE(SYNTAX_ERROR);
    }

    return Extension_One_Line_no_DEF(report, Token);
}

node_AST_t *Extension_One_Line_no_DEF(scan_report_t *report, token_t *Token)
{
    node_AST_t *Method = ast_node_create(AST_FUN_DECL);
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("Missing an identifier of a function");
        DIE(SYNTAX_ERROR);
    }
    Method->as.fun_decl.name = string_pointer_provider(Token);

    /// No semicolon or nothing allowed??
    NoSemicolon(report, Token);
    if (Token->type == TT_BRACKET_OPEN)
    {
        // FUN_Brackets
        Method->as.fun_decl.has_param_parens = true;

        PARAMS(Method->as.fun_decl.first_param);
    }
    else
        Method->as.fun_decl.has_param_parens = false;

    Method->as.fun_decl.ret_type = NULL;
    if (Token->type == TT_COLON)
    {
        /// OF TYPE
        Method->as.fun_decl.ret_type = Of_Type(report, Token);
    }

    if (Token->type != TT_ASSIGNMENT)
    {
        ast_node_free(Method);
        syntax_error("An \"=\" was expected");
        DIE(SYNTAX_ERROR);
    }
    Method->as.fun_decl.body    = body(report, Token);
    Method->as.fun_decl.is_main = false;
    return Method;
}

node_AST_t *Fun_Decl(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("Missing an identifier of a function");
        DIE(SYNTAX_ERROR);
    }
    dynamic_buffer_t name = string_pointer_provider(Token);
    Nothing_Allowed(report, Token);
    if (Token->type != TT_BRACKET_OPEN)
    {
        syntax_error("List of parameters required for a function");
        DIE(SYNTAX_ERROR);
    }

    node_AST_t *function = ast_node_create(AST_FUN_DECL);

    function->as.fun_decl.has_param_parens = true;
    // Makro rovnou zapíše seznam parametrů do uzlu funkce
    PARAMS(function->as.fun_decl.first_param);

    semantic_datatype_t *muj;
    /// OF TYPE
    /// Of type is not forced to exist here
    if (Token->type != TT_COLON)
    {
        muj = NULL;
    }
    else
        muj = Of_Type(report, Token);

    if (Token->type != TT_ASSIGNMENT)
    {
        ast_node_free(function);
        syntax_error("A \"=\" must follow");
        DIE(SYNTAX_ERROR);
    }

    function->as.fun_decl.is_main  = false;
    function->as.fun_decl.name     = name;
    function->as.fun_decl.ret_type = muj;
    function->as.fun_decl.body     = body(report, Token);

    return function;
}

node_AST_t *Parameter(scan_report_t *report, token_t *Token)
{

    node_AST_t *param_node    = ast_node_create(AST_PARAM);
    param_node->as.param.name = string_pointer_provider(Token);

    /// OF Type
    NoSemicolon(report, Token);
    if (Token->type != TT_COLON)
    {
        syntax_error("A \":\" was expected");
        DIE(SYNTAX_ERROR);
    }
    else
        param_node->as.param.data_type = Of_Type(report, Token);

    /// PARAM_NEXT
    if (Token->type == TT_COMMA)
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            syntax_error("After a parameter comma can follow only on the same row");
            DIE(SYNTAX_ERROR);
        }

        // dalsi token
        NoSemicolon(report, Token);
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            if (Token->type == TT_BRACKET_CLOSE)
                return param_node;
            else if (Token->type == TT_IDENTIFIER)
            {
                param_node->next = Parameter(report, Token);
            }
            else
            {
                syntax_error("Not allowed token sequence");
                DIE(SYNTAX_ERROR);
            }
        }
        else
        {
            if (Token->type == TT_BRACKET_CLOSE)
            {
                syntax_error("After trailing comma closing bracket must follow on a new_line");
                DIE(SYNTAX_ERROR);
            }
            else if (Token->type == TT_IDENTIFIER)
                param_node->next = Parameter(report, Token);
            else
            {
                syntax_error("Not allowed token sequence");
                DIE(SYNTAX_ERROR);
            }
        }
    }
    else if (Token->type == TT_BRACKET_CLOSE)
    {
        return param_node;
    }
    else
    {
        syntax_error("Not allowed token sequence");
        DIE(SYNTAX_ERROR);
    }
    // useless
    return param_node;
}

node_AST_t *argument(scan_report_t *report, token_t *Token)
{
    hanging_token        = true;
    node_AST_t *arg_node = expression(report, Token);

    NoSemicolon(report, Token);
    /// ARGUMENT LOOP
    if (Token->type == TT_COMMA)
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            syntax_error("After a parameter comma can follow only on the same row");
            DIE(SYNTAX_ERROR);
        }

        // dalsi token
        NoSemicolon(report, Token);
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            if (Token->type == TT_BRACKET_CLOSE)
                return arg_node;
            else if ((Token->type == TT_KEYWORD && Token->value.keyword == K_IF) || is_standard_expression(Token))
            {
                arg_node->next = argument(report, Token);
            }
            else
            {
                syntax_error("Not allowed token sequence");
                DIE(SYNTAX_ERROR);
            }
        }
        else
        {
            if (Token->type == TT_BRACKET_CLOSE)
            {
                syntax_error("After trailing comma closing bracket must follow on a new_line");
                DIE(SYNTAX_ERROR);
            }
            else if ((Token->type == TT_KEYWORD && Token->value.keyword == K_IF) || is_standard_expression(Token))
                arg_node->next = argument(report, Token);
            else
            {
                syntax_error("Not allowed token sequence");
                DIE(SYNTAX_ERROR);
            }
        }
    }
    else if (Token->type == TT_BRACKET_CLOSE)
    {
        return arg_node;
    }
    else
    {
        syntax_error("Not allowed token sequence");
        DIE(SYNTAX_ERROR);
    }
    return arg_node;
}

semantic_datatype_t *Of_Type(scan_report_t *report, token_t *Token)
{
    semantic_datatype_t *au = ast_type_create();

    NoSemicolon(report, Token);
    if (Is_Data_Type(Token))
    {
        Data_Type(report, Token, au);
        if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
        {
            syntax_error("unallowed semicolon");
            DIE(SYNTAX_ERROR);
        }
    }
    else
    {
        syntax_error("Data type should have followed Double Int ... etc");
        DIE(SYNTAX_ERROR);
    }
    return au;
}

void Data_Type(scan_report_t *report, token_t *Token, semantic_datatype_t *sem_type)
{
    if (Token->type == TT_KEYWORD)
        switch (Token->value.keyword)
        {
        case K_BOOLEAN:
            ast_type_add_base_type(sem_type, DT_BOOL);
            break;
        case K_DOUBLE:
            ast_type_add_base_type(sem_type, DT_DOUBLE);
            break;
        case K_INT:
            ast_type_add_base_type(sem_type, DT_INT);
            break;
        case K_STRING:
            ast_type_add_base_type(sem_type, DT_STRING);
            break;
        case K_UNIT:
            ast_type_add_base_type(sem_type, DT_UNIT);
            break;
        default:
            break;
        }
    else
    {
        char *name = Token->value.identifier.data;
        ast_type_add_class_id(sem_type, name);
    }

    All_Allowed(report, Token);
    if (Token->type == TT_UNION_BAR)
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
        {
            syntax_error("Unallowed semicolon");
            DIE(SYNTAX_ERROR);
        }
        // recursion forced
        NoSemicolon(report, Token);
        if (Is_Data_Type(Token))
            Data_Type(report, Token, sem_type);
        else
        {
            syntax_error("After Union bar a Data type must follow");
            DIE(SYNTAX_ERROR);
        }
    }
    else
    {
        return;
    }
}

node_AST_t *body(scan_report_t *report, token_t *Token)
{
    node_AST_t *buddy = ast_node_create(AST_BLOCK);

    NoSemicolon(report, Token);
    if (Token->type == TT_INDENT)
        buddy->as.block.first_stmt = body_normal(report, Token);
    /// newline now is a problem
    else if (is_body_on_line(Token) && !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
    {
        buddy->as.block.first_stmt = body_on_line(report, Token);
    }
    else
    {
        syntax_error("Unsupported token sequence");
        DIE(SYNTAX_ERROR);
    }
    return buddy;
}

node_AST_t *body_normal(scan_report_t *report, token_t *Token)
{
    bool prev_forced = forced_body;
    forced_body      = false;

    // 1. Založíme si prázdný ukazatel, do kterého budeme skládat příkazy
    node_AST_t *first = NULL;

    //   a:   =
    //   INDENT  g
    Nothing_Allowed(report, Token);
    /// When not dedent then must be Token, and newline or semicolon betweeen two lines of body
    /// Except for first line of body normal
    do
    {
        // 2. Načteme příkaz z daného řádku
        node_AST_t *statement = body_on_line(report, Token);

        // 3. Připojíme ho na konec našeho seznamu příkazů v bloku
        ast_append_node(&first, statement);

        All_Allowed(report, Token);
    }
    while (is_body_on_line(Token) && (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) ||
                                      REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ)));

    /// dedent
    if (Token->type != TT_DEDENT)
    {
        syntax_error("Expected an end of indentation");
        DIE(SYNTAX_ERROR);
    }

    just_dedented = true;
    /// Fixes dangling else which now isnt a problem, so no need to forced body
    forced_body = prev_forced;
    return first;
}

node_AST_t *body_forced(scan_report_t *report, token_t *Token)
{
    node_AST_t *block = ast_node_create(AST_BLOCK);

    NoSemicolon(report, Token);
    if (Token->type == TT_INDENT)
        /// SHOULDN IT BE BODY NORMAL ?  .NOPE Dangling else is only problem for one line stuff
        block->as.block.first_stmt = body_normal(report, Token);
    /// fobidden newline
    else if (is_body_on_line(Token) && !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
    {
        forced_body                = true;
        block->as.block.first_stmt = body_on_line(report, Token);
        /// the bool just turned false
        forced_body = false;
    }
    else
    {
        syntax_error("Unsupported token sequence or an unallowed newline was read");
        DIE(SYNTAX_ERROR);
    }
    return block;
}

node_AST_t *body_on_line(scan_report_t *report, token_t *Token)
{
    node_AST_t *can_be_anything;
    if (Token->type == TT_IDENTIFIER)
    {
        /// IDENTIF STUFF
        dynamic_buffer_t name = string_pointer_provider(Token);
        All_Allowed(report, Token);

        if (Token->type == TT_ASSIGNMENT)
        {
            if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) ||
                REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
            {
                syntax_error("newline or semicolon appeared in front of \"=\"");
                DIE(SYNTAX_ERROR);
            }
            can_be_anything                        = ast_node_create(AST_ASSIGN);
            can_be_anything->as.assign.target_name = name;

            can_be_anything->as.assign.expr = expression(report, Token);
        }
        else
        {
            hanging_token = true;

            node_AST_t *helper;

            helper = identif_tail(report, Token, name, NULL);
            /// IDENTIF EXPR REST

            can_be_anything = PSA_rest_first_is_operand(report, Token, helper);
            /// MATCH OPT
            MATCH_OPT(can_be_anything);
        }
    }
    else if (((Token->type == TT_KEYWORD) && (Token->value.keyword == K_VAL || Token->value.keyword == K_VAR)))
    {
        can_be_anything = ast_node_create(AST_VAR_DECL);
        if (Token->value.keyword == K_VAR)
            can_be_anything->as.var_decl.kind = VAR_KIND_VAR;
        else
            can_be_anything->as.var_decl.kind = VAR_KIND_VAL;

        NoSemicolon(report, Token);
        /// VAR DECL
        if (Token->type != TT_IDENTIFIER)
        {
            syntax_error("an identifier required");
            DIE(SYNTAX_ERROR);
        }

        can_be_anything->as.var_decl.name = string_pointer_provider(Token);

        /// OF TYPE
        NoSemicolon(report, Token);
        if (Token->type != TT_COLON)
        {
            can_be_anything->as.var_decl.declared_type = NULL;
        }
        else
            can_be_anything->as.var_decl.declared_type = Of_Type(report, Token);

        /// VAR ASSIGN
        if (Token->type != TT_ASSIGNMENT)
        {
            syntax_error("Missing \"=\"");
            DIE(SYNTAX_ERROR);
        }
        can_be_anything->as.var_decl.init_expr = expression(report, Token);
    }
    else if ((Token->type == TT_KEYWORD && Token->value.keyword == K_FOR))
    {
        /// FOR
        // CAN I ALLOW SEMICOLON HERE? CHECK ME
        NoSemicolon(report, Token);
        if (Token->type == TT_INDENT)
        {
            indent_after_for_appeared = true;
            /// FOR FREE
            // need to read new token after consumption
            Nothing_Allowed(report, Token);
            can_be_anything           = for_function(report, Token);
            indent_after_for_appeared = false;
        }
        else if (!REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            /// FOR ON LINE
            in_on_line_function = true;
            can_be_anything     = for_function(report, Token);
        }
        else
        {
            syntax_error("Without indentation newline is forbiden, here");
            DIE(SYNTAX_ERROR);
        }
        /// FORCED BODY
        if (forced_body)
        {
            can_be_anything->as.for_stmt.body = body_forced(report, Token);
        }
        else
            can_be_anything->as.for_stmt.body = body(report, Token);
    }
    else if ((Token->type == TT_KEYWORD && Token->value.keyword == K_WHILE))
    {
        /// WHILE
        can_be_anything = while_function(report, Token);
        /// FORCED BODY
        if (forced_body)
        {
            can_be_anything->as.while_stmt.body = body_forced(report, Token);
        }
        else
            can_be_anything->as.while_stmt.body = body(report, Token);
    }
    else if (Token->type == TT_KEYWORD && Token->value.keyword == K_IF)
    {
        if (forced_body)
        {
            can_be_anything = if_forced_else(report, Token);
        }
        else
        {
            /// IF
            can_be_anything                  = ast_node_create(AST_IF);
            can_be_anything->as.if_stmt.cond = expression(report, Token);
            NoSemicolon(report, Token);
            if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_THEN))
            {
                syntax_error("missing \"then\"");
                DIE(SYNTAX_ERROR);
            }
            can_be_anything->as.if_stmt.then_body = body_forced(report, Token);
            can_be_anything->as.if_stmt.else_body = NULL;
            /// ELSE
            // Sensing a problem incoming
            All_Allowed(report, Token);
            if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_ELSE))
            {
                hanging_token = true;
                return can_be_anything;
            }
            /// ERRORR
            if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) &&
                REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
            {
                syntax_error("After body, of one_line_if_forced_else, semicolon and newline occured");
                DIE(SYNTAX_ERROR);
            }

            can_be_anything->as.if_stmt.else_body = body(report, Token);
        }
    }
    else if (is_PSA_no_identif(Token))
    {

        hanging_token = true;
        // CHECK Me
        can_be_anything = PSA_no_identif(report, Token);

        /// CHECK WHETHER I BELONG HERE
        MATCH_OPT(can_be_anything);
    }
    else if (Token->type == TT_KEYWORD && Token->value.keyword == K_RETURN)
    {
        can_be_anything                        = ast_node_create(AST_RETURN);
        can_be_anything->as._return.expression = NULL;
        All_Allowed(report, Token);
        if (is_standard_expression(Token) && !(REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) ||
                                               REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ)))
        {
            hanging_token                          = true;
            can_be_anything->as._return.expression = expression(report, Token);
        }
        else
            hanging_token = true;
    }
    // FIX ME? I might happe to be empty, so i should have an else branch to report error?

    return can_be_anything;
}

node_AST_t *for_function(scan_report_t *report, token_t *Token)
{
    node_AST_t *fr = ast_node_create(AST_FOR);
    /// FROM
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("an identifier required");
        DIE(SYNTAX_ERROR);
    }
    fr->as.for_stmt.iter_name = string_pointer_provider(Token);

    NoSemicolon(report, Token);

    /// TT FOR ARROW
    if (!(Token->type == TT_BOOL_OPERATOR && Token->value.bool_op == BOP_LT))
    {
        syntax_error("\"->\" is required after identifier in for header ");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(report, Token);

    if (!(Token->type == TT_OPERATOR && Token->value.op == OP_MINUS))
    {
        syntax_error("\"->\" is required after identifier in for header ");
        DIE(SYNTAX_ERROR);
    }

    for_expression             = true;
    fr->as.for_stmt.start_expr = expression(report, Token);
    /// Ignoring trailing operator AND I CHOSE to do so.
    /// WONT be fixed never.
    // (THIS MF NEEDS INDENT!) and other stuff, FIX ME perhaps

    for_expression = false;
    NoSemicolon(report, Token);
    /// FIX ME I am not token I am an identifier and that might fuck me up
    if (Token->type == TT_IDENTIFIER && dynamic_buffer_strcmp(&Token->value.identifier, "to") == 0)
    {
        for_expression             = true;
        fr->as.for_stmt.range_kind = FOR_RANGE_TO;
        fr->as.for_stmt.end_expr   = expression(report, Token);
        for_expression             = false;
        NoSemicolon(report, Token);
        fr->as.for_stmt.step_expr = NULL;
        // FIX ME am an identifier
        // NEED some expression magic  ATOM and expression when identifier is not expected
        if (Token->type == TT_IDENTIFIER && dynamic_buffer_strcmp(&Token->value.identifier, "by") == 0)
        {
            /// BY part
            fr->as.for_stmt.step_expr = expression(report, Token);
            NoSemicolon(report, Token);
        }
    }
    // else if (Token->type == TT_FOR_UNTIL)   CHECK ME
    else if (Token->type == TT_IDENTIFIER && dynamic_buffer_strcmp(&Token->value.identifier, "until") == 0)
    {
        fr->as.for_stmt.range_kind = FOR_RANGE_UNTIL;

        fr->as.for_stmt.end_expr = expression(report, Token);
        NoSemicolon(report, Token);
    }
    else
    {
        syntax_error("Unallowed token sequence");
        DIE(SYNTAX_ERROR);
    }

    if (Token->type == TT_DEDENT && !in_on_line_function && indent_after_for_appeared)
    {
        // DO
        NoSemicolon(report, Token);
        if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_DO))
        {
            syntax_error("missing \"do\"");
            DIE(SYNTAX_ERROR);
        }
    }
    else if (Token->type == TT_KEYWORD && Token->value.keyword == K_IF)
    {
        /// Handles problem of if on newline being counted as new command
        /// GUARDS
        if (in_on_line_function && REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            syntax_error("Before guard-if can not be newline, or missing \"do\"");
            DIE(SYNTAX_ERROR);
        }
        else if (in_on_line_function)
        {
            node_AST_t *guard = NULL;
            /// GUARD1 No newline allowed
            while (Token->type == TT_KEYWORD && Token->value.keyword == K_IF &&
                   !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
            {
                node_AST_t *tmp = expression(report, Token);

                // 3. Připojíme ho na konec našeho seznamu příkazů v bloku
                ast_append_node(&guard, tmp);
                NoSemicolon(report, Token);
            }

            fr->as.for_stmt.first_guard = guard;

            if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_DO))
            {
                syntax_error("missing \"do\"");
                DIE(SYNTAX_ERROR);
            }
            in_on_line_function = false;
        }
        else
        {
            node_AST_t *guard = NULL;

            /// GUARD2
            while (Token->type == TT_KEYWORD && Token->value.keyword == K_IF)
            {
                node_AST_t *tmp = expression(report, Token);

                // APPEND SHOULD BE PUTTING AT even the first member if he is null . CHECK ME LATER
                ast_append_node(&guard, tmp);
                NoSemicolon(report, Token);
            }

            fr->as.for_stmt.first_guard = guard;

            if (Token->type != TT_DEDENT)
            {
                syntax_error("an end of indentation was expected");
                DIE(SYNTAX_ERROR);
            }

            NoSemicolon(report, Token);
            if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_DO))
            {
                syntax_error("missing \"do\"");
                DIE(SYNTAX_ERROR);
            }
        }
    }
    else if (Token->type == TT_KEYWORD && Token->value.keyword == K_DO &&
             (in_on_line_function || !indent_after_for_appeared))
    {
        /// DO
        in_on_line_function = false;
    }
    else
    {
        syntax_error("Dedent missed or an unallowed dedent");
        DIE(SYNTAX_ERROR);
    }
    /// Body is being called by the Function calling for , because they know which body to use.
    /// CHECK THOSE two bool rewrites
    indent_after_for_appeared = false;
    in_on_line_function       = false;
    return fr;
}

node_AST_t *while_function(scan_report_t *report, token_t *Token)
{
    node_AST_t *me = ast_node_create(AST_WHILE);

    me->as.while_stmt.cond = expression(report, Token);
    NoSemicolon(report, Token);
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_DO))
    {
        syntax_error("missing \"do\"");
        DIE(SYNTAX_ERROR);
    }
    return me;
}

// Check me
node_AST_t *identif_tail(scan_report_t *report, token_t *Token, dynamic_buffer_t name, node_AST_t *node)
{
    /// CALL PART EXCL
    All_Allowed(report, Token);
    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) || REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
    {
        /// CHECK ME
        hanging_token = true;
        if (node == NULL)
        {
            // Bylo to jen samotné jméno na konci řádku (např. "mojePromenna\n")
            node_AST_t *ident_node    = ast_node_create(AST_IDENTIFIER);
            ident_node->as.ident.name = name;
            return ident_node;
        }
        else
        {
            // Byla to tečka a jméno na konci řádku (např. "objekt.atribut\n")
            node_AST_t *member_node                   = ast_node_create(AST_MEMBER_ACCESS);
            member_node->as.member_access.target      = node;
            member_node->as.member_access.member_name = name;
            member_node->as.member_access.has_parens  = false; // Nebyly tu závorky ()
            member_node->as.member_access.first_arg   = NULL;
            return member_node;
        }
    }
    else
    {
        node_AST_t *args  = NULL;
        bool parens_found = false;

        if (Token->type == TT_BRACKET_OPEN)
        {
            parens_found = true;
            /// So arguments can be empty
            how_deep_in_brackets++;
            in_brackets = true;

            ARGUMENTS(args);

            // 2. Makro ARGUMENTS skončilo (narazilo na zavírací závorku), opouštíme závorku
            how_deep_in_brackets--;
            if (how_deep_in_brackets == 0)
                in_brackets = false;

            All_Allowed(report, Token);
        }
        node_AST_t *curr = NULL;
        if (node == NULL)
        {
            // Před jménem nebyla tečka
            if (parens_found)
            {
                // Jsou tu závorky -> je to volání normální funkce: funkce(args)
                curr                         = ast_node_create(AST_FUNC_CALL);
                curr->as.func_call.func_name = name;
                curr->as.func_call.first_arg = args;
            }
            else
            {
                // Nejsou tu závorky -> je to jen proměnná uprostřed výrazu: promenna + 5
                curr                = ast_node_create(AST_IDENTIFIER);
                curr->as.ident.name = name;
            }
        }
        else
        {
            // Před jménem BYLA tečka (target něco obsahuje) -> je to přístup k metodě/atributu
            curr                               = ast_node_create(AST_MEMBER_ACCESS);
            curr->as.member_access.target      = node;
            curr->as.member_access.member_name = name;
            curr->as.member_access.has_parens  = parens_found; // Uložíme, jestli tam byly ()
            curr->as.member_access.first_arg   = args;
        }

        hanging_token = true;
        return dot_func_call_part(report, Token, curr);
    }
}

node_AST_t *dot_func_call_part(scan_report_t *report, token_t *Token, node_AST_t *base_node)
{
    All_Allowed(report, Token);
    /// NEWLINE STUFF
    if (Token->type == TT_MEMBER_DOT && !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) &&
        !REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
    {
        Nothing_Allowed(report, Token);
        if (Token->type != TT_IDENTIFIER)
        {
            syntax_error("After \".\" an identifier is required");
            DIE(SYNTAX_ERROR);
        }

        dynamic_buffer_t name = string_pointer_provider(Token);
        return identif_tail(report, Token, name, base_node);
    }
    hanging_token = true;
    return base_node;
}

node_AST_t *match(scan_report_t *report, token_t *Token, node_AST_t *tested_expr)
{
    node_AST_t *ast_m                = ast_node_create(AST_MATCH);
    ast_m->as.match_stmt.tested_expr = tested_expr;

    NoSemicolon(report, Token);
    if (Token->type != TT_INDENT)
    {
        syntax_error("after match keyword an indentation is required");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(report, Token);
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_CASE))
    {
        syntax_error("at least one case is required for match");
        DIE(SYNTAX_ERROR);
    }

    ast_m->as.match_stmt.first_case = case_loop(report, Token);

    NoSemicolon(report, Token);
    if (Token->type != TT_DEDENT)
    {
        syntax_error("after match structure an end of indentation is required");
        DIE(SYNTAX_ERROR);
    }
    just_dedented = true;

    return ast_m;
}

node_AST_t *case_loop(scan_report_t *report, token_t *Token)
{
    node_AST_t *vratak = ast_node_create(AST_CASE_BRANCH);

    NoSemicolon(report, Token);
    if (Token->type == TT_UNDERSCORE)
    {
        vratak->as.case_branch.pat_kind = CASE_PAT_WILDCARD;
        /// CASE END
        NoSemicolon(report, Token);
        if (Token->type != TT_CASE_ARROW)
        {
            syntax_error("To a case somthing must be assigned by \"=>\"");
            DIE(SYNTAX_ERROR);
        }

        vratak->as.case_branch.body_expr = body(report, Token);
    }
    else
    {
        /// CASE NOT END
        if (Token->type == TT_LITERAL)
        {
            vratak->as.case_branch.pat_node = ast_create_literal_node(Token->value.literal);
            Token->value.literal.string_val = NULL;
            vratak->as.case_branch.pat_kind = CASE_PAT_LITERAL;
        }
        else if (Token->type == TT_IDENTIFIER)
        {
            // Uloží jméno proměnné (pro 'case x: Int') NEBO jméno třídy (pro 'case Trida(a, b)')
            vratak->as.case_branch.ident_name = string_pointer_provider(Token);

            /// VAR OF TYPE
            NoSemicolon(report, Token);
            if (Token->type == TT_COLON)
            {
                vratak->as.case_branch.pat_kind = CASE_PAT_TYPED_VAR;

                NoSemicolon(report, Token);
                if (!Is_Data_Type(Token))
                {
                    syntax_error("Datatype expected");
                    DIE(SYNTAX_ERROR);
                }

                semantic_datatype_t *typer = ast_type_create();

                /// ADD The IDentif type
                if (Token->type == TT_KEYWORD)
                {
                    switch (Token->value.keyword)
                    {
                    case K_BOOLEAN:
                        ast_type_add_base_type(typer, DT_BOOL);
                        break;
                    case K_DOUBLE:
                        ast_type_add_base_type(typer, DT_DOUBLE);
                        break;
                    case K_INT:
                        ast_type_add_base_type(typer, DT_INT);
                        break;
                    case K_STRING:
                        ast_type_add_base_type(typer, DT_STRING);
                        break;
                    case K_UNIT:
                        ast_type_add_base_type(typer, DT_UNIT);
                        break;
                    default:
                        break;
                    }
                }
                else if (Token->type == TT_IDENTIFIER)
                {
                    // Pro případ 'case x: MujTyp =>'
                    char *type_name = Token->value.identifier.data;
                    ast_type_add_class_id(typer, type_name);
                }

                vratak->as.case_branch.pat_type = typer;
            }
            else
            {
                /// CUSTOM TYPE (součinový typ 'case Trida(a, b) =>')
                // Jméno 'Trida' už máme v ident_name, v Tokenu teď musí být '('
                vratak->as.case_branch.pat_kind = CASE_PAT_CONSTRUCT;

                if (Token->type != TT_BRACKET_OPEN)
                {
                    syntax_error("Missing \"(\"");
                    DIE(SYNTAX_ERROR);
                }

                // Načteme první token uvnitř závorek: buď ')' nebo první identifikátor
                NoSemicolon(report, Token);
                if (Token->type == TT_BRACKET_CLOSE)
                {
                    vratak->as.case_branch.first_destruct_id = NULL;
                }
                else if (Token->type == TT_IDENTIFIER)
                {
                    node_AST_t *first_id    = ast_node_create(AST_IDENTIFIER);
                    first_id->as.ident.name = string_pointer_provider(Token);

                    NoSemicolon(report, Token);
                    first_id->next = guts(report, Token);

                    vratak->as.case_branch.first_destruct_id = first_id;
                }
                else
                {
                    syntax_error("Missing \")\"");
                    DIE(SYNTAX_ERROR);
                }
            }
        }
        else
        {
            syntax_error("unallowed token sequence");
            DIE(SYNTAX_ERROR);
        }

        // Načte 'if' (pro guard) nebo '=>'
        NoSemicolon(report, Token);

        /// GUARD No newline allowed
        while (Token->type == TT_KEYWORD && Token->value.keyword == K_IF &&
               !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            /// GUARDS
            ast_append_node(&vratak->as.case_branch.first_guard, expression(report, Token));
            NoSemicolon(report, Token);
        }

        /// possible cancelation point CHECK ME
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) && Token->type == TT_KEYWORD &&
            Token->value.keyword == K_IF)
        {
            syntax_error("Wrong newline usage");
            DIE(SYNTAX_ERROR);
        }

        if (Token->type != TT_CASE_ARROW)
        {
            syntax_error("To a case somthing must be assigned by \"=>\"");
            DIE(SYNTAX_ERROR);
        }

        vratak->as.case_branch.body_expr = body(report, Token);

        NoSemicolon(report, Token);
        if (Token->type == TT_DEDENT)
        {
            error_report(SEMANTIC_ERROR_OTHER, "Non-exhaustive match: missing default 'case _' branch\n");
            DIE(SEMANTIC_ERROR_OTHER);
        }
        else if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_CASE) ||
                 !REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            syntax_error("Expected 'case' branch on a new line inside match");
            DIE(SYNTAX_ERROR);
        }
        vratak->next = case_loop(report, Token);
    }

    return vratak;
}

node_AST_t *guts(scan_report_t *report, token_t *Token)
{
    node_AST_t *member;
    if (Token->type == TT_COMMA)
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            syntax_error("After a parameter comma can follow only on the same row");
            DIE(SYNTAX_ERROR);
        }

        // dalsi token
        NoSemicolon(report, Token);
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            if (Token->type == TT_BRACKET_CLOSE)
                return NULL;
            else if (Token->type == TT_IDENTIFIER)
            {
                member                = ast_node_create(AST_IDENTIFIER);
                member->as.ident.name = string_pointer_provider(Token);

                NoSemicolon(report, Token);
                member->next = guts(report, Token);
            }
            else
            {
                syntax_error("missing identifier");
                DIE(SYNTAX_ERROR);
            }
        }
        else
        {

            if (Token->type == TT_IDENTIFIER)
            {
                member                = ast_node_create(AST_IDENTIFIER);
                member->as.ident.name = string_pointer_provider(Token);

                NoSemicolon(report, Token);
                member->next = guts(report, Token);
            }
            else
            {
                syntax_error("After trailing comma closing bracket must follow on a new_line or missing identifier");
                DIE(SYNTAX_ERROR);
            }
        }
    }

    else if (Token->type == TT_BRACKET_CLOSE)
    {
        return NULL;
    }
    else
    {
        syntax_error("Not allowed token sequence");
        DIE(SYNTAX_ERROR);
    }
    return member;
}

node_AST_t *expression(scan_report_t *report, token_t *Token)
{
    /// Might be a little issue when in for there would be expression And on newline; CHECK ME
    NoSemicolon(report, Token);

    if (Token->type == TT_KEYWORD && Token->value.keyword == K_IF)
    {
        return if_forced_else(report, Token);
    }
    else
    {
        // CHECK ME I DONT KNOW IF I AM RIGHT!
        return std_expr_PSA(report, Token);
    }
}

node_AST_t *if_forced_else(scan_report_t *report, token_t *Token)
{
    node_AST_t *forced_else = ast_node_create(AST_IF);

    forced_else->as.if_stmt.is_expression = true;
    forced_else->as.if_stmt.cond          = expression(report, Token);

    NoSemicolon(report, Token);
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_THEN))
    {
        syntax_error("After if and expression, \"then\" must follow");
        DIE(SYNTAX_ERROR);
    }

    forced_else->as.if_stmt.then_body = body_forced(report, Token);
    All_Allowed(report, Token);

    if (Token->type == TT_DEDENT)
    {
        // bylo body normal nesmi byt ;
        NoSemicolon(report, Token);
    }
    else
    {

        /// if body ; else OK

        /// IF body /n
        /// ;else NOK

        /// IF body; /n
        /// else NOK

        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) && REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
        {
            syntax_error("After body, of one_line_if_forced_else, semicolon and newline occured");
            DIE(SYNTAX_ERROR);
        }

        /// if body\n
        /// /n
        /// else OK
    }

    /// T else
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_ELSE))
    {
        syntax_error("In an if used as expression a else branch must follow. Missing \"else\"");
        DIE(SYNTAX_ERROR);
    }
    forced_else->as.if_stmt.else_body = body_forced(report, Token);

    return forced_else;
}

node_AST_t *IPS_string(scan_report_t *report, token_t *Token)
{
    // DEPENDS on HONZA
    if (Token->type == TT_IPS_END)
        return NULL;

    node_AST_t *str;
    if (Token->type == TT_IPS_IDENTIFIER)
    {
        str = ast_node_create(AST_IDENTIFIER);

        str->as.ident.name = string_pointer_provider(Token);

        /// INTERP_VAR
        Nothing_Allowed(report, Token);

        if (Token->type != TT_IPS_END)
        {
            str->next = IPS_string(report, Token);
        }
    }
    else if (Token->type == TT_IPS_EXPRESSION_START)
    {

        /// INTERP EXPR
        str = expression(report, Token);

        Nothing_Allowed(report, Token);
        if (Token->type != TT_IPS_EXPRESSION_END)
        {
            syntax_error("end of expression expected in interpolated string");
            DIE(SYNTAX_ERROR);
        }
        Nothing_Allowed(report, Token);
        if (Token->type != TT_IPS_END)
        {
            str->next = IPS_string(report, Token);
        }
    }
    else if (Token->type == TT_IPS_STRING_LITERAL)
    {
        /// TEXT
        /// CHECK ME
        str                   = ast_node_create(AST_IPS_TEXT_PART);
        str->as.ips_text.text = Token->value.interps_str_lit;

        Nothing_Allowed(report, Token);
        if (Token->type != TT_IPS_END)
        {
            str->next = IPS_string(report, Token);
        }
    }
    else
    {
        syntax_error("not allowed token in interpolated string found or missing end of ips string");
        DIE(SYNTAX_ERROR);
    }

    return str;
}

// CHECK ME SEMICOLON handling SEEMS off to me;
node_AST_t *atom(scan_report_t *report, token_t *Token)
{
    node_AST_t *athom = NULL;
    ///@brief whether to allow newline or not
    bool allowed_newline = false;

    // what if i receive newline FIX ME, but  i can receive newline when i am first
    if (hanging_token)
        allowed_newline = true;
    NoSemicolon(report, Token);
    if (!allowed_newline && REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) && !in_brackets)
    {
        syntax_error("Forbidden newline");
        DIE(SYNTAX_ERROR);
    }

    if ((Token->type == TT_BOOL_OPERATOR && Token->value.bool_op == BOP_NOT) ||
        (Token->type == TT_OPERATOR && (Token->value.op == OP_MINUS || Token->value.op == OP_PLUS)))
    {
        athom = ast_node_create(AST_UNARY_OP);

        if (Token->type == TT_BOOL_OPERATOR)
        {
            athom->as.unary_op.op_type = TT_BOOL_OPERATOR;
            athom->as.unary_op.bool_op = BOP_NOT;
        }
        else
        {
            /// Make TOKEN UNARY from normal +-
            if (Token->value.op == OP_MINUS)
            {
                athom->as.unary_op.op_type = TT_OPERATOR;
                athom->as.unary_op.op      = OP_UNARY_MINUS;
            }
            else if (Token->value.op == OP_PLUS)
            {
                athom->as.unary_op.op_type = TT_OPERATOR;
                athom->as.unary_op.op      = OP_UNARY_PLUS;
            }
        }

        Nothing_Allowed(report, Token);

        athom->as.unary_op.operand = atom2(report, Token);
    }
    else
    {
        athom = atom2(report, Token);
    }

    return athom;
}

node_AST_t *atom2(scan_report_t *report, token_t *Token)
{
    node_AST_t *athom = NULL;
    if (Token->type == TT_IDENTIFIER)
    {
        dynamic_buffer_t name = string_pointer_provider(Token);
        athom                 = identif_tail(report, Token, name, NULL);
    }
    else
    {
        switch (Token->type)
        {
        case TT_BRACKET_OPEN:
            /// BRACKETS
            how_deep_in_brackets++;
            in_brackets = true;
            NoSemicolon(report, Token);
            if (Token->type != TT_BRACKET_CLOSE)
            {
                hanging_token = true;
                athom         = expression(report, Token);
                NoSemicolon(report, Token);
                if (Token->type != TT_BRACKET_CLOSE)
                {
                    syntax_error("missing \")\"");
                    DIE(SYNTAX_ERROR);
                }
            }
            else
            {

                literal_t unit_lit;
                unit_lit.lit_type = LT_UNIT;
                athom             = ast_create_literal_node(unit_lit);
            }
            how_deep_in_brackets--;
            if (how_deep_in_brackets == 0)
                in_brackets = false;

            athom = dot_func_call_part(report, Token, athom);
            break;

        case TT_IPS_START:
            /// INTERPOLATED STRING
            athom = ast_node_create(AST_IPS_STRING);

            Nothing_Allowed(report, Token);
            athom->as.ips_string.first_part = IPS_string(report, Token);

            athom = dot_func_call_part(report, Token, athom);
            break;

        case TT_LITERAL:
            athom = ast_create_literal_node(Token->value.literal);
            athom = dot_func_call_part(report, Token, athom);
            break;

        default:
            syntax_error("Not allowed for expression");
            DIE(SYNTAX_ERROR);
            break;
        }
    }

    return athom;
}

node_AST_t *Analysis(FILE *source)
{
    how_deep_in_brackets      = 0;
    have_seen_main            = false;
    in_on_line_function       = false;
    for_expression            = false;
    hanging_token             = false;
    in_brackets               = false;
    forced_body               = false;
    indent_after_for_appeared = false;
    just_dedented             = false;

    /// Incializations of scanner and TOKEN
    if (!scanner_start(source))
    {
        error_report(INTERNAL_ERROR, "Allocation of scanner failed\n");
        /// Can be rewritten to return 1;
        exit(INTERNAL_ERROR);
    }
    token_t Token;
    scan_report_t report;

    /// Prologue
    NoSemicolon(&report, &Token);
    if (!(Token.value.keyword == K_IMPORT && Token.type == TT_KEYWORD))
    {
        syntax_error("n \"import\" is missing \n");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(&report, &Token);
    if (!((Token.type == TT_IDENTIFIER) && dynamic_buffer_strcmp(&Token.value.identifier, "ifj26") == 0))
    {
        /// CHECK ME
        syntax_error("Missing \"ifj26\"");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_MEMBER_DOT)
    {
        syntax_error("Missing \".\" in prologue");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(&report, &Token);
    if (!(Token.value.op == OP_MUL && Token.type == TT_OPERATOR))
    {
        syntax_error("Missing \".\" in prologue");
        DIE(SYNTAX_ERROR);
    }
    node_AST_t *root = ast_node_create(AST_PROGRAM);
    Phase_1(&report, &Token, root);

    ///@main
    if (Token.type != TT_AT_MAIN)
    {
        error_report(SEMANTIC_ERROR_UNDEFINED_USAGE, "Missing \"@main\"");
        DIE(SEMANTIC_ERROR_UNDEFINED_USAGE);
    }
    NoSemicolon(&report, &Token);
    if (!(Token.type == TT_KEYWORD && Token.value.keyword == K_DEF))
    {
        syntax_error("Definition of function required after \"@main\"");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_IDENTIFIER)
    {
        syntax_error("Missing an identifier of a function");
        DIE(SYNTAX_ERROR);
    }
    /// NAme of main
    dynamic_buffer_t id_name = string_pointer_provider(&Token);
    Nothing_Allowed(&report, &Token);
    if (Token.type != TT_BRACKET_OPEN)
    {
        syntax_error("List of parameters required for a function");
        DIE(SYNTAX_ERROR);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_BRACKET_CLOSE)
    {
        error_report(SEMANTIC_ERROR_INVALID_PARAMETERS, "Paramter inside of main function\n");
        DIE(SEMANTIC_ERROR_INVALID_PARAMETERS);
    }
    /// DVOJTECKA
    NoSemicolon(&report, &Token);
    if (Token.type != TT_COLON)
    {
        syntax_error("\":\"required for main function");
        DIE(SYNTAX_ERROR);
    }

    NoSemicolon(&report, &Token);
    if (!(Token.value.keyword == K_UNIT && Token.type == TT_KEYWORD))
    {
        error_report(SEMANTIC_ERROR_INVALID_DATATYPE, "Invalid datatype of main function\n");
        DIE(SEMANTIC_ERROR_INVALID_DATATYPE);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_ASSIGNMENT)
    {
        syntax_error("A \"=\" must follow");
        DIE(SYNTAX_ERROR);
    }

    /// AST MAGIC
    node_AST_t *Main                   = ast_node_create(AST_FUN_DECL);
    Main->as.fun_decl.is_main          = true;
    Main->as.fun_decl.name             = id_name;
    Main->as.fun_decl.first_param      = NULL;
    Main->as.fun_decl.has_param_parens = true;

    Main->as.fun_decl.ret_type = ast_type_create();
    ast_type_add_base_type(Main->as.fun_decl.ret_type, DT_UNIT);

    Main->as.fun_decl.body = body(&report, &Token);
    ast_append_node(&root->as.program.first_decl, Main);

    have_seen_main = true;

    /// PHASE will be checking wheher there isnt a second Main function
    Phase_1(&report, &Token, root);

    if (Token.type == TT_EOF)
    {
        scanner_end();
        return root;
    }

    ast_node_free(root);

    /// FREE
    scanner_end();
    return NULL;
}