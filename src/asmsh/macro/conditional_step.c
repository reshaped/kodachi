// The step of the conditionals that each of .AIF's directives takes.
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"

// What g_condition_action says a directive does to the conditionals.
#define ACTION_CLOSE (-1)
#define ACTION_TURN 0
#define ACTION_OPEN 1

void SHC_CDECL step_conditional(int mode)
{
    signed char previous = g_branch;
    asmsh_conditional *node;
    void *inner;

    if (g_include_level > 0 &&
        g_include_depths[g_include_level] == g_conditional_depth &&
        (mode == STEP_ELSE || mode == STEP_END || mode == STEP_ELIF_HOLDS ||
         mode == STEP_ELIF_FAILS)) {
        report_preprocessor_error(PP_END_DIRECTIVE_MISMATCH);
        g_listing_pending = 1;
        g_listing_event = EVENT_NONE;
        return;
    }
    if (g_condition_next[g_condition_state][mode] == -1) {
        report_preprocessor_error(PP_END_DIRECTIVE_MISMATCH);
        g_listing_pending = 1;
        if (previous != BRANCH_SKIPPED) {
            g_listing_event = EVENT_NONE;
        }
        return;
    }
    switch (g_condition_action[g_condition_state][mode]) {
    case ACTION_OPEN:
        node = acquire_block(BLOCK_CONDITIONAL);
        node->parent = g_conditionals;
        g_conditionals = node;
        // fall through
    case ACTION_TURN:
        g_conditionals->state = g_condition_next[g_condition_state][mode];
        g_conditionals->active = g_condition_active[g_condition_state][mode];
        break;
    case ACTION_CLOSE:
        inner = g_conditionals;
        g_conditionals = g_conditionals->parent;
        release_block(BLOCK_CONDITIONAL, &inner);
        break;
    }
    if (mode == STEP_IF_HOLDS || mode == STEP_IF_FAILS) {
        if (previous == BRANCH_ASSEMBLED) {
            clear_listing();
        }
        g_conditional_depth++;
    }
    if (g_conditionals) {
        g_condition_state = g_conditionals->state;
        g_branch = g_conditionals->active;
    } else {
        g_condition_state = 0;
        g_branch = BRANCH_ASSEMBLED;
    }
    if (mode == STEP_END) {
        g_conditional_depth--;
        if (previous == BRANCH_ASSEMBLED && g_branch == BRANCH_ASSEMBLED &&
            g_listing_event == EVENT_END_CONDITIONAL) {
            g_listing_event = EVENT_CONDITIONAL;
            clear_listing();
        }
    }
    if (previous == BRANCH_SKIPPED && g_branch == BRANCH_ASSEMBLED) {
        g_branch = BRANCH_SKIPPED;
        clear_listing();
        g_branch = BRANCH_ASSEMBLED;
    }
    if (g_branch == BRANCH_SKIPPED && previous == BRANCH_ASSEMBLED) {
        g_listing_event = EVENT_SKIPPING;
    }
    // R10's original jumps to its end from here, as VC4.0 at /Od does for
    // a return.
    return;
}
