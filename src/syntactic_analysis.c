/**
 * @file syntactic_analysis.c
 * @author Jindrich Sedlacek
 * @brief File with definitions of functions for syntactic analysis
 * @date 2026-10-07
 */

#include "syntactic_analysis.h"
#include "error.h"
#include "scanner.h"
#include "util.h"

#define syntax_error(message) error_report(SYNTAX_ERROR, message "\n")

/*
AI (LLM) usage:
    * prompt: [this file inserted] "
Ahoj, Predelej funkce v tomto kodu tak aby vsechny měly deklaraci navrchu, A nad nimi i ty doxygen komentare. Neplati pro funkci analyze, ta ma definici v headeru
Definice funkce nech jak jsou. Nesahej na nic jineho nez deklarace tech funkci. " [Google Gemini Argon Nejvyšší]
*/

/**
 * @brief Functions thats frees all resources and quits the analysis completely.
 */
void DIE(///error_code_t A
    );

/**
 * @brief Get token with flag SEMICOLON_FORBIDDEN
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void NoSemicolon(scan_report_t *report, token_t *Token);

/**
 * @brief Get_token with all flags allowed
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void All_Allowed(scan_report_t *report, token_t *Token);

/**
 * @brief Get_token with all flags forbidden
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Nothing_Allowed(scan_report_t *report, token_t *Token);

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
 * @todo whole thing
 */
bool is_PSA_no_identif(token_t *Token);

/**
 * @brief What can be inside of body on line
 * @param Token A variable to store current token
 * @return true if matches
 */
bool is_body_on_line(token_t *Token);

/**
 * @brief Loop of possible sequences before main function definition
 * @attention never call get_token after this function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Phase_1(scan_report_t *report, token_t *Token);

/**
 * @brief Multiplication of Types declaration
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void case_class(scan_report_t *report, token_t *Token);

/**
 * @brief Unified Type declaration
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Type(scan_report_t *report, token_t *Token);

/**
 * @brief Extensions declaration
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Extension(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension with indents
 * @attention Expects new Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Extension_Multiple_NL(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension all on the same line With semicolons
 * @attention Doesnt expect Token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void extension_multiple_one_line_SEMI(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension without indents
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @attention Is expecting new Token
 */
void Extension_One_Line(scan_report_t *report, token_t *Token);

/**
 * @brief body of extension without indents
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 * @pre DEF Token
 * @attention Is not expecting new Token
 */
void Extension_One_Line_no_DEF(scan_report_t *report, token_t *Token);

/**
 * @brief Loop of possible sequences after main function definition
 * @attention never call get_token after this function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Phase_2(scan_report_t *report, token_t *Token);

/**
 * @brief Represents declaration of a function
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Fun_Decl(scan_report_t *report, token_t *Token);

/**
 * @brief Parameters of normal function
 * @attention Gets its own Token
 * @attention Steals token with closing bracket .
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Params(scan_report_t *report, token_t *Token);

/**
 * @brief Parameters of normal function continuation 1
 * @attention Does not get its own first token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Parameter(scan_report_t *report, token_t *Token);

/**
 * @brief Type handling for extensions of ifj. ALGEBDT
 * @attention Gets its own Token
 * @attention After Of_Type dont ask for token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Of_Type(scan_report_t *report, token_t *Token);

/**
 * @attention Before calling we have to know we have datatype token
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void Data_Type(scan_report_t *report, token_t *Token);

/**
 * @brief Function representing possible insides of Every Function or of every IF FOR WHILE ... etc.
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void body(scan_report_t *report, token_t *Token);

/**
 * @brief Function representing Body of function with indentation
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void body_normal(scan_report_t *report, token_t *Token);

/**
 * @brief Function representing possible insides of Every Function or of every IF FOR WHILE ... etc.
 * @param report Report file used for checking the options
 * @param Token A variable to store current token
 */
void body_on_line(scan_report_t *report, token_t *Token);



/// definitions
void DIE(///error_code_t A
    )
{
    scanner_end;
    //Should i Rerurn code of the problem in exit?
    exit(1);
}
// FREE insides of TOKEN before asking for next WHO is supposed to do it?
void NoSemicolon(scan_report_t *report, token_t *Token)
{
    *(report) = get_token(Token, OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_FORBIDDEN);
    if (!REPORT_IS_OK(*report))
    {
        /// FIX ME
        error_report(LEXICAL_ERROR, "Wrong character Or whatsoewver\n");
        DIE();
    }
    if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
    {
        syntax_error(" semicolon was read where it shouldnt be");
        DIE();
    }
}

void All_Allowed(scan_report_t *report, token_t *Token)
{
    *(report) = get_token(Token, OPT_ALL_ALLOWED);
    if (!REPORT_IS_OK(*report))
    {
        /// FIX ME
        error_report(LEXICAL_ERROR, "Wrong character Or whatsoewver\n");
        DIE();
    }
}

void Nothing_Allowed(scan_report_t *report, token_t *Token)
{
    *(report) = get_token(Token, OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_FORBIDDEN);
    if (!REPORT_IS_OK(*report))
    {
        /// FIX Me
        error_report(LEXICAL_ERROR, "Wrong character Or whatsoewver\n");
        DIE();
    }
    if (REPORT_CONTAINS_FLAG(*report, REPORT_SEMICOLON_READ))
    {
        syntax_error("A semicolon was read, where it shouldnt be");
        DIE();
    }
    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
    {
        syntax_error("A newline was read, where it shouldnt be");
        DIE();
    }
}

bool Is_Data_Type(token_t *Token)
{
    if ((Token->type == TT_KEYWORD && (Token->value.keyword == K_INT || Token->value.keyword == K_BOOLEAN ||
                                       Token->value.keyword == K_DOUBLE || Token->value.keyword == K_STRING)) ||
        (Token->type == TT_IDENTIFIER))
        return true;
    else
        return false;
}

bool is_PSA_no_identif(token_t *Token)
{
    if ((Token->type == TT_KEYWORD && (Token->value.keyword == K_INT || Token->value.keyword == K_BOOLEAN ||
                                       Token->value.keyword == K_DOUBLE || Token->value.keyword == K_STRING)) ||
        (Token->type == TT_IDENTIFIER))
        return true;
    else
        return false;
}

bool is_body_on_line(token_t *Token)
{
    return (Token->type == TT_IDENTIFIER ||
            ((Token->type == TT_KEYWORD) && (Token->value.keyword == K_VAL || Token->value.keyword == K_VAR)) ||
            (Token->type == TT_KEYWORD && Token->value.keyword == K_FOR) ||
            (Token->type == TT_KEYWORD && Token->value.keyword == K_WHILE) ||
            (Token->type == TT_KEYWORD && Token->value.keyword == K_IF) || is_PSA_no_identif(Token));
}

void Phase_1(scan_report_t *report, token_t *Token)
{
    All_Allowed(report, Token);
    if (Token->value.keyword == K_DEF && Token->type == TT_KEYWORD)
        Fun_Decl(report, Token);
    else if (Token->value.keyword == K_EXTENSION && Token->type == TT_KEYWORD)
        Extension(report, Token);
    else if (Token->value.keyword == K_TYPE && Token->type == TT_KEYWORD)
        Type(report, Token);
    /// This should hopefully break me out of recursion
    else if (Token->type == TT_AT_MAIN)
        return;
    else if (Token->value.keyword == K_CASE && Token->type == TT_KEYWORD)
        case_class(report, Token);
    else
    {
        syntax_error("Not allowed token sequence");
        DIE();
    }

    Phase_1(report, Token);
}

void case_class(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (!(Token->type == TT_KEYWORD && Token->value.keyword == K_CLASS))
    {
        syntax_error("Missing \"class\"");
        DIE();
    }
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("An identifier expected after \"class\"");
        DIE();
    }
    // CHeck ME
    Nothing_Allowed(report, Token);
    if (Token->type != TT_BRACKET_OPEN)
    {
        syntax_error("Missing \"(\"");
        DIE();
    }
    NoSemicolon(report, Token);
    Parameter(report, Token);
}

void Type(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("An identifier was expected");
        DIE();
    }
    NoSemicolon(report, Token);
    if (Token->type != TT_ASSIGNMENT)
    {
        syntax_error("A \"=\" must follow");
        DIE();
    }

    NoSemicolon(report, Token);
    if (Is_Data_Type(Token))
        Data_Type(report, Token);
}

void Extension(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type != TT_BRACKET_OPEN)
    {
        syntax_error("A \"(\"should follow ");
        DIE();
    }
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("An identifier should follow");
        DIE();
    }

    /// OF TYPE
    NoSemicolon(report, Token);
    if (Token->type != TT_COLON)
    {
        syntax_error("A \":\" was expected");
        DIE();
    }
    else
        Of_Type(report, Token);

    if (Token->type != TT_BRACKET_CLOSE)
    {
        syntax_error("A \")\" should follow");
        DIE();
    }

    /// Body of extension
    // CHECK ME
    NoSemicolon(report, Token);
    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
    {
        if (Token->type != TT_INDENT)
        {
            syntax_error("Missing indentation");
            DIE();
        }
        else
        {
            /// EXTENSION_BODY - indent
            NoSemicolon(report, Token);
            Extension_Multiple_NL(report, Token);
        }
    }
    else
    {
        NoSemicolon(report, Token);

        /// Not def token
        if (!(Token->type == Token->type == TT_KEYWORD && Token->value.keyword == K_DEF))
        {
            syntax_error("Expected def keyword");
            DIE();
        }
        extension_multiple_one_line_SEMI(report, Token);
    }
}

void Extension_Multiple_NL(scan_report_t *report, token_t *Token)
{
    Extension_One_Line(report, Token);

    // Now it depends on whether Body will end on read token or if i will Have to read it here
    // FIX ME  //All_Allowed

    if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ) && !(Token->type == TT_DEDENT))
    {
        All_Allowed(report, Token);
        Extension_Multiple_NL(report, Token);
        return;
    }
    else if (Token->type == TT_DEDENT)
        return;
    else
    {
        syntax_error("Expected an end of indentation");
        DIE();
    }
}

void extension_multiple_one_line_SEMI(scan_report_t *report, token_t *Token)
{
    Extension_One_Line_no_DEF(report, Token);

    // Now it depends on whether Body will end on read token or if i will Have to read it here
    // FIX ME  //All_Allowed

    if (Token->type == TT_KEYWORD && Token->value.keyword == K_DEF)
    {
        extension_multiple_one_line_SEMI(report, Token);
    }
    return;
}

void Extension_One_Line(scan_report_t *report, token_t *Token)
{
    /// Not def token
    if (!(Token->type == Token->type == TT_KEYWORD && Token->value.keyword == K_DEF))
    {
        syntax_error("Not allowed token sequence");
        DIE();
    }
    Extension_One_Line_no_DEF(report, Token);
}

void Extension_One_Line_no_DEF(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("Missing an identifier of a function");
        DIE();
    }

    /// No semicolon or nothing allowed??
    NoSemicolon(&report, &Token);
    if (Token->type == TT_BRACKET_OPEN)
    {
        // FUN_Brackets
        Params(report, Token);
        NoSemicolon(report, Token);
    }

    if (Token->type == TT_COLON)
    {
        /// OF TYPE
        Of_Type(report, Token);
    }

    if (Token->type != TT_ASSIGNMENT)
    {
        syntax_error("An \"=\" was expected");
        DIE();
    }
    body(report, Token);
}

void Phase_2(scan_report_t *report, token_t *Token)
{
    All_Allowed(report, Token);

    if (Token->type == TT_AT_MAIN)
    {
        error_report(SEMANTIC_ERROR_INVALID_REDEFINITION, "Too many \"@main\" \n");
        DIE();
    }

    if (Token->value.keyword == K_DEF && Token->type == TT_KEYWORD)
        Fun_Decl(report, Token);
    else if (Token->value.keyword == K_EXTENSION && Token->type == TT_KEYWORD)
        Extension(report, Token);
    else if (Token->value.keyword == K_TYPE && Token->type == TT_KEYWORD)
        Type(report, Token);
    else if (Token->value.keyword == K_CASE && Token->type == TT_KEYWORD)
        Case_Class(report, Token);
    /// This should hopefully break me out of recursion
    else if (Token->type == TT_EOF)
        return;

    else
    {
        syntax_error("Not allowed token sequence");
        DIE();
    }

    Phase_2(report, Token);
}

void Fun_Decl(scan_report_t *report, token_t *Token)
{
    NoSemicolon(&report, &Token);
    if (Token->type != TT_IDENTIFIER)
    {
        syntax_error("Missing an identifier of a function");
        DIE();
    }
    Nothing_Allowed(&report, &Token);
    if (Token->type != TT_BRACKET_OPEN)
    {
        syntax_error("List of parameters required for a function");
        DIE();
    }
    Params(report, Token);

    /// OF TYPE
    /// Of type is not forced to exist here
    NoSemicolon(report, Token);
    if (Token->type != TT_COLON)
    {
    }
    else
        Of_Type(report, Token);

    if (Token->type != TT_ASSIGNMENT)
    {
        syntax_error("A \"=\" must follow");
        DIE();
    }
    body(&report, &Token);
}

void Params(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type == TT_IDENTIFIER)
    {
        Parameter(report, Token);
    }
    else
        return;
}

void Parameter(scan_report_t *report, token_t *Token)
{
    /// OF Type
    NoSemicolon(report, Token);
    if (Token->type != TT_COLON)
    {
        syntax_error("A \":\" was expected");
        DIE();
    }
    else
        Of_Type(report, Token);

    /// PARAM_NEXT
    if (Token->type == TT_COMMA)
    {
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            syntax_error("After a parameter comma can follow only on the same row");
            DIE();
        }

        // dalsi token
        NoSemicolon(report, Token);
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            if (Token->type == TT_BRACKET_CLOSE)
                return;
            else if (Token->type == TT_IDENTIFIER)
            {
                Parameter(report, Token);
            }
            else
            {
                syntax_error("Not allowed token sequence");
                DIE();
            }
        }
        else
        {
            if (Token->type == TT_BRACKET_CLOSE)
            {
                syntax_error("After trailing comma closing bracket must follow on a new_line");
                DIE();
            }
            else if (Token->type == TT_IDENTIFIER)
                Parameter(report, Token);
            else
            {
                syntax_error("Not allowed token sequence");
                DIE();
            }
        }
    }
    else if (Token->type == TT_BRACKET_CLOSE)
    {
        return;
    }
    else
    {
        syntax_error("Not allowed token sequence");
        DIE();
    }
}

void Of_Type(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Is_Data_Type(Token))
        Data_Type(report, Token);
    else
    {
        syntax_error("Data type should have followed Double Int ... etc");
        DIE();
    }
}

void Data_Type(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type == TT_UNION_BAR)
    {
        // recursion forced
        NoSemicolon(report, Token);
        if (Is_Data_Type(Token))
            Data_Type(report, Token);
        else
        {
            syntax_error("After Union bar a Data type must follow");
            DIE();
        }
    }
    else
        return;
}

void body(scan_report_t *report, token_t *Token)
{
    NoSemicolon(report, Token);
    if (Token->type == TT_INDENT)
        body_normal(report, Token);
    else if (is_body_on_line(Token))
    {
        body_on_line(report, Token);
    }
    else
    {
        syntax_error("Unsupported token sequence");
        DIE();
    }
}

void body_normal(scan_report_t *report, token_t *Token)
{
    ///When not dedent then must be Token, and newline or semicolon betweeen two lines of body
    while (is_body_on_line(Token) && (REPORT_CONTAINS_FLAG(*report,REPORT_NEWLINE_READ)||REPORT_CONTAINS_FLAG(*report,REPORT_SEMICOLON_READ)))
    {
        body_on_line(report, Token);
        All_Allowed(report, Token);
    }

    /// dedent
    if (Token->type != TT_DEDENT)
    {
        syntax_error("Expected an end of indentation");
        DIE();
    }
}

void body_on_line(scan_report_t *report, token_t *Token)
{
    if (Token->type == TT_IDENTIFIER)
    {
        // IDENTIF STUFF
        NoSemicolon(report, Token);
        if (REPORT_CONTAINS_FLAG(*report, REPORT_NEWLINE_READ))
        {
            /// forced VAR_ASSIGN
            if (Token->type != TT_ASSIGNMENT)
            {
                syntax_error("After newline only value assignment was possible");
                DIE();
            }
            var_assign(report, Token);
        }
        else
        {
            if (Token->type == TT_ASSIGNMENT)
            {
                var_assign(report, Token);
            }
            else
            {
                // FIX ME
                identif_tail(report, Token);
                // Will be solved
                PSA_rest_first_is_operand(report, Token);
            }
        }
    }
    else if (((Token->type == TT_KEYWORD) && (Token->value.keyword == K_VAL || Token->value.keyword == K_VAR)))
    {
    }
    else if ((Token->type == TT_KEYWORD && Token->value.keyword == K_FOR))
    {
    }
    else if ((Token->type == TT_KEYWORD && Token->value.keyword == K_WHILE))
    {
    }
    else if (Token->type == TT_KEYWORD && Token->value.keyword == K_IF)
    {
    }
    else if (is_PSA_no_identif(Token))
    {
    }
}

int Analysis()
{
    /// Incializations of scanner and TOKEN
    if (!scanner_start())
    {
        error_report(INTERNAL_ERROR, "Allocation of scanner failed\n");
        /// Can be rewritten to return 1;
        exit(EXIT_FAILURE);
    }
    token_t Token;
    scan_report_t report;

    /// Prologue
    NoSemicolon(&report, &Token);
    if (!(Token.value.keyword == K_IMPORT && Token.type == TT_KEYWORD))
    {
        syntax_error("n \"import\" is missing \n");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (!(dynamic_buffer_strcmp(&Token.value.identifier, "ifj26") && (Token.type == TT_IDENTIFIER)))
    {
        /// FIX ME I am string in buffer your strcmp not wokring
        syntax_error("Missing \"ifj26\"");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_MEMBER_DOT)
    {
        syntax_error("Missing \".\" in prologue");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (!(Token.value.op == OP_MUL && Token.type == TT_OPERATOR))
    {
        syntax_error("Missing \".\" in prologue");
        DIE(&report, &Token);
    }

    Phase_1(&report, &Token);

    ///@main
    if (Token.type != TT_AT_MAIN)
    {
        error_report(SEMANTIC_ERROR_UNDEFINED_USAGE, "Missing \"@main\"");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != K_DEF)
    {
        syntax_error("Definition of function required after \"@main\"");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_IDENTIFIER)
    {
        syntax_error("Missing an identifier of a function");
        DIE(&report, &Token);
    }
    Nothing_Allowed(&report, &Token);
    if (Token.type != TT_BRACKET_OPEN)
    {
        syntax_error("List of parameters required for a function");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_BRACKET_CLOSE)
    {
        error_report(SEMANTIC_ERROR_INVALID_PARAMETERS, "Paramter inside of main function\n");
        DIE(&report, &Token);
    }
    /// DVOJTECKA
    NoSemicolon(&report, &Token);
    if (Token.type != TT_COLON)
    {
        syntax_error("\":\"required for main function");
        DIE(&report, &Token);
    }

    NoSemicolon(&report, &Token);
    if (!(Token.value.keyword == K_UNIT && Token.type == TT_KEYWORD))
    {
        error_report(SEMANTIC_ERROR_INVALID_DATATYPE, "Invalid datatype of main function\n");
        DIE(&report, &Token);
    }
    NoSemicolon(&report, &Token);
    if (Token.type != TT_ASSIGNMENT)
    {
        syntax_error("A \"=\" must follow");
        DIE(&report, &Token);
    }

    body(&report, &Token);

    /// PHASE2 will be checking wheher there isnt a second Main function
    Phase_2(&report, &Token);

    if (Token.type == TT_EOF)
    {
        // Make the transcript or something?
    }

    /// FREE
    scanner_end();
}