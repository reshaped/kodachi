// The two jumps out of a loop or switch body.
#include "shcgen_statement.h"

void SHC_CDECL generate_continue_statement(shcgen_node *stmt)
{
    (void)stmt;
    if (g_continue_label == 0) {
        g_continue_label = make_new_label_number();
    }
    SHCGEN_EMIT_STATEMENT_JUMP(g_continue_label);
}

void SHC_CDECL generate_break_statement(shcgen_node *stmt)
{
    (void)stmt;
    if (g_break_label == 0) {
        g_break_label = make_new_label_number();
    }
    SHCGEN_EMIT_STATEMENT_JUMP(g_break_label);
}
