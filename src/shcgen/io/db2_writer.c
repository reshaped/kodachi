// Writes DB2, whose records shcgen_db2.h describes. generate_function has each
// function's parameters and locals written before its body, and its logical
// registers after.
#include "shcgen_crt.h"
#include "shcgen_db2.h"
#include "shcgen_io.h"
#include "shcgen_request.h"

void SHC_CDECL write_db2_function_locations(shcgen_node *func)
{
    shcgen_param_block *chunk;
    unsigned char prototype_count;
    unsigned char mark_parameters;
    signed char param_no;
    int slot;
    int byte;
    short param_symno;
    unsigned char param_flags;

#define INCOMING                                                               \
    g_symbol_table[SHCGEN_ABS_INDEX((int)chunk->symno[slot])].storage
#define INCOMING_IN_REGISTER ((INCOMING.type & SHC_EA_MODE_MASK) == SHC_EA_REG)
// For the parameter's marker, the originals read prototype_count as a signed
// char before subtracting 1. With the count unsigned, VC4.1's function has 929
// bytes, not 924, in R26. VC6's function has 978, not 954. The originals also
// pass each record's length as a signed char, here and in write_db2_lreg_table.
// With the length unsigned, 14 bytes of each function differ in VC4.1's
// releases.
#define MARKER                                                                 \
    ((mark_parameters == 0 || prototype_count == 0 ||                          \
      (int)(signed char)prototype_count - 1 >= (int)param_no)                  \
         ? 0                                                                   \
         : 1)

    if (write_file_bytes(g_db2_file, &g_assigned_symbol_count, 2) == -1) {
        report_stage_message(SHCGEN_MSG_WRITE_FAILED, func->filn,
                             (unsigned int)func->line, func->listno, 0);
    }
    mark_parameters = (unsigned char)(SHCGEN_NODE_SYMBOL(func).sym_flags &
                                      SHCGEN_SYMFLAG_NONFIXED);
    prototype_count = SHCGEN_NODE_SYMBOL(func).prototype_count;
    param_no = 0;
    for (chunk = SHCGEN_NODE_SYMBOL(func).info.params; chunk != 0;
         chunk = chunk->next) {
        for (slot = 0; slot < SHCGEN_PARAM_BLOCK_SLOTS; slot++) {
            g_db2_param_record[SHCGEN_DB2_KIND] = SHCGEN_DB2_PARAMETER;
            param_no++;
            param_symno = chunk->symno[slot];
            if (param_symno == -1) {
                break;
            }
            param_symno = (short)(param_symno - SHCGEN_SYMBOL_BIAS);
            g_db2_param_record[SHCGEN_DB2_SYMBOL] =
                ((unsigned char *)&param_symno)[0];
            g_db2_param_record[SHCGEN_DB2_SYMBOL + 1] =
                ((unsigned char *)&param_symno)[1];
            param_flags = chunk->state[slot];
            if ((param_flags & SHCGEN_PARAM_TRANSFER) == 0) {
                if (INCOMING_IN_REGISTER) {
                    g_db2_param_record[SHCGEN_DB2_LOCATION] =
                        SHCGEN_DB2_REGISTER;
                    g_db2_param_record[SHCGEN_DB2_PLACE] =
                        (unsigned char)INCOMING.base;
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER] = MARKER;
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER + 1] = 0;
                    g_db2_param_record[SHCGEN_DB2_LENGTH] =
                        SHCGEN_DB2_AFTER_REGISTER + 1;
                } else {
                    g_db2_param_record[SHCGEN_DB2_LOCATION] = SHCGEN_DB2_FRAME;
                    for (byte = 0; (unsigned int)byte < sizeof(int); byte++) {
                        g_db2_param_record[SHCGEN_DB2_PLACE + byte] =
                            ((unsigned char *)&INCOMING.disp)[byte];
                    }
                    g_db2_param_record[SHCGEN_DB2_AFTER_FRAME] = MARKER;
                    g_db2_param_record[SHCGEN_DB2_AFTER_FRAME + 1] = 0;
                    g_db2_param_record[SHCGEN_DB2_LENGTH] =
                        SHCGEN_DB2_AFTER_FRAME + 1;
                }
            } else if ((param_flags & SHCGEN_PARAM_REG_HOME) != 0) {
                if (INCOMING_IN_REGISTER) {
                    g_db2_param_record[SHCGEN_DB2_LOCATION] =
                        SHCGEN_DB2_REGISTER;
                    g_db2_param_record[SHCGEN_DB2_PLACE] =
                        *(unsigned char *)&chunk->home[slot];
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER] = MARKER;
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER + 1] =
                        SHCGEN_DB2_INCOMING | SHCGEN_DB2_INCOMING_REG;
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER + 2] =
                        (unsigned char)INCOMING.base;
                    g_db2_param_record[SHCGEN_DB2_LENGTH] =
                        SHCGEN_DB2_AFTER_REGISTER + 2;
                } else {
                    g_db2_param_record[SHCGEN_DB2_LOCATION] =
                        SHCGEN_DB2_REGISTER;
                    g_db2_param_record[SHCGEN_DB2_PLACE] =
                        *(unsigned char *)&chunk->home[slot];
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER] = MARKER;
                    g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER + 1] =
                        SHCGEN_DB2_INCOMING;
                    for (byte = 0; (unsigned int)byte < sizeof(int); byte++) {
                        g_db2_param_record[SHCGEN_DB2_AFTER_REGISTER + 2 +
                                           byte] =
                            ((unsigned char *)&INCOMING.disp)[byte];
                    }
                    g_db2_param_record[SHCGEN_DB2_LENGTH] =
                        SHCGEN_DB2_PARAM_BYTES - 1;
                }
            } else {
                // assign_parameter_home moves a parameter into the frame
                // only when it arrives in a register, INCOMING.base.
                g_db2_param_record[SHCGEN_DB2_LOCATION] = SHCGEN_DB2_FRAME;
                for (byte = 0; (unsigned int)byte < sizeof(int); byte++) {
                    g_db2_param_record[SHCGEN_DB2_PLACE + byte] =
                        ((unsigned char *)&chunk->home[slot])[byte];
                }
                g_db2_param_record[SHCGEN_DB2_AFTER_FRAME] = MARKER;
                g_db2_param_record[SHCGEN_DB2_AFTER_FRAME + 1] =
                    SHCGEN_DB2_INCOMING | SHCGEN_DB2_INCOMING_REG;
                g_db2_param_record[SHCGEN_DB2_AFTER_FRAME + 2] =
                    (unsigned char)INCOMING.base;
                g_db2_param_record[SHCGEN_DB2_LENGTH] =
                    SHCGEN_DB2_AFTER_FRAME + 2;
            }
            if (write_file_bytes(
                    g_db2_file, g_db2_param_record,
                    (signed char)g_db2_param_record[SHCGEN_DB2_LENGTH] + 1) ==
                -1) {
                report_stage_message(SHCGEN_MSG_WRITE_FAILED, func->filn,
                                     (unsigned int)func->line, func->listno, 0);
            }
        }
    }
    write_db2_scope_locals((short)(func->child->symx + SHCGEN_SYMBOL_BIAS));
#undef MARKER
#undef INCOMING_IN_REGISTER
#undef INCOMING
}

#define LOCAL_NUMBER (block->locals.symno[slot])
#define SCOPE_SYMBOL g_symbol_table[SHCGEN_ABS_INDEX(sym_index)]
#define LOCAL_SYMBOL g_symbol_table[SHCGEN_ABS_INDEX((int)LOCAL_NUMBER)]
#define LOCAL_BASE_TYPE (LOCAL_SYMBOL.type & SHCGEN_TY_BASE_MASK)

// From R04 on, VC6 reads only the low word of sym_index when the caller
// promotes it to int. VC4 generates the same code either way.
void SHC_CDECL write_db2_scope_locals(short sym_index)
{
    // One pointer walks both of the scope's lists, as one register does
    // in the original. The first loop reads block->locals, and the second
    // block->children.
    union scope_block {
        shcgen_local_block locals;
        shcgen_child_block children;
    } *block;
    int slot;
    unsigned int byte;
    short symbol_id;

    for (block = (union scope_block *)SCOPE_SYMBOL.detail.locals; block != 0;
         block = (union scope_block *)block->locals.next) {
        for (slot = 0; slot < SHCGEN_LOCAL_BLOCK_SLOTS; slot++) {
            if (LOCAL_NUMBER == -1) {
                break;
            }
            if (g_request->optimize == 0 || g_no_reg_ranges != 0 ||
                ((LOCAL_SYMBOL.type & SHCGEN_TY_KIND_MASK) !=
                     SHCGEN_TY_INTEGER &&
                 LOCAL_BASE_TYPE != SHCGEN_TY_FLOAT &&
                 LOCAL_BASE_TYPE != SHCGEN_TY_POINTER &&
                 (!SHCGEN_DOUBLE_IN_REGS(g_request) ||
                  (LOCAL_BASE_TYPE != SHCGEN_TY_DOUBLE &&
                   LOCAL_BASE_TYPE != SHCGEN_TY_LONG_DOUBLE)))) {
                g_db2_local_record[SHCGEN_DB2_KIND] = SHCGEN_DB2_LOCAL;
                symbol_id = (short)(LOCAL_NUMBER - SHCGEN_SYMBOL_BIAS);
                g_db2_local_record[SHCGEN_DB2_SYMBOL] =
                    ((unsigned char *)&symbol_id)[0];
                g_db2_local_record[SHCGEN_DB2_SYMBOL + 1] =
                    ((unsigned char *)&symbol_id)[1];
                if (LOCAL_SYMBOL.sclass == SHCGEN_SCLASS_REGISTER) {
                    g_db2_local_record[SHCGEN_DB2_LOCATION] =
                        SHCGEN_DB2_REGISTER;
                    g_db2_local_record[SHCGEN_DB2_PLACE] =
                        (unsigned char)LOCAL_SYMBOL.storage.base;
                    g_db2_local_record[SHCGEN_DB2_LENGTH] = SHCGEN_DB2_PLACE;
                } else if (LOCAL_SYMBOL.sclass == SHCGEN_SCLASS_AUTO) {
                    // SHCASM adjusts a negative frame offset for the saved
                    // registers.
                    g_db2_local_record[SHCGEN_DB2_LOCATION] = SHCGEN_DB2_FRAME;
                    for (byte = 0; byte < sizeof(int); byte++) {
                        g_db2_local_record[SHCGEN_DB2_PLACE + byte] =
                            ((unsigned char *)&LOCAL_SYMBOL.storage.disp)[byte];
                    }
                    g_db2_local_record[SHCGEN_DB2_LENGTH] =
                        SHCGEN_DB2_LOCAL_BYTES - 1;
                } else {
                    continue;
                }
                if (write_file_bytes(
                        g_db2_file, g_db2_local_record,
                        (int)((signed char)
                                  g_db2_local_record[SHCGEN_DB2_LENGTH] +
                              1)) == -1) {
                    report_stage_message(SHCGEN_MSG_WRITE_FAILED, 1, 0, 0, 0);
                }
            }
        }
    }
    for (block = (union scope_block *)SCOPE_SYMBOL.info.children; block != 0;
         block = (union scope_block *)block->children.next) {
        for (slot = 0; slot < SHCGEN_CHILD_BLOCK_SLOTS; slot++) {
            symbol_id = block->children.symno[slot];
            if (symbol_id == -1) {
                break;
            }
            write_db2_scope_locals(symbol_id);
        }
    }
}

void SHC_CDECL write_db2_lreg_table(void)
{
    unsigned int byte;
    short zero_count;
    shcgen_lreg_entry *entry;

    if (g_request->optimize != 0 && g_no_reg_ranges == 0) {
        if (write_file_bytes(g_db2_file, &g_lreg_entry_count, 2) == -1) {
            report_stage_message(SHCGEN_MSG_WRITE_FAILED, 1, 0, 0, 0);
        }
        for (entry = g_lreg_table; entry->lreg != 0; entry++) {
            g_db2_lreg_record[SHCGEN_DB2_LREG] =
                ((unsigned char *)&entry->lreg)[0];
            g_db2_lreg_record[SHCGEN_DB2_LREG + 1] =
                ((unsigned char *)&entry->lreg)[1];
            if (entry->reg > 0) {
                g_db2_lreg_record[SHCGEN_DB2_LREG_LOCATION] =
                    SHCGEN_DB2_REGISTER;
                g_db2_lreg_record[SHCGEN_DB2_LREG_PLACE] =
                    (unsigned char)entry->reg;
                g_db2_lreg_record[SHCGEN_DB2_LENGTH] = SHCGEN_DB2_LREG_PLACE;
            } else {
                g_db2_lreg_record[SHCGEN_DB2_LREG_LOCATION] = SHCGEN_DB2_FRAME;
                for (byte = 0; byte < sizeof(entry->storage.disp); byte++) {
                    g_db2_lreg_record[SHCGEN_DB2_LREG_PLACE + byte] =
                        ((unsigned char *)&entry->storage.disp)[byte];
                }
                g_db2_lreg_record[SHCGEN_DB2_LENGTH] =
                    SHCGEN_DB2_LREG_BYTES - 1;
            }
            if (write_file_bytes(
                    g_db2_file, g_db2_lreg_record,
                    (int)(signed char)g_db2_lreg_record[SHCGEN_DB2_LENGTH] +
                        1) == -1) {
                report_stage_message(SHCGEN_MSG_WRITE_FAILED, 1, 0, 0, 0);
            }
        }
    } else {
        zero_count = 0;
        if (write_file_bytes(g_db2_file, &zero_count, 2) == -1) {
            report_stage_message(SHCGEN_MSG_WRITE_FAILED, 1, 0, 0, 0);
        }
    }
}
