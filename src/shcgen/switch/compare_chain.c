// A switch's dispatch as a chain of compares.
#include "shcgen_addr.h"
#include "shcgen_memory.h"
#include "shcgen_psd.h"
#include "shcgen_switch.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Whether value fits CMP/EQ #imm,R0, whose immediate is a signed byte.
#define FITS_CMP_EQ(value) ((value) >= -128 && (value) <= 127)

// The loop's current case. From R03 on, i counts the cases done and picks them
// in g_switch_case_order's order. Before R03, i counts those left, and case_rec
// moves through g_switch_cases.
#if SHC_RELEASE >= 5103
#define CURRENT_CASE case_rec[g_switch_case_order[i]]
#else
#define CURRENT_CASE (*case_rec)
#endif

unsigned short SHC_CDECL emit_switch_compare_chain(unsigned int serial,
                                                   short filno,
                                                   unsigned short linno)
{
    unsigned short dispatch_regs;
    shcgen_switch_case *case_rec;
    short i;
    int value;
    shcgen_ea *immediate;
    shcgen_ea *selector;
    shcgen_ea *scratch;

    dispatch_regs = 0;
    if (g_switch_cases != 0) {
#if SHC_RELEASE >= 5103
        for (i = 0, case_rec = g_switch_cases; i < g_switch_case_count; i++) {
#else
        for (i = g_switch_case_count, case_rec = g_switch_cases; i != 0;
             i--, case_rec++) {
#endif
            immediate = alloc_zeroed(sizeof(shcgen_ea));
            value = CURRENT_CASE.value;
            fill_ea(immediate, SHC_EA_IMMEDIATE, -1, -1, 0, value, 0);
            if (FITS_CMP_EQ(value)) {
                selector = alloc_zeroed(sizeof(shcgen_ea));
                fill_ea(selector, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
                fill_psd_record(&g_psd_scratch, SHC_OP_CMP_EQ, SHC_SIZE_LONG, 0,
                                serial, filno, linno, immediate, selector, 0,
                                0);
                emit_psd_record(&g_psd_scratch, 0);
                dispatch_regs |= SHCGEN_R0_MASK;
            } else {
                selector = alloc_zeroed(sizeof(shcgen_ea));
                fill_ea(selector, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
                scratch = alloc_zeroed(sizeof(shcgen_ea));
                fill_ea(scratch, SHC_EA_REG, SHC_REG_R1, -1, 0, 0, 0);
                // emit_psd_record frees the MOVI's operands, so the MOVI gets
                // a copy of scratch.
                fill_psd_record(&g_psd_scratch, SHC_OP_MOVI, SHC_SIZE_LONG, 0,
                                serial, filno, linno, immediate,
                                copy_ea(scratch), 0, 0);
                emit_psd_record(&g_psd_scratch, 0);
                fill_psd_record(&g_psd_scratch, SHC_OP_CMP_EQ, SHC_SIZE_LONG, 0,
                                serial, filno, linno, scratch, selector, 0, 0);
                emit_psd_record(&g_psd_scratch, 0);
                dispatch_regs |= SHCGEN_SWITCH_REGS;
            }
#if defined(SHC_SATURN) || defined(SHC_SF3)
            fill_psd_record(&g_psd_scratch, SHC_OP_JUMPT, SHC_SIZE_LONG, 0,
                            serial, filno, linno,
                            make_label_operand(CURRENT_CASE.label), 0, 0,
                            shcgen_chain_scratch_reg());
            emit_psd_record(&g_psd_scratch, 0);
            dispatch_regs |= shcgen_chain_jump_regs(SHCGEN_R1_MASK);
#else
            fill_psd_record(&g_psd_scratch, SHC_OP_JUMPT, SHC_SIZE_LONG, 0,
                            serial, filno, linno,
                            make_label_operand(CURRENT_CASE.label), 0, 0,
                            SHC_REG_R1);
            emit_psd_record(&g_psd_scratch, 0);
            dispatch_regs |= SHCGEN_R1_MASK;
#endif
        }
    }
    if (g_switch_default_label != 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        fill_psd_record(&g_psd_scratch, SHC_OP_JUMP, SHC_SIZE_LONG, 0, serial,
                        filno, linno,
                        make_label_operand(g_switch_default_label), 0, 0,
                        shcgen_chain_scratch_reg());
        emit_psd_record(&g_psd_scratch, 0);
        dispatch_regs |= shcgen_chain_jump_regs(SHCGEN_R1_MASK);
#else
        fill_psd_record(
            &g_psd_scratch, SHC_OP_JUMP, SHC_SIZE_LONG, 0, serial, filno, linno,
            make_label_operand(g_switch_default_label), 0, 0, SHC_REG_R1);
        emit_psd_record(&g_psd_scratch, 0);
        dispatch_regs |= SHCGEN_R1_MASK;
#endif
    }
    return dispatch_regs;
}
