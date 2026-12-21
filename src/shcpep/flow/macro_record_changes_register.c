// Registers replaced by the instructions SHCASM emits for one macro.
#include "shcpep_crt.h"
#include "shcpep_mask.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

// VC6 in R04 to R13 builds this function in record_changes_register.c, which
// includes this file with SHCPEP_RECORD_CHANGES defined.
#if !SHC_VC6 || defined(SHCPEP_RECORD_CHANGES)

// A global R1 exits at the first test, before the unconditional
// scratch register check. A DR or FV skips the global test.
#define TEST_RESTORED_REGISTER(reg)                                            \
    {                                                                          \
        if ((reg >= SHC_REG_R1 && reg <= SHC_REG_R14) ||                       \
            (reg >= SHC_REG_FR1 && reg <= SHC_REG_FR15)) {                     \
            if (IS_GLOBAL_REG(reg)) {                                          \
                break;                                                         \
            }                                                                  \
            changed = 1;                                                       \
        }                                                                      \
        if ((reg >= SHC_REG_DR2 && reg <= SHC_REG_DR14) ||                     \
            (reg >= SHC_REG_FV4 && reg <= SHC_REG_FV12)) {                     \
            changed = 1;                                                       \
        }                                                                      \
        if (reg == SHC_REG_R1 || reg == SHC_REG_SP || reg == SHC_REG_PR) {     \
            changed = 1;                                                       \
        }                                                                      \
    }

#define TEST_DESTINATION(rec)                                                  \
    {                                                                          \
        ADD_QUERY_REGISTER(writes, (rec)->u2.ea2->base);                       \
        if (REG_MASK_INTERSECT(query, writes)) {                               \
            changed = 1;                                                       \
        }                                                                      \
    }

char SHC_CDECL macro_record_changes_register(shcpep_psd *rec, signed char reg)
{
    unsigned int writes[2];
    unsigned int query[2];
    unsigned char changed;
#if !SHC_VC6
    unsigned char store;
#endif
    short helper;
    signed char scratch;

    CLEAR_QUERY_MASK(writes);
    CLEAR_QUERY_MASK(query);
    ADD_QUERY_REGISTER(query, reg);
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_str_mcrrgchk_start);
    }
    changed = 0;
    // VC6 in R04 to R13 emits CALL first. The VC4.1 order puts the R0 and R1
    // tests for CASEJMP ahead of the helper lookup.
    switch (rec->op) {
#if !SHC_VC6
    case SHC_OP_CASEJMP:
        if (reg == SHC_REG_R0 || reg == SHC_REG_R1) {
            changed = 1;
        }
        break;
    case SHC_OP_ENTER:
        if (reg == SHC_REG_R0 || reg == SHC_REG_SP) {
            changed = 1;
        }
        break;
    case SHC_OP_EXIT:
    case SHC_OP_RETURN:
        TEST_RESTORED_REGISTER(reg);
        break;
#endif
    case SHC_OP_CALL:
        helper = rec->u1.ea1->labels->lab0;
        if (helper == SHCPEP_HELPER_QUICK_STRCMP1 ||
            helper == SHCPEP_HELPER_SLOW_STRCMP1) {
            if (reg >= SHC_REG_R0 && reg <= SHC_REG_R7) {
                changed = 1;
                break;
            }
        } else if (helper <= SHCPEP_LAST_HELPER) {
            switch (reg) {
            case SHC_REG_R0:
                changed = g_runtime_call_changes_r0[helper];
                break;
            case SHC_REG_R2:
                if (helper == SHCPEP_HELPER_QUICK_MVN ||
                    helper == SHCPEP_HELPER_SLOW_MVN) {
                    changed = 1;
                }
                break;
            case SHC_REG_FR0:
            case SHC_REG_DR0:
            case SHC_REG_FV0:
                if (helper == SHCPEP_HELPER_DTOF || helper == SHCPEP_HELPER_UTOF
#if SHC_RELEASE >= 5026
                    || helper == SHCPEP_HELPER_U2D
#endif
                ) {
                    changed = 1;
                }
                break;
#if SHC_RELEASE >= 5026
            case SHC_REG_FR1:
                if (helper == SHCPEP_HELPER_U2D) {
                    changed = 1;
                }
                break;
#endif
            default:
                break;
            }
            if (changed) {
                break;
            }
        }
        // A helper also has CALL's scratch and link effects.
        // Fall through.
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        ADD_QUERY_REGISTER(writes, (signed char)rec->tmp);
        if (REG_MASK_INTERSECT(query, writes)) {
            changed = 1;
        }
        if (reg == SHC_REG_PC || reg == SHC_REG_PR) {
            changed = 1;
        }
        break;
#if SHC_VC6
    case SHC_OP_ENTER:
        if (reg == SHC_REG_R0 || reg == SHC_REG_SP) {
            changed = 1;
        }
        break;
    case SHC_OP_EXIT:
    case SHC_OP_RETURN:
        TEST_RESTORED_REGISTER(reg);
        break;
    // A common case loses two destination tests. VC6 in R04 to R13 emits
    // MOVA_PC first, and VC4.1 MOVA_LC.
    case SHC_OP_MOVA_PC:
        TEST_DESTINATION(rec);
        break;
    case SHC_OP_MOVA_LC:
        TEST_DESTINATION(rec);
        break;
#else
    case SHC_OP_MOV_LOC:
        store = rec->misc & SHCPEP_MOV_LOC_STORE;
        if (store == SHCPEP_MOV_LOC_STORE) {
            scratch = (signed char)rec->tmp;
            ADD_QUERY_REGISTER(writes, scratch);
            if (REG_MASK_INTERSECT(writes, query)) {
                changed = 1;
            }
        }
        if (!store) {
            scratch = (signed char)rec->tmp;
            ADD_QUERY_REGISTER(writes, scratch);
            ADD_QUERY_REGISTER(writes, rec->u2.ea2->base);
            if (REG_MASK_INTERSECT(writes, query)) {
                changed = 1;
            }
        }
        break;
    case SHC_OP_MOVA_LC:
        TEST_DESTINATION(rec);
        break;
    case SHC_OP_MOVA_PC:
        TEST_DESTINATION(rec);
        break;
#endif
    case SHC_OP_MOVI:
        TEST_DESTINATION(rec);
        break;
#if SHC_VC6
    case SHC_OP_MOV_LOC:
        if ((rec->misc & SHCPEP_MOV_LOC_STORE) == SHCPEP_MOV_LOC_STORE) {
            ADD_QUERY_REGISTER(writes, (signed char)rec->tmp);
            if (REG_MASK_INTERSECT(writes, query)) {
                changed = 1;
            }
        }
        if (!(rec->misc & SHCPEP_MOV_LOC_STORE)) {
            ADD_QUERY_REGISTER(writes, (signed char)rec->tmp);
            ADD_QUERY_REGISTER(writes, rec->u2.ea2->base);
            if (REG_MASK_INTERSECT(writes, query)) {
                changed = 1;
            }
        }
        break;
#endif
    case SHC_OP_MOVA_FC:
        ADD_QUERY_REGISTER(writes, (signed char)rec->tmp);
        ADD_QUERY_REGISTER(writes, rec->u2.ea2->base);
        if (REG_MASK_INTERSECT(query, writes)) {
            changed = 1;
        }
        break;
#if SHC_VC6
    case SHC_OP_CASEJMP:
        if (reg == SHC_REG_R0 || reg == SHC_REG_R1) {
            changed = 1;
        }
        break;
#endif
    case SHC_OP_FMOV_IMM:
        scratch = (signed char)rec->tmp;
        if (scratch != SHC_REG_R0 && reg == SHC_REG_FPUL) {
            changed = 1;
        }
        ADD_QUERY_REGISTER(writes, scratch);
        ADD_QUERY_REGISTER(writes, rec->u2.ea2->base);
        if (REG_MASK_INTERSECT(query, writes)) {
            changed = 1;
        }
        break;
    case SHC_OP_FPRSET:
#if SHC_RELEASE >= 5026
        // Changing the precision changes the meaning of every FR.
        ADD_QUERY_REGISTER(writes, rec->u1.ea1->base);
        ADD_QUERY_REGISTER(writes, rec->u2.ea2->base);
        ADD_QUERY_REGISTER(writes, SHC_REG_FV0);
        ADD_QUERY_REGISTER(writes, SHC_REG_FV4);
        ADD_QUERY_REGISTER(writes, SHC_REG_FV8);
        ADD_QUERY_REGISTER(writes, SHC_REG_FV12);
        ADD_QUERY_REGISTER(writes, SHC_REG_FPSCR);
#endif
        if (REG_MASK_INTERSECT(query, writes)) {
            changed = 1;
        }
        break;
#if SHC_RELEASE >= 5026
    // From R26 on, XMTRX occupies a separate bit from XF0 through
    // XF15, so this write does not count for any of them. From R31 on,
    // EXTLD also writes the base of its first operand.
    case SHC_OP_EXTLD:
        if (reg == SHC_REG_XMTRX) {
            changed = 1;
        }
#if SHC_RELEASE >= 5031
        ADD_QUERY_REGISTER(writes, rec->u1.ea1->base);
        if (REG_MASK_INTERSECT(query, writes)) {
            changed = 1;
        }
#endif
        break;
#endif
    default:
        break;
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_str_mcrrgchk_end, (signed char)changed);
    }
    return changed;
}
#endif
