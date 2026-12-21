// The .tkn file, which SHCFRT reads in place of source, and the .id file
// of its identifiers.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_output.h"
#include "shcprep_pragma_output.h"
#include "shcprep_source.h"

// The type byte in a 'c' record has its own encoding.
#define TOKEN_CHAR 0x02
#define TOKEN_LONG_DOUBLE 0x04
#define TOKEN_DOUBLE 0x08
#define TOKEN_FLOAT 0x10
#define TOKEN_INT 0x20
#define TOKEN_LONG 0x40
#define TOKEN_UINT 0xa0
#define TOKEN_ULONG 0xc0

void SHC_CDECL write_id_table(void)
{
    shcprep_id_node *id;
    short count;
    unsigned char length;

    count = 0;
    id = g_id_list_head;
    while (id != 0) {
        id = id->order_next;
        ++count;
    }
    if (count <= 0) {
        return;
    }
    buf_write(g_id_stream, &count, 2);
    id = g_id_list_head;
    while (id != 0) {
        length = (unsigned char)id->name_len;
        buf_write(g_id_stream, &length, 1);
        buf_write(g_id_stream, id->name, id->name_len);
        id = id->order_next;
        buf_flush(g_id_stream);
    }
}

void SHC_CDECL emit_id_ref_token(int id_no, int attr)
{
    char tag;

    tag = 'i';
    buf_write(g_tkn_stream, &tag, 1);
    buf_write(g_tkn_stream, &id_no, 2);
    buf_write(g_tkn_stream, &attr, 2);
    buf_flush(g_tkn_stream);
}

void SHC_CDECL emit_token_record(shcprep_token *tok)
{
    char tag;

    if (tok->varc == SHCPREP_WORD_KEYWORD && tok->symbol != 0) {
        emit_keyword_token(tok);
        return;
    }
    if (tok->op_code != 0) {
        tag = 'o';
        buf_write(g_tkn_stream, &tag, 1);
        buf_write(g_tkn_stream, &tok->op_code, 2);
        buf_write(g_tkn_stream, &tok->attr, 2);
        buf_flush(g_tkn_stream);
        return;
    }
    if (tok->conc != 0) {
        if (tok->conc == SHCPREP_CONST_INT || tok->conc == SHCPREP_CONST_CHAR ||
            tok->conc == SHCPREP_CONST_FLOAT) {
            if (tok->invalf == 1) {
                emit_diag_by_file_id(tok->file_no, tok->line_no,
                                     SHCPREP_MSG_INVALID_CONSTANT, 0);
            }
            emit_const_token(tok);
        } else if (tok->conc == SHCPREP_CONST_STRING) {
            emit_string_token(tok);
        }
    } else if (tok->pcdc == SHCPREP_STRAY ||
               (tok->varc == SHCPREP_WORD_DIGRAPH &&
                tok->kw_index == SHCPREP_DIGRAPH_HASH)) {
        emit_bad_token_diag(tok);
    }
}

void SHC_CDECL emit_const_token(shcprep_token *tok)
{
    short length;
    unsigned char type;
    char tag;

    tag = 'c';
    buf_write(g_tkn_stream, &tag, 1);
    if (tok->conc == SHCPREP_CONST_INT) {
        switch (tok->codc) {
        case SHCPREP_TYPE_INT:
            type = TOKEN_INT;
            break;
        case SHCPREP_TYPE_UINT:
            type = TOKEN_UINT;
            break;
        case SHCPREP_TYPE_LONG:
            type = TOKEN_LONG;
            break;
        case SHCPREP_TYPE_ULONG:
            type = TOKEN_ULONG;
            break;
        }
        buf_write(g_tkn_stream, &type, 1);
        buf_write(g_tkn_stream, &tok->int_val, 4);
    } else if (tok->conc == SHCPREP_CONST_FLOAT) {
        switch (tok->codc) {
        case SHCPREP_TYPE_FLOAT:
            type = TOKEN_FLOAT;
            buf_write(g_tkn_stream, &type, 1);
#if SHC_RELEASE >= 5103
            if (g_cmn_info->fpu_precision == SHCPREP_PRECISION_DOUBLE) {
                buf_write(g_tkn_stream, tok->fp_bytes, 8);
            } else {
                buf_write(g_tkn_stream, tok->fp_bytes, 4);
            }
#else
            buf_write(g_tkn_stream, tok->fp_bytes, 4);
#endif
            break;
        case SHCPREP_TYPE_DOUBLE:
            type = TOKEN_DOUBLE;
            buf_write(g_tkn_stream, &type, 1);
            buf_write(g_tkn_stream, tok->fp_bytes, 8);
            break;
        case SHCPREP_TYPE_LONG_DOUBLE:
            type = TOKEN_LONG_DOUBLE;
            buf_write(g_tkn_stream, &type, 1);
            buf_write(g_tkn_stream, tok->fp_bytes, 8);
            break;
        }
    } else if (tok->conc == SHCPREP_CONST_CHAR) {
        type = TOKEN_CHAR;
        buf_write(g_tkn_stream, &type, 1);
        buf_write(g_tkn_stream, &tok->int_val, 4);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCPREP_MSG_BAD_CONSTANT_CLASS, 0);
        finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    length = (short)tok->len;
    buf_write(g_tkn_stream, &length, 2);
    buf_write(g_tkn_stream, tok->text, tok->len);
    buf_write(g_tkn_stream, &tok->attr, 2);
    buf_flush(g_tkn_stream);
}

void SHC_CDECL emit_string_token(shcprep_token *tok)
{
    short length;
    char tag;

    if (tok->conc != SHCPREP_CONST_STRING) {
        return;
    }
    tag = 's';
    length = (short)(tok->len - 1);
    buf_write(g_tkn_stream, &tag, 1);
    buf_write(g_tkn_stream, &length, 2);
    if (length != 0) {
        buf_write(g_tkn_stream, tok->text, length);
    }
    buf_write(g_tkn_stream, &tok->attr, 2);
    buf_flush(g_tkn_stream);
}

#define KEYWORD_ERROR(message)                                                 \
    do {                                                                       \
        stock_strncpy(spelling, tok->text, tok->len);                          \
        spelling[tok->len] = '\0';                                             \
        emit_diag_by_file_id(tok->file_no, tok->line_no, message, spelling);   \
    } while (0)

// VC4.1 builds R26 to R03, and VC6 R04 to R13, only with a write in each
// switch's default. Where the rejected cases return instead, and one write
// follows both switches, VC4.1's code is 88 bytes shorter. VC6's is 24
// bytes longer.
#define WRITE_KEYWORD()                                                        \
    do {                                                                       \
        tag = 'k';                                                             \
        buf_write(g_tkn_stream, &tag, 1);                                      \
        buf_write(g_tkn_stream, &tok->kw_code, 2);                             \
        buf_write(g_tkn_stream, &tok->attr, 2);                                \
        buf_flush(g_tkn_stream);                                               \
    } while (0)

void SHC_CDECL emit_keyword_token(shcprep_token *tok)
{
    char spelling[32];
    char tag;

    if (g_cmn_info->cpp_info->ecpp == 0) {
        switch (tok->kw_code) {
        case SHCPREP_KW_WCHAR_T:
        case SHCPREP_KW_ASM:
        case SHCPREP_KW_TEMPLATE:
        case SHCPREP_KW_TRY:
        case SHCPREP_KW_CATCH:
        case SHCPREP_KW_THROW:
            KEYWORD_ERROR(SHCPREP_MSG_UNSUPPORTED_KEYWORD);
            break;
        default:
            WRITE_KEYWORD();
            break;
        }
    } else {
        switch (tok->kw_code) {
        case SHCPREP_KW_WCHAR_T:
        case SHCPREP_KW_ASM:
        case SHCPREP_KW_EXPLICIT:
            KEYWORD_ERROR(SHCPREP_MSG_UNSUPPORTED_KEYWORD);
            break;
        case SHCPREP_KW_TEMPLATE:
        case SHCPREP_KW_TRY:
        case SHCPREP_KW_CATCH:
        case SHCPREP_KW_THROW:
        case SHCPREP_KW_DYNAMIC_CAST:
        case SHCPREP_KW_TYPEID:
        case SHCPREP_KW_CONST_CAST:
        case SHCPREP_KW_MUTABLE:
        case SHCPREP_KW_NAMESPACE:
        case SHCPREP_KW_REINTERPRET_CAST:
        case SHCPREP_KW_STATIC_CAST:
        case SHCPREP_KW_TYPENAME:
        case SHCPREP_KW_USING:
            KEYWORD_ERROR(SHCPREP_MSG_EXCLUDED_FROM_ECPP);
            break;
        default:
            WRITE_KEYWORD();
            break;
        }
    }
}

void SHC_CDECL emit_line_rec_token(int line_num, int file_num)
{
    short line;
    char tag;

    tag = 'r';
    line = (short)line_num;
    buf_write(g_tkn_stream, &tag, 1);
    buf_write(g_tkn_stream, &line, 2);
    buf_write(g_tkn_stream, &file_num, 2);
    buf_flush(g_tkn_stream);
}

void SHC_CDECL emit_bad_token_diag(shcprep_token *tok)
{
    char spelling[3];

    if (tok->varc == SHCPREP_WORD_DIGRAPH &&
        tok->kw_index == SHCPREP_DIGRAPH_HASH) {
        spelling[2] = '\0';
        spelling[1] = '%';
        spelling[0] = '%';
    } else {
        spelling[1] = '\0';
        spelling[0] = tok->text[0];
    }
    emit_diag_by_file_id(tok->file_no, tok->line_no,
                         SHCPREP_MSG_STRAY_PUNCTUATOR, spelling);
}

void SHC_CDECL emit_diag_by_file_name(const char *file, int line, int code,
                                      const char *arg)
{
    shc_cmn_file_tag *entry;
    short length;
    short file_id;
    short line_no;
    short message;
    char tag;

    if (g_cmn_info->cpp_info->preprocessor == 1) {
        append_message(file, line, code, arg);
        return;
    }
    for (entry = g_cmn_info->file_tags; entry != 0; entry = entry->next) {
        if (file == 0 || strcmp(entry->name, file) == 0) {
            break;
        }
    }
    file_id = entry == 0 ? 0 : entry->tag;
    message = (short)code;
    tag = 'e';
    line_no = (short)line;
    buf_write(g_tkn_stream, &tag, 1);
    buf_write(g_tkn_stream, &message, 2);
    buf_write(g_tkn_stream, &line_no, 2);
    buf_write(g_tkn_stream, &file_id, 2);

    if (arg != 0) {
        length = (short)strlen(arg);
        if (length > SHCPREP_DIAG_ARG_LIMIT) {
            length = SHCPREP_DIAG_ARG_LIMIT;
        } else if (length == 0) {
            length = 1;
#if defined(_MSC_VER)
            // The original stores a NUL into an empty argument. The native
            // build's argument can be a read-only literal.
            *(char *)arg = '\0';
#endif
        }
        buf_write(g_tkn_stream, &length, 2);
        // length is 1 or more here. The originals test it all the same. Without
        // the test, VC4.1 and VC4.0 are 1 byte short, and VC6 drops a TEST and
        // a JE.
        if (length != 0) {
            buf_write(g_tkn_stream, arg, length);
        }
    } else {
        length = 0;
        buf_write(g_tkn_stream, &length, 2);
    }
    buf_flush(g_tkn_stream);
}

void SHC_CDECL emit_diag_by_file_id(int file_id, int line, int code,
                                    const char *arg)
{
    shc_cmn_file_tag *file;

#if SHC_RELEASE < 5031
    if (g_cmn_info->message_all == 0 && code < SHCPREP_C_WARNING_FIRST) {
        return;
    }
#endif
    file = g_cmn_info->file_tags;
    while (file != 0 && file->tag != file_id) {
        file = file->next;
    }
    if (file != 0) {
        emit_diag_by_file_name(file->name, line, code, arg);
        return;
    }
    emit_diag_by_file_name(g_str_unknown_file, line,
                           SHCPREP_MSG_UNKNOWN_FILE_ID, 0);
    finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
}
