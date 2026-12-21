// Liveness across calls, runtime helpers and traps.
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

// In a flow mask R0 occupies bit 31 and FR15 occupies bit 0.
#define R0_BIT 0x80000000U
#define R0_TO_R3 0xf0000000U
#define R4_TO_R7 0x0f000000U
#define R8_TO_R14 0x00fe0000U
#define FR0_TO_FR3 0x0000f000U
#define FR4_TO_FR11 0x00000ff0U
#define FR12_TO_FR15 0x0000000fU
#define ARGUMENTS (R4_TO_R7 | FR4_TO_FR11)
#define CLOBBERED (R0_TO_R3 | FR0_TO_FR3 | ARGUMENTS)
#define PRESERVED (R8_TO_R14 | FR12_TO_FR15)

#define USE_AND_DEF(reg)                                                       \
    {                                                                          \
        ADD_FIXED_REGISTER(use, reg);                                          \
        ADD_FIXED_REGISTER(def, reg);                                          \
    }

void SHC_CDECL compute_call_register_use_def(shcpep_psd *rec, unsigned int *use,
#if SHC_VC6
                                             unsigned int *definition)
#else
                                             unsigned int *def)
#endif
{
    signed char reg;
    char no_saves;
    shcpep_symbol *symbol;
#if SHC_VC6
    unsigned int *def;
    unsigned int op;
    unsigned int **slot = &definition;
#endif

    no_saves = 0;
#if SHC_VC6
    // VC6 in R04 to R13 checks the opcode range before loading def into EDI. It
    // reuses that check for the switch and loads use after def. Direct use
    // loads def ahead of the branch.
    op = rec->op;
    if (op - SHC_OP_CALL > SHC_OP_TRAPA - SHC_OP_CALL) {
        return;
    }
    def = *slot;
    switch (op) {
#else
    switch (rec->op) {
#endif
    case SHC_OP_CALL:
        ADD_REGISTER(def, (signed char)rec->tmp);
        if (rec->u1.ea1->labels->lab0 <= SHCPEP_LAST_HELPER) {
            // A helper clobbers every input among R0 through R2.
            // Its address replaces tmp before the call, so a read of
            // tmp does not need the incoming value.
            for (reg = SHC_REG_R0; reg <= SHC_REG_R2; ++reg) {
                if ((signed char)rec->tmp == reg) {
                    continue;
                }
                if (macro_record_changes_register(rec, reg)) {
                    ADD_REGISTER(def, reg);
                }
                if (macro_record_references_register(rec, reg)) {
                    ADD_REGISTER(use, reg);
                    ADD_REGISTER(def, reg);
                }
            }
            if (rec->u1.ea1->labels->lab0 >= SHCPEP_HELPER_FTOD &&
                rec->u1.ea1->labels->lab0 <= SHCPEP_HELPER_FTOU) {
                if (macro_record_references_register(rec, SHC_REG_FR0)) {
                    USE_AND_DEF(SHC_REG_FR0);
                }
                if (macro_record_changes_register(rec, SHC_REG_FR0)) {
                    ADD_FIXED_REGISTER(def, SHC_REG_FR0);
                }
#if SHC_RELEASE >= 5026
            } else if (rec->u1.ea1->labels->lab0 == SHCPEP_HELPER_U2D) {
                if (macro_record_changes_register(rec, SHC_REG_DR0)) {
                    ADD_FIXED_REGISTER(def, SHC_REG_DR0);
                }
            } else if (rec->u1.ea1->labels->lab0 == SHCPEP_HELPER_D2U) {
                if (macro_record_references_register(rec, SHC_REG_DR0)) {
                    USE_AND_DEF(SHC_REG_DR0);
                }
#endif
            } else if (rec->u1.ea1->labels->lab0 ==
                           SHCPEP_HELPER_QUICK_STRCMP1 ||
                       rec->u1.ea1->labels->lab0 ==
                           SHCPEP_HELPER_SLOW_STRCMP1) {
                // STRCMP1 discards the first word just computed.
                use[0] = R4_TO_R7;
                def[0] = R0_TO_R3 | R4_TO_R7;
                ADD_REGISTER(def, (signed char)rec->tmp);
            }
            USE_AND_DEF(SHC_REG_SP);
            USE_AND_DEF(SHC_REG_PC);
            ADD_FIXED_REGISTER(def, SHC_REG_PR);
            USE_AND_DEF(SHCPEP_REG_MEMORY);
            return;
        }
        // The CALL case has already read the label, but the originals test
        // the operand and its label again. Without the tests, VC4.1's function
        // is 20 bytes shorter. Under VC6, 1366 or 1367 of its 1536 bytes
        // differ.
        symbol =
            find_label_symbol(rec->u1.ea1 != 0 && rec->u1.ea1->labels != 0 &&
                                      rec->u1.ea1->labels->lab0 != 0
                                  ? rec->u1.ea1->labels->lab0
                                  : 0);
        if (symbol != 0 && CALLEE_OMITS_SAVES(symbol)) {
            no_saves = 1;
        }
        // Fall through.
    case SHC_OP_BSR:
    case SHC_OP_JSR:
    case SHC_OP_BSRF:
        if (rec->op != SHC_OP_CALL && rec->op != SHC_OP_BSR) {
            ADD_REGISTER(use, rec->u1.ea1->base);
        }
        // Fall through.
    case SHC_OP_TRAPA:
        // create_symbol_record appends to a chain. A label created
        // earlier in this bucket can supply noregalloc in place of
        // the function's label. The bit makes every preserved
        // register both an input and a clobber.
        symbol = g_label_hash_table[g_current_node_list->labno %
                                    SHCPEP_LABEL_BUCKETS];
        if (rec->op != SHC_OP_TRAPA) {
            use[0] |= ARGUMENTS;
            def[0] |= CLOBBERED;
        } else {
            use[0] |= R0_BIT | R4_TO_R7;
            def[0] |= R0_BIT;
        }
        if (no_saves == 1 ||
            (symbol != 0 && (symbol->attributes & SHCPEP_ATTR_NOREGALLOC))) {
            use[0] |= PRESERVED;
            def[0] |= PRESERVED;
        } else {
            // global_register numbers the bits in the opposite order.
            for (reg = SHC_REG_R8; reg <= SHC_REG_R14; ++reg) {
                if (g_driver_info->global_reg_mask & (1U << reg)) {
                    use[0] |= g_reg_mask_table[reg];
                    def[0] |= g_reg_mask_table[reg];
                }
            }
            for (reg = SHC_REG_FR12; reg <= SHC_REG_FR15; ++reg) {
                if (g_driver_info->global_reg_mask & (1U << reg)) {
                    use[0] |= g_reg_mask_table[reg];
                    def[0] |= g_reg_mask_table[reg];
                }
            }
        }
        USE_AND_DEF(SHC_REG_SP);
        if (!g_driver_info->macsave) {
            USE_AND_DEF(SHC_REG_MACH);
            USE_AND_DEF(SHC_REG_MACL);
        }
        USE_AND_DEF(SHC_REG_FPUL);
        USE_AND_DEF(SHC_REG_FPSCR);
        USE_AND_DEF(SHC_REG_PC);
        ADD_FIXED_REGISTER(def, SHC_REG_PR);
        USE_AND_DEF(SHCPEP_REG_MEMORY);
        break;
    }
}
