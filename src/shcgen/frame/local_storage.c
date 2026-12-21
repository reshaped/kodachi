#include "shcgen_addr.h"
#include "shcgen_frame.h"

// The scope's symbol, a block's count of slots, and the local at hand with its
// type.
#define SCOPE_SYMBOL g_symbol_table[SHCGEN_ABS_INDEX((int)(short)block_symno)]
#define SCOPE_SLOTS(block)                                                     \
    ((int)(sizeof(block)->symno / sizeof(block)->symno[0]))
#define LOCAL_SYMBOL g_symbol_table[SHCGEN_ABS_INDEX((int)entry_symno)]
#define LOCAL_KIND (local_type & SHCGEN_TY_KIND_MASK)
#define LOCAL_BASE (local_type & SHCGEN_TY_BASE_MASK)

// From R04 on, VC6 reads only the low word of block_symno when the caller
// promotes it to int.
void SHC_CDECL assign_block_local_storage(short block_symno, int frame_offset)
{
    unsigned short saved_fpr_mask;
    int saved_gpr_mask;
    shcgen_local_block *locals;
    shcgen_ea *home;
    short slot;
    shcgen_child_block *children;
    short child_slot;
    short entry_symno;
    short local_type;
    short reg;

    saved_gpr_mask = (short)g_var_gpr_mask;
    saved_fpr_mask = g_var_fpr_mask;
    // When optimizing without g_no_reg_ranges, integer, float and pointer
    // locals get no home here. Nor do an SH-4's doubles, from R26 on.
    // assign_lreg_storage places their logical registers, spills included.
    // Every other local but a block static gets a frame slot.
    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        for (locals = SCOPE_SYMBOL.detail.locals; locals != 0;
             locals = locals->next) {
            for (slot = 0; slot < SCOPE_SLOTS(locals); slot++) {
                entry_symno = locals->symno[slot];
                if (entry_symno == -1) {
                    break;
                }
                home = &LOCAL_SYMBOL.storage;
                local_type =
                    (unsigned short)(LOCAL_SYMBOL.type & (SHCGEN_TY_BASE_MASK |
                                                          SHCGEN_TY_UNSIGNED));
                if (LOCAL_KIND != SHCGEN_TY_INTEGER &&
                    LOCAL_BASE != SHCGEN_TY_FLOAT &&
                    LOCAL_BASE != SHCGEN_TY_POINTER &&
                    !(SHCGEN_DOUBLE_IN_REGS(g_request) &&
                      LOCAL_BASE == SHCGEN_TY_DOUBLE) &&
                    LOCAL_SYMBOL.sclass != SHCGEN_SCLASS_BLOCK_STATIC) {
                    LOCAL_SYMBOL.sclass = SHCGEN_SCLASS_AUTO;
                    frame_offset = allocate_local_frame_offset((int)entry_symno,
                                                               frame_offset);
                    fill_ea(home, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0,
                            frame_offset, 0);
                    g_assigned_symbol_count++;
                }
            }
        }
    } else {
        // Otherwise a register local that is neither volatile nor
        // address-taken gets the highest free register of its kind. A float
        // takes an R only where there is no FPU. Any other local but a block
        // static, and one with no register free, gets a frame slot.
        for (locals = SCOPE_SYMBOL.detail.locals; locals != 0;
             locals = locals->next) {
            for (slot = 0; slot < SCOPE_SLOTS(locals); slot++) {
                entry_symno = locals->symno[slot];
                if (entry_symno == -1) {
                    break;
                }
                home = &LOCAL_SYMBOL.storage;
                local_type =
                    (unsigned short)(LOCAL_SYMBOL.type & (SHCGEN_TY_BASE_MASK |
                                                          SHCGEN_TY_UNSIGNED));
                if (SHCGEN_DOUBLE_IN_REGS(g_request) &&
                    LOCAL_SYMBOL.sclass == SHCGEN_SCLASS_REGISTER &&
                    LOCAL_BASE == SHCGEN_TY_DOUBLE &&
                    (LOCAL_SYMBOL.type & SHCGEN_TY_VOLATILE) == 0 &&
                    locals->address_taken[slot] == 0 &&
                    (reg = alloc_variable_fr_pair(SHC_REG_DR4)) != -1) {
                    fill_ea(home, SHC_EA_REG, reg, -1, 0, 0, 0);
                    g_assigned_symbol_count++;
                } else if (SHCGEN_FPU_LEVEL() != 0 &&
                           LOCAL_SYMBOL.sclass == SHCGEN_SCLASS_REGISTER &&
                           LOCAL_BASE == SHCGEN_TY_FLOAT &&
                           (LOCAL_SYMBOL.type & SHCGEN_TY_VOLATILE) == 0 &&
                           locals->address_taken[slot] == 0 &&
                           (reg = alloc_variable_fr(SHC_REG_FR4)) != -1) {
                    fill_ea(home, SHC_EA_REG, reg, -1, 0, 0, 0);
                    g_assigned_symbol_count++;
                } else if (LOCAL_KIND != SHCGEN_TY_STRUCT &&
                           LOCAL_KIND != SHCGEN_TY_ARRAY &&
                           (LOCAL_KIND == SHCGEN_TY_INTEGER ||
                            LOCAL_BASE == SHCGEN_TY_FLOAT ||
                            LOCAL_BASE == SHCGEN_TY_POINTER) &&
                           !(SHCGEN_FPU_LEVEL() != 0 &&
                             LOCAL_BASE == SHCGEN_TY_FLOAT) &&
                           !(SHCGEN_DOUBLE_IN_REGS(g_request) &&
                             LOCAL_BASE == SHCGEN_TY_DOUBLE) &&
                           LOCAL_SYMBOL.sclass == SHCGEN_SCLASS_REGISTER &&
                           (LOCAL_SYMBOL.type & SHCGEN_TY_VOLATILE) == 0 &&
                           locals->address_taken[slot] == 0 &&
                           (reg = alloc_variable_gpr(SHC_REG_R4)) != -1) {
                    fill_ea(home, SHC_EA_REG, reg, -1, 0, 0, 0);
                    g_assigned_symbol_count++;
                } else if (LOCAL_SYMBOL.sclass != SHCGEN_SCLASS_BLOCK_STATIC) {
                    LOCAL_SYMBOL.sclass = SHCGEN_SCLASS_AUTO;
                    frame_offset = allocate_local_frame_offset((int)entry_symno,
                                                               frame_offset);
                    fill_ea(home, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0,
                            frame_offset, 0);
                    g_assigned_symbol_count++;
                }
            }
        }
    }
    if (g_frame_end > frame_offset) {
        g_frame_end = frame_offset;
    }
    // Each child scope starts at this scope's frame end, so siblings share
    // frame space. They share registers too, since each call puts
    // g_var_gpr_mask and g_var_fpr_mask back as it found them.
    for (children = SCOPE_SYMBOL.info.children; children != 0;
         children = children->next) {
        for (child_slot = 0; child_slot < SCOPE_SLOTS(children); child_slot++) {
            entry_symno = children->symno[child_slot];
            if (entry_symno == -1) {
                break;
            }
            assign_block_local_storage(entry_symno, frame_offset);
        }
    }
    g_var_fpr_mask = saved_fpr_mask;
    g_var_gpr_mask = (unsigned short)saved_gpr_mask;
}
