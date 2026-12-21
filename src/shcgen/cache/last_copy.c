#include "shcgen_cache.h"

void SHC_CDECL record_last_operand_copy_in_register(shcgen_node *node,
                                                    shcgen_tmpl_header *tmpl,
                                                    short left_reg,
                                                    short right_reg,
                                                    shcgen_node *operand)
{
    shcgen_tmpl_entry *entry;
    unsigned short opnd_code;
    short reg;

    SHCGEN_HOST_INIT(opnd_code, 0);
    reg = -1;
    if (left_reg != -1 || right_reg != -1) {
        entry = tmpl->entries;
        while (entry->op != SHCGEN_TEMPLATE_END) {
            entry++;
        }
        // With no copy in tmpl, the originals step one entry before
        // tmpl->entries, a pointer that C leaves undefined. The native build
        // stops at the first entry.
#if defined(_MSC_VER)
        for (entry--; entry >= tmpl->entries; entry--) {
#else
        while (entry > tmpl->entries) {
            entry--;
#endif
            if (SHCGEN_COPIES_VALUE(entry, SHCGEN_OPERAND_LEFT_VALUE)) {
                reg = left_reg;
                opnd_code = SHCGEN_OPERAND_LEFT_VALUE;
                break;
            }
            if (SHCGEN_COPIES_VALUE(entry, SHCGEN_OPERAND_RIGHT_VALUE)) {
                reg = right_reg;
                opnd_code = SHCGEN_OPERAND_RIGHT_VALUE;
                break;
            }
        }
        if (reg != -1) {
            record_operand_copy_in_register(node, tmpl, reg, opnd_code,
                                            operand);
        }
    }
}
