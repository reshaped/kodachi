// The symbol stream, .asa from SHCGEN or .asb from SHCPEP, and the symbols that
// SHCASM creates.

#include "shcasm_crt.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"

#define SYM_NAME_BLOCK_BYTES 256

// The frame of the function being read.
#define FRAME g_aux_record_table[g_aux_record_index]

#define READ_FIELD(field) read_sym_file_bytes(&(field), (int)sizeof(field))

#define SYMBOL_KIND (g_symbol_cur->kind & SHC_AS_TAG_MASK)

// Read a byte of attributes and add its six known bits to the symbol's, one at
// a time as the originals do.
#define ADD_ATTRIBUTE(bit)                                                     \
    g_symbol_cur->attr_flags =                                                 \
        (char)(g_symbol_cur->attr_flags | (attr_byte & (bit)))
#define READ_ATTRIBUTES()                                                      \
    {                                                                          \
        READ_FIELD(attr_byte);                                                 \
        ADD_ATTRIBUTE(SHCASM_SYM_ATTR_G0);                                     \
        ADD_ATTRIBUTE(SHCASM_SYM_ATTR_G1);                                     \
        ADD_ATTRIBUTE(SHCASM_SYM_ATTR_NOREGSAVE);                              \
        ADD_ATTRIBUTE(SHCASM_SYM_ATTR_NOREGALLOC);                             \
        ADD_ATTRIBUTE(SHCASM_SYM_ATTR_REGSAVE);                                \
        ADD_ATTRIBUTE(SHCASM_SYM_ATTR_ABS16);                                  \
    }

#if SHC_RELEASE >= 5103
// Read a symbol's type code, and the size that follows a structure's or an
// array's.
#define READ_TYPE()                                                            \
    {                                                                          \
        READ_FIELD(g_symbol_cur->type_code);                                   \
        if ((g_symbol_cur->type_code & SHCASM_TYPE_KIND_MASK) ==               \
                SHCASM_TYPE_STRUCT ||                                          \
            (g_symbol_cur->type_code & SHCASM_TYPE_KIND_MASK) ==               \
                SHCASM_TYPE_ARRAY) {                                           \
            READ_FIELD(g_symbol_cur->type_value);                              \
        }                                                                      \
    }
#endif

// A function's record has a code for a stack switch and one for a TRAPA exit. A
// value follows a code that has CODE_HAS_VALUE. The stack switch's low bits say
// what its value is.
#define CODE_HAS_VALUE 0x80
#define SP_CODE_KIND(code) ((code) & 0x03)

// At /Od, VC4 ends an if with a jump past its else, though it is empty. R26 and
// R28 have such jumps.
#if SHC_VC4
#define EMPTY_ELSE                                                             \
    else                                                                       \
    {                                                                          \
    }
#else
#define EMPTY_ELSE
#endif

void SHC_CDECL load_symbol_stream(const char *path, shc_cmn_info *req)
{
    unsigned char range_no;
    int saw_end;
    char attr_byte;
    short i;
    shcasm_remap_range *this_remap;
    shcasm_sym_entry *label;
    int sp_variable;
#if SHC_RELEASE < 5103
    char function_codes[2];
#else
    unsigned char function_codes[2];
    char extra;
    shcasm_aux_call *call;
#endif
    unsigned char remap_count;

    saw_end = 0;
    SHCASM_OPEN_STREAM(g_sym_file, stock_fopen(path, g_str_mode_rb));
    g_symbol_base = stock_calloc(req->label_count, sizeof(*g_symbol_base));
    g_symbol_table_head = g_symbol_base;
    if (g_symbol_base == 0) {
        report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
    }
    g_aux_record_table =
        stock_calloc(req->aux_count, sizeof(*g_aux_record_table));
    if (req->aux_count != 0 && g_aux_record_table == 0) {
        report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
    }
    for (i = 0; i < SHCASM_SYMBOL_HASH_SIZE; i++) {
        g_symbol_hash[i] = 0;
    }
    g_symbol_last_named = g_symbol_table_head;
    g_symbol_cur = g_symbol_last_named;
    g_aux_record_index = 0;
    g_sym_order_counter = 0;
    g_sym_str_ptr = 0;
    g_sym_str_end = g_sym_str_ptr;
    g_sym_str_buf = g_sym_str_end;
    while (saw_end == 0) {
        read_sym_file_bytes(g_sym_read_buf, 1);
        switch (g_sym_read_buf[0] & SHC_AS_TAG_MASK) {
        case 0:
            break;
        case SHC_AS_FUNCTION_LABEL:
        case SHC_AS_LABEL:
        case SHC_AS_CASE_LABEL:
        case SHC_AS_DEFAULT_LABEL:
        case SHC_AS_NAMED_LABEL:
        case SHC_AS_CONST_LABEL:
        case SHC_AS_DATA_LABEL:
        case SHC_AS_BSS_LABEL:
        case SHC_AS_EXTERN_OBJECT:
        case SHC_AS_EXTERN_FUNCTION:
            g_symbol_cur->kind = (char)(g_sym_read_buf[0] & SHC_AS_TAG_MASK);
            g_symbol_cur->scope_flags =
                (char)(g_sym_read_buf[0] & SHC_AS_FLAGS);
#if SHC_RELEASE >= 5103
            READ_FIELD(g_symbol_cur->sym_id.id);
            if (SYMBOL_KIND >= SHC_AS_CONST_LABEL &&
                SYMBOL_KIND <= SHC_AS_EXTERN_FUNCTION) {
                READ_TYPE();
            }
            read_sym_file_bytes(g_sym_read_buf, 6);
            g_symbol_cur->section.bytes[0] = g_sym_read_buf[0];
            g_symbol_cur->section.bytes[1] = g_sym_read_buf[1];
            g_symbol_cur->addr.bytes[0] = g_sym_read_buf[2];
            g_symbol_cur->addr.bytes[1] = g_sym_read_buf[3];
            g_symbol_cur->addr.bytes[2] = g_sym_read_buf[4];
            g_symbol_cur->addr.bytes[3] = g_sym_read_buf[5];
#else
            read_sym_file_bytes(g_sym_read_buf, 8);
            g_symbol_cur->sym_id.bytes[0] = g_sym_read_buf[0];
            g_symbol_cur->sym_id.bytes[1] = g_sym_read_buf[1];
            g_symbol_cur->section.bytes[0] = g_sym_read_buf[2];
            g_symbol_cur->section.bytes[1] = g_sym_read_buf[3];
            g_symbol_cur->addr.bytes[0] = g_sym_read_buf[4];
            g_symbol_cur->addr.bytes[1] = g_sym_read_buf[5];
            g_symbol_cur->addr.bytes[2] = g_sym_read_buf[6];
            g_symbol_cur->addr.bytes[3] = g_sym_read_buf[7];
#endif
            g_symbol_cur->hash_next = g_symbol_hash[g_symbol_cur->sym_id.id %
                                                    SHCASM_SYMBOL_HASH_SIZE];
            g_symbol_hash[g_symbol_cur->sym_id.id % SHCASM_SYMBOL_HASH_SIZE] =
                g_symbol_cur;
            g_sym_order_counter++;
            g_symbol_cur->order = g_sym_order_counter;
            if (SYMBOL_KIND >= SHC_AS_NAMED_LABEL) {
                g_symbol_cur->name = read_sym_name_string();
            }
            if (SYMBOL_KIND >= SHC_AS_CONST_LABEL) {
                READ_ATTRIBUTES();
                // R01 adds a byte of flags. From R03 on, its low two bits are a
                // field of their own.
#if SHC_RELEASE >= 5103
                READ_FIELD(extra);
                g_symbol_cur->extra_flags = (unsigned char)(extra & 0xfc);
                g_symbol_cur->extra_kind = (unsigned char)(extra & 3);
#elif SHC_RELEASE == 5101
                READ_FIELD(g_symbol_cur->extra_flags);
#endif
                READ_FIELD(g_symbol_cur->reg_no);
                g_symbol_last_named = g_symbol_cur;
            }
            break;
        case SHC_AS_END_CODE:
            break;
        case SHC_AS_FUNCTION:
            g_symbol_cur->kind = (char)(g_sym_read_buf[0] & SHC_AS_TAG_MASK);
            g_symbol_cur->scope_flags =
                (char)(g_sym_read_buf[0] & SHC_AS_FLAGS);
            READ_FIELD(g_symbol_cur->sym_id.id);
#if SHC_RELEASE >= 5103
            READ_TYPE();
#endif
            READ_FIELD(FRAME.frame_size);
            READ_FIELD(FRAME.max_frame);
            READ_FIELD(FRAME.exit_sp_adjust);
            READ_FIELD(FRAME.save_mask_fp);
            READ_FIELD(FRAME.save_mask_gp);
            READ_FIELD(FRAME.mac_mask);
            READ_FIELD(FRAME.sys_mask);
            READ_FIELD(remap_count);
            FRAME.remap_count = remap_count;
            FRAME.remap_list = 0;
            FRAME.prolog_count = 0;
            for (range_no = 0; range_no < remap_count; range_no++) {
                this_remap = pool_alloc(sizeof(*this_remap));
                if (this_remap == 0) {
                    report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW,
                                                  0, 0);
                }
                this_remap->next = FRAME.remap_list;
                FRAME.remap_list = this_remap;
                READ_FIELD(this_remap->var_reg);
                READ_FIELD(this_remap->scratch_reg);
                READ_FIELD(this_remap->start_exp);
                READ_FIELD(this_remap->end_exp);
            }
            // From R03 on, the first of two codes holds bits, and its bits 1 to
            // 4 go to 0x0400 down to 0x0080 of the frame's flags.
            read_sym_file_bytes(function_codes, 2);
#if SHC_RELEASE >= 5103
            if (function_codes[0] & 1) {
#else
            if (function_codes[0] == 1) {
#endif
                FRAME.flags = (short)(FRAME.flags | SHC_AUX_NO_PR_SAVE);
            }
            EMPTY_ELSE
#if SHC_RELEASE >= 5103
            FRAME.flags |= (short)((function_codes[0] & 0x02) << 9);
            FRAME.flags |= (short)((function_codes[0] & 0x04) << 7);
            FRAME.flags |= (short)((function_codes[0] & 0x08) << 5);
            FRAME.flags |= (short)((function_codes[0] & 0x10) << 3);
#endif
            if (function_codes[1] == 1) {
                FRAME.flags = (short)(FRAME.flags | SHC_AUX_INTERRUPT);
            }
            EMPTY_ELSE
            read_sym_file_bytes(function_codes, 1);
            if ((function_codes[0] & CODE_HAS_VALUE) != 0) {
                switch (SP_CODE_KIND(function_codes[0])) {
                case SP_CODE_KIND(SHC_AS_SP_INTEGER):
                    FRAME.flags = (short)(FRAME.flags | SHC_AUX_SP_INTEGER);
                    READ_FIELD(FRAME.u10.int_val);
                    break;
                case SP_CODE_KIND(SHC_AS_SP_SYMBOL):
                    FRAME.flags = (short)(FRAME.flags | SHC_AUX_SP_SYMBOL);
                    READ_FIELD(sp_variable);
                    FRAME.u10.sym_id = (short)sp_variable;
                    break;
                case SP_CODE_KIND(SHC_AS_SP_ADDRESS):
                    FRAME.flags = (short)(FRAME.flags | SHC_AUX_SP_ADDRESS);
                    READ_FIELD(sp_variable);
                    FRAME.u10.sym_id = (short)sp_variable;
                    break;
                default:
                    report_message_at_source_line(
                        0, 0, SHCASM_MSG_BAD_SYMBOL_RECORD, 0, 0);
                    break;
                }
            }
            EMPTY_ELSE
            read_sym_file_bytes(function_codes, 1);
            if ((function_codes[0] & CODE_HAS_VALUE) != 0) {
                FRAME.flags = (short)(FRAME.flags | SHC_AUX_TRAPA_EXIT);
                READ_FIELD(FRAME.trapa_vec);
            }
            EMPTY_ELSE
            g_symbol_cur->name = read_sym_name_string();
            READ_FIELD(FRAME.end_serial);
            READ_ATTRIBUTES();
            read_sym_file_bytes(FRAME.rtlib_bits, SHC_AS_ROUTINE_BYTES);
            READ_FIELD(FRAME.r0_var_reg);
#if SHC_RELEASE >= 5103
            READ_FIELD(FRAME.call_count);
            for (i = 0; i < FRAME.call_count; i++) {
                call = pool_alloc(sizeof(*call));
                if (!call) {
                    report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW,
                                                  0, 0);
                }
                call->next = FRAME.calls;
                FRAME.calls = call;
                READ_FIELD(call->flags);
                READ_FIELD(call->reg_mask);
                READ_FIELD(call->label);
            }
#endif
            g_symbol_cur->aux_index = (short)g_aux_record_index;
            g_aux_record_index++;
            g_sym_order_counter++;
            g_symbol_cur->order = g_sym_order_counter;
            g_symbol_last_named = g_symbol_cur;
            label = find_symbol_entry_by_id(g_symbol_cur->sym_id.id);
            if (label == 0) {
                report_message_at_source_line(0, 0, SHCASM_MSG_BAD_SYMBOL_ATTR,
                                              0, 0);
            }
            label->name = g_symbol_cur->name;
            label->aux_index = g_symbol_cur->aux_index;
            label->attr_flags = g_symbol_cur->attr_flags;
            break;
        case SHC_AS_LABEL_COUNT:
            // g_symbol_table_head is always g_symbol_base, so this never holds,
            // here or below.
            if (g_symbol_last_named == g_symbol_base &&
                g_symbol_table_head != g_symbol_base) {
                g_symbol_last_named = g_symbol_cur - 1;
            }
            READ_FIELD(g_last_label_number);
            saw_end = 1;
            break;
        case SHC_AS_TRAILER:
            if (g_symbol_last_named == g_symbol_base &&
                g_symbol_table_head != g_symbol_base) {
                g_symbol_last_named = g_symbol_cur - 1;
            }
            READ_FIELD(g_export_symbol_count);
            READ_FIELD(g_import_symbol_header_count);
            read_sym_file_bytes(g_runtime_routines_used,
                                SHCASM_RUNTIME_BITMAP_BYTES);
            break;
        default:
            report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_SYMBOL_KIND,
                                          0, 0);
            break;
        }
        if (g_symbol_cur->kind != 0) {
            g_symbol_cur++;
        }
    }
    g_aux_record_index = 0;
    if (stock_fclose(g_sym_file) != 0) {
        report_message_at_source_line(0, 0, SHC_MSG_CLOSE_FAILED, 0, 0);
    }
}

void SHC_CDECL read_sym_file_bytes(void *buf, int count)
{
    if (read_file_bytes(g_sym_file, buf, count) == -1) {
        report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    }
}

char *SHC_CDECL read_sym_name_string(void)
{
    unsigned char size;
    char *name;

    name = 0;
    read_sym_file_bytes(&size, 1);
    if (size != 0) {
        if (g_sym_str_buf == 0 || g_sym_str_ptr + size + 1 > g_sym_str_end) {
            g_sym_str_buf = (char *)stock_malloc(SYM_NAME_BLOCK_BYTES);
            if (g_sym_str_buf == 0) {
                report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,
                                              0);
            }
            g_sym_str_ptr = g_sym_str_buf;
            g_sym_str_end = g_sym_str_buf + SYM_NAME_BLOCK_BYTES;
        }
        name = g_sym_str_ptr;
        read_sym_file_bytes(g_sym_str_ptr, size);
        g_sym_str_ptr += size;
        *g_sym_str_ptr = '\0';
        g_sym_str_ptr++;
    }
    return name;
}

shcasm_sym_entry *SHC_CDECL find_symbol_entry_by_id(short sym_id)
{
    shcasm_sym_entry *entry;

    entry = g_symbol_hash[sym_id % SHCASM_SYMBOL_HASH_SIZE];
    while (entry != 0 && entry->sym_id.id != sym_id) {
        entry = entry->hash_next;
    }
    return entry;
}

#define CLEAR_CHUNK(chunk)                                                     \
    {                                                                          \
        for (i = 0; i < sizeof(shcasm_sym_chunk); i++) {                       \
            ((char *)(chunk))[i] = 0;                                          \
        }                                                                      \
    }

shcasm_sym_entry *SHC_CDECL create_symbol_entry(char kind, unsigned char attr,
                                                short sym_id)
{
    shcasm_sym_entry *last;
    shcasm_sym_entry *entry;
    shcasm_sym_chunk *block;
    unsigned int i;

    if (g_created_symbol_chunks == 0) {
        block = (shcasm_sym_chunk *)stock_malloc(sizeof(shcasm_sym_chunk));
        g_created_symbol_chunks = block;
        if (block == 0) {
            report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
        }
        CLEAR_CHUNK(block);
    } else {
        for (block = g_created_symbol_chunks; block->next != 0;
             block = block->next) {
        }
        if (block->count >= SHCASM_CHUNK_SYMBOLS) {
            block->next =
                (shcasm_sym_chunk *)stock_malloc(sizeof(shcasm_sym_chunk));
            if (block->next == 0) {
                report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,
                                              0);
            }
            block = block->next;
            CLEAR_CHUNK(block);
        }
    }
    entry = &block->entries[block->count];
    entry->kind = kind;
    entry->scope_flags = attr;
    entry->sym_id.id = sym_id;
    if (g_symbol_hash[sym_id % SHCASM_SYMBOL_HASH_SIZE] != 0) {
        for (last = g_symbol_hash[sym_id % SHCASM_SYMBOL_HASH_SIZE];
             last->hash_next != 0; last = last->hash_next) {
        }
        last->hash_next = entry;
    } else {
        g_symbol_hash[sym_id % SHCASM_SYMBOL_HASH_SIZE] = entry;
    }
    block->count++;
    g_created_symbol_chunks->total_count++;
    return entry;
}
