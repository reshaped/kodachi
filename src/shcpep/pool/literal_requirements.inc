// The first pass asks whether rec would force a split. The second
// looks up the same values in the surviving or newly emptied tables.
// On that pass pending names an operand to enter after the switch.
// The declaration of op says why VC4.1 switches on a copy.
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5010 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032 ||      \
     SHC_RELEASE == 5101) &&                                                   \
    !defined(COMMIT_LITERALS)
op = rec->op;
switch (op) {
#else
switch (rec->op) {
#endif
case SHC_OP_ENTER:
#ifdef COMMIT_LITERALS
    new_bytes = 0;
#endif
    if (FRAME_BITS(SHCPEP_AUX_INTERRUPT) && FRAME_BITS(SHCPEP_AUX_SP_KIND)) {
        if (FRAME_BITS(SHCPEP_AUX_SP_KIND) == SHCPEP_AUX_SP_INTEGER) {
            value = CURRENT_FRAME.sp.integer;
            if (value < -128 || value > 127) {
                if (value >= -32768 && value <= 32767) {
                    if (!BUILD_WORD && !HAS_WORD(value, 0)) {
#ifdef COMMIT_LITERALS
                        new_bytes = 2;
                        ADD_WORD(value, 0);
#else
                        COUNT_WORD();
#endif
                    }
                } else if (!HAS_LONG(value, 0)) {
                    new_bytes = 4;
#ifdef COMMIT_LITERALS
                    ADD_LONG(value, 0);
#endif
                }
            }
        } else {
            label = alloc_zeroed(sizeof(*label));
            label->lab0 = CURRENT_FRAME.sp.label;
            label->lab1 = 0;
            if (get_symbol_gbr_bits(label->lab0) != 1 &&
                !(get_symbol_gbr_bits(label->lab0) != 0 &&
                  FRAME_BITS(SHCPEP_AUX_SP_KIND) == SHCPEP_AUX_SP_SYMBOL)) {
                if (!label_uses_abs16(label->lab0)) {
                    if (!HAS_LONG(0, label)) {
                        new_bytes = 4;
#ifdef COMMIT_LITERALS
                        ADD_LONG(0, label);
#endif
                    }
                } else if (!HAS_WORD(0, label)) {
#ifdef COMMIT_LITERALS
                    new_bytes = 2;
                    ADD_WORD(0, label);
#else
                    COUNT_WORD();
#endif
                }
            }
            pool_free(label, sizeof(*label));
        }
    }
    // ENTER subtracts its frame size. The interrupt stack switch can
    // need a second literal in this same record. VC4.1 tests the frame
    // size before negating it, and negates it on each path. Negating
    // first, as VC6 does, shortens VC4.1's R10, R28, R32 and R03 by 12 bytes,
    // and its R26 and R01 by 8.
#if SHC_VC4
#define FRAME_LITERAL (-value)
    value = CURRENT_FRAME.frame_size;
    if (value < -127 || value > 128) {
        if (value <= 32768 && value >= -32767) {
#else
#define FRAME_LITERAL value
    value = -CURRENT_FRAME.frame_size;
    if (value > 127 || value < -128) {
        if (value >= -32768 && value <= 32767) {
#endif
            if (!BUILD_WORD && !HAS_WORD(FRAME_LITERAL, 0)) {
                new_bytes += 2;
#ifdef COMMIT_LITERALS
                ADD_WORD(FRAME_LITERAL, 0);
#else
                g_pool_cur_has_word = 1;
#endif
            }
        } else if (!HAS_LONG(FRAME_LITERAL, 0)) {
            new_bytes += 4;
#ifdef COMMIT_LITERALS
            ADD_LONG(FRAME_LITERAL, 0);
#endif
        }
    }
#undef FRAME_LITERAL
    break;
#ifndef COMMIT_LITERALS
// An epilogue closes the span. Its literals need no table entries.
case SHC_OP_EXIT:
    COUNT_EXIT_ADJUSTMENT();
    break;
case SHC_OP_RETURN:
#if defined(SHC_SF3)
{
    short saved_count = count_frame_saves((short)g_cur_func_idx);
    if (shcpep_ret_mac()) {
        if ((CURRENT_FRAME.mac_mask & SHCPEP_SAVE_MACL) != 0) {
            saved_count--;
        }
        if ((CURRENT_FRAME.mac_mask & SHCPEP_SAVE_MACH) != 0) {
            saved_count--;
        }
    }
    if (saved_count >= 2) {
        label = alloc_zeroed(sizeof(*label));
        label->lab0 = rec->u1.ea1->labels->lab0;
        if (g_driver_info_dup->pic == 0) {
            if (!HAS_LONG(0, label)) {
                new_bytes = 4;
            }
        } else {
            COUNT_PIC_LITERAL(-4);
        }
        pool_free(label, sizeof(*label));
    } else {
        COUNT_EXIT_ADJUSTMENT();
    }
}
#else
    if (count_frame_saves((short)g_cur_func_idx) >= 2) {
        label = alloc_zeroed(sizeof(*label));
        label->lab0 = rec->u1.ea1->labels->lab0;
        if (g_driver_info_dup->pic == 0) {
            if (!HAS_LONG(0, label)) {
                new_bytes = 4;
            }
        } else {
            COUNT_PIC_LITERAL(-4);
        }
        pool_free(label, sizeof(*label));
    } else {
        COUNT_EXIT_ADJUSTMENT();
    }
#endif
break;
#endif
#if SHC_VC6
#include "immediate_literal_cases.inc"
#else
#include "symbol_literal_cases.inc"
#endif
case SHC_OP_MOV_LOC:
    value = frame_offset_to_sp_displacement(LOCAL_MEMBER(disp), rec->sp_travel);
    if (value > 127 || value < -128) {
        if (BUILD_WORD && value <= 32767 && value >= -32768) {
            break;
        }
        if (!FIND(&g_disp_pool_table, LOCAL_MEMBER(disp),
                  LOCAL_MEMBER(labels))) {
            COUNT_DISPLACEMENT();
#ifdef COMMIT_LITERALS
            if (rec->misc & SHCPEP_MOV_LOC_STORE) {
                pending = rec->u2.ea2;
            } else {
                pending = rec->u1.ea1;
            }
#endif
        }
    }
    break;
case SHC_OP_MOVA_LC:
    value = frame_offset_to_sp_displacement(rec->u1.ea1->disp, rec->sp_travel);
    if (value > 127 || value < -128) {
        if (BUILD_WORD && value <= 32767 && value >= -32768) {
            break;
        }
        if (!FIND(&g_disp_pool_table, rec->u1.ea1->disp, rec->u1.ea1->labels)) {
            COUNT_DISPLACEMENT();
#ifdef COMMIT_LITERALS
            pending = rec->u1.ea1;
#endif
        }
    }
    break;
#if SHC_VC6
#include "symbol_literal_cases.inc"
#else
#include "immediate_literal_cases.inc"
#endif
case SHC_OP_FMOV_IMM:
    if (!HAS_LONG(rec->u1.ea1->disp, 0)) {
        new_bytes = 4;
#ifdef COMMIT_LITERALS
        pending = rec->u1.ea1;
#endif
    }
    break;
#if SHC_RELEASE == 5010
case SHC_OP_FMUL:
case SHC_OP_FDIV:
    if ((g_driver_info_dup->extra_assembler & SHCPEP_EXPAND_FLOAT_OPS) &&
        !HAS_LONG(FLOAT_SIXTEEN, 0)) {
        new_bytes = 4;
#ifdef COMMIT_LITERALS
        ADD_LONG(FLOAT_SIXTEEN, 0);
#endif
    }
    break;
#else
case SHC_OP_FPRSET:
    value = (rec->flg & SHC_SIZE_MASK) == 3 ? FPSCR_SET_PR : FPSCR_CLEAR_PR_SZ;
    if (!HAS_LONG(value, 0)) {
#ifdef COMMIT_LITERALS
        // The original adds four to the first pass's four. Each new
        // FPRSET mask costs the span eight bytes and can split it early.
        new_bytes += 4;
        ADD_LONG(value, 0);
#else
        new_bytes = 4;
#endif
    }
    break;
#endif
default:
    break;
}
