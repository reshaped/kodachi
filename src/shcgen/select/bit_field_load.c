// The template that loads a bit field.
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_select.h"

// After a one-bit field of a GBR section's symbol, three branches take unsigned
// fields that end at the low bit of a byte, a word or a longword, which a load
// of that width and a mask extract. BRANCH_TAKES(n, base) is whether a branch
// for base takes field n. Before R03, a field that mayn't be accessed base wide
// goes on to the later branches. From R03 on it stays, and where LOADS_AT fails
// it takes a template that loads at its own type's width.
#if SHC_RELEASE >= 5103
#define BRANCH_TAKES(n, base) 1
#define LOADS_AT(n, base) SHCGEN_FIELD_CAN_USE(n, base)
#else
#define BRANCH_TAKES(n, base) SHCGEN_FIELD_CAN_USE(n, base)
#define LOADS_AT(n, base) 1
#endif

shcgen_tmpl_header *SHC_CDECL select_bit_field_load_template(shcgen_node *node)
{
    shcgen_tmpl_header *tmpl;
    const shcgen_ea *operand;
    const shcgen_node_desc *desc;

    desc = node->child->desc;
    operand = SHCGEN_RESULT_EA(desc);

    if (SHCGEN_EA_MODE(operand) == SHCGEN_EA_DIRECT_MEMORY &&
        node->desc->bit_width == 1 && BRANCH_TAKES(node, SHCGEN_TY_CHAR) &&
        SHCGEN_IN_GBR_SECTION(operand)) {
        if (LOADS_AT(node, SHCGEN_TY_CHAR)) {
            tmpl = &g_tmpl_abqual008;
        } else if (SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_SHORT) {
            tmpl = &g_tmpl_abqual011;
        } else {
            tmpl = &g_tmpl_abqual012;
        }
    } else if (node->desc->bit_width <= 8 &&
               (((int)node->desc->bit_width + (int)node->desc->bit_offset) %
                8) == 0 &&
               BRANCH_TAKES(node, SHCGEN_TY_CHAR) &&
               !SHCGEN_SIGNED_OPERAND(node->type)) {
        // An update whose address is in a scratch register takes the
        // fallback, abqual005, instead.
        if (node->desc->usage == SHCGEN_USE_LOCATION &&
            SHCGEN_EA_IS_BASE_RELATIVE(operand) &&
            SHCGEN_IS_TEMP_REG(operand->base)) {
            tmpl = &g_tmpl_abqual005;
        } else {
            if (LOADS_AT(node, SHCGEN_TY_CHAR)) {
                tmpl = &g_tmpl_abqual001;
            } else if (SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_SHORT) {
                tmpl = &g_tmpl_abqual009;
            } else {
                tmpl = &g_tmpl_abqual010;
            }
        }
    } else if ((bit_field_byte_offset(node) & 1) == 0 &&
               node->desc->bit_width <= 16 &&
               (((int)node->desc->bit_width + (int)node->desc->bit_offset) %
                16) == 0 &&
               BRANCH_TAKES(node, SHCGEN_TY_SHORT) &&
               !SHCGEN_SIGNED_OPERAND(node->type)) {
        if (node->desc->usage == SHCGEN_USE_LOCATION &&
            SHCGEN_EA_IS_BASE_RELATIVE(operand) &&
            SHCGEN_IS_TEMP_REG(operand->base)) {
            if (LOADS_AT(node, SHCGEN_TY_SHORT)) {
                tmpl = &g_tmpl_abqual003;
            } else {
                tmpl = &g_tmpl_abqual013;
            }
        } else {
            if (LOADS_AT(node, SHCGEN_TY_SHORT)) {
                tmpl = &g_tmpl_abqual002;
            } else {
                tmpl = &g_tmpl_abqual010;
            }
        }
    } else if (node->desc->bit_width <= 32 &&
               (((int)node->desc->bit_offset + (int)node->desc->bit_width) %
                32) == 0 &&
               (SHCGEN_FLEXIBLE_FIELD_WIDTH(node) ||
                SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_INT ||
                SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_LONG) &&
               !SHCGEN_SIGNED_OPERAND(node->type)) {
        if (node->desc->usage == SHCGEN_USE_LOCATION &&
            SHCGEN_EA_IS_BASE_RELATIVE(operand) &&
            SHCGEN_IS_TEMP_REG(operand->base)) {
            tmpl = &g_tmpl_abqual007;
        } else {
            tmpl = &g_tmpl_abqual006;
        }
    } else if (node->desc->bit_width == 1 &&
               BRANCH_TAKES(node, SHCGEN_TY_CHAR) &&
               (node->desc->usage != SHCGEN_USE_LOCATION ||
                (!SHCGEN_EA_IS_BASE_RELATIVE(operand) ||
                 !SHCGEN_IS_TEMP_REG(operand->base)))) {
        if (LOADS_AT(node, SHCGEN_TY_CHAR)) {
            tmpl = &g_tmpl_abqual004;
        } else if (SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_SHORT) {
            tmpl = &g_tmpl_abqual011;
        } else {
            tmpl = &g_tmpl_abqual012;
        }
        // abqual004 lacks the SHCGEN_TMPL_SETS_CONDITION that abqual008,
        // abqual011 and abqual012 carry, so the condition is marked here.
        if (node->desc->usage == SHCGEN_USE_CONDITION) {
            node->desc->eval_flags |= SHCGEN_CONDITION_READY;
        }
    } else {
        tmpl = &g_tmpl_abqual005;
    }
    return tmpl;
}
