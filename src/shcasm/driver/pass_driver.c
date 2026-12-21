// The last pass, which writes the object file or the assembly source, with the
// listing, the debug records and the .iop file.

#include "shcasm_crt.h"
#include "shcasm_debug.h"
#include "shcasm_driver.h"
#include "shcasm_emit.h"
#include "shcasm_input.h"
#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// Give a group section's constants and BSS its data's output section.
#define SHARE_DATA_NUMBER(sec)                                                 \
    (SHCASM_SECTION_OBJ(sec)->sec_num[SHCASM_BSS] =                            \
         SHCASM_SECTION_OBJ(sec)->sec_num[SHCASM_DATA],                        \
     SHCASM_SECTION_OBJ(sec)->sec_num[SHCASM_CONST] =                          \
         SHCASM_SECTION_OBJ(sec)->sec_num[SHCASM_BSS])

// Give g_symbol_base[i] the output section of its section's kind.
#define SET_SECTION_NUMBER(i, section_kind)                                    \
    (g_symbol_base[i].section_num =                                            \
         SHCASM_SECTION_OBJ(                                                   \
             find_section_by_id(g_request, g_symbol_base[i].section.id))       \
             ->sec_num[section_kind])

void SHC_CDECL run_assembler_passes(void)
{
    short leading_opcode;
    short symbol_tag;
    char skipped_lit_byte;
    short end_only;
    short slot_index;
    char *stream_name;
    char start_byte;
    int read_count;
    shc_cmn_section *each_sec;

    g_next_export_index = 0;
    g_next_import_index = 0;
    end_only = 0;
    g_new_symbol_count = 0;
    // VC4's originals compare slot_index unsigned in these two loops. With a
    // signed test, R10 and R32 to R03 are 16 bytes shorter. In R26 and R28, 2
    // bytes differ. VC6 takes either.
    for (slot_index = 0; (unsigned int)slot_index < SHCASM_RUNTIME_BITMAP_BYTES;
         slot_index++) {
        g_runtime_routine_imported[slot_index] = 0;
    }
    for (slot_index = 0; (unsigned int)slot_index < SHCASM_RUNTIME_INDEX_SLOTS;
         slot_index++) {
        g_runtime_routine_import_index[slot_index] = 0;
    }
    if (g_request->optimize == 0) {
        stream_name = g_request->sua_path;
    } else {
        stream_name = g_request->sub_path;
    }
    SHCASM_OPEN_STREAM(g_backend_record_input,
                       stock_fopen(stream_name, g_str_rb_backend));
    g_backend_stream_stage = 0;
    SHCASM_READ_BYTES(g_backend_record_input, &start_byte, 1);
    SHCASM_OPEN_STREAM(g_lit_input,
                       stock_fopen(g_request->lit_path, g_str_rb_lit));
    SHCASM_READ_BYTES(g_lit_input, &skipped_lit_byte, 1);
    leading_opcode = start_byte;
    if (g_request->list_flags & SHCASM_LIST_OBJECT) {
        open_output_stream(SHCASM_CHANNEL_LISTING);
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        open_output_stream(SHCASM_CHANNEL_OBJECT);
    } else if (g_request->code_mode == SHCASM_OUTPUT_SOURCE) {
        open_output_stream(SHCASM_CHANNEL_TEXT);
        SHCASM_OPEN_STREAM(g_text_aux_input,
                           stock_fopen(g_request->asl_path, g_str_rb_text));
    }
    g_source_listing_at_end = 0;
    if ((g_request->list_flags & SHCASM_LIST_OBJECT) &&
        (g_request->list_flags & SHCASM_LIST_SHOW_SOURCE)) {
        SHCASM_OPEN_STREAM(g_source_listing_input,
                           stock_fopen(g_request->list_bin_path, g_str_rb_src));
        read_count =
            read_file_bytes(g_source_listing_input, &g_source_listing_file, 2);
        if (read_count == -1) {
            report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
        } else if (read_count != 0) {
            if (read_file_bytes(g_source_listing_input, &g_source_listing_line,
                                4) == -1) {
                report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
            }
        } else {
            g_source_listing_at_end = 1;
        }
    }
    g_object_record_tag = 0;
    if (g_request->debug_enabled != 0) {
        init_debug_state();
    }
    emit_object_record_kind_table();
    emit_object_module_header_record();
    g_section_count = 0;
    if (g_program_size == 0) {
        if (leading_opcode != SHC_OP_PROGRAM) {
            end_only = 1;
        }
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            emit_listing_page_header();
        }
    }
    // Number the sections kind by kind, in request order within a kind. An
    // empty module still has one code section.
    if (g_program_size == 0) {
        SHCASM_SECTION_OBJ(g_request->section_list)->sec_num[SHCASM_CODE] =
            g_section_count++;
    } else {
        for (slot_index = 0; slot_index <= SHCASM_BSS; slot_index++) {
            for (each_sec = g_request->section_list; each_sec != 0;
                 each_sec = each_sec->next) {
                if (each_sec->sizes[slot_index] != 0) {
                    SHCASM_SECTION_OBJ(each_sec)->sec_num[slot_index] =
                        g_section_count++;
                }
            }
        }
    }
    // A symbol addressed from GBR needs $G0's number even where $G0 holds no
    // data.
    g_needs_empty_g0 = 0;
    for (slot_index = 0; slot_index < g_request->label_count; slot_index++) {
        if ((g_symbol_base[slot_index].scope_flags & SHC_AS_UNREFERENCED) ==
                0 &&
            (g_symbol_base[slot_index].attr_flags & SHCASM_SYM_ATTR_GBR_MASK) !=
                0 &&
            SHCASM_G0_SECTION(g_request)->sizes[SHCASM_DATA] == 0) {
            g_needs_empty_g0 = 1;
            break;
        }
    }
    if (g_needs_empty_g0 == 1) {
        SHCASM_SECTION_OBJ(SHCASM_G0_SECTION(g_request))->sec_num[SHCASM_DATA] =
            g_section_count++;
    }
    // R10's $G0 and $G1 each have a twin for 8-byte alignment after them.
#if SHC_RELEASE == 5010
    each_sec = SHCASM_G0_SECTION(g_request);
    SHARE_DATA_NUMBER(each_sec);
    each_sec = each_sec->next;
    SHARE_DATA_NUMBER(each_sec);
    each_sec = each_sec->next;
    SHARE_DATA_NUMBER(each_sec);
    each_sec = each_sec->next;
    SHARE_DATA_NUMBER(each_sec);
#else
    SHARE_DATA_NUMBER(SHCASM_G0_SECTION(g_request));
    SHARE_DATA_NUMBER(SHCASM_G0_SECTION(g_request)->next);
#endif
    count_import_and_export_symbols();
    emit_object_unit_record();
    if (g_program_size == 0) {
        emit_section_definition_record(SHCASM_CODE, g_request->section_list);
    } else {
        for (slot_index = 0; slot_index <= SHCASM_BSS; slot_index++) {
            for (each_sec = g_request->section_list; each_sec != 0;
                 each_sec = each_sec->next) {
                if (each_sec->sizes[slot_index] != 0) {
                    emit_section_definition_record(slot_index, each_sec);
                }
            }
        }
    }
    if (g_needs_empty_g0 == 1) {
        emit_section_definition_record(SHCASM_DATA,
                                       SHCASM_G0_SECTION(g_request));
    }
    for (slot_index = 0; slot_index < g_request->label_count; slot_index++) {
        symbol_tag = g_symbol_base[slot_index].kind;
        if ((symbol_tag == SHC_AS_EXTERN_OBJECT ||
             symbol_tag == SHC_AS_EXTERN_FUNCTION) &&
            (g_symbol_base[slot_index].scope_flags & SHC_AS_UNREFERENCED) ==
                0) {
            emit_import_symbol(g_symbol_base[slot_index].sym_id.id);
        }
    }
    emit_runtime_routine_imports();
    for (slot_index = 0; slot_index < g_request->label_count; slot_index++) {
        symbol_tag = g_symbol_base[slot_index].kind;
        switch (symbol_tag) {
        case SHC_AS_FUNCTION_LABEL:
        case SHC_AS_LABEL:
        case SHC_AS_CASE_LABEL:
        case SHC_AS_DEFAULT_LABEL:
        case SHC_AS_NAMED_LABEL:
        case SHCASM_SYM_POOL_LABEL:
            SET_SECTION_NUMBER(slot_index, SHCASM_CODE);
            break;
        case SHC_AS_CONST_LABEL:
            SET_SECTION_NUMBER(slot_index, SHCASM_CONST);
            break;
        case SHC_AS_DATA_LABEL:
            SET_SECTION_NUMBER(slot_index, SHCASM_DATA);
            break;
        case SHC_AS_BSS_LABEL:
            SET_SECTION_NUMBER(slot_index, SHCASM_BSS);
            break;
        default:
            break;
        }
        if ((symbol_tag == SHC_AS_CONST_LABEL ||
             symbol_tag == SHC_AS_DATA_LABEL ||
             symbol_tag == SHC_AS_BSS_LABEL || symbol_tag == SHC_AS_FUNCTION) &&
            (g_symbol_base[slot_index].scope_flags & SHC_AS_EXTERN_LINKAGE)) {
            emit_export_symbol(g_symbol_base[slot_index].sym_id.id);
        }
    }
#if SHC_RELEASE >= 5103
    if (g_request->iop_enabled != 0) {
        init_iop_tables();
    }
#endif
    if (end_only != 0) {
        if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
            put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_dot_end,
                               SHCASM_FIELD_MNEMONIC);
            flush_output_line(SHCASM_CHANNEL_TEXT);
        }
    } else if (leading_opcode == SHC_OP_PROGRAM ||
               leading_opcode == SHC_OP_CONST ||
               leading_opcode == SHC_OP_DATA || leading_opcode == SHC_OP_BSS) {
        g_initial_backend_record.opcode = (char)leading_opcode;
        read_backend_record_payload(g_backend_record_input,
                                    &g_initial_backend_record, leading_opcode);
        if (leading_opcode != SHC_OP_PROGRAM ||
            g_request->section_list->sizes[SHCASM_CODE] != 0) {
            handle_section_change_record(&g_initial_backend_record);
        }
        emit_final_record_stream();
    }
#if SHC_RELEASE >= 5103
    if (g_request->iop_enabled != 0) {
        emit_iop_file();
    }
#endif
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        flush_reloc_records();
        if (g_request->debug_enabled != 0) {
            emit_debug_information();
        }
        SHCASM_END_RECORD_GROUP();
        *g_output_channels[SHCASM_CHANNEL_OBJECT].start =
            (char)(SHCASM_SYSROF_TAG_END | SHCASM_SYSROF_GROUP_END);
        g_output_channels[SHCASM_CHANNEL_OBJECT].cur +=
            SHCASM_SYSROF_HEAD_BYTES;
        finish_object_record(SHCASM_SYSROF_TAG_END);
    }
    // A request that writes line directives can have debug_enabled set too, but
    // only an object file takes the debug records above.
    if ((char)g_request->asm_line_directives == 1) {
        flush_line_directives(1);
    }
    free_size_decision_stream_buffer();
    if (g_request->list_flags & SHCASM_LIST_OBJECT) {
        pad_listing_page();
        close_output_stream(SHCASM_CHANNEL_LISTING);
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        close_output_stream(SHCASM_CHANNEL_OBJECT);
    } else {
        close_output_stream(SHCASM_CHANNEL_TEXT);
    }
}
