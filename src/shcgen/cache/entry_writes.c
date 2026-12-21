#include "shcgen_cache.h"
#include "shcgen_reg_choice.h"

// How many template macros g_macro_written_operands describes. The three that
// R03 adds each write their second operand.
#if SHC_RELEASE >= 5103
#define MACRO_COUNT 0x40
#elif SHC_RELEASE == 5010
#define MACRO_COUNT 0x36
#else
#define MACRO_COUNT 0x3d
#endif

// Whether ea is a register, the one kind of operand whose write counts here,
// and the bits of the register if it is.
#define IS_REGISTER(ea) ((ea) != 0 && SHCGEN_EA_MODE(ea) == SHC_EA_REG)
#define WRITTEN_REGISTER(ea) (IS_REGISTER(ea) ? ea_register_mask(ea) : 0)

// The kind in g_psd_op_sua_info of a PSD op whose writes the switch below
// decides.
#define PSD_PSEUDO_KIND 8
// An op from FIRST_MACRO_OP on is a template macro. Its number, from 1, is in
// the high byte. g_macro_written_operands gives its writes as these bits.
#define FIRST_MACRO_OP 0x100
#define WRITES_FIRST 0x80
#define WRITES_SECOND 0x40
#define WRITES_THIRD 0x20

unsigned int SHC_CDECL invalidate_regs_written_by_entry(unsigned short op,
                                                        shcgen_ea *opnd1,
                                                        shcgen_ea *opnd2,
                                                        shcgen_ea *opnd3)
{
    unsigned int mask;

    mask = 0;
    // g_psd_op_sua_info holds a kind byte, then an operand count, for each PSD
    // op. For an instruction, g_psd_op_written_operand names the operand it
    // writes: 1 or 2, or 0 for none.
    if (op < FIRST_MACRO_OP && g_psd_op_sua_info[op * 2] != PSD_PSEUDO_KIND) {
        switch (g_psd_op_written_operand[op]) {
        case 1:
            mask |= WRITTEN_REGISTER(opnd1);
            break;
        case 2:
            mask |= WRITTEN_REGISTER(opnd2);
            break;
        }
    } else {
        // Every op in this switch is below FIRST_MACRO_OP, so none can pass the
        // macro test that follows. The originals jump past that test all the
        // same. With a break for each goto, VC4.1's function has 490 bytes, not
        // 477. VC6's function has 528, not 545.
        switch (op) {
        case SHC_OP_ENTER:
        case SHC_OP_EXIT:
        case SHC_OP_RETURN:
            goto done;
            // The moves below write their second operand. They and the jumps
            // can also write their third, a scratch register.
        case SHC_OP_MOV_LOC:
        case SHC_OP_MOVA_LC:
        case SHC_OP_MOVA_PC:
        case SHC_OP_MOVI:
        case SHC_OP_MOVA_FC:
        case SHC_OP_FMOV_IMM:
            mask |= WRITTEN_REGISTER(opnd2);
            // fall through
        case SHC_OP_JUMP:
        case SHC_OP_JUMPT:
        case SHC_OP_JUMPF:
            mask |= WRITTEN_REGISTER(opnd3);
            goto done;
        // A CALL writes its second operand as well as what its routine
        // clobbers.
        case SHC_OP_CALL:
            mask |= opnd1 != 0 ? g_routine_clobbers[SHCGEN_EA_LAB0(opnd1)] : 0;
            mask |= WRITTEN_REGISTER(opnd2);
            break;
        }
        // An op below FIRST_MACRO_OP gives a negative index here, which the
        // unsigned comparison rejects. Both compilers build the originals
        // only from this one test. With a test of op >= FIRST_MACRO_OP and a
        // signed comparison, VC4.1's function has 493 bytes, not 477. VC6's
        // function has 565, not 545.
        if ((unsigned int)((int)(op - FIRST_MACRO_OP) >> 8) < MACRO_COUNT) {
            unsigned short macro_index =
                (unsigned short)(op - FIRST_MACRO_OP) >> 8;

            if ((g_macro_written_operands[macro_index] & WRITES_FIRST) != 0 &&
                IS_REGISTER(opnd1)) {
                mask |= ea_register_mask(opnd1);
            }
            if ((g_macro_written_operands[macro_index] & WRITES_SECOND) != 0 &&
                IS_REGISTER(opnd2)) {
                mask |= ea_register_mask(opnd2);
            }
            if ((g_macro_written_operands[macro_index] & WRITES_THIRD) != 0 &&
                IS_REGISTER(opnd3)) {
                mask |= ea_register_mask(opnd3);
            }
        }
    }
done:
    invalidate_register_contents(mask);
    return mask;
}
