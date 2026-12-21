// .OUTPUT and .DEBUG, the object file's choices.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_symbol.h"
#include "asmsh_tables.h"

// Pass over the blanks at the field's start.
#define SKIP_SPACES()                                                          \
    while (*g_field_text) {                                                    \
        if (!CTYPE_IS((int)*g_field_text, CTYPE_SPACE)) {                      \
            break;                                                             \
        }                                                                      \
        g_field_text++;                                                        \
        g_field_length = (short)(g_field_length - 1);                          \
    }

void SHC_CDECL set_output_options(void)
{
    int length;

    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
next_option:
    // R10's original only jumps back here. VC4.0 at /Od gives a loop two
    // jumps more.
    read_operand_field(1);
    if (!g_field_status) {
        if (!compare_name("DBG", g_field_text, 3, 1)) {
            g_field_text += 3;
            g_field_length -= 3;
            length = assignment_length(g_field_text, g_field_length);
            // R10's original leaves this arm by two jumps to separator. With
            // else arms in their place, 4 of its bytes differ.
            if (g_field_length == 0) {
                set_exclusive_option((char *)&g_default_modes.debug, DEBUG_ON);
                goto separator;
            }
            SKIP_SPACES();
            if (*g_field_text != '=') {
                report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
                goto separator;
            }
            g_field_text++;
            g_field_length = (short)(g_field_length - 1);
            SKIP_SPACES();
            switch (length) {
            case 0:
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                break;
            case 5:
                if (!compare_name("DWARF", g_field_text, 5, 1)) {
                    set_exclusive_option((char *)&g_default_modes.debug,
                                         DEBUG_DWARF);
                } else {
                    report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                }
                break;
            case 6:
                if (!compare_name("SYSROF", g_field_text, 6, 1)) {
                    set_exclusive_option((char *)&g_default_modes.debug,
                                         DEBUG_SYSROF);
                } else {
                    report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                }
                break;
            default:
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
            }
            g_field_text += length;
            g_field_length = (short)(g_field_length - length);
        } else {
            switch (g_field_length) {
            case 3:
                if (!compare_name("OBJ", g_field_text, 3, 1)) {
                    set_exclusive_option((char *)&g_default_modes.object,
                                         SWITCH_ON);
                    break;
                } else {
                    report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
                }
                break;
            case 5:
                if (!compare_name("NOOBJ", g_field_text, 5, 1)) {
                    set_exclusive_option((char *)&g_default_modes.object,
                                         SWITCH_OFF);
                    break;
                }
                if (!compare_name("NODBG", g_field_text, 5, 1)) {
                    set_exclusive_option((char *)&g_default_modes.debug,
                                         DEBUG_OFF);
                } else {
                    report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
                }
                break;
            default:
                report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
            }
        }
    separator:
        if (g_field_separator == ',') {
            goto next_option;
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    g_row_flags = 0;
}

void SHC_CDECL set_debug_symbols(void)
{
    int status;

    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(0);
    if (!g_field_status) {
        switch (g_field_length) {
        case 2:
            status = compare_name(g_scope_on, g_field_text, 2, 1);
            if (!status) {
                g_debug_symbols = DEBUG_SYMBOLS_ON;
                status = check_field_end();
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
            }
            break;
        case 3:
            status = compare_name(g_scope_off, g_field_text, 3, 1);
            if (!status) {
                g_debug_symbols = DEBUG_SYMBOLS_OFF;
                status = check_field_end();
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
            }
            break;
        default:
            report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    g_row_flags = 0;
}
