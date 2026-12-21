// emit_psd_instruction, which works out an instruction's size, flags and misc
// byte and records what a routine's call uses.
#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"

#define STACK_TRANSFER(src, dst)                                               \
    ((SHCGEN_EA_MODE(src) == SHC_EA_POSTINC && (src)->base == SHC_REG_SP) ||   \
     (SHCGEN_EA_MODE(dst) == SHC_EA_PREDEC && (dst)->base == SHC_REG_SP))
#define REGISTER_IN_BANK(ea, first, last)                                      \
    (SHCGEN_EA_MODE(ea) == SHC_EA_REG && (ea)->base <= (last) &&               \
     (ea)->base >= (first))

// The bit of used_routines[(label - 1) / 8] for a routine's label. A register
// call has label 0 and no bit. The original shifts by -1 for it, which x86
// masks to 31, and the native build tests for it.
#if defined(_MSC_VER)
#define ROUTINE_BIT(label) (0x80 >> (((label) - 1) % 8))
#else
#define ROUTINE_BIT(label) ((label) == 0 ? 0 : 0x80 >> (((label) - 1) % 8))
#endif

void SHC_CDECL emit_psd_instruction(unsigned short op, signed char tmp,
                                    signed char nested_release,
                                    unsigned char size, unsigned char misc,
                                    shcgen_ea *src, shcgen_ea *dst)
{
    int routine;

    if (op == SHC_OP_DUMMY) {
        return;
    }
    // The originals test each move and each zero immediate separately. With one
    // test of the four moves, VC4.1's function has 1362 bytes, not 1418, in
    // R26. In VC6's, 1069 or 1070 of its 1379 bytes differ.
    if (op == SHC_OP_MOV && operands_equal(src, dst) != 0) {
        return;
    }
    if (op == SHCGEN_MACRO_MOV_BYTE && operands_equal(src, dst) != 0) {
        return;
    }
    if (op == SHCGEN_MACRO_MOV_WORD && operands_equal(src, dst) != 0) {
        return;
    }
    if (op == SHCGEN_MACRO_MOV_LONG && operands_equal(src, dst) != 0) {
        return;
    }
    if (op == SHC_OP_ADD && SHCGEN_EA_MODE(src) == SHC_EA_IMMEDIATE &&
        src->disp == 0 && src->labels == 0) {
        return;
    }
    if (op == SHC_OP_OR && SHCGEN_EA_MODE(src) == SHC_EA_IMMEDIATE &&
        src->disp == 0 && src->labels == 0) {
        return;
    }
    switch (op) {
    case SHC_OP_MOV_LOC:
#if SHC_RELEASE != 5010
    case SHC_OP_FPRSET:
#endif
    case SHC_OP_MAC:
        break;
    case SHC_OP_TAS:
        size = SHC_SIZE_BYTE;
        break;
    case SHC_OP_EXTS:
    case SHC_OP_EXTU:
        if (STACK_TRANSFER(src, dst)) {
            size = SHC_SIZE_LONG;
        }
        break;
    case SHC_OP_MOV:
        if (STACK_TRANSFER(src, dst) ||
            ((SHCGEN_EA_MODE(src) == SHC_EA_REG ||
              SHCGEN_EA_MODE(src) == SHC_EA_IMMEDIATE) &&
             SHCGEN_EA_MODE(dst) == SHC_EA_REG)) {
            size = SHC_SIZE_LONG;
        }
        break;
    case SHC_OP_AND:
    case SHC_OP_OR:
    case SHC_OP_XOR:
    case SHC_OP_TST:
        size = (SHCGEN_EA_MODE(dst) == SHC_EA_GBR_INDEXED) ? SHC_SIZE_BYTE
                                                           : SHC_SIZE_LONG;
        // fall through
    case SHC_OP_TRAPA:
        if (SHCGEN_EA_MODE(src) == SHC_EA_IMMEDIATE) {
            src->disp = (unsigned char)src->disp;
        }
        break;
#if SHC_RELEASE == 5010
    // R10 sizes an FMOV of a DR or XD double; from R26 on one needs an FR.
    case SHC_OP_FMOV:
        if ((SHCGEN_EA_MODE(src) == SHC_EA_REG &&
             ((src->base <= SHC_REG_DR14 && src->base >= SHC_REG_DR0) ||
              (src->base <= SHCGEN_REG_XD14 && src->base >= SHC_REG_XD0))) ||
            (SHCGEN_EA_MODE(dst) == SHC_EA_REG &&
             ((dst->base <= SHC_REG_DR14 && dst->base >= SHC_REG_DR0) ||
              (dst->base <= SHCGEN_REG_XD14 && dst->base >= SHC_REG_XD0)))) {
            size = SHCGEN_SIZE_DOUBLE;
        } else {
            size = SHC_SIZE_LONG;
        }
        break;
#else
    case SHC_OP_FMOV:
        if (REGISTER_IN_BANK(src, SHC_REG_FR0, SHC_REG_FR15) ||
            REGISTER_IN_BANK(dst, SHC_REG_FR0, SHC_REG_FR15)) {
            size = SHC_SIZE_LONG;
        } else {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_FMOV_WITHOUT_FR);
        }
        break;
    case SHC_OP_FCNVDS:
    case SHC_OP_FCNVSD:
        size = SHCGEN_SIZE_DOUBLE;
        break;
    case SHC_OP_FADD:
    case SHC_OP_FSUB:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
    case SHC_OP_FCMP_EQ:
    case SHC_OP_FCMP_GT:
    case SHC_OP_FLOAT:
    case SHC_OP_FTRC:
        if (REGISTER_IN_BANK(src, SHC_REG_DR0, SHC_REG_DR14) ||
            REGISTER_IN_BANK(dst, SHC_REG_DR0, SHC_REG_DR14)) {
            size = SHCGEN_SIZE_DOUBLE;
        } else {
            size = SHC_SIZE_LONG;
        }
        break;
    case SHC_OP_FTST_NAN:
    case SHC_OP_FNEG:
    case SHC_OP_FABS:
    case SHC_OP_FSQRT:
        if (REGISTER_IN_BANK(src, SHC_REG_DR0, SHC_REG_DR14)) {
            size = SHCGEN_SIZE_DOUBLE;
        } else {
            size = SHC_SIZE_LONG;
        }
        break;
#endif
    case SHCGEN_MACRO_MOV_BYTE:
    case SHCGEN_MACRO_MOV_WORD:
    case SHCGEN_MACRO_MOV_LONG:
        size = (unsigned char)((op == SHCGEN_MACRO_MOV_BYTE)
                                   ? SHC_SIZE_BYTE
                                   : ((op == SHCGEN_MACRO_MOV_WORD)
                                          ? SHC_SIZE_WORD
                                          : SHC_SIZE_LONG));
        op = SHC_OP_MOV;
        break;
    case SHCGEN_MACRO_MOV_LOC_BYTE:
    case SHCGEN_MACRO_MOV_LOC_WORD:
    case SHCGEN_MACRO_MOV_LOC_LONG:
        size = (unsigned char)((op == SHCGEN_MACRO_MOV_LOC_BYTE)
                                   ? SHC_SIZE_BYTE
                                   : ((op == SHCGEN_MACRO_MOV_LOC_WORD)
                                          ? SHC_SIZE_WORD
                                          : SHC_SIZE_LONG));
        op = SHC_OP_MOV_LOC;
        break;
    default:
        size = SHC_SIZE_LONG;
        break;
    }
    if (op == SHC_OP_MOV_LOC && SHCGEN_EA_MODE(src) == SHC_EA_REG) {
        misc |= SHCGEN_MOV_LOC_STORE;
    }
    if (src != 0 && (src->type & SHC_EA_VOLATILE) != 0) {
        size |= SHC_EA_VOLATILE;
    }
    if (dst != 0 && (dst->type & SHC_EA_VOLATILE) != 0) {
        size |= SHC_EA_VOLATILE;
    }
    if (nested_release == 1) {
        size |= SHCGEN_NESTED_STACK_RELEASE;
    }
    if (g_template_value_unused == 1) {
        misc |= SHCGEN_POST_UPDATE;
    }
    fill_psd_record(&g_psd_scratch, (unsigned char)op, size, misc,
                    g_stmt_serial, g_msg_filn, g_msg_line, src, dst, g_sptravel,
                    tmp);
    if (op == SHC_OP_CALL) {
        routine = SHCGEN_EA_LAB0(src);
        if (routine <= SHCGEN_SYMBOL_BIAS) {
            g_current_aux_record->flags &= (unsigned short)~SHC_AUX_NO_PR_SAVE;
            g_current_aux_record
                ->used_routines[(SHCGEN_EA_LAB0(src) - 1) / 8] |=
                (unsigned char)ROUTINE_BIT(SHCGEN_EA_LAB0(src));
            if (g_routine_stack_adjust[SHCGEN_EA_LAB0(src)] != 0) {
#if SHC_RELEASE != 5010
                // The test after || never holds, since no label is both.
                if (g_request->cpu != SHCGEN_CPU_SH4 ||
                    (SHCGEN_EA_LAB0(src) == SHCGEN_RT_UTOD &&
                     SHCGEN_EA_LAB0(src) == SHCGEN_RT_DTOU)) {
#endif
                    update_stack_travel(
                        1, g_routine_stack_adjust[SHCGEN_EA_LAB0(src)], 0);
#if SHC_RELEASE != 5010
                }
#endif
            }
        }
    } else {
        update_stack_travel(0, 0, &g_psd_scratch);
    }
    emit_psd_record(&g_psd_scratch, 0);
}
