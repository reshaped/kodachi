// LDRE and SETRC, the instructions a REPEAT makes after LDRS, and their
// rows.
#include "asmsh/text.h"
#include "asmsh_code_row.h"
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_operand.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_sysrof.h"

// The column of a SETRC's register in the instruction's text.
#define REGISTER_COLUMN 54

void SHC_CDECL emit_ldre(asmsh_repeat_loop *loop)
{
    asmsh_value reach;
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original shifts the displacement signed, with SAR, and R10's
    // unsigned. The masks keep the same bits either way.
    int offset;
#else
    unsigned int offset;
#endif
    int condition, fill, print_listing;
    short encoded, hex_value_digit;
    char digits[2];

    // The originals compare the count unsigned.
    if ((unsigned int)loop->statements <= SHORT_LOOP) {
        condition = value_subtract(&loop->values[0], &LOCATION, &reach);
    } else {
        condition = value_subtract(&loop->values[2], &LOCATION, &reach);
    }
    (void)condition;
    if (reach.high > 0 || (!reach.high && reach.low > DISPLACEMENT_MAX)) {
        report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_462, NULL);
    }
    offset = reach.low;
    g_source_line++;
    BEGIN_CODE();
    encoded = (short)(((offset >> 1) & 0xff) | CODE_TEMPLATE(g_ldre_code));
    STORE_CODE(encoded);
    print_listing = listing_visible();
    if (print_listing) {
        for (fill = 0; g_page_width > fill; fill++) {
            g_listing_buffer_line[fill] = ' ';
        }
        CODE_COLUMNS();
        ROW_TEXT(TEXT_COLUMN, TEXT_LDRE, 14);
        // Both originals test each digit for 10 or more after ruling out
        // smaller digits. Without the tests, R10's code is 26 bytes shorter
        // and R26's 12.
        hex_value_digit = (short)((offset >> 5) & 15);
        if (hex_value_digit <= 9) {
            digits[0] = (char)(hex_value_digit + '0');
        } else if (hex_value_digit >= 10) {
            digits[0] = (char)(hex_value_digit + 'A' - 10);
        }
        hex_value_digit = (short)((offset >> 1) & 15);
        if (hex_value_digit <= 9) {
            digits[1] = (char)(hex_value_digit + '0');
        } else if (hex_value_digit >= 10) {
            digits[1] = (char)(hex_value_digit + 'A' - 10);
        }
        ROW_TEXT(DIGITS_COLUMN, digits, 2);
        ROW_TEXT(SUFFIX_COLUMN, TEXT_PC_SUFFIX, 10);
        PRINT_ROW();
    }
    FINISH_CODE();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}

void SHC_CDECL emit_setrc(asmsh_repeat_loop *loop)
{
    char digits[2], digit;
    short instruction, number, hex_nibble;
    int i, print_listing;

#if !defined(_MSC_VER)
    // emit_repeat passes no other form. The originals leave the code unset
    // for one.
    instruction = 0;
#endif
    g_source_line++;
    BEGIN_CODE();
    if ((signed char)loop->form == REPEAT_IMMEDIATE) {
        instruction =
            (short)(((short)loop->count & 0xff) | CODE_TEMPLATE(g_setrc_imm));
    } else if ((signed char)loop->form == REPEAT_REGISTER) {
        instruction =
            (short)(((((unsigned int)(short)loop->count - 1) << 8) & 0xf00) |
                    CODE_TEMPLATE(g_setrc_reg));
    }
    STORE_CODE(instruction);
    print_listing = listing_visible();
    if (print_listing) {
        for (i = 0; g_page_width > i; i++) {
            g_listing_buffer_line[i] = ' ';
        }
        CODE_COLUMNS();
        if ((signed char)loop->form == REPEAT_IMMEDIATE) {
            ROW_TEXT(TEXT_COLUMN, g_setrc_imm_text, 14);
            // As in emit_ldre, both originals test each digit again for 10 and
            // up. They test the register's number below the same way. Without
            // the three tests, R10's code is 39 bytes shorter and R26's 18.
            // R10's original loads the count signed and shifts it before
            // the mask, and R26's masks first. VC4.0 builds each only from
            // its own spelling.
#if SHC_VC4 && SHC_RELEASE == 5010
            hex_nibble = (short)(((unsigned int)(short)loop->count >> 4) & 15);
#else
            hex_nibble = (short)((loop->count & 0xf0) >> 4);
#endif
            if (hex_nibble <= 9) {
                digits[0] = (char)(hex_nibble + '0');
            } else if (hex_nibble >= 10) {
                digits[0] = (char)(hex_nibble + 'A' - 10);
            }
            hex_nibble = (short)((short)loop->count & 15);
            if (hex_nibble <= 9) {
                digits[1] = (char)(hex_nibble + '0');
            } else if (hex_nibble >= 10) {
                digits[1] = (char)(hex_nibble + 'A' - 10);
            }
            ROW_TEXT(DIGITS_COLUMN, digits, 2);
            ROW_TEXT(SUFFIX_COLUMN, g_setrc_suffix, 6);
        } else if ((signed char)loop->form == REPEAT_REGISTER) {
            ROW_TEXT(TEXT_COLUMN, g_setrc_reg_text, 12);
            number = (short)((short)loop->count - 1);
            if (number <= 9) {
                digit = (char)(number + '0');
                ROW_TEXT(REGISTER_COLUMN, &digit, 1);
                ROW_TEXT(REGISTER_COLUMN + 1, g_setrc_suffix, 6);
            } else if (number >= 10) {
                digits[0] = '1';
                digits[1] = (char)(number + '0' - 10);
                ROW_TEXT(REGISTER_COLUMN, digits, 2);
                ROW_TEXT(REGISTER_COLUMN + 2, g_setrc_suffix, 6);
            }
        }
        PRINT_ROW();
    }
    FINISH_CODE();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}
