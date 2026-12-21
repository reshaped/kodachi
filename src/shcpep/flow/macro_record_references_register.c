// Register references inside a macro include its intermediate results.
#include "shcpep_crt.h"
#include "shcpep_mask.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#include <limits.h>

// In the global_register pragma's mask, bit n reserves Rn and bit
// 16 + n reserves FRn. x86 takes the shift count modulo 32.
#if SHC_VC4 || SHC_VC6
#define GLOBAL_BIT(n) (1U << (n))
#else
#define GLOBAL_BIT(n) (1U << ((unsigned int)(n) & 31U))
#endif

#define FR_OFFSET (SHC_REG_DR0 - SHC_REG_FR0)

#if SHC_RELEASE == 5010
#define GLOBAL_ON_RETURN(r) (IS_CALLEE_SAVED_REG(r) && IS_GLOBAL_REG(r))
#else
// EXIT and RETURN also give registers outside the saved set the DR
// pair test through DR14. The shifts by r - 15 and r - 16 test bits
// 18 and 17 for R1 and bits 0 and 31 for SP.
#define GLOBAL_ON_RETURN(r)                                                    \
    ((IS_CALLEE_SAVED_REG(r) && (r) < SHC_REG_DR0)                             \
         ? (g_driver_info->global_reg_mask & GLOBAL_BIT(r))                    \
         : ((r) < SHC_REG_DR14 + 1 ? (g_driver_info->global_reg_mask &         \
                                      (GLOBAL_BIT((r) - (FR_OFFSET - 1)) |     \
                                       GLOBAL_BIT((r) - FR_OFFSET)))           \
                                   : 0))
#endif

// With the conversion on a line of its own, VC4.1 in R26 to R03 tests DL
// against itself. The macro keeps CMP DL,BL in R26 and CMP DL,AL in the R32 and
// R03 recipes.
#define ADD_QUERY_NUMBER(mask, reg, number)                                    \
    {                                                                          \
        (reg) = (signed char)(number);                                         \
        ADD_QUERY_REGISTER(mask, reg);                                         \
    }

#define TEST_USES()                                                            \
    {                                                                          \
        if (REG_MASK_INTERSECT(query, uses)) {                                 \
            referenced = 1;                                                    \
        }                                                                      \
    }

char SHC_CDECL macro_record_references_register(shcpep_psd *rec, int number)
{
    signed char reg;
    unsigned int query[2];
    unsigned int uses[2];
    unsigned char referenced;
    unsigned char store;
    short helper;
#if SHC_VC4 && SHC_RELEASE < 5031
    signed char destination;
#endif
    int disp;
#if SHC_VC4 && SHC_RELEASE == 5010
    unsigned int query_low;
#endif

    CLEAR_QUERY_MASK(uses);
#if SHC_VC4 && SHC_RELEASE == 5010
    // VC4.1 in R10 keeps the low word in EDI and the high word and
    // result on the stack. Clearing query[0] directly loses EDI.
    // Dropping volatile shrinks the frame from 16 to 12 bytes.
    query_low = 0;
    *(volatile unsigned int *)&query[1] = 0;
    // A separate assignment changes CMP CL,DL to TEST CL,CL.
    if ((reg = (signed char)number) >= SHC_REG_R0 && reg < SHCPEP_HIGH_REG) {
        query_low = g_reg_mask_table[reg];
    } else if (reg >= SHCPEP_HIGH_REG && REG_MASK_IN_TABLE(reg)) {
        query[1] = g_reg_mask_table[reg];
    }
    query[0] = query_low;
#else
    CLEAR_QUERY_MASK(query);
    ADD_QUERY_NUMBER(query, reg, number);
#endif
    referenced = 0;
    switch (rec->op) {
    case SHC_OP_CALL:
        helper = rec->u1.ea1->labels->lab0;
        if (helper == SHCPEP_HELPER_QUICK_STRCMP1 ||
            helper == SHCPEP_HELPER_SLOW_STRCMP1) {
            if (reg >= SHC_REG_R4 && reg <= SHC_REG_R7) {
                referenced = 1;
                break;
            }
        } else if (helper <= SHCPEP_LAST_HELPER) {
            switch (reg) {
            case SHC_REG_R0:
                referenced = g_runtime_call_reads_r0[helper];
                break;
            case SHC_REG_R1:
                referenced = g_runtime_call_reads_r1[helper];
                break;
            case SHC_REG_R2:
                if ((helper >= SHCPEP_HELPER_QUICK_MVN &&
                     helper <= SHCPEP_HELPER_BFSLU) ||
                    helper == SHCPEP_HELPER_QUICK_EVN_MVN ||
                    helper == SHCPEP_HELPER_QUICK_ODD_MVN) {
                    referenced = 1;
                }
                break;
            case SHC_REG_FR0:
            case SHC_REG_DR0:
            case SHC_REG_FV0:
                if (helper == SHCPEP_HELPER_FTOD || helper == SHCPEP_HELPER_FTOU
#if SHC_RELEASE >= 5026
                    || helper == SHCPEP_HELPER_D2U
#endif
                ) {
                    referenced = 1;
                }
                break;
#if SHC_RELEASE >= 5026
            case SHC_REG_FR1:
                if (helper == SHCPEP_HELPER_D2U) {
                    referenced = 1;
                }
                break;
#endif
            }
            if (referenced) {
                break;
            }
        }
        // A CALL also names the scratch register of its jump.
        // Fall through.
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        ADD_QUERY_REGISTER(uses, (signed char)rec->tmp);
        TEST_USES();
        break;
    case SHC_OP_ENTER:
        if (reg == SHC_REG_R0 || reg == SHC_REG_SP) {
            referenced = 1;
        }
        break;
    case SHC_OP_EXIT:
    case SHC_OP_RETURN:
        if (GLOBAL_ON_RETURN(reg)) {
            break;
        }
        if (reg == SHC_REG_R1 || reg == SHC_REG_SP) {
            referenced = 1;
        }
        break;
    case SHC_OP_MOVA_PC:
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        TEST_USES();
        break;
    case SHC_OP_MOVA_LC:
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_SP);
        ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        TEST_USES();
        break;
    case SHC_OP_MOVI:
        // Only an unlabeled value from -128 to 127 rules out a literal
        // load. PC counts even if SHCASM can build the value without one.
#if SHC_VC4 && SHC_RELEASE < 5031
        // With a direct operand VC4.1 shrinks R10's frame by four
        // bytes and changes R26's initial CMP DL,BL to CMP DL,AL.
        destination = rec->u2.ea2->base;
        ADD_QUERY_REGISTER(uses, destination);
#else
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
#endif
        disp = rec->u1.ea1->disp;
#if SHC_VC4 && SHC_RELEASE == 5010
        if (disp >= SCHAR_MIN && disp <= SCHAR_MAX &&
            REG_MASK_INTERSECT(query, uses)) {
            // VC4.1 in R10 stores the result once. Assigning here
            // emits a second byte store followed by a jump.
            goto found;
        }
        ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        if ((disp < SCHAR_MIN || disp > SCHAR_MAX) &&
            REG_MASK_INTERSECT(query, uses)) {
        found:
            referenced = 1;
        }
#else
        if (disp >= SCHAR_MIN && disp <= SCHAR_MAX &&
            REG_MASK_INTERSECT(query, uses)) {
            referenced = 1;
        } else {
            ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        }
        if (disp < SCHAR_MIN || disp > SCHAR_MAX) {
            TEST_USES();
        }
#endif
        if (rec->u1.ea1->labels != 0 && reg == SHC_REG_PC) {
            referenced = 1;
        }
        break;
    case SHC_OP_MOV_LOC:
        ADD_QUERY_REGISTER(uses, (signed char)rec->tmp);
        ADD_QUERY_REGISTER(uses, SHC_REG_SP);
        ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        store = (unsigned char)(rec->misc & SHCPEP_MOV_LOC_STORE);
        if (store == SHCPEP_MOV_LOC_STORE) {
            ADD_QUERY_REGISTER(uses, rec->u1.ea1->base);
            TEST_USES();
        } else if (store == 0) {
            // Plain else drops the second TEST and its branch under VC4.1, in
            // R10 to R03.
            ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
            TEST_USES();
        }
        break;
    case SHC_OP_MOVA_FC:
        // MOVA takes a local label's address. The expansion adds a
        // function offset from the literal pool to that address.
        ADD_QUERY_REGISTER(uses, (signed char)rec->tmp);
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        TEST_USES();
        break;
    case SHC_OP_CASEJMP:
        if (reg == SHC_REG_R0 || reg == SHC_REG_R1) {
            referenced = 1;
        }
        break;
    case SHC_OP_FMOV_IMM:
        // R0 allows an FMOV through @R0. With another scratch
        // register, LDS and FSTS pass the bits through FPUL.
        if ((signed char)rec->tmp != SHC_REG_R0 && reg == SHC_REG_FPUL) {
            referenced = 1;
        }
#if SHC_VC4 && SHC_RELEASE >= 5026
        // VC4.1 in R26 to R03 rereads tmp for the mask. Without volatile it
        // uses CL from the FPUL test for the comparisons.
        ADD_QUERY_REGISTER(uses, *(volatile signed char *)&rec->tmp);
#else
        ADD_QUERY_REGISTER(uses, (signed char)rec->tmp);
#endif
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_PC);
        TEST_USES();
        break;
    case SHC_OP_FPRSET:
        // R10 tests an empty uses mask, so FPRSET names nothing.
#if SHC_RELEASE >= 5026
        ADD_QUERY_REGISTER(uses, rec->u1.ea1->base);
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_FV0);
        ADD_QUERY_REGISTER(uses, SHC_REG_FV4);
        ADD_QUERY_REGISTER(uses, SHC_REG_FV8);
        ADD_QUERY_REGISTER(uses, SHC_REG_FV12);
        ADD_QUERY_REGISTER(uses, SHC_REG_FPSCR);
#endif
#if SHC_VC6
        // VC6 in R04 to R13 shares the two tests with EXTLD. Separate mask
        // tests repeat the TEST and branch pair.
        goto vector_mask;
#else
        TEST_USES();
        break;
#endif
#if SHC_RELEASE >= 5026
    case SHC_OP_EXTLD:
        ADD_QUERY_REGISTER(uses, rec->u1.ea1->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_FPSCR);
#if SHC_VC6
    vector_mask:
        if ((query[0] & uses[0]) != 0) {
            referenced = 1;
        } else if ((query[1] & uses[1]) != 0) {
            referenced = 1;
        }
#else
        TEST_USES();
#endif
        break;
    case SHC_OP_EXTST:
        // XMTRX has its own bit from R26 on. This use of the matrix
        // therefore misses every one of its XF registers.
        ADD_QUERY_REGISTER(uses, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(uses, SHC_REG_XMTRX);
        ADD_QUERY_REGISTER(uses, SHC_REG_FPSCR);
        TEST_USES();
        break;
#endif
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_str_mcrrfchk_end, (signed char)referenced);
    }
    return referenced;
}
