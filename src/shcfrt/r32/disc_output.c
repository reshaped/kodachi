// Big-endian DISC (.dwi / "\0DISC") cross-reference stream serialization for
// symbol type records, incomplete struct/union tag tracking, and nested
// #include transition logs, active from R31 on.
#include "shcfrt_disc.h"

#if SHC_RELEASE >= 5031

#define MSG_UNKNOWN_DISC_BASIC_TYPE 4503
#define MSG_DISC_TYPE_TOO_LONG 4504

void SHC_CDECL format_disc_month(char *out, const char *month)
{
    if (month[0] == 'J') {
        if (month[1] == 'u') {
            if (month[2] == 'n') {
                out[0] = '0';
                out[1] = '6';
            } else {
                out[0] = '0';
                out[1] = '7';
            }
        } else {
            out[0] = '0';
            out[1] = '1';
        }
    } else if (month[0] == 'M') {
        // A prefix starting with 'M' not followed by 'a' leaves out[0..1]
        // unwritten.
        if (month[1] == 'a') {
            if (month[2] == 'r') {
                out[0] = '0';
                out[1] = '3';
            } else {
                out[0] = '0';
                out[1] = '5';
            }
        }
    } else if (month[0] == 'A') {
        if (month[1] == 'p') {
            out[0] = '0';
            out[1] = '4';
        } else {
            out[0] = '0';
            out[1] = '8';
        }
    } else if (month[0] == 'F') {
        out[0] = '0';
        out[1] = '2';
    } else if (month[0] == 'S') {
        out[0] = '0';
        out[1] = '9';
    } else if (month[0] == 'O') {
        out[0] = '1';
        out[1] = '0';
    } else if (month[0] == 'N') {
        out[0] = '1';
        out[1] = '1';
    } else {
        out[0] = '1';
        out[1] = '2';
    }
}

void SHC_CDECL begin_disc_output(void)
{
    short swapped;
    short count;
    char code;

    g_disc_symbol_count = 0;
    g_disc_pending_tags = 0;
    g_include_log_head = 0;
    g_include_log_tail = 0;
    g_include_log_count = 0;
    write_disc_header();
    code = SHCFRT_DISC_SYMBOLS;
    buf_write(g_disc_stream, &code, 1);
    buf_flush(g_disc_stream);
    g_disc_flags_offset = stock_ftell(g_disc_stream->fp);
    code = 0;
    buf_write(g_disc_stream, &code, 1);
    code = SHCFRT_DISC_SYM_LIST;
    buf_write(g_disc_stream, &code, 1);
    buf_flush(g_disc_stream);
    g_disc_count_offset = stock_ftell(g_disc_stream->fp);
    count = 0;
    bswap16_to_ptr(&count, &swapped);
    buf_write(g_disc_stream, &swapped, 2);
}

void SHC_CDECL finish_disc_output(void)
{
    short swapped;
    char code;

    if (g_disc_pending_tags != 0) {
        buf_flush(g_disc_stream);
        stock_fseek(g_disc_stream->fp, g_disc_flags_offset, SHCFRT_SEEK_SET);
        code = (char)SHCFRT_DISC_INCOMPLETE_TAGS;
        buf_write(g_disc_stream, &code, 1);
    }
    if (g_disc_symbol_count == 0) {
        // Rewind to the 0x11 list tag. If g_include_log_head is also empty,
        // write_disc_end overwrites only that 1-byte tag with 0x7f, leaving
        // the two initial zero count bytes trailing after 0x7f.
        buf_flush(g_disc_stream);
        stock_fseek(g_disc_stream->fp, g_disc_count_offset - 1,
                    SHCFRT_SEEK_SET);
    } else {
        buf_flush(g_disc_stream);
        stock_fseek(g_disc_stream->fp, g_disc_count_offset, SHCFRT_SEEK_SET);
        bswap16_to_ptr(&g_disc_symbol_count, &swapped);
        buf_write(g_disc_stream, &swapped, 2);
        buf_flush(g_disc_stream);
        stock_fseek(g_disc_stream->fp, 0, SHCFRT_SEEK_END);
    }
    write_disc_includes();
    write_disc_end();
}

void SHC_CDECL write_disc_header(void)
{
    char month[2];
    char code;

    code = 0;
    buf_write(g_disc_stream, &code, 1);
    code = 'D';
    buf_write(g_disc_stream, &code, 1);
    code = 'I';
    buf_write(g_disc_stream, &code, 1);
    code = 'S';
    buf_write(g_disc_stream, &code, 1);
    code = 'C';
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[9];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[10];
    buf_write(g_disc_stream, &code, 1);
    format_disc_month(month, &g_cmn_info->timestamp[3]);
    buf_write(g_disc_stream, month, 2);
    code = g_cmn_info->timestamp[0];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[1];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[12];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[13];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[15];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[16];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[18];
    buf_write(g_disc_stream, &code, 1);
    code = g_cmn_info->timestamp[19];
    buf_write(g_disc_stream, &code, 1);
}

void SHC_CDECL write_disc_includes(void)
{
    short swapped;
    char code;
    shcfrt_include_entry *entry;

    if (g_include_log_head != 0) {
        code = SHCFRT_DISC_INCLUDES;
        buf_write(g_disc_stream, &code, 1);
        bswap16_to_ptr(&g_include_log_count, &swapped);
        buf_write(g_disc_stream, &swapped, 2);
        entry = g_include_log_head;
        while (entry != 0) {
            buf_write(g_disc_stream, &entry->depth, 1);
            bswap16_to_ptr(&entry->file_index, &swapped);
            buf_write(g_disc_stream, &swapped, 2);
            entry = entry->next;
        }
    }
}

void SHC_CDECL write_disc_end(void)
{
    char code;

    code = SHCFRT_DISC_END;
    buf_write(g_disc_stream, &code, 1);
}

void SHC_CDECL write_disc_symbol(short sym_no, shcfrt_type *tp)
{
    short swapped;
    short length;
    long offset;

    bswap16_to_ptr(&sym_no, &swapped);
    buf_write(g_disc_stream, &swapped, 2);
    buf_flush(g_disc_stream);
    offset = stock_ftell(g_disc_stream->fp);
    length = 0;
    bswap16_to_ptr(&length, &swapped);
    buf_write(g_disc_stream, &swapped, 2);
    length = write_disc_type(tp);
    buf_flush(g_disc_stream);
    stock_fseek(g_disc_stream->fp, offset, SHCFRT_SEEK_SET);
    bswap16_to_ptr(&length, &swapped);
    buf_write(g_disc_stream, &swapped, 2);
    buf_flush(g_disc_stream);
    stock_fseek(g_disc_stream->fp, 0, SHCFRT_SEEK_END);
    g_disc_symbol_count++;
}

void SHC_CDECL update_disc_tag(shcfrt_type *tp)
{
    shcfrt_sym *sym;
    short sym_no;
    shcfrt_disc_tag *tag;

    sym = get_struct_tag_sym(tp);
    sym_no = sym->vrsymtno;
    tag = g_disc_pending_tags;
    while (tag != 0 && tag->sym_no != sym_no) {
        tag = tag->next;
    }
    if (get_struct_members(tp) == 0) {
        if (tag == 0) {
            tag = (shcfrt_disc_tag *)stock_malloc(sizeof(shcfrt_disc_tag));
            if (tag == 0) {
                emit_diag_by_file_id(sym->vtfileno, sym->vtlineno,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            }
            tag->sym_no = sym_no;
            if (g_disc_pending_tags != 0) {
                tag->next = g_disc_pending_tags;
                tag->prev = 0;
                tag->next->prev = tag;
            } else {
                tag->next = 0;
                tag->prev = 0;
            }
            g_disc_pending_tags = tag;
        }
    } else if (tag != 0) {
        if (tag->prev == 0) {
            g_disc_pending_tags = tag->next;
            if (tag->next != 0) {
                tag->next->prev = tag->prev;
            }
        } else {
            tag->prev->next = tag->next;
            if (tag->next != 0) {
                tag->next->prev = tag->prev;
            }
        }
        stock_free(tag);
    }
}

void SHC_CDECL append_include_log(unsigned char depth, short file_index)
{
    shcfrt_include_entry *entry;

    entry = (shcfrt_include_entry *)stock_malloc(sizeof(shcfrt_include_entry));
    if (entry == 0) {
        fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    entry->next = 0;
    entry->depth = depth;
    entry->file_index = file_index;
    if (g_include_log_tail != 0) {
        g_include_log_tail->next = entry;
        g_include_log_tail = entry;
    } else {
        g_include_log_head = g_include_log_tail = entry;
    }
    g_include_log_count++;
}

short SHC_CDECL write_disc_type(shcfrt_type *tp)
{
    char modifiers[256];
    unsigned short nested;
    short swapped;
    short sym_no;
    char code;
    unsigned char count;
    unsigned char kind;
    unsigned short size;
    shcfrt_sym *sym;
    int i;

    nested = 0;
    count = 0;
    // Collect outermost-first qualifiers and pointer steps down to the first
    // non-pointer or typedef alias node.
    while (tp != 0) {
        if (tp->typedef_sym != 0) {
            kind = 0;
            if ((tp->tbflag & TF_TYPEDEF_CONST) != 0) {
                kind |= TB_CONST;
            }
            if ((tp->tbflag & TF_TYPEDEF_VOLATILE) != 0) {
                kind |= TB_VOLATILE;
            }
        } else {
            kind = (unsigned char)effective_type(tp);
        }
        if ((kind & TB_CONST) != 0) {
            modifiers[count++] = SHCFRT_DISC_MOD_CONST;
        }
        if ((kind & TB_VOLATILE) != 0) {
            modifiers[count++] = SHCFRT_DISC_MOD_VOLATILE;
        }
        if (TB_BASE(kind) != TB_POINTER) {
            break;
        }
        modifiers[count++] = SHCFRT_DISC_MOD_POINTER;
        tp = tp->link.next_type;
    }
    kind = (unsigned char)effective_type(tp);
    if (tp->typedef_sym == 0 && !TB_IS_RECORD(kind) &&
        (tp->tbflag & TF_KIND) != TF_ENUM) {
        if (!TB_IS_ARRAY(kind) && TB_BASE(kind) != TB_FUNCTION) {
            if (count != 0) {
                code = SHCFRT_DISC_MODIFIED_BASIC;
                buf_write(g_disc_stream, &code, 1);
                buf_write(g_disc_stream, &count, 1);
                for (i = 0; i < count; i++) {
                    buf_write(g_disc_stream, &modifiers[i], 1);
                }
                size = (unsigned short)(count + 2);
            } else {
                code = SHCFRT_DISC_BASIC;
                buf_write(g_disc_stream, &code, 1);
                size = 1;
            }
            switch (kind & (unsigned char)~TB_QUAL_MASK) {
            default:
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     MSG_UNKNOWN_DISC_BASIC_TYPE, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                break;
            case TB_VOID:
                code = SHCFRT_DISC_VOID;
                break;
            case TB_CHAR:
                if ((tp->tbflag & SHCFRT_EXPLICIT_SIGNED) != 0) {
                    code = SHCFRT_DISC_SIGNED_CHAR;
                } else {
                    code = SHCFRT_DISC_CHAR;
                }
                break;
            case TB_UCHAR:
                code = SHCFRT_DISC_UNSIGNED_CHAR;
                break;
            case TB_SHORT:
                if ((tp->tbflag & SHCFRT_EXPLICIT_SIGNED) != 0) {
                    code = SHCFRT_DISC_SIGNED_SHORT;
                } else {
                    code = SHCFRT_DISC_SHORT;
                }
                break;
            case TB_USHORT:
                code = SHCFRT_DISC_UNSIGNED_SHORT;
                break;
            case TB_INT:
                if ((tp->tbflag & SHCFRT_EXPLICIT_SIGNED) != 0) {
                    code = SHCFRT_DISC_SIGNED_INT;
                } else {
                    code = SHCFRT_DISC_INT;
                }
                break;
            case TB_UINT:
                code = SHCFRT_DISC_UNSIGNED_INT;
                break;
            case TB_LONG:
                if ((tp->tbflag & SHCFRT_EXPLICIT_SIGNED) != 0) {
                    code = SHCFRT_DISC_SIGNED_LONG;
                } else {
                    code = SHCFRT_DISC_LONG;
                }
                break;
            case TB_ULONG:
                code = SHCFRT_DISC_UNSIGNED_LONG;
                break;
            case TB_FLOAT:
                code = SHCFRT_DISC_FLOAT;
                break;
            case TB_DOUBLE:
                code = SHCFRT_DISC_DOUBLE;
                break;
            case TB_LDOUBLE:
                code = SHCFRT_DISC_LONG_DOUBLE;
                break;
            }
            buf_write(g_disc_stream, &code, 1);
            size++;
        } else {
            if (count != 0) {
                code = SHCFRT_DISC_MODIFIED_DERIVED;
                buf_write(g_disc_stream, &code, 1);
                buf_write(g_disc_stream, &count, 1);
                for (i = 0; i < count; i++) {
                    buf_write(g_disc_stream, &modifiers[i], 1);
                }
                size = (unsigned short)(count + 2);
            } else {
                code = SHCFRT_DISC_DERIVED;
                buf_write(g_disc_stream, &code, 1);
                size = 1;
            }
            if (TB_IS_ARRAY(kind)) {
                code = SHCFRT_DISC_DRV_ARRAY;
            } else {
                code = SHCFRT_DISC_DRV_FUNCTION;
            }
            buf_write(g_disc_stream, &code, 1);
            size++;
            nested = (unsigned short)write_disc_type(tp->link.next_type);
        }
    } else {
        if (count != 0) {
            code = SHCFRT_DISC_MODIFIED_NAMED;
            buf_write(g_disc_stream, &code, 1);
            buf_write(g_disc_stream, &count, 1);
            for (i = 0; i < count; i++) {
                buf_write(g_disc_stream, &modifiers[i], 1);
            }
            size = (unsigned short)(count + 2);
        } else {
            code = SHCFRT_DISC_NAMED;
            buf_write(g_disc_stream, &code, 1);
            size = 1;
        }
        if (tp->typedef_sym != 0) {
            sym = tp->typedef_sym;
        } else if (TB_IS_RECORD(kind)) {
            sym = get_struct_tag_sym(tp);
            update_disc_tag(tp);
        } else {
            sym = get_enum_tag_sym(tp);
        }
        sym_no = sym->vrsymtno;
        bswap16_to_ptr(&sym_no, &swapped);
        buf_write(g_disc_stream, &swapped, 2);
        size = (unsigned short)(size + 2);
    }
    if (SHCFRT_DISC_LENGTH_MAX - size < nested) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             MSG_DISC_TYPE_TOO_LONG, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    nested = (unsigned short)(nested + size);
    return (short)nested;
}

#endif // SHC_RELEASE >= 5031
