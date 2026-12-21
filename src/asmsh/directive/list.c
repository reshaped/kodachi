// .LIST in both passes, .PROGRAM and .RADIX.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"

void SHC_CDECL queue_list_options(void)
{
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
next_option:
    // R10's original only jumps back here. VC4.0 at /Od gives a loop two
    // jumps more.
    read_operand_field(1);
    if (!FIELD_STATUS) {
        switch (g_field_length) {
        case 2:
            if (!compare_name("ON", FIELD_TEXT, 2, 1)) {
                queue_list_option(LIST_ON);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 3:
            if (!compare_name("OFF", FIELD_TEXT, 3, 1)) {
                queue_list_option(LIST_OFF);
                break;
            }
            if (!compare_name("DEF", FIELD_TEXT, 3, 1)) {
                queue_list_option(LIST_DEF);
                break;
            }
            if (!compare_name("EXP", FIELD_TEXT, 3, 1)) {
                queue_list_option(LIST_EXP);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 4:
            if (!compare_name("CODE", FIELD_TEXT, 4, 1)) {
                queue_list_option(LIST_CODE);
                break;
            }
            if (!compare_name("COND", FIELD_TEXT, 4, 1)) {
                queue_list_option(LIST_COND);
                break;
            }
            if (!compare_name("CALL", FIELD_TEXT, 4, 1)) {
                queue_list_option(LIST_CALL);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 5:
            if (!compare_name("NODEF", FIELD_TEXT, 5, 1)) {
                queue_list_option(LIST_NODEF);
                break;
            }
            if (!compare_name("NOEXP", FIELD_TEXT, 5, 1)) {
                queue_list_option(LIST_NOEXP);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 6:
            if (!compare_name("NOCODE", FIELD_TEXT, 6, 1)) {
                queue_list_option(LIST_NOCODE);
                break;
            }
            if (!compare_name("NOCOND", FIELD_TEXT, 6, 1)) {
                queue_list_option(LIST_NOCOND);
                break;
            }
            if (!compare_name("NOCALL", FIELD_TEXT, 6, 1)) {
                queue_list_option(LIST_NOCALL);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        default:
            report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
        }
        if (g_field_separator == ',') {
            goto next_option;
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, FIELD_TEXT);
    }
    g_row_flags = ROW_HIDDEN;
}

void SHC_CDECL queue_list_option(char code)
{
    PACKET[0] = DIRECTIVE_LIST;
    PACKET[1] = code;
    queue_packet(TAG_DIRECTIVE, 2);
}

void SHC_CDECL read_list_option(void)
{
    switch ((signed char)PACKET[1]) {
    case LIST_ON:
        g_list_settings[LIST_OPTION_LISTING] = SWITCH_ON;
        break;
    case LIST_OFF:
        g_list_settings[LIST_OPTION_LISTING] = SWITCH_OFF;
        break;
    case LIST_CODE:
        g_list_settings[LIST_OPTION_CODE] = SWITCH_ON;
        break;
    case LIST_NOCODE:
        g_list_settings[LIST_OPTION_CODE] = SWITCH_OFF;
        break;
    case LIST_COND:
        g_list_settings[LIST_OPTION_COND] = SWITCH_ON;
        break;
    case LIST_NOCOND:
        g_list_settings[LIST_OPTION_COND] = SWITCH_OFF;
        break;
    case LIST_DEF:
        g_list_settings[LIST_OPTION_DEF] = SWITCH_ON;
        break;
    case LIST_NODEF:
        g_list_settings[LIST_OPTION_DEF] = SWITCH_OFF;
        break;
    case LIST_CALL:
        g_list_settings[LIST_OPTION_CALL] = SWITCH_ON;
        break;
    case LIST_NOCALL:
        g_list_settings[LIST_OPTION_CALL] = SWITCH_OFF;
        break;
    case LIST_EXP:
        g_list_settings[LIST_OPTION_EXP] = SWITCH_ON;
        break;
    case LIST_NOEXP:
        g_list_settings[LIST_OPTION_EXP] = SWITCH_OFF;
    }
}

#if defined(_MSC_VER)
// The originals reach the name through its block.
#define PROGRAM_NAME g_program_context.program_name
#else
#define PROGRAM_NAME g_program_name
#endif

void SHC_CDECL set_program_name(void)
{
    char found;
    int extra;

    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(0);
    if (!g_field_status) {
        found = read_symbol_name(g_field_text, g_field_length, &g_label);
        // R10's original jumps from each refusal to done. Written with an
        // else in place of the gotos, its code is 10 bytes shorter.
        if (found & NAME_BAD) {
            report_error(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202,
                         g_field_text);
            goto done;
        } else if (found & NAME_LOCAL) {
            report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
            goto done;
        } else if (found & NAME_TRUNCATED) {
            report_error(ASMSH_INTERNAL_ERROR_812, FIELD_TEXT);
        }
        if (g_program_set) {
            report_error(ASMSH_MULTIPLE_MODULE_NAMES, FIELD_TEXT);
        } else {
            g_program_set = 1;
            g_program_length = g_label.length;
            copy_bytes((unsigned char *)g_label.spelling, PROGRAM_NAME,
                       g_label.length);
        }
        extra = check_field_end();
        (void)extra;
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
done:
    g_row_flags = 0;
}

void SHC_CDECL set_default_radix(void)
{
    int status;

    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(0);
    if (!g_field_status) {
        if (g_field_length == 1) {
            switch (*g_field_text) {
            case 'B':
            case 'b':
                g_default_radix = RADIX_BINARY;
                status = check_field_end();
                (void)status;
                break;
            case 'Q':
            case 'q':
                g_default_radix = RADIX_OCTAL;
                status = check_field_end();
                (void)status;
                break;
            case 'D':
            case 'd':
                g_default_radix = RADIX_DECIMAL;
                status = check_field_end();
                (void)status;
                break;
            case 'H':
            case 'h':
                g_default_radix = RADIX_HEX;
                status = check_field_end();
                (void)status;
                break;
            default:
                report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
            }
        } else {
            report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    g_row_flags = 0;
}
