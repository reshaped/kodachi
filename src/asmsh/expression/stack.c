// The operator stack.
#include "asmsh_expression.h"

// The stack's depth and its bytes. R26's originals load and store both at
// each use, as VC4.0 at /O2 does only for volatile objects. R10's code is
// the same either way.
#if SHC_VC4
#define OPERATOR_DEPTH (*(volatile int *)&g_operator_depth)
#define OPERATOR_STACK ((volatile signed char *)g_operator_stack)
#else
#define OPERATOR_DEPTH g_operator_depth
#define OPERATOR_STACK g_operator_stack
#endif

int SHC_CDECL push_byte(signed char value)
{
    if (OPERATOR_DEPTH == OPERATOR_STACK_BYTES) {
        return -1;
    } else {
        OPERATOR_STACK[OPERATOR_DEPTH] = value;
        OPERATOR_DEPTH++;
        return 0;
    }
}

int SHC_CDECL pop_byte(void)
{
    int value;

    if (OPERATOR_DEPTH <= 0) {
        value = 0;
    } else {
        OPERATOR_DEPTH--;
        value = OPERATOR_STACK[OPERATOR_DEPTH];
    }
    return value;
}

int SHC_CDECL peek_byte(void)
{
    int value;

    if (OPERATOR_DEPTH <= 0) {
        value = 0;
    } else {
        value = OPERATOR_STACK[OPERATOR_DEPTH - 1];
    }
    return value;
}
