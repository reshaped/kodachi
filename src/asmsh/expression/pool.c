// The reset of the expressions and the terms between statements.
#include "asmsh_expression.h"

int SHC_CDECL reset_expressions(void)
{
    g_expression_count = 0;
    g_term_count = 0;
    return 0;
}
