// What a line shows in the listing: the macro processor's lines staged as
// they are read, and each statement's flags and label.
#include "asmsh_listing.h"
#include "asmsh_macro.h"

// The include depth from which the label shows two digits.
#define LABEL_TWO_DIGITS 10

void SHC_CDECL finish_listing_event(void)
{
    if (!g_listing_pending) {
        return;
    }
    g_listing_pending = 0;
    if (!g_source) {
        return;
    }
    if (g_source->ended == 1) {
        g_source->held = 0;
        return;
    }
    if (g_listing_event == EVENT_END_CONDITIONAL) {
        g_listing_event = EVENT_NONE;
    }
    // Nothing sets events 1, 3 and 9, which the originals test for.
    if (g_listing_event == 9) {
        choose_listing_kind(LISTING_KIND_CALL);
    } else if (g_listing_event == EVENT_SKIPPING) {
        choose_listing_kind(LISTING_KIND_PLAIN);
    } else if (g_listing_event == EVENT_DIRECTIVE) {
        choose_listing_kind(LISTING_KIND_DEFINITION);
    } else if (g_listing_event == EVENT_CALL) {
        choose_listing_kind(LISTING_KIND_CALL);
    } else if (g_listing_event == EVENT_CONDITIONAL) {
        choose_listing_kind(LISTING_KIND_CALL);
    }
    g_statement_lines = 1;
    stage_listing_record();
    finish_line_marks();
    if (g_listing_event == EVENT_SKIPPING ||
        g_listing_event == EVENT_DIRECTIVE || g_listing_event == EVENT_CALL ||
        g_listing_event == 9 || g_listing_event == 3 ||
        g_listing_event == EVENT_CONDITIONAL || g_listing_event == 1) {
        g_listing_event = EVENT_STAGED;
    }
}

void SHC_CDECL finish_line_marks(void)
{
    if (g_line_mark_count) {
        collect_line_marks();
        g_line_mark_count = 0;
    }
}

void SHC_CDECL clear_listing(void)
{
    finish_listing_event();
    g_listing_kind = LISTING_KIND_PLAIN;
    g_listing_status = 0;
    g_listing_event = EVENT_NONE;
}

// g_listing_status, where a bit is set or dropped. R26's original reads the
// byte from memory each time, which VC4.0 at /O2 does only for a volatile
// read. R10's reads it signed, with MOVSX.
#if SHC_VC4
#define LISTING_STATUS (*(volatile signed char *)&g_listing_status)
#else
#define LISTING_STATUS g_listing_status
#endif

void SHC_CDECL choose_listing_kind(int kind)
{
    if (kind == LISTING_KIND_UNTESTED) {
        g_listing_kind = LISTING_KIND_UNTESTED;
    } else if (kind == LISTING_KIND_DEFINITION) {
        g_listing_kind = LISTING_KIND_DEFINITION;
    } else if (kind == LISTING_KIND_CALL) {
        g_listing_kind = LISTING_KIND_CALL;
    } else {
        g_listing_kind = LISTING_KIND_PLAIN;
    }
    if (g_listing_event == EVENT_SKIPPING ||
        g_listing_event == EVENT_DIRECTIVE || g_listing_event == EVENT_CALL ||
        g_listing_event == EVENT_CONDITIONAL ||
        g_listing_event == EVENT_END_CONDITIONAL ||
        g_listing_event == EVENT_STAGED) {
        LISTING_STATUS |= EXPAND_COMMENT;
        if ((signed char)g_has_label == 1 && g_listing_event == EVENT_CALL) {
            LISTING_STATUS |= EXPAND_KEEP_FIELD;
        }
    }
}

void SHC_CDECL prepare_listing(void)
{
    set_listing_flags();
    set_listing_label();
    g_listing_count = 0;
    if (g_branch == BRANCH_SKIPPED) {
        g_listing_saved = EXPAND_COMMENT;
    } else {
        g_listing_saved = g_listing_status;
    }
    LISTING_STATUS &= ~EXPAND_KEEP_FIELD;
}

// R26's original reads the kind from memory at each test, which VC4.0 at
// /O2 does only for a volatile read.
#if SHC_VC4
#define LISTING_KIND (*(volatile short *)&g_listing_kind)
#else
#define LISTING_KIND g_listing_kind
#endif

void SHC_CDECL set_listing_flags(void)
{
    char flags = 0;

    if (g_branch == BRANCH_SKIPPED) {
        flags |= LISTING_SKIPPED;
    }
    if (LISTING_KIND == LISTING_KIND_CALL) {
        flags |= LISTING_CALL;
    }
    if (LISTING_KIND == LISTING_KIND_DEFINITION) {
        flags |= LISTING_DEFINITION;
    }
    if (g_macro_depth >= 1 || g_awhile_depth >= 1 || g_arepeat_depth >= 1) {
        flags |= LISTING_EXPANSION;
    }
    if (LISTING_KIND == LISTING_KIND_UNTESTED) {
        flags |= LISTING_UNTESTED;
    }
    g_listing_flags = flags;
}

void SHC_CDECL set_listing_label(void)
{
    char right, left, prefix;
    const asmsh_source *entry;

    prefix = ' ';
    right = ' ';
    left = ' ';
    if (g_source) {
        entry = g_source;
        if (entry->kind == SOURCE_ITERATION) {
            if (g_branch == BRANCH_SKIPPED) {
                prefix = ' ';
#if SHC_VC4
                // The prefix is 'C' either way. Both originals' code still
                // reads the iteration's depth to test it.
            } else if (g_iteration->depth < g_conditional_depth) {
                prefix = 'C';
#endif
            } else {
                prefix = 'C';
            }
        } else if (entry->kind == SOURCE_MACRO) {
            if (g_branch == BRANCH_SKIPPED) {
                prefix = ' ';
            } else {
                if (g_macro_call->depth < g_conditional_depth) {
                    prefix = 'C';
                } else {
                    prefix = 'M';
                }
            }
        } else if (entry->kind == SOURCE_UNUSED) {
            prefix = 'S';
        } else if (g_include_level) {
            if (g_branch == BRANCH_SKIPPED) {
                prefix = ' ';
            } else if (g_include_depths[g_include_level] <
                       g_conditional_depth) {
                prefix = 'C';
            } else {
                prefix = 'I';
                if (g_include_level >= LABEL_TWO_DIGITS) {
                    left = (char)((char)(g_include_level / 10) + '0');
                    right = (char)((char)(g_include_level % 10) + '0');
                } else {
                    left = (char)((char)g_include_level + '0');
                    right = ' ';
                }
            }
        } else if (g_conditional_depth && g_branch != BRANCH_SKIPPED) {
            prefix = 'C';
        }
    }
    g_listing_label[0] = prefix;
    g_listing_label[1] = left;
    g_listing_label[2] = right;
}

void SHC_CDECL finish_source_line(void)
{
    int code = 0;

    if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE) {
        if (g_operation) {
            code = g_operation->directive.code;
            if (code >= DIRECTIVE_MACRO) {
                finish_listing_event();
            }
        }
    } else if ((signed char)g_statement_kind == STATEMENT_MACRO_CALL) {
        finish_listing_event();
    }
}
