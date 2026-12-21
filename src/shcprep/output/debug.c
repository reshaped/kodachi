// Traces for the debug option.
#include "shcprep/trace.h"
#include "shcprep_crt.h"
#include "shcprep_lexer.h"
#include "shcprep_output.h"

#define TRACE_COLUMNS 16
#define TRACE_GROUP 8
// The trace warns about a pointer from 0 to this address.
#define TRACE_WARNING_LIMIT 0x100

void SHC_CDECL dump_cur_token_debug(void)
{
    stock_printf(TRACE_WD_VARC, g_cur_tok->varc);
    stock_printf(TRACE_WD_ARTC_LINE, g_cur_tok->artc);
    stock_printf(TRACE_WD_CMPC, g_cur_tok->cmpc);
    stock_printf(TRACE_WD_SFTC, g_cur_tok->sftc);
    stock_printf(TRACE_WD_LOGC_INLINE, g_cur_tok->logc);
    stock_printf(TRACE_WD_ASSC, g_cur_tok->assc);
    stock_printf(TRACE_WD_OTHC_LINE, g_cur_tok->othc);
    stock_printf(TRACE_WD_DELC, g_cur_tok->delc);
    stock_printf(TRACE_WD_CONC, g_cur_tok->conc);
    stock_printf(TRACE_WD_CODC_HEX, g_cur_tok->codc);
    if (g_cur_tok->conc == SHCPREP_CONST_FLOAT) {
        stock_printf(TRACE_FLOATING_VALUE);
        if (g_cur_tok->codc == SHCPREP_TYPE_FLOAT) {
            dump_buf_write_debug(g_cur_tok->fp_bytes, 4);
        } else if (g_cur_tok->codc == SHCPREP_TYPE_DOUBLE) {
            dump_buf_write_debug(g_cur_tok->fp_bytes, 8);
        } else if (g_cur_tok->codc == SHCPREP_TYPE_LONG_DOUBLE) {
            dump_buf_write_debug(g_cur_tok->fp_bytes, 12);
        }
    }
    stock_printf(TRACE_WD_INVALF, g_cur_tok->invalf);
    stock_printf(TRACE_FILE_NO, g_cur_tok->file_no);
    stock_printf(TRACE_LINE_NO, g_cur_tok->line_no);
    stock_printf(TRACE_LIST_NO, g_cur_tok->list_no);
}

void SHC_CDECL dump_buf_write_debug(const unsigned char *buf, int count)
{
    unsigned long address;
    int column;
    int len;
    char byte;
    signed char digit;

    // VC6 builds R04 to R13 only with count copied into len. With count
    // itself, VC6 saves EBX after the loop's first test. The original saves
    // EBX on entry.
    len = count;
    stock_printf(TRACE_BUFWRT_LENGTH, (long)len);
    SHCPREP_PUTCHAR('\n');
    address = (unsigned long)buf;
    if ((long)buf <= TRACE_WARNING_LIMIT && (long)buf >= 0) {
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_MARGIN);
        stock_printf(TRACE_ERROR_ADDRESS_VIOLATION);
        stock_printf(TRACE_ADDRESS_MARGIN);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
    }
    while (len != 0) {
        stock_printf("*%8lx* ", address);
        address += TRACE_COLUMNS;
        for (column = 1; len != 0 && column <= TRACE_COLUMNS; ++column) {
            byte = (char)*buf;
            digit = (signed char)((byte >> 4) & 15);
            SHCPREP_PUTCHAR(g_hex_digits[digit]);
            digit = (signed char)(byte & 15);
            SHCPREP_PUTCHAR(g_hex_digits[digit]);
            if (column % TRACE_GROUP == 0) {
                SHCPREP_PUTCHAR(' ');
            }
            --len;
            ++buf;
        }
        SHCPREP_PUTCHAR('\n');
    }
}
