// Shared pre-5.0 SHCGEN rules:
// GEN_TST_R0, GEN_MUL_L, GEN_R0VAR, GEN_RELOAD, GEN_EVICT_ORDER,
// GEN_MEM_INDEX, and GEN_CHAIN_SCRATCH_R0 (bit 1).
#include "shc_v4_profile.h"
#include "shcgen_r0.h"
#include "shcgen_v4_rules.h"

int g_shcgen_r0var_reserved;

int shcgen_tst_r0(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_TST_R0", 1);
    }
    return cached;
}

int shcgen_mul_l(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_MUL_L", 5);
    }
    return cached;
}

int shcgen_r0var(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_R0VAR", 2);
    }
    return cached;
}

int shcgen_r0var_statement(int count, int symx)
{
    int k = shcgen_r0var();
    int drop;

    g_shcgen_r0var_reserved = 0;
    if (count < 0) {
        return 0;
    }
    drop = (k == 2 || k == 5 || k == 6 || k == 7 || (k == 8 && symx > 0) ||
            (k == 9 && symx < 0) || ((k == 3 || k == 4) && count < k - 1));
    if (drop && k == 5) {
        g_shcgen_r0var_reserved = 2;
    }
    if (drop && k == 6) {
        g_shcgen_r0var_reserved = 1;
    }
    if (drop && k == 7) {
        g_shcgen_r0var_reserved = 3;
    }
    return drop;
}

short shcgen_r0var_slot_pref(shcgen_node *node, short pref)
{
    shcgen_node *parent;

    if (g_shcgen_r0var_reserved != 3 || (pref & SHCGEN_R0_MASK) == 0) {
        return pref;
    }
    parent = node->parent;
    if (parent == 0 || parent->op != SHCGEN_IL_ADD) {
        return pref;
    }
    if (parent->child == node && node->next != 0 &&
        classify_indexed_address_operands(node, node->next) !=
            SHCGEN_INDEX_NONE) {
        return pref;
    }
    if (shcgen_r0var() == 7 &&
        !(parent->parent != 0 && parent->parent->op == SHCGEN_IL_ASTER)) {
        return pref;
    }
    return (short)(pref & ~SHCGEN_R0_MASK);
}

int shcgen_reload_last_use(const shcgen_node *node)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_RELOAD", 1);
    }
    if (cached == 0 || node->lreg >= 0 ||
        (unsigned short)node->lreg == SHCGEN_LREG_LAST_REGISTER) {
        return 0;
    }
    return 1;
}

int shcgen_evict_order(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_EVICT_ORDER", 1);
    }
    return cached;
}

static int mem_index_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
#if defined(SHC_SATURN)
        int dflt = 31;
#else
        int dflt = 27;
#endif
        cached = shc_v4_env_int("GEN_MEM_INDEX", dflt);
    }
    return cached;
}

int shcgen_mem_index_plain(const shcgen_node *left, const shcgen_node *right,
                           int other)
{
    int mode = mem_index_mode();
    int bit = 0;

    if (other == SHCGEN_ADDR_REG) {
        bit = 1;
    } else if (other == SHCGEN_ADDR_SYMBOL) {
        bit = 2;
    } else if (other == SHCGEN_ADDR_MEMORY) {
        bit = 4;
    } else if (other == SHCGEN_ADDR_R0) {
        bit = 8;
    } else if (other == SHCGEN_ADDR_CONSTANT) {
        const shcgen_node *m = (left->op != SHCGEN_IL_CONST) ? left : right;
        if (m->op == SHCGEN_IL_ID && m->symx < 0 && m->lreg != 0) {
            bit = 16;
        }
    }
    return (mode & bit) != 0 ||
           (other == SHCGEN_ADDR_CONSTANT && shcgen_mem_number() != 0);
}

static int chain_scratch_setting(void)
{
    static int cached = -1;

    if (cached < 0) {
#if defined(SHC_SATURN)
        int dflt = 1;
#else
        int dflt = 3;
#endif
        cached = shc_v4_env_int("GEN_CHAIN_SCRATCH_R0", dflt);
    }
    return cached;
}

signed char shcgen_chain_scratch_reg(void)
{
    return ((chain_scratch_setting() & 1) != 0 && !shcgen_chain_keeps_r1())
               ? SHC_REG_R0
               : SHC_REG_R1;
}

unsigned short shcgen_chain_jump_regs(unsigned short mask)
{
    return shcgen_chain_scratch_reg() == SHC_REG_R0 ? SHCGEN_R0_MASK : mask;
}
