#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_file.h"

// DRn's number less DR_TO_FR is FRn's.
#define DR_TO_FR (SHC_REG_DR0 - SHC_REG_FR0)

#define PARAM_SYMBOL(block, index)                                             \
    g_symbol_table[SHCGEN_ABS_INDEX((int)(block)->symno[index])]

// A double in DRn goes through memory as FRn and FR(n+1), a word each.
// FIRST_MEMORY_FPR(reg) is the FR whose word goes at the lower address, and
// NEXT_MEMORY_FPR steps reg to the other. From R31 on, a little-endian request
// puts FR(n+1), DRn's low half, first.
#if SHC_RELEASE >= 5031
#define FIRST_MEMORY_FPR(reg)                                                  \
    (g_request->little_endian == 0 ? (signed char)((reg) - DR_TO_FR)           \
                                   : (signed char)((reg) - (DR_TO_FR - 1)))
#define NEXT_MEMORY_FPR(reg) (g_request->little_endian == 0 ? ++(reg) : --(reg))
#else
#define FIRST_MEMORY_FPR(reg) ((signed char)((reg) - DR_TO_FR))
#define NEXT_MEMORY_FPR(reg) ((reg) + 1)
#endif

// A memory move's flags, and the operand of a pair's other FR. VC6 builds R04
// and later only with reg stepped before the call, and VC4.1 the earlier
// releases only with it stepped in the argument.
#if SHC_VC6
#define PARAM_MEMORY_FLAGS ((int)(size_code | (signed char)psd_flags))
#define FILL_NEXT_MEMORY_FPR(loc, reg)                                         \
    do {                                                                       \
        NEXT_MEMORY_FPR(reg);                                                  \
        fill_ea(loc, SHC_EA_REG, reg, -1, 0, 0, 0);                            \
    } while (0)
#else
#define PARAM_MEMORY_FLAGS ((int)(psd_flags | size_code))
#define FILL_NEXT_MEMORY_FPR(loc, reg)                                         \
    fill_ea(loc, SHC_EA_REG, NEXT_MEMORY_FPR(reg), -1, 0, 0, 0)
#endif

void SHC_CDECL move_parameters_to_storage(shcgen_node *node)
{
    shcgen_ea *home;
    short i;
    shcgen_param_block *param_list;
    shcgen_ea *incoming;
    unsigned char psd_flags;
    signed char mov_flags;
    signed char size_code;
    short work_reg;
    signed char base_reg;
    // The frame side's displacement, cut to a signed byte. The second word goes
    // at frame_disp + 4. That is right only for a displacement from -128 to
    // 127. One of 0x1fc becomes -4, and puts the second word at 0.
    signed char frame_disp;

    param_list =
        g_symbol_table[SHCGEN_ABS_INDEX(
                           (int)(short)(node->symx + SHCGEN_SYMBOL_BIAS))]
            .info.params;
    while (param_list != 0) {
        for (i = 0; i < SHCGEN_PARAM_BLOCK_SLOTS; i++) {
            if (param_list->symno[i] == -1) {
                break;
            }
            if ((param_list->state[i] & SHCGEN_PARAM_TRANSFER) == 0) {
                continue;
            }
            size_code = mov_flags = psd_flags = 0;
            home = (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
            if ((param_list->state[i] & SHCGEN_PARAM_REG_HOME) != 0) {
                fill_ea(home, SHC_EA_REG, (signed char)param_list->home[i], -1,
                        0, 0, 0);
            } else {
                fill_ea(home, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0,
                        param_list->home[i], 0);
            }
            // size_code and mov_flags take the parameter's width and
            // signedness. Only a move through the frame reads size_code. A move
            // between registers moves the whole register, as a long. mov_flags
            // is 0 already, but the originals store 0 again for a signed type.
            // Without those stores, the function is 12 to 16 bytes shorter in
            // VC4.1's releases. In VC6's, it is 5 bytes shorter.
            switch (PARAM_SYMBOL(param_list, i).type &
                    SHCGEN_TY_UNQUALIFIED_MASK) {
            case SHCGEN_TY_CHAR:
                size_code = SHC_SIZE_BYTE;
                mov_flags = 0;
                break;
            case SHCGEN_TY_CHAR | SHCGEN_TY_UNSIGNED:
                size_code = SHC_SIZE_BYTE;
                mov_flags = SHCGEN_MOV_LOC_UNSIGNED;
                break;
            case SHCGEN_TY_SHORT:
                size_code = SHC_SIZE_WORD;
                mov_flags = 0;
                break;
            case SHCGEN_TY_SHORT | SHCGEN_TY_UNSIGNED:
                size_code = SHC_SIZE_WORD;
                mov_flags = SHCGEN_MOV_LOC_UNSIGNED;
                break;
            case SHCGEN_TY_INT:
            case SHCGEN_TY_LONG:
            case SHCGEN_TY_FLOAT:
#if SHC_RELEASE != 5010
            case SHCGEN_TY_DOUBLE:
            case SHCGEN_TY_LONG_DOUBLE:
#endif
                size_code = SHC_SIZE_LONG;
                mov_flags = 0;
                break;
            case SHCGEN_TY_INT | SHCGEN_TY_UNSIGNED:
            case SHCGEN_TY_LONG | SHCGEN_TY_UNSIGNED:
            case SHCGEN_TY_POINTER:
                size_code = SHC_SIZE_LONG;
                mov_flags = SHCGEN_MOV_LOC_UNSIGNED;
                break;
            default:
                report_stage_message(SHCGEN_MSG_BAD_PARAMETER_TYPE, 1, 0, 0, 0);
                break;
            }
            if ((PARAM_SYMBOL(param_list, i).type & SHCGEN_TY_VOLATILE) != 0) {
                psd_flags = SHC_EA_VOLATILE;
            }
            incoming = (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
            if (PARAM_SYMBOL(param_list, i).storage.type == SHC_EA_REG) {
                fill_ea(incoming, SHC_EA_REG,
                        PARAM_SYMBOL(param_list, i).storage.base, -1, 0, 0, 0);
                mov_flags |= SHCGEN_MOV_LOC_STORE;
            } else {
                fill_ea(incoming, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0,
                        PARAM_SYMBOL(param_list, i).storage.disp, 0);
            }
            // The symbol takes home before a double's moves below rewrite its
            // DRs as FRs.
            copy_ea_into(&PARAM_SYMBOL(param_list, i).storage, home);
            if ((incoming->type & SHC_EA_MODE_MASK) == SHC_EA_REG &&
                (home->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
                if (SHCGEN_LOAD_STORE_DOUBLE(
                        PARAM_SYMBOL(param_list, i).type)) {
                    base_reg = (signed char)(incoming->base - DR_TO_FR);
                    fill_ea(incoming, SHC_EA_REG, base_reg, -1, 0, 0, 0);
                    fill_ea(home, SHC_EA_REG,
                            (signed char)param_list->home[i] - DR_TO_FR, -1, 0,
                            0, 0);
                    fill_psd_record(&g_psd_scratch, SHC_OP_FMOV,
                                    (int)(SHC_SIZE_LONG | psd_flags),
                                    (int)mov_flags, g_stmt_serial, g_msg_filn,
                                    g_msg_line, incoming, home, 0, -1);
                    emit_psd_record(&g_psd_scratch, 0);
                    incoming =
                        (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                    fill_ea(incoming, SHC_EA_REG, base_reg + 1, -1, 0, 0, 0);
                    home = (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                    fill_ea(home, SHC_EA_REG,
                            (signed char)param_list->home[i] - (DR_TO_FR - 1),
                            -1, 0, 0, 0);
                    fill_psd_record(&g_psd_scratch, SHC_OP_FMOV,
                                    (int)(SHC_SIZE_LONG | psd_flags),
                                    (int)mov_flags, g_stmt_serial, g_msg_filn,
                                    g_msg_line, incoming, home, 0, -1);
                    emit_psd_record(&g_psd_scratch, 0);
                } else if (SHCGEN_LOAD_STORE_FLOAT(
                               PARAM_SYMBOL(param_list, i).type)) {
                    fill_psd_record(&g_psd_scratch, SHC_OP_FMOV,
                                    (int)(SHC_SIZE_LONG | psd_flags),
                                    (int)mov_flags, g_stmt_serial, g_msg_filn,
                                    g_msg_line, incoming, home, 0, -1);
                    emit_psd_record(&g_psd_scratch, 0);
                } else {
                    fill_psd_record(&g_psd_scratch, SHC_OP_MOV,
                                    (int)(SHC_SIZE_LONG | psd_flags),
                                    (int)mov_flags, g_stmt_serial, g_msg_filn,
                                    g_msg_line, incoming, home, 0, -1);
                    emit_psd_record(&g_psd_scratch, 0);
                }
            } else {
                if (SHCGEN_LOAD_STORE_DOUBLE(
                        PARAM_SYMBOL(param_list, i).type)) {
                    if ((incoming->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
                        base_reg = FIRST_MEMORY_FPR(incoming->base);
                        frame_disp = home->disp;
                        fill_ea(incoming, SHC_EA_REG, base_reg, -1, 0, 0, 0);
                        work_reg = choose_general_register(0, 0, 0);
                        remove_serial_from_free_ranges(
                            (unsigned int)(short)SHCGEN_REG_BIT(work_reg),
                            g_stmt_serial);
                        fill_psd_record(&g_psd_scratch, SHC_OP_MOV_LOC,
                                        PARAM_MEMORY_FLAGS, (int)mov_flags,
                                        g_stmt_serial, g_msg_filn, g_msg_line,
                                        incoming, home, g_sptravel,
                                        (int)work_reg);
                        emit_psd_record(&g_psd_scratch, 0);
                        incoming =
                            (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                        FILL_NEXT_MEMORY_FPR(incoming, base_reg);
                        home =
                            (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                        fill_ea(home, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0,
                                (int)frame_disp + 4, 0);
                    } else {
                        base_reg = FIRST_MEMORY_FPR(home->base);
                        frame_disp = incoming->disp;
                        fill_ea(home, SHC_EA_REG, base_reg, -1, 0, 0, 0);
                        work_reg = choose_general_register(0, 0, 0);
                        remove_serial_from_free_ranges(
                            (unsigned int)(short)SHCGEN_REG_BIT(work_reg),
                            g_stmt_serial);
                        fill_psd_record(&g_psd_scratch, SHC_OP_MOV_LOC,
                                        PARAM_MEMORY_FLAGS, (int)mov_flags,
                                        g_stmt_serial, g_msg_filn, g_msg_line,
                                        incoming, home, g_sptravel,
                                        (int)work_reg);
                        emit_psd_record(&g_psd_scratch, 0);
                        incoming =
                            (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                        fill_ea(incoming, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0,
                                (int)frame_disp + 4, 0);
                        home =
                            (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                        FILL_NEXT_MEMORY_FPR(home, base_reg);
                    }
                    work_reg = choose_general_register(0, 0, 0);
                    remove_serial_from_free_ranges(
                        (unsigned int)(short)SHCGEN_REG_BIT(work_reg),
                        g_stmt_serial);
                    fill_psd_record(&g_psd_scratch, SHC_OP_MOV_LOC,
                                    PARAM_MEMORY_FLAGS, (int)mov_flags,
                                    g_stmt_serial, g_msg_filn, g_msg_line,
                                    incoming, home, g_sptravel, (int)work_reg);
                } else {
                    work_reg = choose_general_register(0, 0, 0);
                    remove_serial_from_free_ranges(
                        (unsigned int)(short)SHCGEN_REG_BIT(work_reg),
                        g_stmt_serial);
                    fill_psd_record(&g_psd_scratch, SHC_OP_MOV_LOC,
                                    PARAM_MEMORY_FLAGS, (int)mov_flags,
                                    g_stmt_serial, g_msg_filn, g_msg_line,
                                    incoming, home, g_sptravel, (int)work_reg);
                }
                emit_psd_record(&g_psd_scratch, 0);
            }
        }
        param_list = param_list->next;
    }
}
