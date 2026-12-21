// The directives of the assembly's settings: .CPU, .POOL and .NOPOOL with
// the section's pool at the other directives, and .ENDIAN in both
// passes.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"
#include "asmsh_tables.h"

// The bytes from a delayed branch to the end of its delay slot.
#define PAST_DELAY_SLOT_BYTES 4

// Set the CPU to cpu unless -CPU chose one, and check the field's end.
#define CHOOSE_CPU(cpu)                                                        \
    if (!(signed char)g_cpu_option) {                                          \
        g_cpu = (cpu);                                                         \
    }                                                                          \
    check_field_end()

void SHC_CDECL set_cpu_directive(void)
{
    // R10's original stores 1 and 0 to two words of its frame that nothing
    // reads.
    int initial_one, initial_zero;

    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    if (!(signed char)g_cpu_settled) {
        g_cpu_settled = 1;
    } else {
        report_error(ASMSH_ILLEGAL_CPU_POSITION, NULL);
        return;
    }
    read_operand_field(0);
    if (!g_field_status) {
        initial_one = 1;
        initial_zero = 0;
        (void)initial_one;
        (void)initial_zero;
        if (FIELD_LENGTH == 3) {
            if (!compare_name("SH1", g_field_text, 3, 1)) {
                CHOOSE_CPU(CPU_SH1);
            } else if (!compare_name("SH2", g_field_text, 3, 1)) {
                CHOOSE_CPU(CPU_SH2);
            } else if (!compare_name("SH3", g_field_text, 3, 1)) {
                CHOOSE_CPU(CPU_SH3);
            } else if (!compare_name("SH4", g_field_text, 3, 1)) {
                CHOOSE_CPU(CPU_SH4);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, NULL);
            }
        } else if (FIELD_LENGTH == 4) {
            if (!compare_name("7000", g_field_text, 4, 1)) {
                CHOOSE_CPU(CPU_SH1);
            } else if (!compare_name("7600", g_field_text, 4, 1)) {
                CHOOSE_CPU(CPU_SH2);
            } else if (!compare_name("SH3E", g_field_text, 4, 1)) {
                CHOOSE_CPU(CPU_SH3E);
            } else if (!compare_name("SH2E", g_field_text, 4, 1)) {
                CHOOSE_CPU(CPU_SH2E);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, NULL);
            }
        } else if (FIELD_LENGTH == 5) {
            if (!compare_name("SHDSP", g_field_text, 5, 1)) {
                CHOOSE_CPU(CPU_SHDSP);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, NULL);
            }
        } else if (FIELD_LENGTH == 6) {
            if (!compare_name("SH3DSP", g_field_text, 6, 1)) {
                CHOOSE_CPU(CPU_SH3DSP);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, NULL);
            }
        } else {
            report_error(ASMSH_ILLEGAL_OPERAND_505, NULL);
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, NULL);
    }
}

// Write the section's pool here, after the line's listing record, which
// the line's end then passes over. branch says whether a BRA goes over
// it.
#define WRITE_POOL_HERE(branch_over)                                           \
    {                                                                          \
        queue_listing_record();                                                \
        g_listing_hold = 1;                                                    \
        CURRENT_POOL.branch = (branch_over);                                   \
        write_literal_pool(g_section->pool, NULL, 0);                          \
    }

void SHC_CDECL place_pool(void)
{
    asmsh_symbol *label;
    short found;

    g_row_flags = 0;
    if (g_has_label) {
        ensure_current_section();
        found = lookup_symbol(LOOKUP_DEFINE, &g_label, &label);
        if (found & FOUND_REGISTER) {
            report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line,
                      0);
        } else if (found & FOUND_REDEFINED) {
            report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        } else {
            g_row_flags = ROW_LABEL;
            check_repeat_bound(label, STATEMENT_DIRECTIVE,
                               g_operation->directive.code);
        }
    }
    check_field_end();
    if (g_section->pool) {
        switch (CURRENT_POOL.state) {
        case POOL_EMPTY:
            if (g_section->loop && g_section->loop->state >= LOOP_AT_START) {
                report_error(ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP, NULL);
            }
            break;
        case POOL_WAITING:
            if (g_location.low & 1) {
                report_error(ASMSH_ILLEGAL_POOL_POSITION, NULL);
                return;
            }
            if (IN_DELAY_SLOT) {
                report_error(ASMSH_ILLEGAL_POOL_POSITION, NULL);
                return;
            }
            // The last test always holds where the one before has failed.
            // The originals make it all the same.
            if (!g_section->loop) {
                if (g_literal_options_mask & LITERAL_AT_POOL) {
                    WRITE_POOL_HERE(1)
                }
            } else if (g_section->loop->state < LOOP_AT_START) {
                if (g_literal_options_mask & LITERAL_AT_POOL) {
                    WRITE_POOL_HERE(1)
                }
            } else if (g_section->loop->state >= LOOP_AT_START) {
                report_error(ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP, NULL);
            }
            break;
        case POOL_BRANCHED:
            report_error(ASMSH_ILLEGAL_POOL_POSITION, NULL);
            break;
        case POOL_DUE:
            if (g_location.low & 1) {
                report_error(ASMSH_ILLEGAL_POOL_POSITION, NULL);
                CURRENT_POOL.state = POOL_WAITING;
                return;
            }
            if (!g_section->loop) {
                if (g_literal_options_mask & LITERAL_AT_POOL) {
                    WRITE_POOL_HERE(0)
                } else {
                    CURRENT_POOL.state = POOL_WAITING;
                }
            } else if (g_section->loop->state < LOOP_AT_START) {
                if (g_literal_options_mask & LITERAL_AT_POOL) {
                    WRITE_POOL_HERE(0)
                } else {
                    CURRENT_POOL.state = POOL_WAITING;
                }
            } else {
                CURRENT_POOL.state = POOL_WAITING;
                report_error(ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP, NULL);
            }
            break;
        }
    } else if (g_section->loop && g_section->loop->state >= LOOP_AT_START) {
        report_error(ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP, NULL);
    }
}

void SHC_CDECL suppress_pool(void)
{
    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    check_field_end();
    // R10's original reads g_section->branch signed in both tests below.
    // VC4.0 at /Od does that only from the casts.
    if (g_section->pool) {
        switch (CURRENT_POOL.state) {
        case POOL_EMPTY:
            if (!(short)g_section->branch) {
                report_error(ASMSH_ILLEGAL_NOPOOL_POSITION, NULL);
            } else if (g_section->branch_address + PAST_DELAY_SLOT_BYTES !=
                       g_location.low) {
                report_error(ASMSH_ILLEGAL_NOPOOL_POSITION, NULL);
            }
            break;
        case POOL_WAITING:
            report_error(ASMSH_ILLEGAL_NOPOOL_POSITION, NULL);
            break;
        case POOL_BRANCHED:
            report_error(ASMSH_ILLEGAL_NOPOOL_POSITION, NULL);
            break;
        case POOL_DUE:
            CURRENT_POOL.state = POOL_WAITING;
            break;
        }
    } else {
        if (!(short)g_section->branch) {
            report_error(ASMSH_ILLEGAL_NOPOOL_POSITION, NULL);
        } else if (g_section->branch_address + PAST_DELAY_SLOT_BYTES !=
                   g_location.low) {
            report_error(ASMSH_ILLEGAL_NOPOOL_POSITION, NULL);
        }
    }
}

void SHC_CDECL flush_pool_at_data(void)
{
    if (g_section->pool) {
        switch (CURRENT_POOL.state) {
        case POOL_BRANCHED:
            CURRENT_POOL.state = POOL_WAITING;
            break;
        case POOL_DUE:
            WRITE_DUE_POOL();
            break;
        }
    }
}

void SHC_CDECL release_literal_pool(void)
{
    if (g_section->pool) {
        switch (CURRENT_POOL.state) {
        case POOL_EMPTY:
            g_pool_slots[0].totals.pools--;
            free(CURRENT_POOL.literals);
            CURRENT_POOL.literals = NULL;
            CURRENT_POOL.section = NULL;
            g_section->pool = 0;
            break;
        case POOL_DUE:
            WRITE_DUE_POOL();
            break;
        }
    }
}

void SHC_CDECL queue_endian(void)
{
    int found;

    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(0);
    found = 0;
    if (!g_field_status) {
        if (FIELD_LENGTH == 3 &&
            !compare_name(g_big_order, g_field_text, 3, 1)) {
            found = 1;
            PACKET[0] = DIRECTIVE_ENDIAN;
            PACKET[1] = ENDIAN_BIG;
            queue_packet(TAG_DIRECTIVE, 2);
            check_field_end();
            if (!(char)g_endian_set) {
                g_endian_set = 1;
            }
        }
        if (FIELD_LENGTH == 6 &&
            !compare_name(g_little_order, g_field_text, 6, 1)) {
            found = 1;
            PACKET[0] = DIRECTIVE_ENDIAN;
            PACKET[1] = ENDIAN_LITTLE;
            queue_packet(TAG_DIRECTIVE, 2);
            check_field_end();
            if (!(char)g_endian_set) {
                g_endian_set = 1;
                g_default_order = ENDIAN_LITTLE;
            }
        }
        if (!found) {
            report_error(ASMSH_ILLEGAL_OPERAND_505, NULL);
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, NULL);
    }
}

void SHC_CDECL read_endian(void)
{
    g_data_order = PACKET[1];
}
