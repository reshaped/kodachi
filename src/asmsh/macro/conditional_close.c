// The close of the conditionals that a source leaves open at its end.
#include "asmsh_listing.h"
#include "asmsh_macro.h"

void SHC_CDECL close_open_conditionals(short level)
{
    if (level < g_conditional_depth) {
        g_statement_skipped = 0;
        if (g_listing_event == EVENT_SKIPPING) {
            choose_listing_kind(LISTING_KIND_PLAIN);
        }
        if (g_branch == BRANCH_ASSEMBLED) {
            report_preprocessor_error(PP_ILLEGAL_END_POSITION_662);
        } else {
            report_preprocessor_error(PP_ILLEGAL_END_POSITION_664);
        }
        if ((signed char)g_token_mode == READ_STATEMENT) {
            queue_line_marks();
        }
        g_listing_pending = 0;
        while (level < g_conditional_depth) {
            step_conditional(STEP_END);
        }
    }
}
