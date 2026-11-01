/**
 * @file syntactic_analysis.c
 * @author TBD
 * @brief File with definitions of functions for syntactic analysis
 * @date 2026-10-07
 */

#include "syntactic_analysis.h"
#include "scanner.h"
#include "error.h"
#include "util.h"
#include <string.h>

#define syntax_error(message)  error_report(SYNTAX_ERROR, message"\n")

//FREE insides of TOKEN before asking for next WHO is supposed to do it?
/**
 * @brief Doesnt allow any semicolon before the next valid token
 * @param report Report file used for checking the options 
 */

void NoSemicolon (scan_report_t* report, token_t * Token)
{
    *(report)=get_token(Token,OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_FORBIDDEN);
    if (!REPORT_IS_OK(*report))
        ///FIX ME
        error_report(LEXICAL_ERROR,"Wrong character Or whatsoewver\n");
    if (REPORT_CONTAINS_FLAG(*report,REPORT_SEMICOLON_READ))
        syntax_error(" semicolon was read where it shouldnt be");

}
void All_Allowed (scan_report_t* report, token_t * Token)
{
    *(report)=get_token(Token,All_Allowed);
    if (!REPORT_IS_OK(*report))
        ///FIX ME
        error_report(LEXICAL_ERROR,"Wrong character Or whatsoewver\n");
    
}
void Nothing_Allowed (scan_report_t* report, token_t * Token)
{
    *(report)=get_token(Token,OPT_NEWLINE_ALLOWED | OPT_SEMICOLON_FORBIDDEN);
    if (!REPORT_IS_OK(*report))
        ///FIX ME
        error_report(LEXICAL_ERROR,"Wrong character Or whatsoewver\n");
    if (REPORT_CONTAINS_FLAG(*report,REPORT_SEMICOLON_READ))
        syntax_error("A semicolon was read, where it shouldnt be");
    if (REPORT_CONTAINS_FLAG(*report,REPORT_NEWLINE_READ))
        syntax_error("A newline was read, where it shouldnt be");


}

void Phase_1 (scan_report_t* report, token_t * Token)
{   
    if(0)
        NULL;
    
    
    else
        Phase_1(report,Token);
}

void Phase_2 (scan_report_t* report, token_t * Token)
{
    if (Token->type==TT_AT_MAIN)
        error_report(SEMANTIC_ERROR_INVALID_REDEFINITION,"Too many \"@main\" \n");
    
    
    
    
    else
        Phase_2(report,Token);
}

void Body (scan_report_t*report, token_t *Token)
{

}

int Analysis () 
{
    ///Incializations of scanner and TOKEN
    if (!scanner_start())
        error_report(INTERNAL_ERROR, "Allocation of scanner failed\n");
    
    token_t Token;
    scan_report_t report;
    
    ///Prologue
    NoSemicolon(&report,&Token);
    if(Token.value.keyword!=K_IMPORT)
        syntax_error("n \"import\" is missing \n");
    NoSemicolon(&report, &Token);
    if (!strcmp(Token.value.literal.string_val,"ifj26"))
    {
        syntax_error("Missing \"ifj26\"");
    }
    NoSemicolon(&report,&Token);
    if(Token.type!=TT_MEMBER_DOT)
        syntax_error("Missing \".\" in prologue");
    NoSemicolon(&report,&Token);
    if(Token.value.op!=OP_MUL)
        syntax_error("Missing \".\" in prologue");
    

    Phase_1(&report,&Token);
    
    ///@main
    All_Allowed(&report, &Token);
    if (Token.type!=TT_AT_MAIN)
        error_report(SEMANTIC_ERROR_UNDEFINED_USAGE,"Missing \"@main\"");
    NoSemicolon(&report,&Token);
    if (Token.type!=K_DEF)
        syntax_error("Definition of function required after \"@main\"");
    NoSemicolon(&report,&Token);
    if (Token.type!=TT_IDENTIFIER)
        syntax_error("Missing an identifier of a function");
    Nothing_Allowed(&report,&Token);
    if (Token.type!=TT_BRACKET_OPEN)
        syntax_error("List of parameters required for a function");
    NoSemicolon(&report,&Token);
    if (Token.type!=TT_BRACKET_CLOSE)
        error_report(SEMANTIC_ERROR_INVALID_PARAMETERS, "Paramter inside of main function\n");
    NoSemicolon(&report,&Token);
    if (Token.value.keyword!=K_UNIT)
        error_report(SEMANTIC_ERROR_INVALID_DATATYPE, "Invalid datatype of main function\n");
    NoSemicolon(&report,&Token);
    if (Token.type!=TT_ASSIGNMENT)
        syntax_error("A \"=\" must follow");
    
    Body(&report,&Token);

    
    ///PHASE2 will be checking wheher there isnt a second Main function
    Phase_2(&report,&Token);

    All_Allowed(&report,&Token);
    if (Token.type==TT_EOF)
    {
        ///Make the transcript or something?
    }


    ///FREE
    scanner_end();
}