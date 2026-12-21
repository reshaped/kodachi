#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_emit.h"
#include "shcgen_select.h"

void SHC_CDECL record_operand_copy_in_register(shcgen_node *node,
                                               shcgen_tmpl_header *tmpl,
                                               short reg,
                                               unsigned short opnd_code,
                                               shcgen_node *operand)
{
    shcgen_tmpl_entry *entry;
    shcgen_tmpl_entry *first;
    unsigned short op;
    shcgen_ea *opnd1;
    shcgen_ea *opnd2;
    shcgen_ea *opnd3;
    unsigned int written;

    if (reg == -1) {
        return;
    }
    // VC6 builds R04 and later only with both read from tmpl, and VC4.1 the
    // earlier releases only with entry copied from first.
#if SHC_VC6
    entry = tmpl->entries;
    first = tmpl->entries;
#else
    first = tmpl->entries;
    entry = first;
#endif
    while (entry->op != SHCGEN_TEMPLATE_END) {
        entry++;
    }
    // Step back to the entry after the last copy, or to the first entry where
    // there is none. The originals then step one entry before it, a pointer
    // that C leaves undefined, and the native build doesn't.
#if defined(_MSC_VER)
    for (entry--; entry >= first; entry--) {
        if (SHCGEN_COPIES_VALUE(entry, opnd_code)) {
            break;
        }
    }
    entry++;
#else
    while (entry != first && !SHCGEN_COPIES_VALUE(entry - 1, opnd_code)) {
        entry--;
    }
#endif
    for (; reg != -1 && entry->op != SHCGEN_TEMPLATE_END; entry++) {
        op = entry->op;
        // A jump or a label has a label number first, not an operand.
        if ((op >= SHC_OP_JUMP && op <= SHC_OP_JUMPF) || op == SHC_OP_LABEL) {
            opnd1 = 0;
        } else if (op == SHC_OP_CALL) {
            opnd1 =
                make_call_routine_operand((unsigned int)entry->opnd[0], node);
        } else {
            opnd1 = make_template_operand(node, entry->opnd[0],
                                          g_template_extra_operands);
        }
        opnd2 = make_template_operand(node, entry->opnd[1],
                                      g_template_extra_operands);
        opnd3 = make_template_operand(node, entry->opnd[2],
                                      g_template_extra_operands);
        // op holds entry->op, but both compilers build the originals only with
        // entry->op read again. With op passed, VC4.1's function has 464 bytes,
        // not 457. VC6's function has 442, not 428.
        written =
            invalidate_regs_written_by_entry(entry->op, opnd1, opnd2, opnd3);
        free_ea(opnd1);
        free_ea(opnd2);
        free_ea(opnd3);
        if ((written & SHCGEN_UNSIGNED_REG_BIT(reg)) != 0) {
            reg = -1;
        }
    }
    if (reg != -1) {
        if (operand->op == SHCGEN_IL_ID) {
            forget_cached_variable(operand);
            record_variable_in_register(operand, reg);
        } else {
            record_constant_in_register(&operand->desc->value, reg, operand);
        }
    }
}
