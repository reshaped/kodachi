// The browser's cross-reference file.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_request.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

#include "output_time.inc"

shcprep_xref_node *SHC_CDECL alloc_xref_node(void)
{
    shcprep_xref_node *record;

    record = stock_malloc(sizeof(*record));
    if (record == 0) {
        REPORT(SHC_MSG_MEMORY_OVERFLOW);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
    }
    return record;
}

void SHC_CDECL free_xref_list(shcprep_xref_node *head)
{
    shcprep_xref_node *node;
    shcprep_xref_node *next;

    for (node = head; node != 0; node = next) {
        next = node->next;
        stock_free(node->name);
        stock_free(node);
    }
}

void SHC_CDECL init_xref_macro_node(shcprep_xref_node *node,
                                    const shcprep_token *tok)
{
    short length;

    zero_dwords(node, sizeof(*node) / 4);
    node->next = 0;
    if (tok->len <= SHCPREP_MACRO_NAME_LIMIT) {
        length = (short)tok->len;
    } else {
        length = SHCPREP_MACRO_NAME_LIMIT;
    }
    node->name_len = length;
    node->name = alloc_aligned_copy(length, tok->text);
    node->file_no = tok->file_no;
    node->line_no = tok->line_no;
    node->attr = tok->attr;
    node->flags = 0;
    node->extra.definition = 0;
    node->rec_len = (short)(SHCPREP_XREF_FIELD_BYTES + length);
}

void SHC_CDECL init_xref_header(void)
{
    g_xref_hdr.flags = 0;
    if (g_cmn_info->cpp_info->browser != 0) {
        g_xref_hdr.flags = SHCPREP_XREF_BROWSER_FLAGS;
    }
    g_xref_hdr.reserved_01 = 0;
    SET_OUTPUT_TIME(g_xref_hdr);
    g_xref_hdr.reserved_0e = 0;
    g_xref_hdr.reserved_10 = 0;
    g_xref_hdr.record_size = SHCPREP_XREF_HEADER_BYTES;
}

void SHC_CDECL write_xref_header(void)
{
    short reserved;

    init_xref_header();
    buf_write(g_xref_stream, &g_xref_hdr.flags, 1);
    buf_flush(g_xref_stream);
    g_xref_size_pos = (int)stock_ftell(g_xref_stream->fp);
    buf_write(g_xref_stream, &g_xref_hdr.record_size, 4);
    buf_write(g_xref_stream, &g_xref_hdr.reserved_01, 1);
    WRITE_OUTPUT_TIME(g_xref_stream, g_xref_hdr);
    bswap16_to_ptr(&g_xref_hdr.reserved_0e, &reserved);
    buf_write(g_xref_stream, &reserved, 2);
    buf_flush(g_xref_stream);
}

void SHC_CDECL convert_month_name(char *dst, const char *mon)
{
    if (mon[0] == 'J') {
        if (mon[1] == 'u') {
            if (mon[2] == 'n') {
                dst[0] = '0';
                dst[1] = '6';
            } else {
                dst[0] = '0';
                dst[1] = '7';
            }
        } else {
            dst[0] = '0';
            dst[1] = '1';
        }
    } else if (mon[0] == 'M') {
        if (mon[1] == 'a') {
            if (mon[2] == 'r') {
                dst[0] = '0';
                dst[1] = '3';
            } else {
                dst[0] = '0';
                dst[1] = '5';
            }
        }
    } else if (mon[0] == 'A') {
        if (mon[1] == 'p') {
            dst[0] = '0';
            dst[1] = '4';
        } else {
            dst[0] = '0';
            dst[1] = '8';
        }
    } else if (mon[0] == 'F') {
        dst[0] = '0';
        dst[1] = '2';
    } else if (mon[0] == 'S') {
        dst[0] = '0';
        dst[1] = '9';
    } else if (mon[0] == 'O') {
        dst[0] = '1';
        dst[1] = '0';
    } else if (mon[0] == 'N') {
        dst[0] = '1';
        dst[1] = '1';
    } else {
        dst[0] = '1';
        dst[1] = '2';
    }
}

void SHC_CDECL finish_xref(void)
{
    int size;
    short end;

    end = 0;
    if (g_cmn_info->cpp_info->browser != 0) {
        buf_write(g_xref_stream, &end, 2);
        g_xref_body_bytes += 2;
        buf_flush(g_xref_stream);
        g_xref_hdr.record_size += g_xref_body_bytes;
    }
    stock_fseek(g_xref_stream->fp, g_xref_size_pos, SHCPREP_SEEK_SET);
    bswap32_to_ptr(&g_xref_hdr.record_size, &size);
    buf_write(g_xref_stream, &size, 4);
    buf_flush(g_xref_stream);
    stock_fseek(g_xref_stream->fp, 0, SHCPREP_SEEK_END);
}

void SHC_CDECL write_xref_symbol_list(shcprep_xref_node *node)
{
    for (; node != 0; node = node->next) {
        g_xref_body_bytes += write_xref_symbol_node(node);
    }
}

// Each caller supplies one 2-byte scratch word.
#define WRITE_WORD(field, word)                                                \
    do {                                                                       \
        bswap16_to_ptr(&(field), &(word));                                     \
        buf_write(g_xref_stream, &(word), 2);                                  \
    } while (0)

// VC6 builds R04 to R13 only with each size added through the counter's
// address. With a plain +=, VC6 folds the file, line, column and flag sizes
// into one ADD of 7, where the original adds each in turn. VC4.1 builds R26
// to R03 only with the plain +=. Through the address, VC4.1 keeps the count
// in a stack slot, not EDI.
#if SHC_VC6
#define COUNT_BYTES(total, n)                                                  \
    do {                                                                       \
        int *counter = &(total);                                               \
        *counter += (n);                                                       \
    } while (0)
#else
#define COUNT_BYTES(total, n) ((total) += (n))
#endif

int SHC_CDECL write_xref_symbol_node(shcprep_xref_node *node)
{
    int bytes;
    int extra;
    int length;
    short word;
    short file;

    bytes = 0;
    extra = 0;
    WRITE_WORD(node->rec_len, word);
    COUNT_BYTES(bytes, 2);
    WRITE_WORD(node->name_len, word);
    COUNT_BYTES(bytes, 2);
    length = node->name_len;
    buf_write(g_xref_stream, node->name, length);
    COUNT_BYTES(bytes, length);
    file = node->file_no > 0 ? (short)(node->file_no - 1) : 0;
    WRITE_WORD(file, word);
    COUNT_BYTES(bytes, 2);
    WRITE_WORD(node->line_no, word);
    COUNT_BYTES(bytes, 2);
    WRITE_WORD(node->attr, word);
    COUNT_BYTES(bytes, 2);
    buf_write(g_xref_stream, &node->flags, 1);
    COUNT_BYTES(bytes, 1);

    if ((node->flags & SHCPREP_XREF_KIND_MASK) ==
        SHCPREP_XREF_KIND_DEFINITION) {
        if (node->extra.definition != 0) {
            extra = write_xref_macro_info(node->extra.definition);
        }
    } else if ((node->flags & SHCPREP_XREF_KIND_MASK) ==
               SHCPREP_XREF_KIND_PREDEFINED) {
        if (node->extra.value != 0) {
            extra = write_xref_value_info(node->extra.value);
        }
    }
    buf_flush(g_xref_stream);
    return bytes + extra;
}

int SHC_CDECL write_xref_macro_info(shcprep_xref_macro *info)
{
    int parameters;
    short word;

    parameters = 0;
    WRITE_WORD(info->param_cnt, word);
    if (info->param_cnt > 0) {
        parameters = write_xref_param_list(info->params);
    }
    WRITE_WORD(info->start_line, word);
    WRITE_WORD(info->start_col, word);
    WRITE_WORD(info->end_line, word);
    buf_flush(g_xref_stream);
    return SHCPREP_XREF_DEFINITION_BYTES + parameters;
}

int SHC_CDECL write_xref_param_list(shcprep_xref_param *head)
{
    short word;
    int bytes;
    int length;

    bytes = 0;
    for (; head != 0; head = head->next) {
        WRITE_WORD(head->name_len, word);
        COUNT_BYTES(bytes, 2);
        length = head->name_len;
        buf_write(g_xref_stream, head->name, length);
        COUNT_BYTES(bytes, length);
        WRITE_WORD(head->line_no, word);
        COUNT_BYTES(bytes, 2);
        WRITE_WORD(head->col, word);
        COUNT_BYTES(bytes, 2);
    }
    buf_flush(g_xref_stream);
    return bytes;
}

int SHC_CDECL write_xref_value_info(shcprep_xref_value *info)
{
    int bytes;
    short word;

    WRITE_WORD(info->len, word);
    bytes = 2;
    if (info->len > 0) {
        buf_write(g_xref_stream, info->text, info->len);
        bytes += info->len;
    }
    buf_flush(g_xref_stream);
    return bytes;
}

void SHC_CDECL write_xref_include(void)
{
    short word;
    short file;
    short length;
    short line;
    short no_name;

    length = SHCPREP_XREF_INCLUDE_BYTES;
    WRITE_WORD(length, word);
    no_name = 0;
    buf_write(g_xref_stream, &no_name, 2);
    file = (short)(g_cur_file_ctx[-1].file_node->tag - 1);
    WRITE_WORD(file, word);
    line = (short)g_cur_file_ctx[-1].line_no;
    WRITE_WORD(line, word);
    file = (short)(g_cur_file_ctx->file_node->tag - 1);
    WRITE_WORD(file, word);
    buf_flush(g_xref_stream);
    g_xref_body_bytes += length + 2;
}
