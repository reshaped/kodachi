// The handler for a constant.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_memory.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Whether the current expression has reused a register cache slot. VC6 builds
// R04 to R13 only with the flag tested as a signed char. From the plain test,
// 81 of the 750 bytes of prepare_constant_node differ.
#define CONTENTS_IN_USE(entry)                                                 \
    ((signed char)((entry).flags & SHCGEN_CACHE_IN_USE) != 0)

void SHC_CDECL prepare_constant_node(shcgen_node *node)
{
    shcgen_label_ref *ref;
    shcgen_node *parent;
    shcgen_tmpl_header *parent_tmpl;
    shcgen_node_desc *desc;
    int hit_to_keep;
    short reg;
    int position;

    // A pointer constant with a nonzero val2 is symbol val2's address plus val.
    // A double's val2 is its second word, which value.labels carries.
    if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER &&
        node->val2 != 0) {
        node->desc->opnd_class = SHCGEN_OPND_OTHER;
        ref = alloc_zeroed(sizeof(shcgen_label_ref));
        fill_ea(&node->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0, node->val,
                ref);
        node->desc->value.labels->lab0 =
            (short)(node->val2 + SHCGEN_SYMBOL_BIAS);
    } else {
        if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
            fill_ea(
                &node->desc->value, SHCGEN_EA_DOUBLE_IMMEDIATE, -1, -1, 0,
                node->val,
                (shcgen_label_ref *)(unsigned long)(unsigned int)node->val2);
        } else {
            fill_ea(&node->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0, node->val,
                    0);
        }
        node->desc->opnd_class = SHCGEN_OPND_CONSTANT;
    }
    node->desc->emit_flags |= SHCGEN_SKIP_TEMPLATE;
    parent = node->parent;
    hit_to_keep = g_content_hit;
    // A hit cuts the register's free ranges at its slot's stamp. They stay cut
    // even where node keeps the immediate after all.
    reg = reuse_register_holding_constant(&node->desc->value,
                                          (signed char)node->type);
    position = operand_index(node);
    if (parent->desc != 0 && reg != -1 &&
        (node->desc->selection_flags & SHCGEN_NO_CONST_REUSE) == 0) {
        parent_tmpl = parent->desc->tmpl;
        if (parent_tmpl != 0) {
            if (position == 1 &&
                (parent_tmpl->flags2 & SHCGEN_TMPL_KEEP_FIRST_CONSTANT) != 0) {
                goto restore;
            }
            if (position == 2 &&
                (parent_tmpl->flags2 & SHCGEN_TMPL_KEEP_SECOND_CONSTANT) != 0) {
                goto restore;
            }
            if ((parent_tmpl->flags2 & SHCGEN_TMPL_KEEP_PENULTIMATE_CONSTANT) !=
                    0 &&
                position == count_operands(parent) - 1) {
                goto restore;
            }
        }
        if (position == 2 &&
            (SHCGEN_FPU_LEVEL() == 0 ||
             (node->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_FLOAT) &&
            (parent->op == SHCGEN_IL_ADD || parent->op == SHCGEN_IL_SUB)) {
            desc = parent->child->desc;
            if ((desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE &&
                desc->value.labels != 0) {
                goto restore;
            }
            if ((desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_REG
#if defined(SHC_SF3)
                && !shcgen_narrow_const(parent->type)
#endif
            ) {
                goto restore;
            }
        }
        hit_to_keep = g_content_hit;
        fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
        // The first operand to take a cached register owns it, as a TEMP, and
        // marks the slot IN_USE. An operand that finds the slot IN_USE takes
        // the register as FIXED, busy but not its own.
        if (reg >= SHC_REG_FR0 && reg <= SHC_REG_FR3 &&
            CONTENTS_IN_USE(g_fpr_contents[reg - SHC_REG_FR0])) {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            SHCGEN_USE_FR(node->desc, reg);
        } else if (reg >= 0 && reg <= SHCGEN_CACHE_SLOTS - 1 &&
                   CONTENTS_IN_USE(g_gpr_contents[reg])) {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            SHCGEN_USE_GPR(node->desc, reg);
        } else {
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
            if (reg >= SHC_REG_FR0 && reg <= SHC_REG_FR3) {
                SHCGEN_TAKE_TEMP_FR(node->desc, reg);
                g_fpr_contents[reg - SHC_REG_FR0].flags |= SHCGEN_CACHE_IN_USE;
            } else {
                SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
                g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
            }
        }
        // In the other bank's mask, reg's bit is 16 to 19, and the unsigned
        // short drops it.
        node->desc->reused_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
        // VC4.1 builds the originals of R32 to R03 only with node->desc held in
        // desc here. Through node->desc, 4 of their 769 bytes differ. No count
        // of names above the function makes it match.
        desc = node->desc;
        desc->freused_regs |= (unsigned short)SHCGEN_REG_BIT(reg - SHC_REG_FR0);
    }
restore:
    g_content_hit = hit_to_keep;
}
