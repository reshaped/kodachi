// The stack of what lines come from: files, macro calls and iterations.
#include "asmsh_diagnostic.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_source.h"

void SHC_CDECL pop_source(void)
{
    void *source;

    if (g_source_kind == SOURCE_MACRO) {
        release_macro_call();
    }
    source = g_source;
    g_source = g_source->parent;
    // Both originals test source, which the line above has read through.
    // Without the test, R10's code is 10 bytes shorter and R26's 4.
    if (source) {
        release_block(BLOCK_SOURCE, &source);
    }
    if (!g_source) {
        g_source_kind = SOURCE_NONE;
        finish_sources();
    } else {
        g_source_kind = g_source->kind;
        if (g_source_kind == SOURCE_MACRO) {
            g_macro_call = g_source->context;
        } else if (g_source_kind == SOURCE_ITERATION) {
            g_iteration = g_source->context;
        } else {
            g_file_context = g_source->context;
        }
    }
    check_nested_source();
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original jumps to this return, which VC4.0 at /Od builds only
    // when the return is written.
    return;
#endif
}

void SHC_CDECL finish_sources(void)
{
    if (!g_sources_finished) {
        if (g_macro_call) {
            report_preprocessor_error(PP_ILLEGAL_END_POSITION_621);
        }
        if (g_open_groups) {
            report_preprocessor_error(PP_INTERNAL_ERROR_661);
        }
        if (g_include_level > 0) {
            report_preprocessor_error(PP_ILLEGAL_END_POSITION_663);
        }
        if (g_conditionals) {
            if (g_branch == BRANCH_ASSEMBLED) {
                report_preprocessor_error(PP_ILLEGAL_END_POSITION_662);
            } else {
                report_preprocessor_error(PP_ILLEGAL_END_POSITION_664);
            }
        }
        g_sources_finished = 1;
    }
}

int SHC_CDECL push_source(short kind)
{
    asmsh_source *source;
    UNUSED_LOCAL(char unread_before[32]);
    UNUSED_LOCAL(int unread_after[2]);

    source = acquire_block(BLOCK_SOURCE);
    if (kind == SOURCE_MACRO) {
        source->context = g_macro_call;
        g_iteration = NULL;
    } else if (kind == SOURCE_ITERATION) {
        source->context = g_iteration;
        g_macro_call = NULL;
    } else {
        g_macro_call = NULL;
        g_iteration = NULL;
    }
    source->parent = g_source;
    g_source = source;
    g_source_kind = kind;
    g_source->kind = kind;
    g_source->ended = 0;
    check_nested_source();
    return 0;
}

void SHC_CDECL check_nested_source(void)
{
    asmsh_source *source;

    if (g_source) {
        source = g_source->parent;
        g_iteration_in_macro = 0;
        while (source) {
            if (source->kind == SOURCE_ITERATION) {
                source = source->parent;
            } else {
                if (source->kind == SOURCE_MACRO) {
                    g_iteration_in_macro = 1;
                }
                source = NULL;
            }
        }
    } else {
        g_iteration_in_macro = 0;
    }
}
