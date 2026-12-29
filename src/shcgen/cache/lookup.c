#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_reg_file.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

short SHC_CDECL reuse_register_holding_constant(shcgen_ea *value,
                                                unsigned char type)
{
    shcgen_reg_content *contents;
    short reg;
    int is_fpr;

    if ((value->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE) {
        // Each bank has a search of its own, as in the originals. With one
        // search after the bank is chosen, VC4.1's function has 255 bytes, not
        // 354, in R26. VC6's function has 240, not 325.
        if (SHCGEN_CACHE_USES_FPR(type)) {
            contents = g_fpr_contents;
            is_fpr = 1;
            for (reg = 0; reg < SHCGEN_CACHE_SLOTS; reg++) {
                if (SHCGEN_CACHE_MATCHES_CONSTANT(contents[reg], value)) {
                    break;
                }
            }
        } else {
            contents = g_gpr_contents;
            is_fpr = 0;
            for (reg = 0; reg < SHCGEN_CACHE_SLOTS; reg++) {
                if (SHCGEN_CACHE_MATCHES_CONSTANT(contents[reg], value)) {
                    break;
                }
            }
        }
        if (reg >= SHCGEN_CACHE_SLOTS) {
            reg = -1;
        } else {
            truncate_free_ranges_at_serial(reg, contents[reg].stamp, contents);
            g_content_hit = 1;
            if (is_fpr) {
                reg = (short)(reg + SHC_REG_FR0);
            }
        }
    } else {
        reg = -1;
    }
    return reg;
}

short SHC_CDECL reuse_register_holding_variable(shcgen_node *node)
{
    shcgen_reg_content *contents;
    short reg;
    int is_fpr;
    short abs_lreg;

    if (SHCGEN_CACHE_USES_FPR(node->type)) {
        contents = g_fpr_contents;
        is_fpr = 1;
    } else {
        contents = g_gpr_contents;
        is_fpr = 0;
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (shcgen_reload_last_use(node)) {
        return -1;
    }
#endif
    abs_lreg = (short)SHCGEN_ABS_INDEX((int)node->lreg);
    // When node->lreg is 0, so is abs_lreg. One search would do, but the
    // originals make both. With the second alone, VC4.1's function has 277
    // bytes, not 333, in R26. VC6's function has 272, not 332.
    if (node->lreg == 0) {
        for (reg = 0; reg < SHCGEN_CACHE_SLOTS; reg++) {
            if (SHCGEN_CACHE_MATCHES_VARIABLE(contents[reg], node, 0)) {
                break;
            }
        }
    } else {
        for (reg = 0; reg < SHCGEN_CACHE_SLOTS; reg++) {
            if (SHCGEN_CACHE_MATCHES_VARIABLE(contents[reg], node, abs_lreg)) {
                break;
            }
        }
    }
    if (reg >= SHCGEN_CACHE_SLOTS) {
        reg = -1;
    } else {
        if (SHCGEN_CACHE_TRIMS_RANGE(contents, reg, node, abs_lreg)) {
            truncate_free_ranges_at_serial(reg, contents[reg].stamp, contents);
        }
        g_content_hit = 1;
        if (is_fpr) {
            reg = (short)(reg + SHC_REG_FR0);
        }
    }
    return reg;
}
