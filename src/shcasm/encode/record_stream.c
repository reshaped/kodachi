// The final pass's reader of the backend's record stream, and its writers of
// sections, labels, data, source comments and inline assembly.

#include "shcasm_crt.h"
#include "shcasm_debug.h"
#include "shcasm_demangle.h"
#include "shcasm_emit.h"
#include "shcasm_encode.h"
#include "shcasm_iop.h"
#include "shcasm_queue.h"
#include "shcasm_relax.h"
#include "shcasm_sched.h"
#include "shcasm_superscalar.h"
#include "shcasm_sysrof.h"

// A position past every source line. Copying the source to it copies what is
// left.
#define SOURCE_END_FILE 0x7fff
#define SOURCE_END_LINE 0xffff

// The largest frame whose size fits an int.
#define MAX_FRAME_BYTES 0x7fffffff

// The boundary a code label can ask for, and the .ALIGN of the pad ahead of
// it.
#if SHC_RELEASE == 5010
#define LABEL_ALIGNMENT 16
#else
#define LABEL_ALIGNMENT 32
#endif

// SH's NOP.
#define NOP_CODE 0x0009

// The strings of g_label_comment_prefixes, by the label they go beside.
#define LABEL_COMMENT_FUNCTION 0
#define LABEL_COMMENT_PLAIN 1
#define LABEL_COMMENT_CASE 2
#define LABEL_COMMENT_DEFAULT 3
#define LABEL_COMMENT_NAMED 4
#define LABEL_COMMENT_STATIC 5

// The columns that a source file's name takes in a LINE record's comment.
#define SOURCE_NAME_WIDTH 10

// The longest absolute path that .LINE takes.
#define LINE_PATH_LIMIT 224

// The bytes of inline assembly that go out at a time.
#define INLINE_CHUNK_BYTES 30

// Whether the object listing shows the source lines too.
#define LISTS_SOURCE                                                           \
    ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0 &&                      \
     (g_request->list_flags & SHCASM_LIST_SHOW_SOURCE) != 0)

// Whether the branch opcode has a delay slot.
#define IS_DELAYED_BRANCH(opcode)                                              \
    ((opcode) == SHC_OP_BRA || (opcode) == SHC_OP_BSR ||                       \
     (opcode) == SHC_OP_BT_S || (opcode) == SHC_OP_BF_S ||                     \
     (opcode) == SHC_OP_BSRF || (opcode) == SHC_OP_BRAF ||                     \
     (opcode) == SHC_OP_JMP || (opcode) == SHC_OP_JSR ||                       \
     (opcode) == SHC_OP_RTS || (opcode) == SHC_OP_RTE)

// Keep the current section's numbers and counters. kind is a local to count
// with.
#define SAVE_SECTION_STATE(kind)                                               \
    do {                                                                       \
        for ((kind) = 0; (kind) <= SHCASM_BSS; (kind)++) {                     \
            SHCASM_SECTION_OBJ(g_current_section)->sec_num[kind] =             \
                g_section_numbers[kind];                                       \
            SHCASM_SECTION_OBJ(g_current_section)->loc[kind] =                 \
                *g_section_location_counters[kind];                            \
            SHCASM_SECTION_OBJ(g_current_section)->obj_off[kind] =             \
                g_section_object_offsets[kind];                                \
        }                                                                      \
    } while (0)

#if SHC_RELEASE >= 5103
short g_iop_function_label;
#endif

void SHC_CDECL emit_final_record_stream(void)
{
    int section_kind;
    shcasm_inst_record next_rec;
    char unused_buffer[0x200];

    (void)unused_buffer; // R26's and R28's frames have room for it.
#if SHC_RELEASE >= 5026
#if SHC_RELEASE >= 5031
    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        g_ss_trace_fp = stock_fopen(g_debug_file_name, "w");
    }
#endif
    g_sched_drain_mode = 0;
    g_sched_init_flag = 0;
    g_pipeline_end_of_stream = 0;
    g_superscalar_eof = 0;
#endif
    SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
    while (read_next_backend_record(&next_rec, 0) != 0) {
        if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
            FLUSH_LONG_SECTION_DATA();
        }
        // In assembly output, .LINE for a delay slot's instruction goes ahead
        // of the branch's. Object debug lines follow the order of the
        // code instead.
        if ((char)g_request->asm_line_directives == 1 &&
            g_current_section_kind == SHCASM_CODE) {
            if (IS_DELAYED_BRANCH(SHCASM_OPCODE(&next_rec))) {
                if (SHCASM_OPCODE(&g_delay_slot_rec) != SHC_OP_NOP) {
                    track_line_directive(&g_delay_slot_rec);
                }
            }
            track_line_directive(&next_rec);
        }
        if (LISTS_SOURCE && g_source_listing_at_end == 0) {
            copy_source_lines_to_listing(SHCASM_OPCODE(&next_rec),
                                         next_rec.file_no, next_rec.line_no);
        }
        switch (SHCASM_OPCODE(&next_rec)) {
        case SHC_OP_PROGRAM:
        case SHC_OP_CONST:
        case SHC_OP_DATA:
        case SHC_OP_BSS:
            if (LISTS_SOURCE && g_source_listing_at_end == 0 &&
                SHCASM_OPCODE(&next_rec) != SHC_OP_PROGRAM) {
                copy_source_lines_to_listing(0, SOURCE_END_FILE,
                                             SOURCE_END_LINE);
            }
            handle_section_change_record(&next_rec);
            g_inline_consecutive = 0;
            break;
        case SHC_OP_ASM:
            emit_inline_block(&next_rec);
            break;
        case SHC_OP_DC:
            emit_initialized_data(&next_rec);
            break;
        case SHC_OP_DZ:
            emit_zero_fill_data(&next_rec);
            break;
        case SHC_OP_DS:
            emit_reserve_space_data(&next_rec);
            break;
        case SHC_OP_DSTR:
            emit_string_data(&next_rec);
            break;
#if SHC_RELEASE >= 5103
        case SHC_OP_FLABEL:
            if (g_request->iop_enabled) {
                g_iop_function_id = next_rec.u1.label_id;
            }
            // fall through
        case SHC_OP_LABEL:
        case SHC_OP_CLABEL:
        case SHC_OP_DLABEL:
            if (g_request->iop_enabled) {
                collect_iop_opcode(&next_rec);
            }
#else
        case SHC_OP_LABEL:
        case SHC_OP_CLABEL:
        case SHC_OP_DLABEL:
        case SHC_OP_FLABEL:
#endif
            emit_label_definition(&next_rec);
            g_inline_consecutive = 0;
            break;
        case SHC_OP_LINE:
            emit_source_line_comment(&next_rec);
            break;
        case SHC_OP_CASEJMP:
            expand_switch_jump(&next_rec);
            break;
        case SHC_OP_BBGN:
            if (g_request->debug_enabled != 0) {
                push_debug_block_scope(0);
            }
            break;
        case SHC_OP_BEND:
            if (g_request->debug_enabled != 0) {
                pop_debug_block_scope(0, 0);
            }
            break;
        case SHC_OP_SWBGN:
        case SHC_OP_SWEND:
            break;
        default:
            assemble_instruction(&next_rec);
            break;
        }
        if (g_request->debug_enabled != 0 &&
            g_current_section_kind == SHCASM_CODE) {
            update_debug_record_state(&next_rec);
        }
        if (IS_DELAYED_BRANCH(SHCASM_OPCODE(&next_rec))) {
            if (SHCASM_OPCODE(&g_delay_slot_rec) == SHC_OP_NOP) {
                g_delay_slot_rec.flags = SHCASM_IN_DELAY_SLOT | SHC_SIZE_LONG;
                g_delay_slot_rec.stmt_id = next_rec.stmt_id;
                g_delay_slot_rec.file_no = next_rec.file_no;
                g_delay_slot_rec.line_no = next_rec.line_no;
            }
            if (LISTS_SOURCE && g_source_listing_at_end == 0) {
                copy_source_lines_to_listing(SHCASM_OPCODE(&g_delay_slot_rec),
                                             g_delay_slot_rec.file_no,
                                             g_delay_slot_rec.line_no);
            }
            assemble_instruction(&g_delay_slot_rec);
            if (g_request->debug_enabled != 0) {
                update_debug_record_state(&g_delay_slot_rec);
            }
            if (g_delay_slot_rec.u1.op1 != 0) {
                free_ea_operand(g_delay_slot_rec.u1.op1);
            }
            if (g_delay_slot_rec.u2.op2 != 0) {
                free_ea_operand(g_delay_slot_rec.u2.op2);
            }
            SHCASM_COPY_RECORD(&g_delay_slot_rec, &g_zero_record);
            if (SHCASM_OPCODE(&g_delay_slot_next) != 0) {
                SHCASM_COPY_RECORD(&g_delay_slot_rec, &g_delay_slot_next);
                SHCASM_COPY_RECORD(&g_delay_slot_next, &g_zero_record);
            }
        }
        if ((next_rec.flags & SHCASM_EMIT_POOL_AFTER) != 0) {
            if (g_word_literal_table.count != 0 ||
                g_long_literal_table.count != 0) {
                emit_literal_pool();
            }
        }
        if (SHCASM_OPCODE(&next_rec) >= SHCASM_OP_FIRST_HAS_EA) {
            if (next_rec.u1.op1 != 0) {
                free_ea_operand(next_rec.u1.op1);
            }
            if (next_rec.u2.op2 != 0) {
                free_ea_operand(next_rec.u2.op2);
            }
        }
        SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
    }
    if (LISTS_SOURCE && g_source_listing_at_end == 0) {
        copy_source_lines_to_listing(0, SOURCE_END_FILE, SOURCE_END_LINE);
    }
    // No record filled $G0, but a symbol is addressed from GBR, which points at
    // its start. .SECTION still declares it.
    if (g_needs_empty_g0 == 1) {
        next_rec.opcode = SHC_OP_DATA;
        next_rec.file_no = SHC_SECTION_G0;
        handle_section_change_record(&next_rec);
    }
    if (g_current_section != 0) {
        SAVE_SECTION_STATE(section_kind);
    }
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_end,
                           SHCASM_FIELD_MNEMONIC);
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
    SHCASM_CLOSE_STREAM(g_backend_record_input);
    SHCASM_CLOSE_STREAM(g_lit_input);
    if (g_request->code_mode == SHCASM_OUTPUT_SOURCE) {
        SHCASM_CLOSE_STREAM(g_text_aux_input);
    }
    if (LISTS_SOURCE) {
        SHCASM_CLOSE_STREAM(g_source_listing_input);
    }
#if SHC_RELEASE >= 5031
    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        stock_fclose(g_ss_trace_fp);
    }
#endif
}

// Whether the pipeline scheduler serves the target CPU. R10 has no other
// scheduler.
#if SHC_RELEASE >= 5026
#define USES_PIPELINE_SCHEDULER (g_request->cpu != SHCASM_CPU_SH4)
#else
#define USES_PIPELINE_SCHEDULER 1
#endif

// Return the section record that ended a scheduler's input, if there is one,
// and otherwise null.
#define RETURN_DEFERRED_SECTION(rec)                                           \
    do {                                                                       \
        if (SHCASM_OPCODE(&g_deferred_section_rec) != 0) {                     \
            SHCASM_COPY_RECORD(rec, &g_deferred_section_rec);                  \
            SHCASM_COPY_RECORD(&g_deferred_section_rec, &g_zero_record);       \
            return rec;                                                        \
        } else {                                                               \
            return 0;                                                          \
        }                                                                      \
    } while (0)

// Move the queue's next instruction to rec, with its operands.
#define TAKE_QUEUED(rec)                                                       \
    do {                                                                       \
        SHCASM_COPY_RECORD(rec, &g_expand_queue[g_expand_read_idx]);           \
        SHCASM_COPY_RECORD(&g_expand_queue[g_expand_read_idx],                 \
                           &g_zero_record);                                    \
        g_expand_read_idx++;                                                   \
    } while (0)

shcasm_inst_record *SHC_CDECL read_next_backend_record(shcasm_inst_record *rec,
                                                       int bypass_sched)
{
    shcasm_sp_adjustment *new_change;
    shcasm_sp_adjustment *last_change;
    char tag;
    int got_bytes;
    char unused_text[0x200];
    int unused_length;
#if SHC_RELEASE >= 5026
    shcasm_inst_record *next;
#endif
    char pool_wanted;
#if SHC_RELEASE >= 5104
    char branch_kind;
#endif

    // R26's and R28's frames have room for these two.
    (void)unused_text;
    (void)unused_length;
    if (bypass_sched == 0 && g_request->optimize != 0 &&
        g_current_section_kind == SHCASM_CODE &&
        (g_request->extra_assembler & SHCASM_NO_SCHEDULING) == 0 &&
        USES_PIPELINE_SCHEDULER) {
        if (g_sched_active == 0) {
            g_sched_active = 1;
            pipeline();
        }
        while (g_pipeline_end_of_stream == 0) {
            if (read_next_scheduled_pipeline_record(rec) != 0) {
                return rec;
            }
        }
        g_sched_active = 0;
        RETURN_DEFERRED_SECTION(rec);
#if SHC_RELEASE >= 5026
    } else if (bypass_sched == 0 && g_request->optimize != 0 &&
               g_current_section_kind == SHCASM_CODE &&
               (g_request->extra_assembler & SHCASM_NO_SCHEDULING) == 0 &&
               g_request->cpu == SHCASM_CPU_SH4) {
        g_sched_active = 1;
        g_pipeline_end_of_stream = 0;
        g_sched_block_state = 0;
        if (g_sched_drain_mode == 1) {
            // R26 and R28 return the record through a local. Without the local
            // they are 6 bytes shorter.
            next = drain_superscalar_scheduled_record(rec);
            return next;
        }
        if (g_superscalar_eof == 0) {
            if (read_next_superscalar_scheduled_record(rec) != 0) {
                return rec;
            }
        } else {
            g_superscalar_eof = 0;
        }
        g_sched_active = 0;
        RETURN_DEFERRED_SECTION(rec);
#endif
    } else {
        // These three labels name one place. With one label for all the gotos,
        // VC4.1 and VC6 place this function's blocks otherwise.
    next_record:
    skip_debug_record:
    retry_empty_expansion:
        if (g_expand_read_idx < g_expand_write_cnt) {
            // A queued instruction skips the switch below. So an expander that
            // queues a MOV to R0 queues the NOP after it too.
            TAKE_QUEUED(rec);
        } else {
            g_expand_write_cnt = g_expand_read_idx = 0;
            got_bytes = read_file_bytes(g_backend_record_input, &tag, 1);
            if (got_bytes == 0 && g_backend_stream_stage == 0) {
                SHCASM_CLOSE_STREAM(g_backend_record_input);
                SHCASM_OPEN_STREAM(g_backend_record_input,
                                   stock_fopen(g_request->sud_path, g_str_rb));
                g_backend_stream_stage = 1;
                got_bytes = read_file_bytes(g_backend_record_input, &tag, 1);
            }
            if (got_bytes == -1) {
                report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
            } else if (got_bytes == 0) {
                return 0;
            }
            rec->opcode = tag;
            // The data records' writers read their own payloads.
            if (SHCASM_OPCODE(rec) == SHC_OP_PROGRAM ||
                SHCASM_OPCODE(rec) == SHC_OP_CONST ||
                SHCASM_OPCODE(rec) == SHC_OP_DATA ||
                SHCASM_OPCODE(rec) == SHC_OP_BSS ||
                SHCASM_OPCODE(rec) == SHC_OP_ASM ||
                SHCASM_OPCODE(rec) >= SHC_OP_CASEJMP) {
                read_backend_record_payload(g_backend_record_input, rec,
                                            SHCASM_OPCODE(rec));
            }
            switch (SHCASM_OPCODE(rec)) {
            case SHC_OP_ENTER:
                expand_enter_pseudo(rec);
                if (g_expand_write_cnt == 0) {
                    goto retry_empty_expansion;
                }
                break;
            case SHC_OP_EXIT:
                expand_exit_pseudo(rec);
                break;
            case SHC_OP_RETURN:
                expand_return_pseudo(rec);
                break;
            case SHC_OP_CALL:
                expand_call_pseudo(rec);
                break;
            case SHC_OP_JUMP:
                expand_jump_pseudo(rec);
                break;
            case SHC_OP_JUMPT:
            case SHC_OP_JUMPF:
                expand_cond_jump_pseudo(rec);
                break;
            case SHC_OP_MOV_LOC:
                expand_mv_loc_pseudo(rec);
                break;
            case SHC_OP_MOVA_LC:
                expand_mva_lc_pseudo(rec);
                break;
            case SHC_OP_MOVA_PC:
                expand_mva_pc_pseudo(rec);
                break;
            case SHC_OP_MOVI:
                if (g_request->debug_enabled != 0 &&
                    SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_REG) {
                    g_debug_sp_delta = rec->u1.op1->offset;
                }
                expand_movi_pseudo(rec);
                break;
            case SHC_OP_MOVA_FC:
                expand_mva_fc_pseudo(rec);
                break;
            case SHC_OP_FMOV_IMM:
                expand_movif_pseudo(rec);
                break;
#if SHC_RELEASE == 5010
            case SHC_OP_SHAD:
            case SHC_OP_SHLD:
                if ((g_request->extra_assembler & SHCASM_R10_PREFIX_SHIFTS) &&
                    (rec->flags & SHCASM_IN_DELAY_SLOT) == 0) {
                    expand_shad_shld(rec);
                }
                break;
            case SHC_OP_FADD:
            case SHC_OP_FSUB:
                if ((g_request->extra_assembler &
                     SHCASM_R10_EXPAND_FLOAT_OPS) != 0) {
                    expand_fadd_fsub(rec);
                }
                break;
            case SHC_OP_FMUL:
            case SHC_OP_FDIV:
                if ((g_request->extra_assembler &
                     SHCASM_R10_EXPAND_FLOAT_OPS) != 0) {
                    expand_fmul_fdiv(rec);
                }
                break;
#else
            case SHC_OP_FPRSET:
                expand_fprset_pseudo(rec);
                break;
            case SHC_OP_EXTLD:
                expand_extld_pseudo(rec);
                break;
            case SHC_OP_EXTST:
                expand_extst_pseudo(rec);
                break;
#endif
            case SHC_OP_ADD:
            case SHC_OP_SUB:
                if (g_request->debug_enabled != 0 &&
                    SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_REG &&
                    SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_REG &&
                    rec->u2.op2->reg == SHC_REG_SP) {
                    ADD_SP_CHANGE(new_change, last_change, g_debug_sp_delta);
                }
                break;
            case SHC_OP_RTE:
            case SHC_OP_BRA:
            case SHC_OP_JMP:
            case SHC_OP_RTS:
                SHCASM_READ_BYTES(g_lit_input, &pool_wanted, 1);
                if (pool_wanted == 1) {
                    rec->flags |= SHCASM_EMIT_POOL_AFTER;
                }
#if SHC_RELEASE >= 5103
                if (SHCASM_OPCODE(rec) != SHC_OP_JMP) {
                    break;
                }
                // fall through
            case SHC_OP_JSR:
            case SHC_OP_BSRF:
            case SHC_OP_BRAF:
#if SHC_RELEASE >= 5104
                if (g_request->iop_enabled) {
                    switch ((unsigned char)rec->opcode) {
                    case SHC_OP_JSR:
                        branch_kind = SHCASM_IOP_KIND_JSR;
                        break;
                    case SHC_OP_JMP:
                        branch_kind = SHCASM_IOP_KIND_JMP;
                        break;
                    case SHC_OP_BSRF:
                        branch_kind = SHCASM_IOP_KIND_BSRF;
                        break;
                    case SHC_OP_BRAF:
#if !defined(_MSC_VER)
                    // Only these four get here, which a compiler can't see.
                    default:
#endif
                        branch_kind = SHCASM_IOP_KIND_BRAF;
                        break;
                    }
                    rec->iop_flags[0] = SHCASM_IOP_INDIRECT_BRANCH;
                    append_iop_indirect_branch(
                        &g_iop_indirect_branches,
                        g_section_numbers[g_current_section_kind], branch_kind,
                        -1, -1);
                }
#else
                rec->iop_flags[0] = SHCASM_IOP_INDIRECT_BRANCH;
                g_iop_literal_addr = -1;
#endif
#endif
                break;
            case SHC_OP_MOV:
                if ((g_request->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) !=
                        0 &&
                    (rec->flags & SHCASM_IN_DELAY_SLOT) == 0 &&
                    SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_REG &&
                    SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_REG &&
                    rec->u2.op2->reg == SHC_REG_R0) {
                    expand_mov_to_r0(rec);
                }
                break;
#if SHC_RELEASE >= 5103
            case SHC_OP_LDS:
                if (SHCASM_IS_SH3E(g_request) &&
                    rec->u2.op2->reg == SHC_REG_FPUL) {
                    rec->flags |= SHCASM_SCHEDULE_BARRIER;
                }
                break;
#endif
#if SHC_RELEASE >= 5111
            case SHC_OP_FDIV:
            case SHC_OP_FSQRT:
                if (SHCASM_IS_SH3E(g_request) &&
                    (rec->flags & SHCASM_IN_DELAY_SLOT) == 0) {
                    expand_sh3e_fp_pseudo(rec);
                }
                break;
#endif
            }
            if (SHCASM_OPCODE(rec) == SHC_OP_LINE) {
                g_last_stmt_file = rec->file_no;
                g_last_stmt_line = rec->line_no;
            }
            if (g_request->optimize != 0 &&
                (SHCASM_OPCODE(rec) == SHC_OP_LINE ||
                 SHCASM_OPCODE(rec) == SHC_OP_BBGN ||
                 SHCASM_OPCODE(rec) == SHC_OP_BEND ||
                 SHCASM_OPCODE(rec) == SHC_OP_SWBGN ||
                 SHCASM_OPCODE(rec) == SHC_OP_SWEND)) {
                goto skip_debug_record;
            }
            if (g_request->optimize != 0 && g_sched_active == 1 &&
                (SHCASM_OPCODE(rec) == SHC_OP_CONST ||
                 SHCASM_OPCODE(rec) == SHC_OP_DATA ||
                 SHCASM_OPCODE(rec) == SHC_OP_BSS ||
                 SHCASM_OPCODE(rec) == SHC_OP_PROGRAM) &&
                SHCASM_OPCODE(&g_deferred_section_rec) == 0) {
                SHCASM_COPY_RECORD(&g_deferred_section_rec, rec);
                return 0;
            }
            if (SHCASM_OPCODE(rec) == SHC_OP_FLABEL) {
                rec->file_no = g_last_stmt_file;
                rec->line_no = g_last_stmt_line;
                g_function_label_pass2 = rec->u1.label_id;
#if SHC_RELEASE >= 5103
                if (g_request->iop_enabled) {
                    g_iop_function_label = g_function_label_pass2;
                }
                if (g_iop_function_id == 0 && g_request->iop_enabled) {
                    g_iop_function_id = g_function_label_pass2;
                }
#endif
            }
            if (g_expand_write_cnt != 0) {
                TAKE_QUEUED(rec);
            }
        }
        if ((rec->flags & SHCASM_IN_DELAY_SLOT) != 0) {
            if (SHCASM_OPCODE(&g_delay_slot_rec) == 0) {
                SHCASM_COPY_RECORD(&g_delay_slot_rec, rec);
            } else {
                SHCASM_COPY_RECORD(&g_delay_slot_next, rec);
            }
            SHCASM_COPY_RECORD(rec, &g_zero_record);
            goto next_record;
        }
        if (SHCASM_OPCODE(rec) == SHC_OP_RTE ||
            SHCASM_OPCODE(rec) == SHC_OP_BRA ||
            SHCASM_OPCODE(rec) == SHC_OP_BT_S ||
            SHCASM_OPCODE(rec) == SHC_OP_BF_S ||
            SHCASM_OPCODE(rec) == SHC_OP_BSRF ||
            SHCASM_OPCODE(rec) == SHC_OP_BRAF ||
            SHCASM_OPCODE(rec) == SHC_OP_BSR ||
            SHCASM_OPCODE(rec) == SHC_OP_JMP ||
            SHCASM_OPCODE(rec) == SHC_OP_JSR ||
            SHCASM_OPCODE(rec) == SHC_OP_RTS) {
            if (SHCASM_OPCODE(&g_delay_slot_rec) == 0) {
                g_delay_slot_rec.opcode = (char)SHC_OP_NOP;
            }
            // The pipeline scheduler reads past a branch before it is written.
            // If the slot's instruction that waits is the last branch's, this
            // branch needs a NOP of its own.
            if (SHCASM_OPCODE(&g_delay_slot_next) == 0 &&
                g_prev_was_branch == 1 &&
                (g_request->extra_assembler & SHCASM_NO_SCHEDULING) == 0 &&
                USES_PIPELINE_SCHEDULER) {
                g_delay_slot_next.opcode = (char)SHC_OP_NOP;
            }
            g_prev_was_branch = 1;
        } else {
            g_prev_was_branch = 0;
        }
        return rec;
    }
}

// Set unit to the bytes of an item of size, an SHC_SIZE_ code. unit / 2 is the
// code again.
#define SET_UNIT(unit, size)                                                   \
    do {                                                                       \
        if ((size) == SHC_SIZE_BYTE) {                                         \
            (unit) = 1;                                                        \
        } else if ((size) == SHC_SIZE_WORD) {                                  \
            (unit) = 2;                                                        \
        } else {                                                               \
            (unit) = 4;                                                        \
        }                                                                      \
    } while (0)

void SHC_CDECL emit_zero_fill_data(shcasm_inst_record *rec)
{
    short unit;
    union {
        int value;
        char bytes[4];
    } count;
    short channel;
    char packed[5];

    (void)rec;
    // The four bytes below fill count, but every original clears it first.
    // Without the store, VC4's releases are 7 or 8 bytes shorter and VC6's are
    // 1 byte longer.
    count.value = 0;
    SHCASM_READ_BYTES(g_backend_record_input, packed, 5);
    count.bytes[0] = packed[1];
    count.bytes[1] = packed[2];
    count.bytes[2] = packed[3];
    count.bytes[3] = packed[4];
    SET_UNIT(unit, packed[0]);
    channel = 0;
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            format_listing_location(CURRENT_LOCATION);
        }
        if (count.value <= 1) {
            CURRENT_LOCATION += unit * count.value;
            append_sized_value_to_data_record(&g_zero_const_value, unit / 2);
            if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                list_object_code_value(&g_zero_const_value, unit / 2, 0);
                channel = SHCASM_CHANNEL_LISTING;
            }
        } else {
            flush_reloc_records();
            CURRENT_LOCATION += unit * count.value;
            append_object_record_byte(SHCASM_DATA_HAS_OFFSET |
                                          SHCASM_DATA_REPEATS,
                                      SHCASM_SYSROF_REPEAT_DATA);
            append_sized_value_to_repeat_data_record(
                g_section_object_offsets[g_current_section_kind],
                SHC_SIZE_LONG);
            append_sized_value_to_repeat_data_record(count.value,
                                                     SHC_SIZE_LONG);
            append_object_record_byte(unit, SHCASM_SYSROF_REPEAT_DATA);
            append_sized_value_to_repeat_data_record(0, unit / 2);
            flush_reloc_records();
            if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                list_object_code_value(&count.value, SHC_SIZE_LONG, 0);
                list_object_code_byte(unit, 0);
                list_object_code_value(&g_zero_const_value, unit / 2, 0);
                channel = SHCASM_CHANNEL_LISTING;
            }
            g_section_object_offsets[g_current_section_kind] +=
                unit * count.value;
        }
    } else {
        channel = SHCASM_CHANNEL_TEXT;
    }
    if (channel != 0) {
        put_text_at_column(channel, g_str_datab, SHCASM_FIELD_MNEMONIC);
        write_size_suffix(channel, packed[0], SHCASM_FIELD_MNEMONIC);
        write_decimal(channel, count.value, SHCASM_FIELD_OPERAND);
        put_text_at_column(channel, g_str_comma_zero, SHCASM_FIELD_OPERAND);
        flush_output_line(channel);
    }
}

// Write value on channel as H' and the hexadecimal digits that write_digits
// writes. prefix is the H' of this place.
#define WRITE_HEX(channel, prefix, write_digits, value)                        \
    do {                                                                       \
        put_text_at_column((channel), (prefix), SHCASM_FIELD_OPERAND);         \
        write_digits((channel), (value), SHCASM_FIELD_OPERAND);                \
    } while (0)

// Write the comma after an item, unless it is the last.
#define WRITE_COMMA(channel, items_left)                                       \
    do {                                                                       \
        if ((items_left) != 1) {                                               \
            put_char_at_column((channel), ',', SHCASM_FIELD_OPERAND);          \
        }                                                                      \
    } while (0)

void SHC_CDECL emit_initialized_data(shcasm_inst_record *rec)
{
    unsigned int little_word;
    shcasm_label_ref label_ref;
    shcasm_label_ref *chained_ref;
    short item_word;
    union {
        int whole;
        short low;
    } labels_in_sum;
    short printed_term;
    int emitted_value;
    int values_left;
    char data_item;
    char data_kind;
    short long_width;
    shcasm_label_ref *next_node;
    int addend;

    (void)rec;
    SHCASM_READ_BYTES(g_backend_record_input, &data_kind, 1);
    SHCASM_READ_BYTES(g_backend_record_input, &values_left, 4);
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            format_listing_location(CURRENT_LOCATION);
            put_text_at_column(SHCASM_CHANNEL_LISTING, g_str_data,
                               SHCASM_FIELD_MNEMONIC);
            write_size_suffix(SHCASM_CHANNEL_LISTING, data_kind,
                              SHCASM_FIELD_MNEMONIC);
        }
        // R26 and R28 pass the size from a local. Without the local they are 9
        // bytes shorter.
        long_width = SHC_SIZE_LONG;
        switch (data_kind) {
        case SHC_SIZE_BYTE:
            while (values_left > 0) {
                SHCASM_READ_BYTES(g_backend_record_input, &data_item, 1);
                SHCASM_READ_BYTES(g_backend_record_input, &labels_in_sum.whole,
                                  4);
                FLUSH_LONG_SECTION_DATA();
                if (labels_in_sum.whole == 0) {
                    append_object_record_byte(data_item,
                                              SHCASM_SYSROF_TAG_DATA);
                    CURRENT_LOCATION++;
                    if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                        list_object_code_byte(data_item, 0);
                        WRITE_HEX(SHCASM_CHANNEL_LISTING, g_str_hex_0,
                                  write_hex_byte, data_item);
                        WRITE_COMMA(SHCASM_CHANNEL_LISTING, values_left);
                    }
                } else {
                    report_message_at_source_line(
                        0, 0, SHCASM_MSG_NARROW_RELOC_DATA, 0, 0);
                }
                values_left--;
            }
            break;
        case SHC_SIZE_WORD:
            while (values_left > 0) {
                SHCASM_READ_BYTES(g_backend_record_input, &item_word, 2);
                SHCASM_READ_BYTES(g_backend_record_input, &labels_in_sum.whole,
                                  4);
                FLUSH_LONG_SECTION_DATA();
                if (labels_in_sum.whole == 0) {
                    emitted_value = item_word;
                    APPEND_TARGET_VALUE(emitted_value, little_word,
                                        SHC_SIZE_WORD);
                    if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                        list_object_code_value(&item_word, SHC_SIZE_WORD, 0);
                        WRITE_HEX(SHCASM_CHANNEL_LISTING, g_str_hex_1,
                                  write_hex_word, item_word);
                        WRITE_COMMA(SHCASM_CHANNEL_LISTING, values_left);
                    }
                } else {
                    report_message_at_source_line(
                        0, 0, SHCASM_MSG_NARROW_RELOC_DATA, 0, 0);
                }
                values_left--;
            }
            break;
        case SHC_SIZE_LONG:
            while (values_left > 0) {
                SHCASM_READ_BYTES(g_backend_record_input, &addend, 4);
                SHCASM_READ_BYTES(g_backend_record_input, &labels_in_sum.whole,
                                  4);
                FLUSH_LONG_SECTION_DATA();
                if (labels_in_sum.whole == 0) {
                    APPEND_TARGET_VALUE(addend, little_word, SHC_SIZE_LONG);
                    if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                        list_object_code_value(&addend, SHC_SIZE_LONG, 0);
                        WRITE_HEX(SHCASM_CHANNEL_LISTING, g_str_hex_2,
                                  write_hex_long, addend);
                        WRITE_COMMA(SHCASM_CHANNEL_LISTING, values_left);
                    }
                } else {
                    label_ref.next = 0;
                    label_ref.sym1 = 0;
                    label_ref.sym2 = 0;
                    read_data_label_refs(labels_in_sum.low, &label_ref);
                    emitted_value = emit_relocation_expression(
                        &label_ref, addend, CURRENT_LOCATION, 32, 0, 1);
                    APPEND_TARGET_VALUE(emitted_value, little_word,
                                        SHC_SIZE_LONG);
                    if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                        list_object_code_value(&addend, long_width, 1);
                        printed_term = 0;
                        if (addend != 0) {
                            WRITE_HEX(SHCASM_CHANNEL_LISTING, g_str_hex_3,
                                      write_hex_long, addend);
                            printed_term = 1;
                        }
                        print_label_ref_expression_to_listing(&label_ref,
                                                              printed_term);
                        WRITE_COMMA(SHCASM_CHANNEL_LISTING, values_left);
                    }
                    for (chained_ref = label_ref.next; chained_ref != 0;
                         chained_ref = next_node) {
                        next_node = chained_ref->next;
                        pool_free(chained_ref, sizeof(*chained_ref));
                    }
                }
                values_left--;
            }
            break;
        default:
            break;
        }
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            flush_output_line(SHCASM_CHANNEL_LISTING);
        }
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_data,
                           SHCASM_FIELD_MNEMONIC);
        write_size_suffix(SHCASM_CHANNEL_TEXT, data_kind,
                          SHCASM_FIELD_MNEMONIC);
        switch (data_kind) {
        case SHC_SIZE_BYTE:
            while (values_left > 0) {
                SHCASM_READ_BYTES(g_backend_record_input, &data_item, 1);
                SHCASM_READ_BYTES(g_backend_record_input, &labels_in_sum.whole,
                                  4);
                if (labels_in_sum.whole == 0) {
                    WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_4, write_hex_byte,
                              data_item);
                } else {
                    printed_term = 0;
                    if (data_item != 0) {
                        WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_5,
                                  write_hex_byte, data_item);
                        printed_term = 1;
                    }
                    print_label_sum_from_backend_stream(
                        SHCASM_CHANNEL_TEXT, labels_in_sum.low, printed_term);
                }
                WRITE_COMMA(SHCASM_CHANNEL_TEXT, values_left);
                values_left--;
            }
            break;
        case SHC_SIZE_WORD:
            while (values_left > 0) {
                SHCASM_READ_BYTES(g_backend_record_input, &item_word, 2);
                SHCASM_READ_BYTES(g_backend_record_input, &labels_in_sum.whole,
                                  4);
                if (labels_in_sum.whole == 0) {
                    WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_6, write_hex_word,
                              item_word);
                } else {
                    printed_term = 0;
                    if (item_word != 0) {
                        WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_7,
                                  write_hex_word, item_word);
                        printed_term = 1;
                    }
                    print_label_sum_from_backend_stream(
                        SHCASM_CHANNEL_TEXT, labels_in_sum.low, printed_term);
                }
                WRITE_COMMA(SHCASM_CHANNEL_TEXT, values_left);
                values_left--;
            }
            break;
        case SHC_SIZE_LONG:
            while (values_left > 0) {
                SHCASM_READ_BYTES(g_backend_record_input, &addend, 4);
                SHCASM_READ_BYTES(g_backend_record_input, &labels_in_sum.whole,
                                  4);
                if (labels_in_sum.whole == 0) {
                    WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_8, write_hex_long,
                              addend);
                } else {
                    printed_term = 0;
                    if (addend != 0) {
                        WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_9,
                                  write_hex_long, addend);
                        printed_term = 1;
                    }
                    print_label_sum_from_backend_stream(
                        SHCASM_CHANNEL_TEXT, labels_in_sum.low, printed_term);
                }
                WRITE_COMMA(SHCASM_CHANNEL_TEXT, values_left);
                values_left--;
            }
            break;
        default:
            break;
        }
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
}

void SHC_CDECL read_data_label_refs(short count, shcasm_label_ref *head)
{
    shcasm_label_ref *node;

    node = head;
    node->next = 0;
    while (count != 0) {
        SHCASM_READ_BYTES(g_backend_record_input, &node->sym1, 2);
        node->sym2 = 0;
        count--;
        if (count == 0) {
            break;
        }
        SHCASM_READ_BYTES(g_backend_record_input, &node->sym2, 2);
        count--;
        if (count == 0) {
            break;
        }
        node->next = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
        node = node->next;
    }
}

void SHC_CDECL emit_reserve_space_data(shcasm_inst_record *rec)
{
    int reserved_bytes;
    union {
        int value;
        char bytes[4];
    } count;
    short unit;
    short channel;
    char packed[5];

    (void)rec;
    // As in emit_zero_fill_data, every original clears count.value first.
    // Each clears reserved_bytes too. Without that store, every release
    // differs.
    count.value = 0;
    reserved_bytes = 0;
    SHCASM_READ_BYTES(g_backend_record_input, packed, 5);
    count.bytes[0] = packed[1];
    count.bytes[1] = packed[2];
    count.bytes[2] = packed[3];
    count.bytes[3] = packed[4];
    SET_UNIT(unit, packed[0]);
    channel = 0;
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            format_listing_location(CURRENT_LOCATION);
        }
        if (g_current_section_kind != SHCASM_BSS) {
            g_object_record_break = 1;
        }
        CURRENT_LOCATION += unit * count.value;
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            reserved_bytes = unit * count.value;
            list_object_code_value(&reserved_bytes, SHC_SIZE_LONG, 0);
            channel = SHCASM_CHANNEL_LISTING;
        }
        g_section_object_offsets[g_current_section_kind] += unit * count.value;
    } else {
        channel = SHCASM_CHANNEL_TEXT;
    }
    if (channel != 0) {
        put_text_at_column(channel, g_str_res, SHCASM_FIELD_MNEMONIC);
        write_size_suffix(channel, packed[0], SHCASM_FIELD_MNEMONIC);
        write_decimal(channel, count.value, SHCASM_FIELD_OPERAND);
        flush_output_line(channel);
    }
}

void SHC_CDECL emit_string_data(shcasm_inst_record *rec)
{
    char string_byte;
    short line_width;
    int length;
    short in_quote;
    int data_left;
    short in_data;
    short line_length;

#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    line_length = 0;
#endif
    (void)rec;
    SHCASM_READ_BYTES(g_backend_record_input, &length, 4);
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        in_data = 0;
        in_quote = 0;
        data_left = length;
        line_width = (short)(g_output_channels[SHCASM_CHANNEL_LISTING].end -
                             g_column_starts[SHCASM_FIELD_OPERAND] - 1);
        while (data_left > 0) {
            SHCASM_READ_BYTES(g_backend_record_input, &string_byte, 1);
            FLUSH_LONG_SECTION_DATA();
            append_object_record_byte(string_byte, SHCASM_SYSROF_TAG_DATA);
            if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                if (is_unprintable_char(string_byte) != 0) {
                    if (in_quote == 1) {
                        put_char_at_column(SHCASM_CHANNEL_LISTING, '"',
                                           SHCASM_FIELD_OPERAND);
                        flush_output_line(SHCASM_CHANNEL_LISTING);
                        in_quote = 0;
                    }
                    if (in_data == 0) {
                        format_listing_location(CURRENT_LOCATION);
                        put_text_at_column(SHCASM_CHANNEL_LISTING,
                                           g_str_data_b_0,
                                           SHCASM_FIELD_MNEMONIC);
                        in_data = 1;
                    } else {
                        put_char_at_column(SHCASM_CHANNEL_LISTING, ',',
                                           SHCASM_FIELD_OPERAND);
                    }
                    list_object_code_byte(string_byte, 0);
                    WRITE_HEX(SHCASM_CHANNEL_LISTING, g_str_hex_10,
                              write_hex_byte, string_byte);
                } else {
                    if (in_data == 1) {
                        flush_output_line(SHCASM_CHANNEL_LISTING);
                        in_data = 0;
                    }
                    if (in_quote == 0) {
                        format_listing_location(CURRENT_LOCATION);
                        put_text_at_column(SHCASM_CHANNEL_LISTING, g_str_sdata,
                                           SHCASM_FIELD_MNEMONIC);
                        line_length = 1;
                        put_char_at_column(SHCASM_CHANNEL_LISTING, '"',
                                           SHCASM_FIELD_OPERAND);
                        in_quote = 1;
                    } else if (line_length >=
                               line_width - (string_byte == '"')) {
                        put_char_at_column(SHCASM_CHANNEL_LISTING, '"',
                                           SHCASM_FIELD_OPERAND);
                        flush_output_line(SHCASM_CHANNEL_LISTING);
                        format_listing_location(CURRENT_LOCATION);
                        put_text_at_column(SHCASM_CHANNEL_LISTING, g_str_sdata,
                                           SHCASM_FIELD_MNEMONIC);
                        line_length = 1;
                        put_char_at_column(SHCASM_CHANNEL_LISTING, '"',
                                           SHCASM_FIELD_OPERAND);
                    }
                    line_length++;
                    list_object_code_byte(string_byte, 0);
                    if (string_byte == '"') {
                        line_length++;
                        put_char_at_column(SHCASM_CHANNEL_LISTING, string_byte,
                                           SHCASM_FIELD_OPERAND);
                    }
                    put_char_at_column(SHCASM_CHANNEL_LISTING, string_byte,
                                       SHCASM_FIELD_OPERAND);
                }
            }
            data_left--;
            CURRENT_LOCATION++;
        }
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            if (in_quote == 1) {
                put_char_at_column(SHCASM_CHANNEL_LISTING, '"',
                                   SHCASM_FIELD_OPERAND);
            }
            flush_output_line(SHCASM_CHANNEL_LISTING);
        }
    } else {
        in_data = 0;
        in_quote = 0;
        data_left = length;
        line_width = (short)(g_output_channels[SHCASM_CHANNEL_TEXT].end -
                             g_column_starts[SHCASM_FIELD_OPERAND] - 1);
        while (data_left > 0) {
            SHCASM_READ_BYTES(g_backend_record_input, &string_byte, 1);
            if (is_unprintable_char(string_byte) != 0) {
                if (in_quote == 1) {
                    put_char_at_column(SHCASM_CHANNEL_TEXT, '"',
                                       SHCASM_FIELD_OPERAND);
                    flush_output_line(SHCASM_CHANNEL_TEXT);
                    in_quote = 0;
                }
                if (in_data == 0) {
                    put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_data_b_1,
                                       SHCASM_FIELD_MNEMONIC);
                    in_data = 1;
                } else {
                    put_char_at_column(SHCASM_CHANNEL_TEXT, ',',
                                       SHCASM_FIELD_OPERAND);
                }
                WRITE_HEX(SHCASM_CHANNEL_TEXT, g_str_hex_11, write_hex_byte,
                          string_byte);
            } else {
                if (in_data == 1) {
                    flush_output_line(SHCASM_CHANNEL_TEXT);
                    in_data = 0;
                }
                if (in_quote == 0) {
                    put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_sdata,
                                       SHCASM_FIELD_MNEMONIC);
                    line_length = 1;
                    put_char_at_column(SHCASM_CHANNEL_TEXT, '"',
                                       SHCASM_FIELD_OPERAND);
                    in_quote = 1;
                } else if (line_length >= line_width - (string_byte == '"')) {
                    put_char_at_column(SHCASM_CHANNEL_TEXT, '"',
                                       SHCASM_FIELD_OPERAND);
                    flush_output_line(SHCASM_CHANNEL_TEXT);
                    put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_sdata,
                                       SHCASM_FIELD_MNEMONIC);
                    line_length = 1;
                    put_char_at_column(SHCASM_CHANNEL_TEXT, '"',
                                       SHCASM_FIELD_OPERAND);
                }
                line_length++;
                if (string_byte == '"') {
                    line_length++;
                    put_char_at_column(SHCASM_CHANNEL_TEXT, string_byte,
                                       SHCASM_FIELD_OPERAND);
                }
                put_char_at_column(SHCASM_CHANNEL_TEXT, string_byte,
                                   SHCASM_FIELD_OPERAND);
            }
            data_left--;
        }
        if (in_quote == 1) {
            put_char_at_column(SHCASM_CHANNEL_TEXT, '"', SHCASM_FIELD_OPERAND);
        }
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
}

// Whether the new section's part aligns to 8, when it doesn't align to more. In
// R10 that is the data of every second section, whose name ends in "$8". From
// R26 to R01 it is SH-4's data. A part that R31 to R01 name exactly D_INIT_ or
// D_END_ stays at 4, since each comparison takes in the name's NUL.
#if SHC_RELEASE == 5010
#define ALIGNS_TO_8 (kind != SHC_OP_PROGRAM && (rec->file_no % 2) == 0)
#elif SHC_RELEASE >= 5103
#define ALIGNS_TO_8 (g_current_section->alignment[g_current_section_kind] == 8)
#elif SHC_RELEASE >= 5031
#define ALIGNS_TO_8                                                            \
    (g_request->cpu == SHCASM_CPU_SH4 && kind != SHC_OP_PROGRAM &&             \
     memcmp(section_name, g_str_data_init_prefix, sizeof("D_INIT_")) != 0 &&   \
     memcmp(section_name, g_str_data_end_prefix, sizeof("D_END_")) != 0)
#else
#define ALIGNS_TO_8 (g_request->cpu == SHCASM_CPU_SH4 && kind != SHC_OP_PROGRAM)
#endif

void SHC_CDECL handle_section_change_record(shcasm_inst_record *rec)
{
    int n;
    char kind;
    char section_name[SHCASM_SECTION_NAME_SIZE];

#if SHC_RELEASE == 5010
    if (rec->file_no == SHC_SECTION_G0 || rec->file_no == SHC_SECTION_G0_8 ||
        rec->file_no == SHC_SECTION_G1 || rec->file_no == SHC_SECTION_G1_8) {
#else
    if (rec->file_no == SHC_SECTION_G0 || rec->file_no == SHC_SECTION_G1) {
#endif
        rec->opcode = SHC_OP_DATA;
    }
    kind = rec->opcode;
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        flush_reloc_records();
    }
    switch (kind) {
    case SHC_OP_PROGRAM:
        g_current_section_kind = SHCASM_CODE;
        break;
    case SHC_OP_CONST:
        g_current_section_kind = SHCASM_CONST;
        break;
    case SHC_OP_DATA:
        g_current_section_kind = SHCASM_DATA;
        break;
    case SHC_OP_BSS:
        g_current_section_kind = SHCASM_BSS;
        break;
    default:
        break;
    }
    if (g_current_section != 0) {
        SAVE_SECTION_STATE(n);
    }
    g_current_section = find_section_by_id(g_request, rec->file_no);
    for (n = 0; n <= SHCASM_BSS; n++) {
        g_section_numbers[n] =
            SHCASM_SECTION_OBJ(g_current_section)->sec_num[n];
        *g_section_location_counters[n] =
            SHCASM_SECTION_OBJ(g_current_section)->loc[n];
        g_section_object_offsets[n] =
            SHCASM_SECTION_OBJ(g_current_section)->obj_off[n];
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            format_listing_section_column(g_current_section_kind);
        }
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_section,
                           SHCASM_FIELD_MNEMONIC);
        build_section_name(section_name, g_current_section,
                           g_current_section_kind);
        put_text_at_column(SHCASM_CHANNEL_TEXT, section_name,
                           SHCASM_FIELD_OPERAND);
        put_char_at_column(SHCASM_CHANNEL_TEXT, ',', SHCASM_FIELD_OPERAND);
        put_text_at_column(SHCASM_CHANNEL_TEXT,
                           g_section_type_names[g_current_section_kind],
                           SHCASM_FIELD_OPERAND);
#if SHC_RELEASE >= 5026
        if ((g_request->extra_assembler & SHCASM_CODE_ALIGN32) != 0 &&
            kind == SHC_OP_PROGRAM) {
            put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_align32,
                               SHCASM_FIELD_OPERAND);
        } else
#endif
            if ((char)g_request->align16 != 0 && kind == SHC_OP_PROGRAM) {
            put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_align16,
                               SHCASM_FIELD_OPERAND);
#if SHC_RELEASE >= 5101
        } else if (g_current_section->alignment[g_current_section_kind] == 32) {
            put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_align32,
                               SHCASM_FIELD_OPERAND);
#endif
        } else if (ALIGNS_TO_8) {
            put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_align8,
                               SHCASM_FIELD_OPERAND);
        } else {
            put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_align4,
                               SHCASM_FIELD_OPERAND);
        }
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
}

// Write symbol's name as a comment. A C++ request gets it demangled, or with
// its leading underscore if the demangler can't read it. link_symbol and
// source_name are the caller's locals.
#define WRITE_SOURCE_NAME(channel, symbol)                                     \
    do {                                                                       \
        if (SHC_CMN_IS_CPP(g_request)) {                                       \
            link_symbol[0] = '_';                                              \
            SHCASM_STRCPY(&link_symbol[1], (symbol)->name);                    \
            source_name = 0;                                                   \
            if (demangle_cpp_symbol(link_symbol, &source_name) == 0) {         \
                put_text_at_column((channel), source_name,                     \
                                   SHCASM_FIELD_COMMENT);                      \
            } else {                                                           \
                put_text_at_column((channel), link_symbol,                     \
                                   SHCASM_FIELD_COMMENT);                      \
            }                                                                  \
        } else {                                                               \
            put_text_at_column((channel), (symbol)->name,                      \
                               SHCASM_FIELD_COMMENT);                          \
        }                                                                      \
    } while (0)

void SHC_CDECL emit_label_definition(shcasm_inst_record *rec)
{
    short sym_id;
    int byte_number;
    shcasm_sym_entry *label_sym;
    int frame;
    int bit_place;
#if SHC_RELEASE >= 5026
    char *source_name;
#endif
    char called_bits;
    short channel;
#if SHC_RELEASE >= 5026
    char link_symbol[SHCASM_DM_NAME_SIZE];
#endif
    char no_comma;

#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    frame = 0;
#endif
    no_comma = 1;
    sym_id = rec->u1.label_id;
    label_sym = find_symbol_by_id(sym_id);
    if ((label_sym->kind & SHC_AS_TAG_MASK) == SHC_AS_FUNCTION_LABEL) {
        frame = count_saved_registers(label_sym->aux_index) * 4;
        if ((g_aux_record_table[label_sym->aux_index].flags &
             SHC_AUX_NO_PR_SAVE) == 0) {
            frame += 4;
        }
        if ((g_aux_record_table[label_sym->aux_index].flags &
             SHC_AUX_SP_MASK) != 0) {
            frame += 4;
        }
        if (MAX_FRAME_BYTES - frame <
            g_aux_record_table[label_sym->aux_index].max_frame) {
            report_message_at_source_line(rec->file_no, rec->line_no,
                                          SHCASM_MSG_FRAME_OVERFLOW, 0, 0);
        }
    }
    if (g_current_section_kind == SHCASM_CODE &&
        label_sym->addr.value != CURRENT_LOCATION) {
        emit_alignment_fill((char)g_request->align16 ? 16 : LABEL_ALIGNMENT,
                            label_sym->addr.value - CURRENT_LOCATION);
    }
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT ||
        (g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            format_listing_location(CURRENT_LOCATION);
            channel = SHCASM_CHANNEL_LISTING;
        } else {
            channel = SHCASM_CHANNEL_TEXT;
        }
        write_label_name(channel, sym_id, SHCASM_FIELD_LABEL);
        switch (label_sym->kind & SHC_AS_TAG_MASK) {
        case 0:
            break;
        case SHC_AS_FUNCTION_LABEL:
            if (label_sym->name != 0) {
                put_text_at_column(
                    channel, g_label_comment_prefixes[LABEL_COMMENT_FUNCTION],
                    SHCASM_FIELD_COMMENT);
#if SHC_RELEASE == 5010
                put_text_at_column(channel, label_sym->name,
                                   SHCASM_FIELD_COMMENT);
#else
                WRITE_SOURCE_NAME(channel, label_sym);
#endif
            }
            flush_output_line(channel);
            put_text_at_column(channel, g_str_frame_size, SHCASM_FIELD_COMMENT);
            frame += g_aux_record_table[label_sym->aux_index].max_frame;
            write_decimal(channel, frame, SHCASM_FIELD_COMMENT);
            for (byte_number = 0; byte_number < SHC_AS_ROUTINE_BYTES;
                 byte_number++) {
                if (g_aux_record_table[label_sym->aux_index]
                        .rtlib_bits[byte_number] != 0) {
                    break;
                }
            }
            if (byte_number != SHC_AS_ROUTINE_BYTES) {
                flush_output_line(channel);
                put_text_at_column(channel, g_str_rtlib_header,
                                   SHCASM_FIELD_COMMENT);
                flush_output_line(channel);
                put_char_at_column(channel, ';', SHCASM_FIELD_COMMENT);
                for (byte_number = 0; byte_number < SHC_AS_ROUTINE_BYTES;
                     byte_number++) {
                    called_bits = g_aux_record_table[label_sym->aux_index]
                                      .rtlib_bits[byte_number];
                    if (called_bits != 0) {
                        for (bit_place = 0; bit_place < 8; bit_place++) {
                            if ((called_bits & (1 << (7 - bit_place))) != 0) {
                                if (no_comma == 0) {
                                    put_char_at_column(channel, ',',
                                                       SHCASM_FIELD_COMMENT);
                                } else {
                                    no_comma = 0;
                                }
                                put_text_at_column(channel,
                                                   g_str_space_underscore,
                                                   SHCASM_FIELD_COMMENT);
                                put_text_at_column(
                                    channel,
                                    g_rtlib_names[(byte_number << 3) +
                                                  bit_place],
                                    SHCASM_FIELD_COMMENT);
                            }
                        }
                    }
                }
            }
            break;
        case SHC_AS_LABEL:
        case 16: // No symbol has this kind.
            put_text_at_column(channel,
                               g_label_comment_prefixes[LABEL_COMMENT_PLAIN],
                               SHCASM_FIELD_COMMENT);
            break;
        case SHC_AS_CASE_LABEL:
            put_text_at_column(channel,
                               g_label_comment_prefixes[LABEL_COMMENT_CASE],
                               SHCASM_FIELD_COMMENT);
            break;
        case SHC_AS_DEFAULT_LABEL:
            put_text_at_column(channel,
                               g_label_comment_prefixes[LABEL_COMMENT_DEFAULT],
                               SHCASM_FIELD_COMMENT);
            break;
        case SHC_AS_NAMED_LABEL:
            if (label_sym->name != 0) {
                put_text_at_column(
                    channel, g_label_comment_prefixes[LABEL_COMMENT_NAMED],
                    SHCASM_FIELD_COMMENT);
                put_text_at_column(channel, label_sym->name,
                                   SHCASM_FIELD_COMMENT);
            }
            break;
        case SHC_AS_END_CODE:
            break;
        case SHC_AS_CONST_LABEL:
        case SHC_AS_DATA_LABEL:
        case SHC_AS_BSS_LABEL:
            if (label_sym->name != 0) {
                put_text_at_column(
                    channel, g_label_comment_prefixes[LABEL_COMMENT_STATIC],
                    SHCASM_FIELD_COMMENT);
#if SHC_RELEASE >= 5103
                WRITE_SOURCE_NAME(channel, label_sym);
#else
                put_text_at_column(channel, label_sym->name,
                                   SHCASM_FIELD_COMMENT);
#endif
            }
            break;
        default:
            break;
        }
        flush_output_line(channel);
    }
}

void SHC_CDECL emit_alignment_fill(int align_val, int pad_bytes)
{
#if SHC_RELEASE >= 5104
    unsigned char fill[2];
#else
    short fill;
#endif
    short channel;
    int nops;

    if (pad_bytes <= 0 || pad_bytes >= LABEL_ALIGNMENT) {
        report_message_at_source_line(0, 0, SHCASM_MSG_BAD_ALIGNMENT_FILL, 0,
                                      0);
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
#if SHC_RELEASE >= 5104
        if ((char)g_request->little_endian == 0) {
            fill[0] = NOP_CODE >> 8;
            fill[1] = NOP_CODE & 0xff;
        } else {
            fill[0] = NOP_CODE & 0xff;
            fill[1] = NOP_CODE >> 8;
        }
#else
        if ((char)g_request->little_endian == 0) {
            fill = NOP_CODE;
        } else {
            fill = NOP_CODE << 8;
        }
#endif
        nops = pad_bytes / 2;
        while (nops--) {
            append_object_record_bytes(&fill, 2, SHCASM_SYSROF_TAG_DATA);
        }
    }
    g_location_counter += pad_bytes;
    if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0 ||
        g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
            format_listing_location(CURRENT_LOCATION);
            channel = SHCASM_CHANNEL_LISTING;
        } else {
            channel = SHCASM_CHANNEL_TEXT;
        }
        put_text_at_column(channel, g_str_align_0, SHCASM_FIELD_MNEMONIC);
        write_decimal(channel, align_val, SHCASM_FIELD_OPERAND);
        flush_output_line(channel);
    }
}

void SHC_CDECL emit_source_line_comment(shcasm_inst_record *rec)
{
    short i;
    unsigned short rec_line_no;
    char file_base[SHCASM_FILE_NAME_SIZE];
    short comment_kind;
    shc_cmn_file_tag *found_node;
    int unused_count;
    int unused_column;
    short wanted_file;
    short channel;
    short name_length;
    int unused_length;

    // R26's and R28's frames have room for these three.
    (void)unused_count;
    (void)unused_column;
    (void)unused_length;
    // R26 and R28 clear the three before they load them. Without the clears,
    // R26 is 31 bytes shorter and R28 37.
    wanted_file = rec_line_no = comment_kind = 0;
    wanted_file = rec->file_no;
    rec_line_no = rec->line_no;
    comment_kind = rec->u1.stmt_kind;
    if (g_request->optimize == 0 ||
        (g_request->extra_back & SHCASM_SOURCE_COMMENTS) != 0) {
        if (g_request->code_mode != SHCASM_OUTPUT_OBJECT ||
            ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0 &&
             (g_request->list_flags & SHCASM_LIST_SHOW_SOURCE) == 0)) {
            if (wanted_file != 0) {
                if ((g_request->list_flags & SHCASM_LIST_OBJECT) != 0) {
                    channel = SHCASM_CHANNEL_LISTING;
                } else {
                    channel = SHCASM_CHANNEL_TEXT;
                }
                put_text_at_column(channel, g_str_file_comment,
                                   SHCASM_FIELD_LABEL);
                found_node = g_request->file_tags;
                while (found_node != 0) {
                    if (found_node->tag == wanted_file) {
                        break;
                    }
                    found_node = found_node->next;
                }
                // file_base holds the name's length and then its
                // characters.
                get_source_file_basename(file_base, found_node);
                name_length = file_base[0];
                if (name_length > SOURCE_NAME_WIDTH) {
                    name_length = SOURCE_NAME_WIDTH;
                }
                for (i = 0; i < SOURCE_NAME_WIDTH; i++) {
                    if (i < name_length) {
                        put_char_at_column(channel, file_base[i + 1],
                                           SHCASM_FIELD_LABEL);
                    } else {
                        put_char_at_column(channel, ' ', SHCASM_FIELD_LABEL);
                    }
                }
                put_text_at_column(channel, g_str_comma_space,
                                   SHCASM_FIELD_LABEL);
                put_text_at_column(channel, g_str_line_comment,
                                   SHCASM_FIELD_LABEL);
                write_decimal(channel, rec_line_no, SHCASM_FIELD_LABEL);
                // This repeats the outer test, as every original does. Without
                // it every release is shorter, by 18 to 35 bytes.
                if (g_request->optimize == 0 ||
                    (g_request->extra_back & SHCASM_SOURCE_COMMENTS) != 0) {
                    put_text_at_column(channel,
                                       g_stmt_comment_names[comment_kind],
                                       SHCASM_FIELD_COMMENT);
                }
                flush_output_line(channel);
            }
        }
    }
}

void SHC_CDECL emit_line_directive(int file_no, int line_no)
{
    shc_cmn_file_tag *file_tag;
    char absolute_path[SHCASM_FULL_PATH_BUFFER];

#if SHC_RELEASE >= 5103
    g_output_channels[SHCASM_CHANNEL_TEXT].end += SHCASM_LINE_DIRECTIVE_ROOM;
#endif
    put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_line_dir,
                       SHCASM_FIELD_MNEMONIC);
    put_char_at_column(SHCASM_CHANNEL_TEXT, '"', SHCASM_FIELD_OPERAND);
    file_tag = g_request->file_tags;
    while (file_tag != 0) {
        if (file_tag->tag == (unsigned short)file_no) {
            break;
        }
        file_tag = file_tag->next;
    }
    if (get_full_path(file_tag->name, absolute_path) != 0 &&
        SHCASM_STRLEN(absolute_path) <= LINE_PATH_LIMIT) {
        put_text_at_column(SHCASM_CHANNEL_TEXT, absolute_path,
                           SHCASM_FIELD_OPERAND);
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, file_tag->name,
                           SHCASM_FIELD_OPERAND);
    }
    put_char_at_column(SHCASM_CHANNEL_TEXT, '"', SHCASM_FIELD_OPERAND);
    put_char_at_column(SHCASM_CHANNEL_TEXT, ',', SHCASM_FIELD_OPERAND);
    write_decimal(SHCASM_CHANNEL_TEXT, (unsigned short)line_no,
                  SHCASM_FIELD_OPERAND);
    flush_output_line(SHCASM_CHANNEL_TEXT);
#if SHC_RELEASE >= 5103
    g_output_channels[SHCASM_CHANNEL_TEXT].end -= SHCASM_LINE_DIRECTIVE_ROOM;
#endif
}

void SHC_CDECL emit_inline_block(shcasm_inst_record *rec)
{
    char last;
    int field;
    int chunk_count;
    char chunk_text[32];
    shcasm_emit_inline_hdr block;
    int done;

    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        report_message_at_source_line(rec->file_no, rec->line_no,
                                      SHCASM_MSG_INLINE_ASM_IN_OBJECT, 0, 0);
    }
    SHCASM_SEEK_STREAM(g_text_aux_input, rec->u1.inline_offset);
    SHCASM_READ_BYTES(g_text_aux_input, &block.file_no, 2);
    SHCASM_READ_BYTES(g_text_aux_input, &block.line_no, 2);
    SHCASM_READ_BYTES(g_text_aux_input, &block.list_no, 2);
    SHCASM_READ_BYTES(g_text_aux_input, &block.text_len, 4);
    field = SHCASM_FIELD_LABEL;
    if (block.text_len != 0) {
        done = 0;
        if (g_inline_consecutive == 1) {
            if (g_last_label_number == SHCASM_LAST_LABEL_NO) {
                report_message_at_source_line(rec->file_no, rec->line_no,
                                              SHCASM_MSG_NO_LABEL_NUMBER, 0, 0);
            }
            g_last_label_number++;
            put_char_at_column(SHCASM_CHANNEL_TEXT, 'L', SHCASM_FIELD_LABEL);
            write_decimal(SHCASM_CHANNEL_TEXT, g_last_label_number,
                          SHCASM_FIELD_LABEL);
            g_new_symbol_count++;
            put_char_at_column(SHCASM_CHANNEL_TEXT, ':', SHCASM_FIELD_LABEL);
            flush_output_line(SHCASM_CHANNEL_TEXT);
        }
        g_inline_consecutive = 1;
    } else {
        done = 1;
    }
    // A newline that ends a chunk opens the next chunk instead. The block's
    // last byte is dropped, since flush_output_line ends its last line.
    last = 0;
    while (done == 0) {
        if (last == '\n') {
            chunk_count = 1;
            chunk_text[0] = '\n';
        } else {
            chunk_count = 0;
        }
        while (chunk_count < INLINE_CHUNK_BYTES) {
            SHCASM_READ_BYTES(g_text_aux_input, &chunk_text[chunk_count++], 1);
            if (--block.text_len == 0) {
                done = 1;
                break;
            }
        }
        last = chunk_text[chunk_count - 1];
        if (done == 0 && last != '\n') {
            chunk_text[chunk_count] = 0;
        } else {
            chunk_text[chunk_count - 1] = 0;
        }
        g_line_wrap_disabled = 1;
        put_text_at_column(SHCASM_CHANNEL_TEXT, chunk_text, field);
        g_line_wrap_disabled = 0;
        field = SHCASM_FIELD_OPERAND;
    }
    flush_output_line(SHCASM_CHANNEL_TEXT);
    put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_align_1,
                       SHCASM_FIELD_MNEMONIC);
    put_char_at_column(SHCASM_CHANNEL_TEXT, '4', SHCASM_FIELD_OPERAND);
    flush_output_line(SHCASM_CHANNEL_TEXT);
    if (rec->u2.inline_bytes == 0) {
        g_location_counter += SHCASM_ASM_RESERVE;
        if (g_location_counter % 4 != 0) {
            g_location_counter = (g_location_counter / 4) * 4;
        }
    } else {
        g_location_counter += rec->u2.inline_bytes;
        if (g_location_counter % 4 != 0) {
            g_location_counter = (g_location_counter / 4 + 1) * 4;
        }
    }
}
