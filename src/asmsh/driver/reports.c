// The reports of a code alone, without a place: a failed allocation, a
// code passed on, and the preprocessor's numbers.
#include "asmsh_diagnostic.h"

void SHC_CDECL report_memory_overflow(void)
{
    report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
}

void SHC_CDECL report_code(int code, ...)
{
    if (code == 142) {
        code = ASMSH_LISTING_FILE_OUTPUT_ERROR;
    }
    report_error(code, NULL);
}

void SHC_CDECL report_preprocessor_error(int number)
{
    int code;

    // No caller passes 818, 820, 825 to 828, 839 or 881. Their codes but
    // 602 and 603 have no message, and print INTERNAL ERROR.
    switch (number) {
    case PP_MULTIPLE_MACRO_PARAMETERS:
        code = ASMSH_MULTIPLE_MACRO_PARAMETERS;
        break;
    case PP_ENDM_NOT_FOUND:
        code = ASMSH_ENDM_NOT_FOUND;
        break;
    case PP_MULTIPLE_MACRO_NAMES:
        code = ASMSH_MULTIPLE_MACRO_NAMES;
        break;
    case PP_MACRO_NAME_NOT_FOUND:
        code = ASMSH_MACRO_NAME_NOT_FOUND;
        break;
    case PP_ILLEGAL_MACRO_POSITION:
        code = ASMSH_ILLEGAL_MACRO_POSITION;
        break;
    case PP_INVALID_CHARACTER:
        code = ASMSH_INVALID_CHARACTER;
        break;
    case PP_INVALID_DELIMITER:
        code = ASMSH_INVALID_DELIMITER;
        break;
    case PP_INVALID_CHARACTER_STRING_FORMAT:
        code = ASMSH_INVALID_CHARACTER_STRING_FORMAT;
        break;
    case PP_MACRO_EXPANSION_TOO_LONG:
        code = ASMSH_MACRO_EXPANSION_TOO_LONG;
        break;
    case PP_ILLEGAL_MACRO_PARAMETER:
        code = ASMSH_ILLEGAL_MACRO_PARAMETER;
        break;
    case PP_UNDEFINED_PREPROCESSOR_VARIABLE:
        code = ASMSH_UNDEFINED_PREPROCESSOR_VARIABLE;
        break;
    case PP_SYNTAX_ERROR_IN_OPERAND_640:
        code = ASMSH_SYNTAX_ERROR_IN_OPERAND_640;
        break;
    case 818:
        code = ASMSH_INVALID_CHARACTER_STRING_FORMAT;
        break;
    case PP_INVALID_RELATIONAL_OPERATOR:
        code = ASMSH_INVALID_RELATIONAL_OPERATOR;
        break;
    case 820:
        code = 630;
        break;
    case PP_END_DIRECTIVE_MISMATCH:
        code = ASMSH_END_DIRECTIVE_MISMATCH;
        break;
    case PP_UNNECESSARY_CHARACTER:
        code = ASMSH_UNNECESSARY_CHARACTER;
        break;
    case 825:
        code = ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603;
        break;
    case 826:
        code = 632;
        break;
    case 827:
        code = 633;
        break;
    case 828:
        code = 634;
        break;
    case PP_MACRO_SERIAL_NUMBER_OVERFLOW:
        code = ASMSH_MACRO_SERIAL_NUMBER_OVERFLOW;
        break;
    case PP_ILLEGAL_SYMBOL_DEFINITION_850:
        code = ASMSH_ILLEGAL_SYMBOL_DEFINITION_850;
        break;
    case PP_INTERNAL_ERROR_605:
        code = ASMSH_INTERNAL_ERROR_605;
        break;
    case PP_ILLEGAL_END_POSITION_615:
        code = ASMSH_ILLEGAL_END_POSITION_615;
        break;
    case PP_ILLEGAL_MACRO_NAME:
        code = ASMSH_ILLEGAL_MACRO_NAME;
        break;
    case PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603:
        code = ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603;
        break;
    case 839:
        code = 617;
        break;
    case PP_INVALID_INCLUDE_FILE:
        code = ASMSH_INVALID_INCLUDE_FILE;
        break;
    case PP_CANNOT_OPEN_INCLUDE_FILE:
        code = ASMSH_CANNOT_OPEN_INCLUDE_FILE;
        break;
    case PP_ILLEGAL_SYMBOL_IN_OPERAND_604:
        code = ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604;
        break;
    case PP_ILLEGAL_END_POSITION_621:
        code = ASMSH_ILLEGAL_END_POSITION_621;
        break;
    case PP_INTERNAL_ERROR_661:
        code = ASMSH_INTERNAL_ERROR_661;
        break;
    case PP_ILLEGAL_END_POSITION_663:
        code = ASMSH_ILLEGAL_END_POSITION_663;
        break;
    case PP_ILLEGAL_END_POSITION_662:
        code = ASMSH_ILLEGAL_END_POSITION_662;
        break;
    case PP_INCLUDE_NEST_TOO_DEEP:
        code = ASMSH_INCLUDE_NEST_TOO_DEEP;
        break;
    case PP_ILLEGAL_END_POSITION_664:
        code = ASMSH_ILLEGAL_END_POSITION_664;
        break;
    case PP_SYNTAX_ERROR_IN_OPERAND_653:
        code = ASMSH_SYNTAX_ERROR_IN_OPERAND_653;
        break;
    case PP_PAREN_NOT_FOUND:
        code = ASMSH_PAREN_NOT_FOUND;
        break;
    case PP_SYNTAX_ERROR_IN_STRING_FUNCTION:
        code = ASMSH_SYNTAX_ERROR_IN_STRING_FUNCTION;
        break;
    case 881:
        code = 853;
        break;
    case PP_ILLEGAL_END_POSITION_642:
        code = ASMSH_ILLEGAL_END_POSITION_642;
        break;
    case PP_DIRECTIVE_MISMATCH:
        code = ASMSH_DIRECTIVE_MISMATCH;
        break;
    case PP_ILLEGAL_AENDW_OR_AENDR_POSITION:
        code = ASMSH_ILLEGAL_AENDW_OR_AENDR_POSITION;
        break;
    case PP_MACRO_DIRECTIVES_MISMATCH:
        code = ASMSH_MACRO_DIRECTIVES_MISMATCH;
        break;
    case PP_EXPANSION_TOO_LONG_645:
        code = ASMSH_EXPANSION_TOO_LONG_645;
        break;
    case PP_MACRO_PARAMETERS_MISMATCH:
        code = ASMSH_MACRO_PARAMETERS_MISMATCH;
        break;
    default:
        code = ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603;
    }
    report_error(code, NULL);
}
