// The expanders of the ops that change the flow of control: switches, a
// function's entry and exit, calls, jumps and conditional jumps.

#include "shcasm_crt.h"
#include "shcasm_debug.h"
#include "shcasm_emit.h"
#include "shcasm_encode.h"
#include "shcasm_iop.h"
#include "shcasm_queue.h"
#include "shcasm_relax.h"
#include "shcasm_sysrof.h"

// The ".RES" that aligns a jump table.
#if SHC_RELEASE == 5028
#define TABLE_RES g_str_switch_res
#else
#define TABLE_RES g_str_dot_res
#endif

// Begin or queue an instruction of a switch. Its record has no place in the
// source, since a CASEJMP's line_no holds a label. BEGIN_SWITCH_LOAD also
// clears the entry's IOP bits, from R03 on.
#define BEGIN_SWITCH(opcode, size)                                             \
    init_expanded_record(&NEXT_ENTRY, (opcode), (size), 0, 0, 0, rec->stmt_id, \
                         0, 0)
#define BEGIN_SWITCH_LOAD(size)                                                \
    init_expanded_record_ext(&NEXT_ENTRY, SHC_OP_MOV, (size), 0, 0, 0,         \
                             rec->stmt_id, 0, 0)
#define QUEUE_SWITCH(opcode, source, destination)                              \
    do {                                                                       \
        BEGIN_SWITCH(opcode, SHC_SIZE_LONG);                                   \
        END_ENTRY(source, destination);                                        \
    } while (0)

// Read the byte of g_lit_input that says whether a pool follows the op, and
// mark the last instruction queued if one does.
#define READ_POOL_MARK(rec, has_pool)                                          \
    do {                                                                       \
        if (!((rec)->flags & SHCASM_EMIT_POOL_AFTER)) {                        \
            SHCASM_READ_BYTES(g_lit_input, &(has_pool), 1);                    \
            if ((has_pool) == 1) {                                             \
                LAST_ENTRY.flags |= SHCASM_EMIT_POOL_AFTER;                    \
            }                                                                  \
        }                                                                      \
    } while (0)

// End an entry whose target is rec's op1, which leaves rec.
#define END_WITH_TARGET(rec)                                                   \
    do {                                                                       \
        NEXT_ENTRY.u1.op1 = (rec)->u1.op1;                                     \
        (rec)->u1.op1 = 0;                                                     \
        NEXT_ENTRY.u2.op2 = 0;                                                 \
        g_expand_write_cnt++;                                                  \
    } while (0)

// Whether the pool holds rec's target as a word.
#define TARGET_IS_WORD(rec)                                                    \
    is_word_symbol_literal((rec)->u1.op1->offset, (rec)->u1.op1->labels)

#if SHC_RELEASE >= 5103
// Set g_iop_literal_addr to the place of the last load from the pool that the
// IOP file's lists have, or to 0. The literal's own address replaces it once
// the pool is written.
#define SET_IOP_LITERAL_ADDR()                                                 \
    do {                                                                       \
        if (g_iop_pool_refs.tail == 0) {                                       \
            g_iop_literal_addr = 0;                                            \
        } else {                                                               \
            g_iop_literal_addr = g_iop_pool_refs.tail->offset;                 \
        }                                                                      \
    } while (0)
#endif

// Begin the indirect call or branch that follows a target's load. From R04 on,
// with an IOP file, the branch also joins that file's list as one of kind.
#if SHC_RELEASE >= 5104
#define BEGIN_INDIRECT(rec, opcode, flags, kind)                               \
    do {                                                                       \
        if (g_request->iop_enabled != 0) {                                     \
            SET_IOP_LITERAL_ADDR();                                            \
            BEGIN_SITE(rec, opcode, flags, SHCASM_IOP_INDIRECT_BRANCH);        \
            append_iop_indirect_branch(                                        \
                &g_iop_indirect_branches,                                      \
                g_section_numbers[g_current_section_kind], (kind),             \
                g_iop_literal_addr, 0);                                        \
        } else {                                                               \
            BEGIN_ENTRY(rec, opcode, flags);                                   \
        }                                                                      \
    } while (0)
#else
#define BEGIN_INDIRECT(rec, opcode, flags, kind) BEGIN_ENTRY(rec, opcode, flags)
#endif

void SHC_CDECL expand_switch_jump(shcasm_inst_record *rec)
{
    short base_label;
    shcasm_inst_record next_op;
    char word_entries;
    char spool_bytes[2];
    short cases_label;
    int n;
    shcasm_label_ref *ref;
    shcasm_inst_record slot_nop;

    base_label = 0;
#if SHC_RELEASE >= 5103
    if (g_request->iop_enabled != 0) {
        g_aux_record_table[find_symbol_by_id(g_function_label_pass2)->aux_index]
            .flags |= SHC_AUX_HAS_SWITCH;
    }
#endif
    // Subtract the first case's value, and send what is then past the last one
    // to the default label. The comparison is unsigned, so it catches a value
    // below the first case too.
    if (rec->u1.switch_min == 0) {
        // The index already starts at 0.
    } else if (rec->u1.switch_min >= -127 && rec->u1.switch_min <= 128) {
        QUEUE_SWITCH(SHC_OP_ADD, CONSTANT_EA(-rec->u1.switch_min),
                     REG_EA(SHC_REG_R0));
    } else {
        init_expanded_record(&next_op, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, 0, 0);
        next_op.u1.op1 = CONSTANT_EA(rec->u1.switch_min);
        next_op.u2.op2 = REG_EA(SHC_REG_R1);
        expand_movi_pseudo(&next_op);
        QUEUE_SWITCH(SHC_OP_SUB, REG_EA(SHC_REG_R1), REG_EA(SHC_REG_R0));
    }
    init_expanded_record(&next_op, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                         rec->stmt_id, 0, 0);
    next_op.u1.op1 = CONSTANT_EA(rec->u2.switch_count);
    next_op.u2.op2 = REG_EA(SHC_REG_R1);
    expand_movi_pseudo(&next_op);
    QUEUE_SWITCH(SHC_OP_CMP_HS, REG_EA(SHC_REG_R1), REG_EA(SHC_REG_R0));
    init_expanded_record(&next_op, SHC_OP_JUMPT, SHC_SIZE_LONG, 0, 0, 0,
                         rec->stmt_id, 0, 0);
    NEW_LABEL_REF(ref, (short)rec->line_no);
    next_op.u1.op1 = LABEL_EA(ref);
    next_op.u2.op2 = 0;
    expand_cond_jump_pseudo(&next_op);

    // Load the case's entry. SH-1 takes the table's address from the pool. The
    // others take it from MOVA, which needs R0, so the index moves to R1.
    word_entries = (char)read_spool_byte();
    if (word_entries == 0) {
        BEGIN_SWITCH(SHC_OP_SHLL2, SHC_SIZE_LONG);
    } else {
        BEGIN_SWITCH(SHC_OP_SHLL, SHC_SIZE_LONG);
    }
    END_ENTRY(REG_EA(SHC_REG_R0), 0);
    if (g_request->cpu == SHCASM_CPU_SH1) {
        init_expanded_record(&next_op, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, 0, 0);
        READ_SPOOLED_LABEL(spool_bytes, &cases_label);
        NEW_LABEL_REF(ref, cases_label);
        next_op.u1.op1 = LABEL_EA(ref);
        next_op.u2.op2 = REG_EA(SHC_REG_R1);
        expand_movi_pseudo(&next_op);
    } else {
        READ_SPOOLED_LABEL(spool_bytes, &base_label);
        QUEUE_SWITCH(SHC_OP_MOV, REG_EA(SHC_REG_R0), REG_EA(SHC_REG_R1));
        BEGIN_SWITCH(SHC_OP_MOVA, SHC_SIZE_LONG);
        READ_SPOOLED_LABEL(spool_bytes, &cases_label);
        NEW_LABEL_REF(ref, cases_label);
        END_ENTRY(PC_EA(0, ref), REG_EA(SHC_REG_R0));
    }
    // The originals queue the load in both arms. With one load, every release
    // is shorter, by 42 to 141 bytes.
    if (word_entries == 0 && g_request->cpu == SHCASM_CPU_SH1) {
        BEGIN_SWITCH_LOAD(SHC_SIZE_LONG);
        END_ENTRY(
            alloc_ea_operand(SHC_EA_INDEXED, SHC_REG_R1, SHC_REG_R0, 0, 0),
            REG_EA(SHC_REG_R0));
    } else {
        BEGIN_SWITCH_LOAD(word_entries == 0 ? SHC_SIZE_LONG : SHC_SIZE_WORD);
        END_ENTRY(
            alloc_ea_operand(SHC_EA_INDEXED, SHC_REG_R1, SHC_REG_R0, 0, 0),
            REG_EA(SHC_REG_R0));
        if (g_request->cpu == SHCASM_CPU_SH1) {
            QUEUE_SWITCH(SHC_OP_ADD, REG_EA(SHC_REG_R1), REG_EA(SHC_REG_R0));
        }
    }
#if SHC_RELEASE >= 5103
    if (g_request->iop_enabled != 0) {
        init_expanded_record_ext(&NEXT_ENTRY,
                                 g_request->cpu == SHCASM_CPU_SH1 ? SHC_OP_JMP
                                                                  : SHC_OP_BRAF,
                                 SHC_SIZE_LONG, SHCASM_IOP_INDIRECT_BRANCH, 0,
                                 0, rec->stmt_id, 0, 0);
#if SHC_RELEASE >= 5104
        append_iop_indirect_branch(
            &g_iop_indirect_branches, g_section_numbers[g_current_section_kind],
            g_request->cpu == SHCASM_CPU_SH1 ? SHCASM_IOP_KIND_JMP
                                             : SHCASM_IOP_KIND_BRAF,
            -1, -1);
#endif
    } else
#endif
    {
        BEGIN_SWITCH(g_request->cpu == SHCASM_CPU_SH1 ? SHC_OP_JMP
                                                      : SHC_OP_BRAF,
                     SHC_SIZE_LONG);
    }
    END_ENTRY(INDIRECT_EA(SHC_REG_R0), 0);

    for (n = 0; n < g_expand_write_cnt; n++) {
        SHCASM_COPY_RECORD(&next_op, &g_expand_queue[n]);
        if (g_request->debug_enabled != 0 &&
            g_current_section_kind == SHCASM_CODE) {
            update_debug_record_state(&next_op);
        }
        if (SHCASM_OPCODE(&next_op) == SHC_OP_LABEL) {
#if SHC_RELEASE >= 5103
            if (g_request->iop_enabled != 0) {
                collect_iop_opcode(&next_op);
            }
#endif
            emit_label_definition(&next_op);
        } else {
#if SHC_RELEASE >= 5103
            g_iop_literal_addr = -1;
#endif
            assemble_instruction(&next_op);
            if (SHCASM_OPCODE(&next_op) == SHC_OP_BRA ||
                SHCASM_OPCODE(&next_op) == SHC_OP_BT_S ||
                SHCASM_OPCODE(&next_op) == SHC_OP_BF_S ||
                SHCASM_OPCODE(&next_op) == SHC_OP_BRAF ||
                SHCASM_OPCODE(&next_op) == SHC_OP_JMP) {
                SHCASM_COPY_RECORD(&slot_nop, &g_zero_record);
                slot_nop.opcode = (char)SHC_OP_NOP;
                slot_nop.flags = SHCASM_IN_DELAY_SLOT | SHC_SIZE_LONG;
                slot_nop.stmt_id = next_op.stmt_id;
                slot_nop.file_no = next_op.file_no;
                slot_nop.line_no = next_op.line_no;
                assemble_instruction(&slot_nop);
            }
        }
        if (SHCASM_OPCODE(&next_op) >= SHCASM_OP_FIRST_HAS_EA) {
            if (next_op.u1.op1 != 0) {
                free_ea_operand(next_op.u1.op1);
            }
            if (next_op.u2.op2 != 0) {
                free_ea_operand(next_op.u2.op2);
            }
        }
        SHCASM_COPY_RECORD(&g_expand_queue[n], &g_zero_record);
    }
    if (g_request->cpu != SHCASM_CPU_SH1) {
        next_op.opcode = SHC_OP_LABEL;
        next_op.u1.label_id = base_label;
#if SHC_RELEASE >= 5103
        if (g_request->iop_enabled != 0) {
            MARK_ADDED_LABEL(next_op);
            collect_iop_opcode(&next_op);
        }
#endif
        emit_label_definition(&next_op);
    }
    g_expand_write_cnt = 0;
    if (g_word_literal_table.count != 0 || g_long_literal_table.count != 0) {
        emit_literal_pool();
    }
    emit_switch_jump_table(cases_label, base_label, word_entries);
}

void SHC_CDECL emit_switch_jump_table(short table_label, short base_label,
                                      int word_entries)
{
    short line_no;
    char record_tag;
    short channel;
    int entry_position;
    int gap;
    short entry_total;

    channel = 0;
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            channel = SHCASM_CHANNEL_LISTING;
        }
    } else {
        channel = SHCASM_CHANNEL_TEXT;
    }
    if (word_entries == 0 || g_request->cpu != SHCASM_CPU_SH1) {
        if (g_location_counter % 4 != 0) {
            if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
                if (g_request->list_flags & SHCASM_LIST_OBJECT) {
                    format_listing_location(g_location_counter);
                }
                g_object_record_break = 1;
                CURRENT_LOCATION += SHCASM_LONG_ALIGN_PAD;
                if (g_request->list_flags & SHCASM_LIST_OBJECT) {
                    gap = SHCASM_LONG_ALIGN_PAD;
                    list_object_code_value(&gap, SHC_SIZE_LONG, 0);
                }
                g_section_object_offsets[g_current_section_kind] +=
                    SHCASM_LONG_ALIGN_PAD;
            } else {
                CURRENT_LOCATION += SHCASM_LONG_ALIGN_PAD;
            }
            if (channel != 0) {
                put_text_at_column(channel, TABLE_RES, SHCASM_FIELD_MNEMONIC);
                write_size_suffix(channel, SHC_SIZE_WORD,
                                  SHCASM_FIELD_MNEMONIC);
                write_decimal(channel, 1, SHCASM_FIELD_OPERAND);
                flush_output_line(channel);
            }
        }
    }
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT ||
        (g_request->list_flags & SHCASM_LIST_OBJECT)) {
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            format_listing_location(CURRENT_LOCATION);
        }
        write_label_name(channel, table_label, SHCASM_FIELD_LABEL);
        flush_output_line(channel);
    }
    SHCASM_READ_BYTES(g_backend_record_input, &record_tag, 1);
    SHCASM_READ_BYTES(g_backend_record_input, &entry_total, 2);
    SHCASM_READ_BYTES(g_backend_record_input, &line_no, 2);
    for (entry_position = 0; entry_position < entry_total; entry_position++) {
        emit_switch_table_entry(table_label, base_label, word_entries);
    }
}

void SHC_CDECL emit_switch_table_entry(short table_label, short base_label,
                                       int word_entries)
{
    char entry_op;
    shcasm_label_ref difference;
    int case_value;
    unsigned int target_bytes;
    short label;
    short listed_value;
    char case_size;
    int empty_addend;

    empty_addend = 0;
    if (word_entries == 0) {
        case_size = SHC_SIZE_LONG;
    } else {
        case_size = SHC_SIZE_WORD;
    }
    SHCASM_READ_BYTES(g_backend_record_input, &entry_op, 1);
    SHCASM_READ_BYTES(g_backend_record_input, &label, 2);
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            format_listing_location(CURRENT_LOCATION);
            put_text_at_column(SHCASM_CHANNEL_LISTING, g_str_dot_data,
                               SHCASM_FIELD_MNEMONIC);
            write_size_suffix(SHCASM_CHANNEL_LISTING, case_size,
                              SHCASM_FIELD_MNEMONIC);
        }
        FLUSH_LONG_SECTION_DATA();
        difference.next = 0;
        difference.sym1 = label;
        if (word_entries == 0 && g_request->cpu == SHCASM_CPU_SH1) {
            difference.sym2 = 0;
            case_value = emit_relocation_expression(&difference, empty_addend,
                                                    CURRENT_LOCATION, 32, 0, 1);
            APPEND_TARGET_VALUE(case_value, target_bytes, SHC_SIZE_LONG);
        } else {
            if (g_request->cpu == SHCASM_CPU_SH1) {
                difference.sym2 = (short)(-table_label);
                case_value = find_symbol_by_id(label)->addr.value -
                             find_symbol_by_id(table_label)->addr.value;
            } else {
                difference.sym2 = (short)(-base_label);
                case_value = find_symbol_by_id(label)->addr.value -
                             find_symbol_by_id(base_label)->addr.value;
            }
            listed_value = (short)case_value;
            APPEND_TARGET_VALUE(case_value, target_bytes,
                                word_entries == 0 ? SHC_SIZE_LONG
                                                  : SHC_SIZE_WORD);
        }
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            if (word_entries == 0 && g_request->cpu == SHCASM_CPU_SH1) {
                list_object_code_value(&empty_addend, SHC_SIZE_LONG, 1);
            } else if (word_entries == 0) {
                list_object_code_value(&case_value, SHC_SIZE_LONG, 1);
            } else {
                list_object_code_value(&listed_value, SHC_SIZE_WORD, 0);
            }
            print_label_ref_expression_to_listing(&difference, 0);
            flush_output_line(SHCASM_CHANNEL_LISTING);
        }
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_dot_data,
                           SHCASM_FIELD_MNEMONIC);
        write_size_suffix(SHCASM_CHANNEL_TEXT, case_size,
                          SHCASM_FIELD_MNEMONIC);
        write_label_name(SHCASM_CHANNEL_TEXT, label, SHCASM_FIELD_OPERAND);
        if (word_entries == 1 || g_request->cpu != SHCASM_CPU_SH1) {
            put_char_at_column(SHCASM_CHANNEL_TEXT, '-', SHCASM_FIELD_OPERAND);
            if (g_request->cpu == SHCASM_CPU_SH1) {
                write_label_name(SHCASM_CHANNEL_TEXT, table_label,
                                 SHCASM_FIELD_OPERAND);
            } else {
                write_label_name(SHCASM_CHANNEL_TEXT, base_label,
                                 SHCASM_FIELD_OPERAND);
            }
        }
        flush_output_line(SHCASM_CHANNEL_TEXT);
        if (word_entries == 0) {
            CURRENT_LOCATION += 4;
        } else {
            CURRENT_LOCATION += 2;
        }
    }
}

void SHC_CDECL expand_enter_pseudo(shcasm_inst_record *rec)
{
    shcasm_sp_adjustment *last;
    shcasm_label_ref *symbol_ref;
    shcasm_sp_adjustment *stack_adjustment;
    unsigned short saved_bit;
    short aux_index;
    shcasm_inst_record inner;
    int lowest;
    int reg_no;

    aux_index = find_symbol_by_id(g_function_label_pass2)->aux_index;
    if (SHCASM_SWITCHES_STACK(g_aux_record_table[aux_index])) {
        QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_R0), PUSH_EA);
        // A symbol in $G0 or $G1 is reached from GBR, and its address too if
        // it is in $G0. Any other stack pointer takes a MOVI.
        if ((g_aux_record_table[aux_index].flags & SHC_AUX_SP_MASK) ==
                SHC_AUX_SP_SYMBOL &&
            get_symbol_attribute_bits(
                g_aux_record_table[aux_index].u10.sym_id) != 0) {
            BEGIN_ENTRY(rec, SHC_OP_MOV, SHC_SIZE_LONG);
            NEW_LABEL_REF(symbol_ref, g_aux_record_table[aux_index].u10.sym_id);
            symbol_ref->sym2 = SHC_LABEL_GBR_BASE;
            END_ENTRY(alloc_ea_operand(SHC_EA_GBR_REL, SHC_REG_GBR, -1, 0,
                                       symbol_ref),
                      REG_EA(SHC_REG_R0));
        } else if ((g_aux_record_table[aux_index].flags & SHC_AUX_SP_MASK) ==
                       SHC_AUX_SP_ADDRESS &&
                   get_symbol_attribute_bits(
                       g_aux_record_table[aux_index].u10.sym_id) ==
                       SHCASM_SYM_ATTR_G0) {
            QUEUE(rec, SHC_OP_STC, MODE_EA(SHC_EA_CONTROL, SHC_REG_GBR),
                  REG_EA(SHC_REG_R0));
            BEGIN_ENTRY(rec, SHC_OP_ADD, SHC_SIZE_LONG);
            NEW_LABEL_REF(symbol_ref, g_aux_record_table[aux_index].u10.sym_id);
            symbol_ref->sym2 = SHC_LABEL_GBR_BASE;
            END_ENTRY(LABEL_EA(symbol_ref), REG_EA(SHC_REG_R0));
        } else {
            init_expanded_record(&inner, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                                 rec->stmt_id, rec->file_no, rec->line_no);
            if ((g_aux_record_table[aux_index].flags & SHC_AUX_SP_MASK) ==
                SHC_AUX_SP_INTEGER) {
                inner.u1.op1 =
                    CONSTANT_EA(g_aux_record_table[aux_index].u10.int_val);
            } else {
                NEW_LABEL_REF(symbol_ref,
                              g_aux_record_table[aux_index].u10.sym_id);
                inner.u1.op1 = LABEL_EA(symbol_ref);
            }
            inner.u2.op2 = REG_EA(SHC_REG_R0);
            expand_movi_pseudo(&inner);
            if ((g_aux_record_table[aux_index].flags & SHC_AUX_SP_MASK) ==
                SHC_AUX_SP_SYMBOL) {
                QUEUE(rec, SHC_OP_MOV, INDIRECT_EA(SHC_REG_R0),
                      REG_EA(SHC_REG_R0));
            }
        }
        QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_SP),
              MODE_EA(SHC_EA_PREDEC, SHC_REG_R0));
        QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_R0), REG_EA(SHC_REG_SP));
    }
    if (SHCASM_SWITCHES_STACK(g_aux_record_table[aux_index])) {
        // The switch has already pushed R0 and R15.
        reg_no = SHC_REG_R14;
        lowest = SHC_REG_R1;
        saved_bit = SHCASM_SAVES_REG15 >> 1;
    } else {
        reg_no = SHC_REG_SP;
        lowest = SHC_REG_R0;
        saved_bit = SHCASM_SAVES_REG15;
    }
    for (; reg_no >= lowest; reg_no--, saved_bit >>= 1) {
        if (g_aux_record_table[aux_index].save_mask_gp & saved_bit) {
            QUEUE_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG, SHCASM_IOP_SAVE_RESTORE,
                       REG_EA(reg_no), PUSH_EA);
        }
    }
    for (reg_no = 15, saved_bit = SHCASM_SAVES_REG15; reg_no >= 0;
         reg_no--, saved_bit >>= 1) {
        if (g_aux_record_table[aux_index].save_mask_fp & saved_bit) {
            QUEUE_SITE(rec, SHC_OP_FMOV, SHC_SIZE_LONG, SHCASM_IOP_SAVE_RESTORE,
                       REG_EA(reg_no + SHC_REG_FR0), PUSH_EA);
        }
    }
    if (!(g_aux_record_table[aux_index].flags & SHC_AUX_NO_PR_SAVE)) {
        QUEUE_SITE(rec, SHC_OP_STS, SHC_SIZE_LONG, SHCASM_IOP_SAVE_RESTORE,
                   MODE_EA(SHC_EA_SYSTEM, SHC_REG_PR), PUSH_EA);
    }
    if (g_aux_record_table[aux_index].mac_mask & SHC_SAVE_MACH) {
        QUEUE(rec, SHC_OP_STS, MODE_EA(SHC_EA_SYSTEM, SHC_REG_MACH), PUSH_EA);
    }
    if (g_aux_record_table[aux_index].mac_mask & SHC_SAVE_MACL) {
        QUEUE(rec, SHC_OP_STS, MODE_EA(SHC_EA_SYSTEM, SHC_REG_MACL), PUSH_EA);
    }
    if (g_aux_record_table[aux_index].sys_mask & SHC_SAVE_FPUL) {
        QUEUE(rec, SHC_OP_STS, MODE_EA(SHC_EA_FPUL, SHC_REG_FPUL), PUSH_EA);
    }
    if (g_aux_record_table[aux_index].sys_mask & SHC_SAVE_FPSCR) {
        QUEUE(rec, SHC_OP_STS, MODE_EA(SHC_EA_FPSCR, SHC_REG_FPSCR), PUSH_EA);
    }
    if (g_aux_record_table[aux_index].frame_size == 0) {
        return;
    }
    if (g_aux_record_table[aux_index].frame_size <=
        SHCASM_ADD_IMMEDIATE_LIMIT) {
        QUEUE(rec, SHC_OP_ADD,
              CONSTANT_EA(-g_aux_record_table[aux_index].frame_size),
              REG_EA(SHC_REG_SP));
    } else {
        init_expanded_record(&inner, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, rec->file_no, rec->line_no);
        inner.u1.op1 = CONSTANT_EA(-g_aux_record_table[aux_index].frame_size);
        inner.u2.op2 = REG_EA(SHC_REG_R0);
        expand_movi_pseudo(&inner);
        QUEUE(rec, SHC_OP_ADD, REG_EA(SHC_REG_R0), REG_EA(SHC_REG_SP));
        if (g_request->debug_enabled != 0) {
            ADD_SP_CHANGE(stack_adjustment, last,
                          -g_aux_record_table[aux_index].frame_size);
        }
    }
}

void SHC_CDECL expand_exit_pseudo(shcasm_inst_record *rec)
{
    shcasm_sp_adjustment *sp_step;
    shcasm_sp_adjustment *last;
    char has_pool;
    short saved_bit;
    short aux_index;
    shcasm_inst_record inner;
    int sp_bytes;
    int past_end;
    int reg_no;

    aux_index = find_symbol_by_id(g_function_label_pass2)->aux_index;
    sp_bytes = g_aux_record_table[aux_index].exit_sp_adjust +
               g_aux_record_table[aux_index].frame_size;
    if (sp_bytes == 0) {
        // There is no frame to drop. R26 and R28 test for that first.
        // Without this branch they are 5 bytes shorter.
    } else if (sp_bytes < SHCASM_ADD_IMMEDIATE_LIMIT) {
        QUEUE(rec, SHC_OP_ADD, CONSTANT_EA(sp_bytes), REG_EA(SHC_REG_SP));
    } else {
        init_expanded_record(&inner, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, rec->file_no, rec->line_no);
        inner.u1.op1 = CONSTANT_EA(sp_bytes);
        inner.u2.op2 = REG_EA(SHC_REG_R1);
        expand_movi_pseudo(&inner);
        QUEUE(rec, SHC_OP_ADD, REG_EA(SHC_REG_R1), REG_EA(SHC_REG_SP));
        if (g_request->debug_enabled != 0) {
            ADD_SP_CHANGE(sp_step, last, sp_bytes);
        }
    }
    if (g_aux_record_table[aux_index].sys_mask & SHC_SAVE_FPSCR) {
        QUEUE(rec, SHC_OP_LDS, POP_EA, MODE_EA(SHC_EA_FPSCR, SHC_REG_FPSCR));
    }
    if (g_aux_record_table[aux_index].sys_mask & SHC_SAVE_FPUL) {
        QUEUE(rec, SHC_OP_LDS, POP_EA, MODE_EA(SHC_EA_FPUL, SHC_REG_FPUL));
    }
    if (g_aux_record_table[aux_index].mac_mask & SHC_SAVE_MACL) {
        QUEUE(rec, SHC_OP_LDS, POP_EA, MODE_EA(SHC_EA_SYSTEM, SHC_REG_MACL));
    }
    if (g_aux_record_table[aux_index].mac_mask & SHC_SAVE_MACH) {
        QUEUE(rec, SHC_OP_LDS, POP_EA, MODE_EA(SHC_EA_SYSTEM, SHC_REG_MACH));
    }
    if (!(g_aux_record_table[aux_index].flags & SHC_AUX_NO_PR_SAVE)) {
        QUEUE_SITE(rec, SHC_OP_LDS, SHC_SIZE_LONG, SHCASM_IOP_SAVE_RESTORE,
                   POP_EA, MODE_EA(SHC_EA_SYSTEM, SHC_REG_PR));
    }
    for (reg_no = 0, saved_bit = SHCASM_SAVES_REG0; reg_no < 16;
         reg_no++, saved_bit <<= 1) {
        if (g_aux_record_table[aux_index].save_mask_fp & saved_bit) {
            QUEUE_SITE(rec, SHC_OP_FMOV, SHC_SIZE_LONG, SHCASM_IOP_SAVE_RESTORE,
                       POP_EA, REG_EA(reg_no + SHC_REG_FR0));
        }
    }
    if (SHCASM_SWITCHES_STACK(g_aux_record_table[aux_index])) {
        reg_no = SHC_REG_R1;
        past_end = SHC_REG_SP;
        saved_bit = SHCASM_SAVES_REG0 << 1;
    } else {
        reg_no = SHC_REG_R0;
        past_end = SHC_REG_SP + 1;
        saved_bit = SHCASM_SAVES_REG0;
    }
    for (; reg_no < past_end; reg_no++, saved_bit <<= 1) {
        if (g_aux_record_table[aux_index].save_mask_gp & saved_bit) {
            QUEUE_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG, SHCASM_IOP_SAVE_RESTORE,
                       POP_EA, REG_EA(reg_no));
        }
    }
    if (SHCASM_SWITCHES_STACK(g_aux_record_table[aux_index])) {
        QUEUE(rec, SHC_OP_MOV, POP_EA, REG_EA(SHC_REG_SP));
        QUEUE(rec, SHC_OP_MOV, POP_EA, REG_EA(SHC_REG_R0));
    }
    if ((g_aux_record_table[aux_index].flags & SHC_AUX_INTERRUPT) &&
        (g_aux_record_table[aux_index].flags & SHC_AUX_TRAPA_EXIT)) {
        QUEUE(rec, SHC_OP_TRAPA,
              CONSTANT_EA(g_aux_record_table[aux_index].trapa_vec), 0);
    } else if (g_aux_record_table[aux_index].flags & SHC_AUX_INTERRUPT) {
        QUEUE(rec, SHC_OP_RTE, 0, 0);
    } else {
        QUEUE(rec, SHC_OP_RTS, 0, 0);
    }
    // The instruction ahead of RTS pops PR, unless a register of the masks
    // comes after it or PR isn't saved.
    if (g_request->optimize != 0 &&
        !(g_aux_record_table[aux_index].flags & SHC_AUX_INTERRUPT) &&
        (g_aux_record_table[aux_index].save_mask_gp != 0 ||
         g_aux_record_table[aux_index].save_mask_fp != 0 ||
         ((g_aux_record_table[aux_index].flags & SHC_AUX_NO_PR_SAVE) &&
          (sp_bytes != 0 ||
           (g_aux_record_table[aux_index].sys_mask &
            (SHC_SAVE_FPUL | SHC_SAVE_FPSCR)) ||
           (g_aux_record_table[aux_index].mac_mask &
            (SHC_SAVE_MACL | SHC_SAVE_MACH)))))) {
        g_expand_queue[g_expand_write_cnt - 2].flags |= SHCASM_IN_DELAY_SLOT;
    }
    READ_POOL_MARK(rec, has_pool);
}

void SHC_CDECL expand_return_pseudo(shcasm_inst_record *rec)
{
    char has_pool;
    int saved;
    short aux_index;
    shcasm_inst_record inner;

    aux_index = find_symbol_by_id(g_function_label_pass2)->aux_index;
    saved = count_saved_registers(aux_index);
    if (saved >= SHCASM_SHARED_EXIT_REGISTERS) {
        init_expanded_record(&inner, SHC_OP_JUMP, SHC_SIZE_LONG, 0, SHC_REG_R1,
                             0, rec->stmt_id, rec->file_no, rec->line_no);
        inner.u1.op1 = rec->u1.op1;
        rec->u1.op1 = 0;
        inner.u2.op2 = 0;
        inner.flags |= SHCASM_EMIT_POOL_AFTER;
        expand_jump_pseudo(&inner);
    } else {
        init_expanded_record(&inner, SHC_OP_EXIT, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, rec->file_no, rec->line_no);
        inner.u1.op1 = 0;
        inner.u2.op2 = 0;
        inner.flags |= SHCASM_EMIT_POOL_AFTER;
        expand_exit_pseudo(&inner);
    }
    READ_POOL_MARK(rec, has_pool);
}

void SHC_CDECL expand_call_pseudo(shcasm_inst_record *rec)
{
    shcasm_sp_adjustment *new_adjustment;
    shcasm_literal_table *chosen_table;
    shcasm_sp_adjustment *last_change;
    shcasm_label_ref *terms;
    int byte_offset;
    char form_code;
    short near_base;
    char spooled_label[2];
    int table_place;

    form_code = (char)read_spool_byte();
    if (form_code == SHCASM_FORM_DIRECT) {
        BEGIN_ENTRY(rec, SHC_OP_BSR, SHC_SIZE_LONG);
        END_WITH_TARGET(rec);
    } else {
        if (form_code != SHCASM_FORM_ADDRESS || TARGET_IS_WORD(rec) == 0) {
            BEGIN_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG,
                       SHCASM_IOP_POOL_REF | SHCASM_IOP_INDIRECT_BRANCH);
        } else {
            BEGIN_SITE(rec, SHC_OP_MOV, SHC_SIZE_WORD,
                       SHCASM_IOP_POOL_REF | SHCASM_IOP_INDIRECT_BRANCH);
        }
        if (form_code == SHCASM_FORM_DISTANCE) {
            terms = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
            READ_SPOOLED_LABEL(spooled_label, &near_base);
        }
        READ_POOL_LABEL(spooled_label);
        if (form_code == SHCASM_FORM_ADDRESS) {
            if (TARGET_IS_WORD(rec) == 0) {
                chosen_table = &g_long_literal_table;
            } else {
                chosen_table = &g_word_literal_table;
            }
            ENTER_LITERAL(chosen_table, rec->u1.op1->offset,
                          rec->u1.op1->labels, SHCASM_LITERAL_TARGET);
            table_place = find_literal_pool_index(
                chosen_table, rec->u1.op1->offset, rec->u1.op1->labels);
        } else {
            // near_base lies at the branch, which adds this to its own address
            // plus SHCASM_PC_BIAS.
            terms->sym1 = rec->u1.op1->labels->sym1;
            terms->sym2 = (short)(-near_base);
            add_pool_literal(&g_long_literal_table, -SHCASM_PC_BIAS,
                             terms SHCASM_LITERAL_MODE(SHCASM_LITERAL_TARGET));
            table_place = find_literal_pool_index(&g_long_literal_table,
                                                  -SHCASM_PC_BIAS, terms);
            pool_free(terms, sizeof(shcasm_label_ref));
        }
        if (form_code != SHCASM_FORM_ADDRESS || TARGET_IS_WORD(rec) == 0) {
            byte_offset = LONG_LITERAL_OFFSET(table_place);
        } else {
            byte_offset = WORD_LITERAL_OFFSET(table_place);
        }
        END_POOL_LOAD(terms, byte_offset, rec->scratch_reg);
        if (form_code == SHCASM_FORM_DISTANCE) {
            QUEUE_LABEL(rec, near_base);
        }
        if (g_request->debug_enabled != 0 &&
            rec->u1.op1->labels->sym1 <= SHCASM_LAST_RUNTIME_SYMBOL &&
            g_runtime_helper_sp_adj[rec->u1.op1->labels->sym1] != 0) {
            ADD_SP_CHANGE(new_adjustment, last_change,
                          g_runtime_helper_sp_adj[rec->u1.op1->labels->sym1]);
#if SHC_RELEASE == 5103
            // R03 begins the entry again after both arms. That changes nothing,
            // since init_expanded_record leaves iop_flags alone.
            if (g_request->iop_enabled != 0) {
                BEGIN_SITE(rec,
                           form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JSR
                                                            : SHC_OP_BSRF,
                           SHC_SIZE_LONG | SHCASM_CALL_ADJUSTS_SP,
                           SHCASM_IOP_INDIRECT_BRANCH);
            } else {
                BEGIN_SITE(rec,
                           form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JSR
                                                            : SHC_OP_BSRF,
                           SHC_SIZE_LONG | SHCASM_CALL_ADJUSTS_SP, 0);
            }
#endif
            BEGIN_INDIRECT(
                rec,
                form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JSR : SHC_OP_BSRF,
                SHC_SIZE_LONG | SHCASM_CALL_ADJUSTS_SP,
                form_code == SHCASM_FORM_ADDRESS ? SHCASM_IOP_KIND_JSR
                                                 : SHCASM_IOP_KIND_BSRF);
        } else {
#if SHC_RELEASE == 5103
            if (g_request->iop_enabled != 0) {
                BEGIN_SITE(rec,
                           form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JSR
                                                            : SHC_OP_BSRF,
                           SHC_SIZE_LONG, SHCASM_IOP_INDIRECT_BRANCH);
            } else
#endif
            {
                BEGIN_INDIRECT(
                    rec,
                    form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JSR : SHC_OP_BSRF,
                    SHC_SIZE_LONG,
                    form_code == SHCASM_FORM_ADDRESS ? SHCASM_IOP_KIND_JSR
                                                     : SHCASM_IOP_KIND_BSRF);
            }
        }
        END_ENTRY(INDIRECT_EA(rec->scratch_reg), 0);
    }
}

void SHC_CDECL expand_jump_pseudo(shcasm_inst_record *rec)
{
    char pool_here;
    shcasm_literal_table *chosen_table;
    shcasm_label_ref *terms;
    int byte_offset;
    char form_code;
    short near_base;
    char spooled_label[2];
    int table_place;

    form_code = (char)read_spool_byte();
    if (form_code == SHCASM_FORM_DIRECT) {
        BEGIN_ENTRY(rec, SHC_OP_BRA, SHC_SIZE_LONG);
        END_WITH_TARGET(rec);
    } else {
        if (form_code != SHCASM_FORM_ADDRESS || TARGET_IS_WORD(rec) == 0) {
            BEGIN_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG,
                       SHCASM_IOP_POOL_REF | SHCASM_IOP_INDIRECT_BRANCH);
        } else {
            BEGIN_SITE(rec, SHC_OP_MOV, SHC_SIZE_WORD,
                       SHCASM_IOP_POOL_REF | SHCASM_IOP_INDIRECT_BRANCH);
        }
        if (form_code == SHCASM_FORM_DISTANCE) {
            terms = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
            READ_SPOOLED_LABEL(spooled_label, &near_base);
        }
        READ_POOL_LABEL(spooled_label);
        if (form_code == SHCASM_FORM_ADDRESS) {
            if (TARGET_IS_WORD(rec) == 0) {
                chosen_table = &g_long_literal_table;
            } else {
                chosen_table = &g_word_literal_table;
            }
            ENTER_LITERAL(chosen_table, rec->u1.op1->offset,
                          rec->u1.op1->labels, SHCASM_LITERAL_TARGET);
            table_place = find_literal_pool_index(
                chosen_table, rec->u1.op1->offset, rec->u1.op1->labels);
        } else {
            // near_base lies at the branch, which adds this to its own address
            // plus SHCASM_PC_BIAS.
            terms->sym1 = rec->u1.op1->labels->sym1;
            terms->sym2 = (short)(-near_base);
            add_pool_literal(&g_long_literal_table, -SHCASM_PC_BIAS,
                             terms SHCASM_LITERAL_MODE(SHCASM_LITERAL_TARGET));
            table_place = find_literal_pool_index(&g_long_literal_table,
                                                  -SHCASM_PC_BIAS, terms);
            pool_free(terms, sizeof(shcasm_label_ref));
        }
        if (form_code != SHCASM_FORM_ADDRESS || TARGET_IS_WORD(rec) == 0) {
            byte_offset = LONG_LITERAL_OFFSET(table_place);
        } else {
            byte_offset = WORD_LITERAL_OFFSET(table_place);
        }
        END_POOL_LOAD(terms, byte_offset, rec->scratch_reg);
        if (form_code == SHCASM_FORM_DISTANCE) {
            QUEUE_LABEL(rec, near_base);
        }
#if SHC_RELEASE == 5103
        if (g_request->iop_enabled != 0) {
            SET_IOP_LITERAL_ADDR();
            BEGIN_SITE(rec,
                       form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JMP
                                                        : SHC_OP_BRAF,
                       SHC_SIZE_LONG, SHCASM_IOP_INDIRECT_BRANCH);
        } else
#endif
        {
            BEGIN_INDIRECT(
                rec,
                form_code == SHCASM_FORM_ADDRESS ? SHC_OP_JMP : SHC_OP_BRAF,
                SHC_SIZE_LONG,
                form_code == SHCASM_FORM_ADDRESS ? SHCASM_IOP_KIND_JMP
                                                 : SHCASM_IOP_KIND_BRAF);
        }
        END_ENTRY(INDIRECT_EA(rec->scratch_reg), 0);
    }
    READ_POOL_MARK(rec, pool_here);
}

// Begin a conditional branch: opcode, or delayed when its form has a delay
// slot. R10 tests SHCASM_R10_DELAYED_CONDS first, which gives every form
// one.
#if SHC_RELEASE == 5010
#define BEGIN_CONDITIONAL(rec, has_no_slot, opcode, delayed)                   \
    do {                                                                       \
        if ((g_request->extra_assembler & SHCASM_R10_DELAYED_CONDS) == 0) {    \
            BEGIN_ENTRY(rec, (has_no_slot) ? (opcode) : (delayed),             \
                        SHC_SIZE_LONG);                                        \
        } else {                                                               \
            BEGIN_ENTRY(rec, delayed, SHC_SIZE_LONG);                          \
        }                                                                      \
    } while (0)
#else
#define BEGIN_CONDITIONAL(rec, has_no_slot, opcode, delayed)                   \
    BEGIN_ENTRY(rec, (has_no_slot) ? (opcode) : (delayed), SHC_SIZE_LONG)
#endif

void SHC_CDECL expand_cond_jump_pseudo(shcasm_inst_record *rec)
{
    shcasm_label_ref *labels;
    char branch_form;
    char raw_id[2];
    shcasm_inst_record jump_rec;
    short next_label;

    branch_form = (char)read_spool_byte();
    if (branch_form == SHCASM_FORM_NEAR ||
        branch_form == SHCASM_FORM_NEAR_DELAYED) {
        if (SHCASM_OPCODE(rec) == SHC_OP_JUMPT) {
            BEGIN_CONDITIONAL(rec, branch_form == SHCASM_FORM_NEAR, SHC_OP_BT,
                              SHC_OP_BT_S);
        } else {
            BEGIN_CONDITIONAL(rec, branch_form == SHCASM_FORM_NEAR, SHC_OP_BF,
                              SHC_OP_BF_S);
        }
        END_WITH_TARGET(rec);
    } else {
        if (SHCASM_OPCODE(rec) == SHC_OP_JUMPT) {
            BEGIN_CONDITIONAL(rec, branch_form == SHCASM_FORM_FAR, SHC_OP_BF,
                              SHC_OP_BF_S);
        } else {
            BEGIN_CONDITIONAL(rec, branch_form == SHCASM_FORM_FAR, SHC_OP_BT,
                              SHC_OP_BT_S);
        }
        READ_SPOOLED_LABEL(raw_id, &next_label);
        NEW_LABEL_REF(labels, next_label);
        END_ENTRY(LABEL_EA(labels), 0);
        init_expanded_record(&jump_rec, SHC_OP_JUMP, SHC_SIZE_LONG, 0,
                             rec->scratch_reg, 0, rec->stmt_id, rec->file_no,
                             rec->line_no);
        jump_rec.u1.op1 = rec->u1.op1;
        rec->u1.op1 = 0;
        jump_rec.u2.op2 = 0;
        jump_rec.flags |= SHCASM_EMIT_POOL_AFTER;
        expand_jump_pseudo(&jump_rec);
        QUEUE_LABEL(rec, next_label);
    }
}
