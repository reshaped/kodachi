// The stack of FPSCR.PR states that a branch saves and its paths restore.
#include "shcgen_frame.h"
#include "shcgen_memory.h"

void SHC_CDECL push_fpscr_pr_state(void)
{
    shcgen_fpscr_save *save;

    save = alloc_zeroed(sizeof *save);
    save->prev = g_fpscr_pr_stack;
    g_fpscr_pr_stack = save;
    save->fpscr_pr = g_fpscr_pr;
}

void SHC_CDECL pop_fpscr_pr_state(void)
{
    shcgen_fpscr_save *save;

    save = g_fpscr_pr_stack;
    g_fpscr_pr_stack = g_fpscr_pr_stack->prev;
    pool_free(save, sizeof *save);
}

void SHC_CDECL restore_fpscr_pr_state(void)
{
    g_fpscr_pr = g_fpscr_pr_stack->fpscr_pr;
}
