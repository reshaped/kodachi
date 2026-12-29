// The two jumps out of a loop or switch body.
#include "shcgen_statement.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL generate_continue_statement(shcgen_node *stmt)
{
    (void)stmt;
    if (g_continue_label == 0) {
        g_continue_label = make_new_label_number();
    }
#if defined(SHC_SF3)
    SHCGEN_EMIT_STATEMENT_JUMP_BIT(g_continue_label, 1);
#else
    SHCGEN_EMIT_STATEMENT_JUMP(g_continue_label);
#endif
}

void SHC_CDECL generate_break_statement(shcgen_node *stmt)
{
    (void)stmt;
    if (g_break_label == 0) {
        g_break_label = make_new_label_number();
    }
#if defined(SHC_SF3)
    SHCGEN_EMIT_STATEMENT_JUMP_BIT(g_break_label, 2);
#else
    SHCGEN_EMIT_STATEMENT_JUMP(g_break_label);
#endif
}
