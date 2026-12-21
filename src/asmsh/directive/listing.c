// The listing's directives in the first pass, .FORM, .HEADING and .SPACE,
// and .PRINT. The rest, which lie between these in the originals, are
// directive/page.c: R10 numbers their literal as another unit's.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"

void SHC_CDECL queue_page_form(void)
{
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
next_option:
    // R10's original only jumps back here. VC4.0 at /Od gives a loop two
    // jumps more.
    read_operand_field(1);
    if (!FIELD_STATUS) {
        if (!compare_name("LIN", FIELD_TEXT, 3, 1)) {
            queue_page_dimension(DIMENSION_LINES, FIELD_TEXT + 3,
                                 g_field_length - 3);
            // R10's original jumps twice here. VC4.0 at /Od builds the
            // second jump only from this goto.
            goto separator;
        } else if (!compare_name("COL", FIELD_TEXT, 3, 1)) {
            queue_page_dimension(DIMENSION_COLUMNS, FIELD_TEXT + 3,
                                 g_field_length - 3);
        } else {
            report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
        }
    separator:
        if (g_field_separator == ',') {
            goto next_option;
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, FIELD_TEXT);
    }
    g_row_flags = 0;
}

// A page's bounds.
#define PAGE_LINES_LEAST 20
#define PAGE_COLUMNS_LEAST 79
#define PAGE_MOST 255

void SHC_CDECL queue_page_dimension(int kind, char *text, int length)
{
    asmsh_expression *operand;
    asmsh_value dimension;
    int status;
    char set_by_option;

    // status holds the value's length, then two statuses. R10 gives the
    // three one word of its frame only while one local holds them.
    status = assignment_length(text, length);
    if (status) {
        text += length - status;
        length = status;
        status = (short)parse_expression(PARSE_EXPRESSION, text, length,
                                         &operand, 4);
        if (!status) {
            if (operand->kind == EXPR_VALUE) {
                if (!(operand->flags & VALUE_NOT_PLAIN)) {
                    status = narrow_signed(&operand->value, &dimension, 2);
                    if (status) {
                        dimension.low = PAGE_MOST;
                    }
                    if (kind == DIMENSION_LINES) {
                        if ((int)dimension.low < PAGE_LINES_LEAST) {
                            dimension.low = PAGE_LINES_LEAST;
                        }
                        if ((int)dimension.low > PAGE_MOST) {
                            dimension.low = PAGE_MOST;
                        }
                        set_by_option = g_page_lines_set;
                    } else {
                        if ((int)dimension.low < PAGE_COLUMNS_LEAST) {
                            dimension.low = PAGE_COLUMNS_LEAST;
                        }
                        if ((int)dimension.low > PAGE_MOST) {
                            dimension.low = PAGE_MOST;
                        }
                        set_by_option = g_page_columns_set;
                    }
                    if (!set_by_option) {
                        PACKET[0] = DIRECTIVE_FORM;
                        PACKET[1] = (unsigned char)kind;
                        PACKET[2] = (unsigned char)(dimension.low >> 8);
                        PACKET[3] = (unsigned char)dimension.low;
                        queue_packet(TAG_DIRECTIVE, 4);
                    }
                } else {
                    report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,
                                 g_field_text);
                }
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
            }
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
}

void SHC_CDECL queue_page_title(void)
{
    char *tail;
    unsigned char heading[HEADING_BYTES];
    int len, status, size;

    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(0);
    if (!g_field_status && g_field_length) {
        if (*g_field_text == '"') {
            tail = g_field_length + g_field_text;
            g_field_text++;
            len = 0;
            // R10's original jumps between these blocks. With a loop in
            // place of the jumps, R10's code is 10 bytes shorter.
        next_byte:
            if (*g_field_text == '"') {
                g_field_text++;
                if (*g_field_text != '"') {
                    if (g_field_text == tail) {
                        if (!len) {
                            len = 1;
                            heading[0] = ' ';
                        }
                        status = check_field_end();
                        (void)status;
                    } else {
                        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE,
                                     g_field_text);
                        if (!len) {
                            len = 1;
                            heading[0] = ' ';
                        }
                    }
                    goto queue;
                }
                goto copy;
            } else if (!*g_field_text) {
                report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
                if (!len) {
                    len = 1;
                    heading[0] = ' ';
                }
                goto queue;
            } else {
            copy:
                if (len < HEADING_BYTES) {
                    heading[len++] = *g_field_text;
                }
                g_field_text++;
                goto next_byte;
            }
        queue:
            if (len) {
                PACKET[0] = DIRECTIVE_HEADING;
                PACKET[1] = (unsigned char)len;
                copy_bytes(heading, PACKET + 2, len);
                size = len + 2;
                queue_packet(TAG_DIRECTIVE, size);
            }
        } else {
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    g_row_flags = 0;
}

#define SPACE_MOST 50

void SHC_CDECL queue_page_space(void)
{
    asmsh_value space_lines;
    int status;
    asmsh_expression *operand;

    g_row_flags = ROW_HIDDEN;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(1);
    if (!g_field_status && g_field_length) {
        status = (short)parse_expression(PARSE_EXPRESSION, g_field_text,
                                         g_field_length, &operand, 4);
        if (!status) {
            if (operand->kind == EXPR_VALUE) {
                if (!(operand->flags & VALUE_NOT_PLAIN)) {
                    status = narrow_signed(&operand->value, &space_lines, 4);
                    if (status || (int)space_lines.low > SPACE_MOST) {
                        space_lines.low = SPACE_MOST;
                    }
                    if ((int)space_lines.low < 1) {
                        space_lines.low = 1;
                    }
                    PACKET[0] = DIRECTIVE_SPACE;
                    PACKET[1] = (unsigned char)(space_lines.low >> 8);
                    PACKET[2] = (unsigned char)space_lines.low;
                    queue_packet(TAG_DIRECTIVE, 3);
                    status = check_field_end();
                } else {
                    report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,
                                 g_field_text);
                    g_row_flags = 0;
                }
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                g_row_flags = 0;
            }
        } else {
            g_row_flags = 0;
        }
    } else {
        PACKET[0] = DIRECTIVE_SPACE;
        PACKET[1] = 0;
        PACKET[2] = 1;
        queue_packet(TAG_DIRECTIVE, 3);
        if (!g_field_status) {
            status = check_field_end();
        }
    }
}

void SHC_CDECL set_print_options(void)
{
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
next_option:
    // R10's original only jumps back here. VC4.0 at /Od gives a loop two
    // jumps more.
    read_operand_field(1);
    if (FIELD_STATUS == READ_END) {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, FIELD_TEXT);
    } else {
        switch (g_field_length) {
        case 3:
            if (!compare_name("SRC", FIELD_TEXT, 3, 1)) {
                set_exclusive_option((char *)&g_default_modes.source,
                                     SWITCH_ON);
            } else if (!compare_name("SCT", FIELD_TEXT, 3, 1)) {
                set_exclusive_option((char *)&g_default_modes.section,
                                     SWITCH_ON);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 4:
            if (!compare_name("CREF", FIELD_TEXT, 4, 1)) {
                set_exclusive_option((char *)&g_default_modes.cross_reference,
                                     SWITCH_ON);
            } else if (!compare_name("LIST", FIELD_TEXT, 4, 1)) {
                set_exclusive_option((char *)&g_default_modes.listing,
                                     SWITCH_ON);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 5:
            if (!compare_name("NOSRC", FIELD_TEXT, 5, 1)) {
                set_exclusive_option((char *)&g_default_modes.source,
                                     SWITCH_OFF);
            } else if (!compare_name("NOSCT", FIELD_TEXT, 5, 1)) {
                set_exclusive_option((char *)&g_default_modes.section,
                                     SWITCH_OFF);
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_505, FIELD_TEXT);
            }
            break;
        case 6:
            if (!compare_name("NOCREF", FIELD_TEXT, 6, 1)) {
                set_exclusive_option((char *)&g_default_modes.cross_reference,
                                     SWITCH_OFF);
            } else if (!compare_name("NOLIST", FIELD_TEXT, 6, 1)) {
                set_exclusive_option((char *)&g_default_modes.listing,
                                     SWITCH_OFF);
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
    }
    g_row_flags = 0;
}
