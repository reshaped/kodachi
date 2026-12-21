// The handler of each token, which dispatch_token calls, or NULL for a
// token it never handles. R10's original has no slot for token 0: its
// table starts 4 bytes after the address its code indexes from.
#include "asmsh_expression.h"

asmsh_token_handler *g_token_handlers[] = {
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    NULL,
#endif
    token_blank,
    token_immediate,
    token_and,
    token_open_paren,
    token_close_paren,
    token_multiply,
    token_plus,
    token_comma,
    token_minus,
    NULL,
    token_divide,
    token_colon,
    token_end,
    token_indirect,
    token_xor,
    token_or,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    token_shift_right,
    token_shift_left};
