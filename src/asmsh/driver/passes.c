// The two passes: the first reads the statements and queues what the
// second needs, and the second writes the object file and the listing
// from the queue.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_elf.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_operand.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"

void SHC_CDECL initialize_pass(void)
{
    g_has_entry = 0;
    g_line_count = 0;
    g_program_length = 0;
    g_title_length = 0;
    g_listing_option = g_default_listing;
    g_page_option = g_default_page;
    g_title_option = g_default_title;
    g_page_length = g_default_length;
    g_page_width = g_default_width;
    g_primary_input = g_output_stem;
    g_sections = &g_initial_section;
    g_section_tail = &g_initial_section;
    g_section_count = 0;
    g_section_state = SECTIONS_NONE;
    g_local_block = 0;
    g_elf_symbol_head = NULL;
    g_elf_symbol = NULL;
    g_elf_line_head = NULL;
    g_elf_scope_head = NULL;
    g_elf_current_scope = NULL;
    activate_section(&g_initial_section);
    g_include_level = 0;
    g_include_limit = INCLUDE_LEVELS;
    g_include_first = NULL;
    g_include_next = NULL;
    g_source_kind = 0;
    g_listing_kind = LISTING_KIND_PLAIN;
    g_listing_status = 0;
    g_listing_event = 0;
    g_branch = BRANCH_ASSEMBLED;
    g_object_file = NULL;
    g_elf_file = NULL;
    g_include_pending = 0;
    g_while_limit = 65535;
}

// The statement's directive code.
#define DIRECTIVE_CODE ((signed char)g_operation->directive.code)

// Define the statement's label. A register's name reports
// ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, and a label defined before
// ASMSH_MULTIPLE_SYMBOLS. The originals hold each use inline.
#define DEFINE_LABEL(kind, operation)                                          \
    do {                                                                       \
        lookup_result = lookup_symbol(LOOKUP_DEFINE, &g_label, &sym);          \
        if (lookup_result & FOUND_REGISTER) {                                  \
            report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line,  \
                      0);                                                      \
        } else if (lookup_result & FOUND_REDEFINED) {                          \
            report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);                \
        } else {                                                               \
            g_row_flags = ROW_LABEL;                                           \
            if ((signed char)g_label_local != 1) {                             \
                begin_local_block();                                           \
            }                                                                  \
            check_repeat_bound(sym, kind, operation);                          \
        }                                                                      \
    } while (0)

// Begin a DSP statement: step the section's literal pool, open the line's
// entry, and define the label.
#define BEGIN_DSP(kind)                                                        \
    do {                                                                       \
        ensure_current_section();                                              \
        if (g_section->pool) {                                                 \
            switch (CURRENT_POOL.state) {                                      \
            case POOL_BRANCHED:                                                \
                CURRENT_POOL.state = POOL_WAITING;                             \
                break;                                                         \
            case POOL_DUE:                                                     \
                if (!g_section->loop) {                                        \
                    write_literal_pool(g_section->pool, NULL, 0);              \
                } else if (g_section->loop->state < LOOP_AT_START) {           \
                    write_literal_pool(g_section->pool, NULL, 0);              \
                } else {                                                       \
                    CURRENT_POOL.state = POOL_WAITING;                         \
                }                                                              \
                break;                                                         \
            }                                                                  \
        }                                                                      \
        open_line_entry(LINE_STATEMENT);                                       \
        if ((signed char)g_has_label == 1) {                                   \
            DEFINE_LABEL(kind, 0);                                             \
        }                                                                      \
    } while (0)

#define SECTION_KIND (g_section->flags & SECTION_TYPE)

void SHC_CDECL run_first_pass(void)
{
    asmsh_symbol *sym;
    int lookup_result, code, line_status, opcode_status;
    const asmsh_operation *instruction;
    short dsp_status;

    g_line_mark_count = 0;
    push_source(SOURCE_FILE);
    g_line_state = LINE_CLOSED;
    g_line_pending = 0;
    while (!((signed char)g_pass_flags & PASS_ENDED)) {
        g_opcode_state = 0;
        g_form_mask = 0;
        g_opcode_form = NULL;
        g_opcode_detail = NULL;
        g_opcode_table = NULL;
        g_suffix = NULL;
        g_statement_size.high = 0;
        g_statement_size.low = 0;
        g_has_marks = 0;
        g_row_flags = 0;
        if (g_branch != BRANCH_ASSEMBLED) {
            g_statement_skipped = 1;
        } else {
            g_statement_skipped = 0;
        }
        line_status = read_statement_start();
        if ((signed char)g_include_pending == 1) {
            close_mapped_lines(0);
            g_include_pending = 0;
        }
        if (line_status) {
            goto finish;
        }
        opcode_status = parse_opcode();
        code = 0;
        if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE &&
            g_operation) {
            code = DIRECTIVE_CODE;
        }
        if (g_branch == BRANCH_ASSEMBLED || code == DIRECTIVE_END ||
            code == DIRECTIVE_AIF || code == DIRECTIVE_AELSE ||
            code == DIRECTIVE_AENDI || code == DIRECTIVE_AELIF ||
            code == DIRECTIVE_AIFDEF) {
            if (opcode_status) {
                if ((signed char)g_has_label == 1) {
                    ensure_current_section();
                    flush_pool_at_label();
                    if ((signed char)g_label_local != 1) {
                        open_line_entry(LINE_STATEMENT);
                    }
                    DEFINE_LABEL(0, 0);
                }
                goto finish;
            }
            if ((signed char)g_statement_kind == STATEMENT_INSTRUCTION) {
                ensure_current_section();
                advance_pool();
                open_line_entry(LINE_STATEMENT);
                if ((signed char)g_has_label == 1) {
                    DEFINE_LABEL(0, 0);
                }
                if (SECTION_KIND == SECTION_STACK) {
                    report_error(ASMSH_ILLEGAL_INSTRUCTION_IN_STACK_SECTION,
                                 NULL);
                    g_statement_kind = STATEMENT_NONE;
                } else {
                    if (SECTION_KIND == SECTION_DUMMY) {
                        report_error(ASMSH_ILLEGAL_INSTRUCTION_IN_DUMMY_SECTION,
                                     NULL);
                    }
                    track_loop_statement(&LOCATION, TRACK_INSTRUCTION, 0);
                    parse_operands();
                    check_instruction_alignment();
                    queue_operand_records();
                }
            }
            if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE) {
                if (g_operation) {
                    code = DIRECTIVE_CODE;
                    if (code >= DIRECTIVE_MACRO &&
                        (signed char)g_has_label == 1 &&
                        code != DIRECTIVE_ASSIGNA &&
                        code != DIRECTIVE_ASSIGNC) {
                        report_preprocessor_error(
                            PP_ILLEGAL_SYMBOL_DEFINITION_850);
                    }
                    instruction = g_operation;
                    if (instruction->directive.stores_data == 1) {
                        if (SECTION_KIND == SECTION_STACK) {
                            if ((signed char)g_has_label == 1) {
                                DEFINE_LABEL(0, DIRECTIVE_CODE);
                            }
                            report_error(
                                ASMSH_ILLEGAL_INSTRUCTION_IN_STACK_SECTION,
                                NULL);
                            g_statement_kind = STATEMENT_NONE;
                            goto finish;
                        } else if (SECTION_KIND == SECTION_DUMMY) {
                            report_error(
                                ASMSH_ILLEGAL_INSTRUCTION_IN_DUMMY_SECTION,
                                NULL);
                        }
                    }
                    advance_directive_pool();
                    run_directive_first_pass();
                } else {
                    g_statement_kind = STATEMENT_NONE;
                }
            }
            if ((signed char)g_statement_kind == STATEMENT_DSP) {
                BEGIN_DSP(0);
                if (SECTION_KIND == SECTION_STACK) {
                    report_error(ASMSH_ILLEGAL_INSTRUCTION_IN_STACK_SECTION,
                                 NULL);
                    g_statement_kind = STATEMENT_NONE;
                } else {
                    if (SECTION_KIND == SECTION_DUMMY) {
                        report_error(ASMSH_ILLEGAL_INSTRUCTION_IN_DUMMY_SECTION,
                                     NULL);
                    }
                    g_row_flags = ROW_DATA;
                    track_loop_statement(&LOCATION, TRACK_INSTRUCTION, 0);
                    if (!(dsp_status = assemble_dsp())) {
                        check_instruction_alignment();
                    }
                }
            }
            if ((signed char)g_statement_kind == STATEMENT_REPEAT) {
                BEGIN_DSP(STATEMENT_REPEAT);
                if (SECTION_KIND == SECTION_STACK) {
                    report_error(ASMSH_ILLEGAL_INSTRUCTION_IN_STACK_SECTION,
                                 NULL);
                    g_statement_kind = STATEMENT_NONE;
                } else {
                    if (SECTION_KIND == SECTION_DUMMY) {
                        report_error(ASMSH_ILLEGAL_INSTRUCTION_IN_DUMMY_SECTION,
                                     NULL);
                    }
                    g_row_flags = 0;
                    // Nothing tests the result. R10's original stores it.
                    dsp_status = assemble_repeat();
                }
            }
        } else {
            g_statement_kind = STATEMENT_NONE;
        }
    finish:
        if ((signed char)g_pass_flags & PASS_ENDED) {
            if (!(signed char)g_eof_listing ||
                (signed char)g_eof_listing == 2) {
                prepare_listing();
                g_eof_listing = 1;
            }
            finish_sources();
            if ((signed char)g_file_flags & FILE_PRIMARY) {
                pop_source();
            }
            finish_source_line();
        }
        queue_listing_record();
        advance_location();
        close_statement_line();
        if ((signed char)g_include_pending == 1) {
            close_mapped_lines(0);
            g_include_pending = 0;
        }
    }
    track_source_line(2);
}

void SHC_CDECL check_instruction_alignment(void)
{
    // In R10's original, each return before an else is followed by a jump
    // past the else. VC4.0 at /Od builds that jump only for an else.
    if (SECTION_KIND == SECTION_STACK || SECTION_KIND == SECTION_DUMMY) {
        return;
    } else if (!(g_section->flags & SECTION_LOCATED) &&
               g_section->alignment.low < 2) {
        return;
    } else {
        if ((g_location.low & 1) && !(signed char)g_section->misaligned) {
            g_section->misaligned = 1;
            report_error(ASMSH_ILLEGAL_ADDRESS, NULL);
        }
    }
}

// A label or an EQU, which can be exported.
#define EXPORTABLE(flags)                                                      \
    (((flags) & SYMBOL_LABEL_MASK) == SYMBOL_DEFINED || ((flags) & SYMBOL_EQU))

#if SHC_VC4 && SHC_RELEASE == 5010
// R10's original tests each symbol's flags where they lie. Its frame has a
// word for attributes, the copy of them that R26's tests, but nothing uses
// it.
#define FLAGS(symbol) ((symbol)->flags)
#define COPY_FLAGS(symbol) ((void)0)
#else
#define FLAGS(symbol) attributes
#define COPY_FLAGS(symbol) (attributes = (symbol)->flags)
#endif

void SHC_CDECL begin_second_pass(void)
{
    asmsh_symbol *sym;
    int close_result;
    int slot;
    asmsh_section *section;
    int attributes;

    if (g_include_level > 0) {
        close_result = fclose(g_input_streams[g_include_level - 1]);
        if (close_result) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        pop_source();
    }
    g_include_level = 0;
    if ((signed char)g_file_flags & FILE_PRIMARY) {
        close_result = fclose(g_primary_stream);
        if (close_result) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        pop_source();
        g_primary_stream = NULL;
        g_file_flags = (signed char)g_file_flags & ~FILE_PRIMARY;
    }
    if ((signed char)g_file_flags & FILE_PACKETS) {
        g_packet_stream = NULL;
        g_file_flags = (signed char)g_file_flags & ~FILE_PACKETS;
    }
    // A global symbol that is defined becomes an export, and one that
    // isn't an import. The imports that an operand named are numbered from
    // 0 in bucket order. An .ASSIGN name loses its value and section,
    // which the second pass gives it again.
    g_export_count = 0;
    g_import_count = 0;
    for (slot = 0; slot < SYMBOL_BUCKETS; slot++) {
        sym = g_symbol_buckets[slot];
        while (sym) {
            COPY_FLAGS(sym);
            if ((FLAGS(sym) & SYMBOL_EXPORT) && EXPORTABLE(FLAGS(sym))) {
                section = sym->section;
                if (!section) {
                    g_export_count++;
                } else if ((section->flags & SECTION_TYPE) != SECTION_DUMMY) {
                    g_export_count++;
                }
            } else if ((FLAGS(sym) & (SYMBOL_DEFINED | SYMBOL_IMPORT)) ==
                       SYMBOL_IMPORT) {
                if ((signed char)sym->used == 1) {
                    sym->section_id = (unsigned short)g_import_count;
                    g_import_count++;
                }
            } else if (FLAGS(sym) & SYMBOL_GLOBAL) {
                if (EXPORTABLE(FLAGS(sym))) {
                    section = sym->section;
                    if (!section) {
                        CLEAR_FLAG(sym, SYMBOL_GLOBAL);
                        sym->flags |= SYMBOL_EXPORT;
                        g_export_count++;
                    } else if ((section->flags & SECTION_TYPE) !=
                               SECTION_DUMMY) {
                        CLEAR_FLAG(sym, SYMBOL_GLOBAL);
                        sym->flags |= SYMBOL_EXPORT;
                        g_export_count++;
                    }
                } else if (!(FLAGS(sym) & SYMBOL_DEFINED)) {
                    CLEAR_FLAG(sym, SYMBOL_GLOBAL);
                    sym->flags |= SYMBOL_IMPORT;
                    if ((signed char)sym->used == 1) {
                        sym->section_id = (unsigned short)g_import_count;
                        g_import_count++;
                    }
                }
            }
            if (sym->flags & SYMBOL_ASSIGN) {
                sym->value.high = 0;
                sym->value.low = 0;
                sym->section_id = 0;
                sym->section = NULL;
            }
            sym = sym->next;
        }
    }
    if (g_import_count > 65535) {
        report_error(ASMSH_IMPORT_SYMBOL_OVERFLOW, NULL);
    }
    if (g_export_count > 65535) {
        report_error(ASMSH_EXPORT_SYMBOL_OVERFLOW, NULL);
    }
    begin_object();
    g_pass = 2;
    g_pass_flags = 0;
    g_source_line = 0;
    g_title_length = 0;
    g_list_settings[0] = 0;
    g_list_settings[1] = 0;
    g_list_settings[2] = 0;
    g_list_settings[3] = 0;
    g_list_settings[4] = 0;
    g_list_settings[5] = 0;
    g_list_settings[6] = 0;
    g_page_length = g_page_lines;
    g_page_width = g_page_columns;
    g_error_count = 0;
    g_warning_count = 0;
    g_page_break_pending = 0;
    // Each section keeps the end the first pass reached, and starts the
    // second from its base.
    section = g_sections;
    while (section) {
        section->first_pass_end.high = section->end.high;
        section->first_pass_end.low = section->end.low;
        section->end.high = section->base.high;
        section->end.low = section->base.low;
        section = section->next;
    }
    activate_section(g_sections);
    g_primary_input = g_output_stem;
    g_source_pending = 0;
    g_include_next = g_include_first;
    g_source_top = NULL;
    step_source_node(1);
    g_define_next = g_define_first;
    g_define_reached = 0;
}

void SHC_CDECL run_second_pass(void)
{
    int kind;
    int pending = 0;

    while (!((signed char)g_pass_flags & PASS_ENDED)) {
        g_statement_size.high = 0;
        g_statement_size.low = 0;
        g_has_marks = 0;
        g_line_mark_count = 0;
        g_read_mark_count = 0;
        g_render_address_set = 0;
    again:
        if (!pending) {
            kind = next_packet_tag();
        }
        // Nothing reaches the break after each goto, but R10's original
        // holds a jump for it.
        switch (kind) {
        case TAG_OPERANDS:
            read_operand_records();
            encode_operands();
            pending = 0;
            goto again;
            break;
        case TAG_DIRECTIVE:
            load_directive_packet();
            run_directive_second_pass();
            pending = 0;
            goto again;
            break;
        case TAG_LISTING:
            read_listing_record();
            for (;;) {
                kind = next_packet_tag();
                if (kind == TAG_MARKS) {
                    read_line_marks();
                } else {
                    break;
                }
            }
            // Unless the statement's packets set it, the address listed
            // is the location before the statement.
#if SHC_VC4 && SHC_RELEASE != 5010
            // R26's original copies the location through EAX and ECX, and
            // sets the flag last. VC4.0 at /O2 copies through ECX and EDX
            // unless the flag is volatile and is set last.
            if (!*(volatile unsigned char *)&g_render_address_set) {
                g_render_address.high = g_location.high;
                g_render_address.low = g_location.low;
                *(volatile unsigned char *)&g_render_address_set = 1;
            }
#else
            if (!(signed char)g_render_address_set) {
                g_render_address_set = 1;
                g_render_address.high = g_location.high;
                g_render_address.low = g_location.low;
            }
#endif
            advance_location();
            list_statement();
            pending = 1;
            advance_mapping();
            mark_define_reached();
            break;
        case TAG_POOL:
            emit_pool();
            pending = 0;
            break;
        case TAG_DSP:
            load_dsp_packet();
            emit_dsp_code();
            pending = 0;
            goto again;
            break;
        case TAG_REPEAT:
            load_repeat_packet();
            emit_repeat();
            pending = 0;
            break;
        }
    }
}
