// Register conflicts when moving an instruction across another.
#include "shcpep_delay_masks.h"
#include "shcpep_io.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

#define UNKNOWN_OPERAND_MODE 4731

void SHC_CDECL accumulate_operand_register_masks(shcpep_psd *rec, int which)
{
    shcpep_ea *ea;

    if (which == 1) {
        ea = rec->u1.ea1;
    } else if (which == 2) {
        ea = rec->u2.ea2;
    } else {
        return;
    }
    switch (SHC_EA_MODE(ea)) {
    case SHC_EA_REG:
    case SHC_EA_SYSTEM:
    case SHC_EA_CONTROL:
    case SHC_EA_FPUL:
    case SHC_EA_FPSCR:
        if (record_changes_register(rec, ea->base)) {
            WRITE_REGISTER(ea->base);
        }
        if (operand_uses_register(rec, ea->base, (signed char)which)) {
            USE_REGISTER(ea->base);
        }
        break;
    case SHC_EA_INDIRECT:
    case SHC_EA_DISP:
        USE_REGISTER(ea->base);
        break;
    case SHC_EA_PREDEC:
        if (which == 2) {
            WRITE_REGISTER(ea->base);
        }
        break;
    case SHC_EA_POSTINC:
        WRITE_REGISTER(ea->base);
        break;
    case SHC_EA_INDEXED:
        USE_REGISTER(ea->base);
        USE_REGISTER(ea->index);
        break;
    case SHC_EA_PC_REL:
        USE_FIXED(SHC_REG_PC);
        break;
    case SHC_EA_GBR_REL:
        USE_FIXED(SHC_REG_GBR);
        break;
    case SHC_EA_GBR_INDEXED:
        USE_FIXED(SHC_REG_GBR);
        USE_REGISTER(ea->index);
        break;
    case SHC_EA_IMMEDIATE:
        break;
    default:
        report_fatal_message(0, 0, UNKNOWN_OPERAND_MODE);
        break;
    }
}

char SHC_CDECL is_register_scan_barrier(shcpep_psd *rec)
{
    char barrier;
    int op;

    barrier = 0;
#if SHC_RELEASE == 5010
    if (SHCPEP_R10_BARRIER(rec)) {
        return 1;
    }
#endif
    // With a switch on the byte, VC6 in R04 to R13 compares CL with the opcode
    // limits instead of ECX.
    op = rec->op;
    switch (op) {
    case SHC_OP_LDC:
        if (rec->u2.ea2->base == SHC_REG_SR ||
            rec->u2.ea2->base == SHC_REG_VBR) {
            barrier = 1;
        }
        break;
    case SHC_OP_TRAPA:
    case SHC_OP_SLEEP:
        barrier = 1;
        break;
    }
    return barrier;
}

void SHC_CDECL accumulate_t_bit_masks(shcpep_psd *rec)
{
    if (rec->op >= SHC_OP_SHAD && rec->op <= SHC_OP_NEGC) {
        switch (rec->op) {
        case SHC_OP_SHAD:
        case SHC_OP_SHLL2:
        case SHC_OP_SHLL8:
        case SHC_OP_SHLL16:
        case SHC_OP_SHLD:
        case SHC_OP_SHLR2:
        case SHC_OP_SHLR8:
        case SHC_OP_SHLR16:
        case SHC_OP_ADD:
        case SHC_OP_SUB:
        case SHC_OP_MUL:
        case SHC_OP_MULS:
        case SHC_OP_MULU:
        case SHC_OP_MAC:
        // DIV1 shifts T into Rn and sets T. SHCPEP omits it here,
        // so the slot test misses a conflict on T in every release.
        case SHC_OP_DIV1:
        case SHC_OP_NEG:
            break;
        default:
            WRITE_FIXED(SHC_REG_SR);
            break;
        }
    } else {
        switch (rec->op) {
        case SHC_OP_CASEJMP:
        case SHC_OP_TST:
        case SHC_OP_TAS:
        case SHC_OP_DT:
        case SHC_OP_CLRT:
        case SHC_OP_RTE:
        case SHC_OP_SETT:
        case SHC_OP_FCMP_EQ:
        case SHC_OP_FCMP_GT:
        case SHC_OP_FTST_NAN:
            DEF_FIXED(SHC_REG_SR);
            // Fall through.
        case SHC_OP_JUMPT:
        case SHC_OP_JUMPF:
        case SHC_OP_MOVT:
        case SHC_OP_BF:
        case SHC_OP_BT:
        case SHC_OP_BT_S:
        case SHC_OP_BF_S:
        case SHC_OP_TRAPA:
            USE_FIXED(SHC_REG_SR);
            break;
        }
    }
}

void SHC_CDECL accumulate_special_register_masks(shcpep_psd *rec)
{
    unsigned char op;

    op = rec->op;
    if (op == SHC_OP_MULU || op == SHC_OP_MULS || op == SHC_OP_MUL ||
        op == SHC_OP_MAC || op == SHC_OP_CLRMAC) {
        if (op == SHC_OP_CLRMAC || op == SHC_OP_MAC) {
            WRITE_FIXED(SHC_REG_MACH);
        }
        WRITE_FIXED(SHC_REG_MACL);
    } else {
        accumulate_t_bit_masks(rec);
    }
}

char SHC_CDECL compute_record_register_masks(shcpep_psd *rec)
{
    unsigned char op;
    signed char mode;

    CLEAR_REGISTER_MASK(g_common_use_mask);
    CLEAR_REGISTER_MASK(g_common_def_mask);
    if (rec == 0) {
        return 1;
    }
    op = rec->op;
    if (op <= SHC_OP_BSS || (op >= SHC_OP_CTBL && op <= SHC_OP_SWEND)) {
        return 0;
    }
    if (op == SHC_OP_SLEEP || op == SHC_OP_ASM) {
        return 1;
    }
#if SHC_RELEASE >= 5026
    if (op == SHC_OP_FCMP_EQ || op == SHC_OP_FCMP_GT) {
        USE_FIXED(SHC_REG_FPSCR);
    }
#endif
    switch (rec->op) {
    case SHC_OP_TRAPA:
        USE_FIXED(SHC_REG_R0);
        WRITE_FIXED(SHC_REG_PC);
        break;
    case SHC_OP_CASEJMP:
        WRITE_FIXED(SHC_REG_R0);
        WRITE_FIXED(SHC_REG_R1);
        WRITE_FIXED(SHC_REG_PC);
        USE_FIXED(SHCPEP_REG_MEMORY);
        break;
    case SHC_OP_TST:
        if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_GBR_INDEXED) {
            USE_FIXED(SHC_REG_GBR);
            USE_REGISTER(rec->u2.ea2->index);
            USE_FIXED(SHCPEP_REG_MEMORY);
        }
        // Fall through.
    case SHC_OP_CMP_EQ:
    case SHC_OP_CMP_HS:
    case SHC_OP_CMP_GE:
    case SHC_OP_CMP_HI:
    case SHC_OP_CMP_GT:
    case SHC_OP_CMP_STR:
    case SHC_OP_FCMP_EQ:
    case SHC_OP_FCMP_GT:
        if (rec->u2.ea2 && SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG) {
            USE_REGISTER(rec->u2.ea2->base);
        }
        // Fall through.
    case SHC_OP_CMP_PZ:
    case SHC_OP_CMP_PL:
    case SHC_OP_FTST_NAN:
        if (rec->u1.ea1 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG) {
            USE_REGISTER(rec->u1.ea1->base);
        }
        break;
    case SHC_OP_DT:
        if (rec->u1.ea1 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG) {
            USE_REGISTER(rec->u1.ea1->base);
            DEF_REGISTER(rec->u1.ea1->base);
        }
        break;
    case SHC_OP_CALL:
        WRITE_FIXED(SHC_REG_FPUL);
        WRITE_FIXED(SHC_REG_FPSCR);
        WRITE_REGISTER((signed char)rec->tmp);
        WRITE_FIXED(SHC_REG_PR);
        WRITE_FIXED(SHC_REG_PC);
        WRITE_FIXED(SHCPEP_REG_MEMORY);
        if (!g_driver_info->macsave) {
            WRITE_FIXED(SHC_REG_MACH);
            WRITE_FIXED(SHC_REG_MACL);
        }
        break;
    case SHC_OP_JSR:
        USE_FIXED(SHCPEP_REG_MEMORY);
        // Fall through.
    case SHC_OP_BSRF:
        USE_REGISTER(rec->u1.ea1->base);
        // Fall through.
    case SHC_OP_BSR:
        if (!g_driver_info->macsave) {
            WRITE_FIXED(SHC_REG_MACH);
            WRITE_FIXED(SHC_REG_MACL);
        }
        DEF_FIXED(SHC_REG_PR);
        // Fall through.
    case SHC_OP_RTS:
        USE_FIXED(SHC_REG_PR);
        WRITE_FIXED(SHC_REG_PC);
        break;
    case SHC_OP_JMP:
        USE_FIXED(SHCPEP_REG_MEMORY);
        USE_REGISTER(rec->u1.ea1->base);
        WRITE_FIXED(SHC_REG_PC);
        break;
    case SHC_OP_EXIT:
    case SHC_OP_RETURN:
        WRITE_FIXED(SHC_REG_R1);
        WRITE_FIXED(SHC_REG_SP);
        WRITE_FIXED(SHC_REG_PR);
        WRITE_FIXED(SHC_REG_MACL);
        WRITE_FIXED(SHC_REG_PC);
        break;
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        WRITE_REGISTER((signed char)rec->tmp);
        WRITE_FIXED(SHC_REG_PC);
        break;
    case SHC_OP_RTE:
    case SHC_OP_BF:
    case SHC_OP_BT:
    case SHC_OP_BRA:
    case SHC_OP_BT_S:
    case SHC_OP_BF_S:
        WRITE_FIXED(SHC_REG_PC);
        break;
    // BRAF repeats JMP's last two statements. With JMP falling into
    // BRAF's case, VC4.1 builds the function 120 bytes shorter in R10 to R03,
    // and VC6 builds it 79 bytes shorter in R04 to R13.
    case SHC_OP_BRAF:
        USE_REGISTER(rec->u1.ea1->base);
        WRITE_FIXED(SHC_REG_PC);
        // VC6 in R04 to R13 shares the epilogue with JMP. A break here lets the
        // optimizer duplicate it.
        goto finish;
#if SHC_RELEASE >= 5026
    case SHC_OP_FPRSET:
#if SHC_RELEASE >= 5031
        // SHCASM copies FPSCR to the first register and constructs
        // the mask in the second.
        USE_REGISTER(rec->u1.ea1->base);
        DEF_REGISTER(rec->u1.ea1->base);
        USE_REGISTER(rec->u2.ea2->base);
        DEF_REGISTER(rec->u2.ea2->base);
#endif
        // R26 and R28 omit the two general registers. FPRSET sets
        // PR in FPSCR or clears PR and SZ. The four vectors cover
        // all sixteen FR registers whose meaning can change.
        WRITE_FIXED(SHC_REG_FV0);
        WRITE_FIXED(SHC_REG_FV4);
        WRITE_FIXED(SHC_REG_FV8);
        WRITE_FIXED(SHC_REG_FV12);
        WRITE_FIXED(SHC_REG_FPSCR);
        break;
#else
    case SHC_OP_FRCHG:
    case SHC_OP_FSCHG:
        WRITE_FIXED(SHC_REG_FPSCR);
        break;
#endif
    default:
        switch (rec->op) {
        case SHC_OP_FMAC:
            USE_FIXED(SHC_REG_FR0);
#if SHC_RELEASE >= 5026
            USE_FIXED(SHC_REG_FPSCR);
#endif
            break;
        case SHC_OP_MOV_LOC:
            MACRO_FIXED(rec, SHC_REG_R0);
            MACRO_TEMP(rec);
            // Fall through.
        case SHC_OP_MOVA_LC:
            MACRO_FIXED(rec, SHC_REG_SP);
            // Fall through.
        case SHC_OP_MOVA_PC:
        case SHC_OP_MOVI:
            // A label or a value outside -128 through 127 can need
            // a literal. Count PC even if SHCASM builds it another way.
            MACRO_FIXED(rec, SHC_REG_PC);
            break;
        case SHC_OP_FMOV_IMM:
            if (macro_record_changes_register(rec, SHC_REG_FPUL)) {
                WRITE_FIXED(SHC_REG_FPUL);
            }
            // Fall through.
        case SHC_OP_MOVA_FC:
            if (macro_record_references_register(rec, SHC_REG_PC)) {
                USE_FIXED(SHC_REG_PC);
            }
            MACRO_TEMP(rec);
            break;
        case SHC_OP_ADD:
            if (SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
                rec->u1.ea1->labels == 0 && rec->u1.ea1->disp == 0) {
                return 0;
            }
            break;
#if SHC_RELEASE >= 5026
        case SHC_OP_EXTLD:
        case SHC_OP_EXTST:
        case SHC_OP_FMOV:
        case SHC_OP_FLDI0:
        case SHC_OP_FLDI1:
        case SHC_OP_FCNVDS:
        case SHC_OP_FCNVSD:
        case SHC_OP_FADD:
        case SHC_OP_FSUB:
        case SHC_OP_FMUL:
        case SHC_OP_FDIV:
        case SHC_OP_FNEG:
        case SHC_OP_FABS:
        case SHC_OP_FSQRT:
        case SHC_OP_FIPR:
        case SHC_OP_FTRV:
        case SHC_OP_FLOAT:
        case SHC_OP_FTRC:
        case SHC_OP_FSCA:
        case SHC_OP_FSRRA:
            USE_FIXED(SHC_REG_FPSCR);
            break;
#endif
        }
        if (rec->u1.ea1 != 0) {
            accumulate_operand_register_masks(rec, 1);
            if (record_has_memory_source(rec)) {
                USE_FIXED(SHCPEP_REG_MEMORY);
            }
            if (rec->op == SHC_OP_TAS) {
                DEF_FIXED(SHCPEP_REG_MEMORY);
            }
        }
        if (rec->u2.ea2 != 0) {
            accumulate_operand_register_masks(rec, 2);
            mode = (signed char)SHC_EA_MODE(rec->u2.ea2);
            // MAC reads through the second postincrement operand.
            if (mode != SHC_EA_POSTINC && IS_MEMORY_MODE(mode)) {
                WRITE_FIXED(SHCPEP_REG_MEMORY);
            }
        }
        break;
    }
finish:
    accumulate_special_register_masks(rec);
    if (is_register_scan_barrier(rec)) {
        return 1;
    }
    return 0;
}
