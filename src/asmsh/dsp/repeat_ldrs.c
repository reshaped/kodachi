// LDRS, the first instruction a REPEAT makes, and its row.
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

void SHC_CDECL emit_ldrs(asmsh_repeat_loop *loop)
{
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original shifts the displacement signed, with SAR, and R10's
    // unsigned. The masks keep the same bits either way.
    int offset;
#else
    unsigned int offset;
#endif
    int condition, fill, print_listing;
    asmsh_value reach, distance, addend;
    short word, hex_nibble;
    char digits[2];

    if (loop->statements == 1) {
        condition = value_subtract(&loop->values[0], &LOCATION, &distance);
        addend.high = 0;
        addend.low = 4;
        condition = value_add(&distance, &addend, &reach);
    } else if (loop->statements == 2) {
        condition = value_subtract(&loop->values[0], &LOCATION, &distance);
        addend.high = 0;
        addend.low = 2;
        condition = value_add(&distance, &addend, &reach);
    } else if (loop->statements == 3) {
        condition = value_subtract(&loop->values[0], &LOCATION, &distance);
        addend.high = 0;
        addend.low = 0;
        condition = value_add(&distance, &addend, &reach);
    } else {
        condition = value_subtract(&loop->values[1], &LOCATION, &distance);
        addend.high = 0;
        addend.low = 4;
        condition = value_subtract(&distance, &addend, &reach);
    }
    (void)condition;
    if (reach.high > 0 || (!reach.high && reach.low > DISPLACEMENT_MAX)) {
        report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_462, NULL);
    }
    offset = reach.low;
    g_source_line++;
    BEGIN_CODE();
    word = (short)(((offset >> 1) & 0xff) | CODE_TEMPLATE(g_ldrs_code));
    STORE_CODE(word);
    print_listing = listing_visible();
    if (print_listing) {
        for (fill = 0; g_page_width > fill; fill++) {
            g_listing_buffer_line[fill] = ' ';
        }
        CODE_COLUMNS();
        ROW_TEXT(TEXT_COLUMN, TEXT_LDRS, 14);
        // Both originals test each digit again for 10 and up, which can't
        // fail. Without the tests, R10's code is 26 bytes shorter and R26's
        // 12.
        hex_nibble = (short)((offset >> 5) & 15);
        if (hex_nibble <= 9) {
            digits[0] = (char)(hex_nibble + '0');
        } else if (hex_nibble >= 10) {
            digits[0] = (char)(hex_nibble + 'A' - 10);
        }
        hex_nibble = (short)((offset >> 1) & 15);
        if (hex_nibble <= 9) {
            digits[1] = (char)(hex_nibble + '0');
        } else if (hex_nibble >= 10) {
            digits[1] = (char)(hex_nibble + 'A' - 10);
        }
        ROW_TEXT(DIGITS_COLUMN, digits, 2);
        ROW_TEXT(SUFFIX_COLUMN, TEXT_PC_SUFFIX, 10);
        PRINT_ROW();
    }
    FINISH_CODE();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}
