// The register cache's two writers.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL record_variable_in_register(shcgen_node *node, short reg)
{
    shcgen_reg_content *contents;
    int is_fpr;
    short can_record;
    int is_r0_candidate;
    short abs_lreg;
    const shcgen_lreg_entry *entry;
    shcgen_reg_content *slot;

    if (SHCGEN_CACHE_USES_FPR(node->type) && reg >= SHC_REG_FR0 &&
        reg <= SHC_REG_FR3) {
        contents = g_fpr_contents;
        is_fpr = 1;
        reg = (short)(reg - SHC_REG_FR0);
    } else {
        contents = g_gpr_contents;
        is_fpr = 0;
    }
    can_record = 0;
    is_r0_candidate = 0;
    if (g_content_hit != 0 || node->op != SHCGEN_IL_ID ||
        (node->type & SHCGEN_TY_VOLATILE) != 0) {
        return;
    }
    // This test lets FR0 to FR3 through in either bank. Only the FPR bank has
    // mapped them to slots 0 to 3. For a node of the GPR bank, they would index
    // past the end of g_gpr_contents. The originals bound a slot by
    // SHCGEN_CACHE_SLOTS - 1. With reg >= SHCGEN_CACHE_SLOTS, 2 of VC4.1's 530
    // bytes differ in R26. With VC6, 333 of 499 bytes differ.
    if ((reg < SHC_REG_FR0 || reg > SHC_REG_FR3) &&
        (reg < 0 || reg > SHCGEN_CACHE_SLOTS - 1)) {
        return;
    }
    // A REG entry with a negative reg gives its variable a frame slot.
    abs_lreg = (short)SHCGEN_ABS_INDEX((int)node->lreg);
    if (node->lreg != 0) {
        entry = g_lreg_table;
        while (entry->lreg != 0 && entry->lreg != abs_lreg) {
            entry++;
        }
        if (entry->lreg != 0) {
            if (g_r0_candidate != 0 && g_r0_candidate->symx == node->symx &&
                g_r0_candidate->lreg == entry->lreg) {
                can_record = 1;
                is_r0_candidate = 1;
            } else if (entry->reg < 0) {
                can_record = 1;
            }
        }
    } else {
        can_record = 1;
    }
    if (can_record == 1 &&
        (is_r0_candidate == 1 ||
         (node->desc->value.type & SHC_EA_MODE_MASK) != SHC_EA_REG)) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (SHCGEN_EVICT_BEFORE_INVALIDATE(1)) {
            evict_oldest_register_content(contents);
        }
#endif
        if (is_fpr) {
            invalidate_register_contents(1U << (reg + SHC_REG_FR0));
        } else {
            invalidate_register_contents(1U << reg);
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (!SHCGEN_EVICT_BEFORE_INVALIDATE(1)) {
            evict_oldest_register_content(contents);
        }
#else
        evict_oldest_register_content(contents);
#endif
        slot = &contents[reg];
        slot->value = (int)node->symx;
        slot->u.lreg = abs_lreg;
        slot->type = node->type;
        slot->stamp = g_stmt_serial;
        slot->flags = 0;
        // Where reg is R0, slot points to contents[0]. With contents[0]
        // accessed through slot, VC4.1's function has 526 bytes, not 530, in
        // R26. With VC6, 12 of 499 bytes differ.
        if (is_r0_candidate && reg == SHC_REG_R0) {
            contents[0].flags |= SHCGEN_CACHE_R0_CANDIDATE;
        }
        if (is_fpr) {
            node->desc->fcached_regs |= (unsigned short)(1 << reg);
        } else {
            node->desc->cached_regs |= (unsigned short)(1 << reg);
        }
        // As in the original, an FPR's bit goes to node again, not to the
        // parent.
        if (node->parent != 0 && node->parent->desc != 0) {
            if (is_fpr) {
                node->desc->fcached_regs |= (unsigned short)(1 << reg);
            } else {
                node->parent->desc->cached_regs |= (unsigned short)(1 << reg);
            }
        }
    }
}

void SHC_CDECL record_constant_in_register(shcgen_ea *value, short reg,
                                           shcgen_node *node)
{
    shcgen_reg_content *contents;
    int is_fpr;
    shcgen_reg_content *slot;

    if (SHCGEN_CACHE_USES_FPR(node->type) && reg >= SHC_REG_FR0 &&
        reg <= SHC_REG_FR3) {
        contents = g_fpr_contents;
        is_fpr = 1;
        reg = (short)(reg - SHC_REG_FR0);
    } else {
        contents = g_gpr_contents;
        is_fpr = 0;
    }
    // While g_content_hit is set, the slot keeps the stamp of its first write.
    // A later hit then reserves the register from that stamp on. A slot's
    // bound is SHCGEN_CACHE_SLOTS - 1, as in record_variable_in_register. With
    // reg >= SHCGEN_CACHE_SLOTS, 2 of VC4.1's 442 bytes differ in R26. With
    // VC6, 309 of 423 bytes differ.
    if (reg > SHCGEN_CACHE_SLOTS - 1 || reg < 0 || g_content_hit != 0) {
        return;
    }
    slot = &contents[reg];
    if ((slot->flags & SHCGEN_CACHE_CONSTANT) != 0 &&
        slot->value == value->disp && SHCGEN_CACHE_LABELS_MATCH(*slot, value) &&
        slot->stamp == g_stmt_serial) {
        return;
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (SHCGEN_EVICT_BEFORE_INVALIDATE(2)) {
        evict_oldest_register_content(contents);
    }
#endif
    if (is_fpr) {
        invalidate_register_contents(1U << (reg + SHC_REG_FR0));
    } else {
        invalidate_register_contents(1U << reg);
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (!SHCGEN_EVICT_BEFORE_INVALIDATE(2)) {
        evict_oldest_register_content(contents);
    }
#else
    evict_oldest_register_content(contents);
#endif
    slot->value = value->disp;
    // A list whose first label is zero is a plain displacement, whatever
    // follows. The slot keeps no list for it.
    if (SHCGEN_EA_LAB0(value) != 0) {
        slot->u.labels = copy_label_ref_list(value->labels);
    } else {
        slot->u.labels = 0;
    }
    slot->stamp = g_stmt_serial;
    // VC6 builds R04 and later only with this slot indexed again. Through
    // slot, 18 of its 423 bytes differ. VC4.1 builds the earlier originals
    // either way.
    contents[reg].flags = SHCGEN_CACHE_CONSTANT;
    if (is_fpr) {
        node->desc->fcached_regs |= (unsigned short)(1 << reg);
    } else {
        node->desc->cached_regs |= (unsigned short)(1 << reg);
    }
    // As in record_variable_in_register, the parent gets no FPR's bit.
    if (node->parent != 0 && node->parent->desc != 0) {
        if (is_fpr) {
            node->desc->fcached_regs |= (unsigned short)(1 << reg);
        } else {
            node->parent->desc->cached_regs |= (unsigned short)(1 << reg);
        }
    }
}
