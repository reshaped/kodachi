// Sega Saturn SHCGEN rules:
// GEN_MEM_NUMBER, GEN_READ_R0, and GEN_BIT_R0.
#include "shc_v4_profile.h"
#include "shcgen_v4_rules.h"

int shcgen_mem_number(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_MEM_NUMBER", 1);
    }
    return cached;
}

static int read_r0_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt =
            (prof == SHC_PROFILE_SBL601 || prof == SHC_PROFILE_FFS) ? 2 : 1;
        cached = shc_v4_env_int("GEN_READ_R0", dflt);
    }
    return cached;
}

static int r0_operand(const shcgen_node *x)
{
    return x->op != SHCGEN_IL_CONST &&
           (x->op != SHCGEN_IL_ID || x->desc->need_regs != 0);
}

int shcgen_read_r0(const shcgen_node *node)
{
    const shcgen_node *sum;
    const shcgen_node *a;
    int mode = read_r0_mode();

    if (mode == 0) {
        return 0;
    }
    if (node->parent != 0 && node->parent->op == SHCGEN_IL_ASSIGN &&
        node->parent->child == node) {
        return 0;
    }
    sum = node->child;
    if (sum == 0 || (sum->op != SHCGEN_IL_ADD && sum->op != SHCGEN_IL_SUB)) {
        return 0;
    }
    a = sum->child;
    if (a == 0 || a->next == 0 || !r0_operand(a) || !r0_operand(a->next)) {
        return 0;
    }
    if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
        (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||
        (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
        return 1;
    }
    return mode == 2 &&
           ((a->op == SHCGEN_IL_ID && a->desc->need_regs != 0) ||
            (a->next->op == SHCGEN_IL_ID && a->next->desc->need_regs != 0));
}

int shcgen_bit_r0(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_BIT_R0", 1);
    }
    return cached;
}
