// The debug records, which are written after the last instruction. Most come
// from the .db1 file, record by record. The scopes' addresses, the prologs, the
// live ranges and the line numbers come from what debug_track.c kept.

#include "shcasm_crt.h"
#include "shcasm_debug.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// A .db1 record starts with its tag and its length, which counts them both. A
// symbol's name follows its record and isn't counted.
#define DB1_HEAD_BYTES 2

// Read the next .db1 record into g_dbg_in_buf, with got set to 0 at the end of
// the file.
#define READ_DB1_RECORD(got)                                                   \
    {                                                                          \
        (got) =                                                                \
            read_file_bytes(g_dbg_rec_input, g_dbg_in_buf, DB1_HEAD_BYTES);    \
        if ((got) == -1) {                                                     \
            report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);    \
        } else if ((got) != 0) {                                               \
            SHCASM_READ_BYTES(g_dbg_rec_input, g_dbg_in_buf + DB1_HEAD_BYTES,  \
                              SHCASM_DEBUG_LENGTH(g_dbg_in_buf[1]) -           \
                                  DB1_HEAD_BYTES);                             \
        }                                                                      \
    }

// The tag of the record in g_dbg_in_buf, which what becomes of it takes too.
#define DB1_TAG (g_dbg_in_buf[0] & 0xff)

// Copy a byte of the .db1 record, or a word or longword turned big-endian.
#define COPY_BYTE() (*g_dbg_out_ptr++ = *g_dbg_in_ptr++)
#define COPY_WORD()                                                            \
    {                                                                          \
        store_u16_big_endian(g_dbg_in_ptr, g_dbg_out_ptr);                     \
        g_dbg_in_ptr += 2;                                                     \
        g_dbg_out_ptr += 2;                                                    \
    }
#define COPY_LONG()                                                            \
    {                                                                          \
        store_u32_big_endian(g_dbg_in_ptr, g_dbg_out_ptr);                     \
        g_dbg_in_ptr += 4;                                                     \
        g_dbg_out_ptr += 4;                                                    \
    }

// Append what g_dbg_out_buf holds to a record of tag, unless the symbol it
// belongs to is dropped.
#define APPEND_UNLESS_SKIPPED(tag)                                             \
    {                                                                          \
        if (g_dbg_skip_emit == 0) {                                            \
            append_object_record_bytes(                                        \
                g_dbg_out_buf, (int)(g_dbg_out_ptr - g_dbg_out_buf), (tag));   \
        }                                                                      \
    }

#if SHC_RELEASE >= 5031
// The .dwi file's block of symbol addresses, and the byte that ends the file. A
// symbol there is its .db1 number, its output section and its address.
#define DWI_ADDRESSES 0x23
#define DWI_END 0x7f
#endif

void SHC_CDECL emit_debug_information(void)
{
    int got;

    flush_debug_line_entries(1);
    if (g_request->optimize != 0 && g_debug_function_label != 0) {
        pop_debug_block_scope(0, commit_debug_live_range_block());
        flush_debug_live_range_block();
        free_debug_live_range_table();
        pop_debug_block_scope(0, 0);
        pop_debug_block_scope(0, 0);
    }
    g_debug_scope_stack[g_debug_scope_depth]->end_addr = g_location_counter;
    g_debug_scope_depth--;
    SHCASM_OPEN_STREAM(g_dbg_rec_input,
                       stock_fopen(g_request->db1_path, g_str_rb_dbg_rec));
    SHCASM_OPEN_STREAM(g_debug_symbol_input,
                       stock_fopen(g_request->db2_path, g_str_rb_dbg_sym));
    if (g_request->optimize != 0) {
        SHCASM_CLOSE_STREAM(g_dbg_reg_stream);
    }
    SHCASM_SEEK_STREAM(g_dbg_line_stream, 0);
    SHCASM_SEEK_STREAM(g_dbg_prolog_stream, 0);
    SHCASM_SEEK_STREAM(g_dbg_live_stream, 0);
    g_dbg_block_index = -1;
    g_dbg_out_ptr = g_dbg_out_buf;
    emit_debug_header_and_files();
    READ_DB1_RECORD(got);
    while (got != 0) {
        g_dbg_in_ptr = g_dbg_in_buf + DB1_HEAD_BYTES;
        g_dbg_out_ptr = g_dbg_out_buf;
        switch (g_dbg_in_buf[0] & SHCASM_SYSROF_TAG_MASK) {
        case SHCASM_SYSROF_TAG_SCOPE:
            emit_debug_block_record();
            break;
        case SHCASM_SYSROF_TAG_SYMBOL:
            emit_debug_symbol_record();
            break;
        case SHCASM_SYSROF_TAG_ARRAY_TYPE:
            emit_debug_array_type_record();
            break;
        case SHCASM_SYSROF_TAG_BASE_TYPE:
            emit_debug_base_type_record();
            break;
        case SHCASM_SYSROF_TAG_TYPE:
        case SHCASM_SYSROF_TAG_FUNCTION_TYPE:
        case SHCASM_SYSROF_TAG_ENUM_TYPE:
        case SHCASM_SYSROF_TAG_STRUCT_TYPE:
        case SHCASM_SYSROF_TAG_POINTER_TYPE:
            emit_debug_simple_record(DB1_TAG);
            break;
        default:
            report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_DEBUG_RECORD,
                                          0, 0);
            break;
        }
        SHCASM_END_RECORD_GROUP();
        READ_DB1_RECORD(got);
    }
    g_dbg_out_ptr = g_dbg_out_buf;
    emit_debug_line_number_records();
    SHCASM_CLOSE_STREAM(g_dbg_rec_input);
    SHCASM_CLOSE_STREAM(g_debug_symbol_input);
#if SHC_RELEASE >= 5031
    if (g_request->cpp_mode == 1 && g_request->dwi_enabled != 0) {
        shc_file *fp;
        int index;
        int address;
        short word;
        short id;
        char tag;

        SHCASM_OPEN_STREAM(fp,
                           stock_fopen(g_request->dwi_path, g_str_mode_abp));
        if (g_dwi_symbol_count != 0) {
            tag = DWI_ADDRESSES;
            SHCASM_WRITE_BYTES(fp, &tag, 1);
            store_u16_big_endian(&g_dwi_symbol_count, &word);
            SHCASM_WRITE_BYTES(fp, &word, 2);
            for (index = 0; index < g_request->label_count; index++) {
                if (g_symbol_base[index].scope_flags & SHCASM_SYM_IN_DWI) {
                    id = (short)(g_symbol_base[index].sym_id.id -
                                 SHCASM_LAST_RUNTIME_SYMBOL);
                    store_u16_big_endian(&id, &word);
                    SHCASM_WRITE_BYTES(fp, &word, 2);
                    store_u16_big_endian(&g_symbol_base[index].section_num,
                                         &word);
                    SHCASM_WRITE_BYTES(fp, &word, 2);
                    store_u32_big_endian(&g_symbol_base[index].addr.value,
                                         &address);
                    SHCASM_WRITE_BYTES(fp, &address, 4);
                }
            }
        }
        tag = DWI_END;
        SHCASM_WRITE_BYTES(fp, &tag, 1);
        SHCASM_CLOSE_STREAM(fp);
    }
#endif
}

// Bits of the debug header record's first byte.
#define DEBUG_HEADER_BASE 0x48
#define DEBUG_HEADER_OPTIMIZED 0x20

// Append a section's number, the word 0 and the section's size to the debug
// header record. zero_int holds the 0.
#define APPEND_SECTION(sec, kind)                                              \
    {                                                                          \
        store_u16_big_endian(&SHCASM_SECTION_OBJ(sec)->sec_num[kind],          \
                             g_dbg_out_buf);                                   \
        store_u32_big_endian(&zero_int, g_dbg_out_buf + 2);                    \
        store_u32_big_endian(&(sec)->sizes[kind], g_dbg_out_buf + 6);          \
        append_object_record_bytes(g_dbg_out_buf, 10,                          \
                                   SHCASM_SYSROF_TAG_DEBUG_HEADER);            \
    }

void SHC_CDECL emit_debug_header_and_files(void)
{
    // Nothing uses filler_int or stack_spare. They take their places in R26's
    // and R28's stack frames.
    int zero_int;
    int filler_int;
    int loop_i;
    shc_cmn_section *each_sec;
    int stack_spare;
    short zero_halfword;
    short source_files;
    char source_path[SHCASM_FULL_PATH_BUFFER];
    shc_cmn_file_tag *listed_source;

    (void)filler_int;
    (void)stack_spare;
    g_dbg_out_buf[0] = DEBUG_HEADER_BASE;
    if (g_request->optimize != 0) {
        g_dbg_out_buf[0] |= DEBUG_HEADER_OPTIMIZED;
    }
    store_u16_big_endian(&g_dbg_const_0, g_dbg_out_buf + 1);
    store_u16_big_endian(&g_section_count, g_dbg_out_buf + 3);
    append_object_record_bytes(g_dbg_out_buf, 5,
                               SHCASM_SYSROF_TAG_DEBUG_HEADER);
    zero_int = 0;
    if (g_program_size == 0) {
        APPEND_SECTION(g_request->section_list, SHCASM_CODE);
    } else {
        for (loop_i = 0; loop_i <= SHCASM_BSS; loop_i++) {
            for (each_sec = g_request->section_list; each_sec != 0;
                 each_sec = each_sec->next) {
                if (each_sec->sizes[loop_i] != 0) {
                    APPEND_SECTION(each_sec, loop_i);
                }
            }
        }
    }
    if (g_needs_empty_g0 == 1) {
        APPEND_SECTION(SHCASM_G0_SECTION(g_request), SHCASM_DATA);
    }
    if (SHCASM_SOURCE_IS_C(g_request)) {
        copy_to_counted_string(g_dbg_out_buf, g_object_language_tag_c);
    } else {
        copy_to_counted_string(g_dbg_out_buf, g_object_language_tag_cpp);
    }
    append_object_record_bytes(g_dbg_out_buf, g_dbg_out_buf[0] + 1,
                               SHCASM_SYSROF_TAG_DEBUG_HEADER);
    SHCASM_STORE_TIMESTAMP(g_dbg_out_buf);
    append_object_record_bytes(g_dbg_out_buf, SHCASM_TIMESTAMP_DIGITS,
                               SHCASM_SYSROF_TAG_DEBUG_HEADER);
    g_dbg_out_ptr = g_dbg_out_buf;
    store_u16_big_endian(&g_dbg_const_1001, g_dbg_out_buf);
    source_files = 0;
    for (listed_source = g_request->file_tags; listed_source != 0;
         listed_source = listed_source->next) {
        source_files++;
    }
    store_u16_big_endian(&source_files, g_dbg_out_buf + 2);
    append_object_record_bytes(g_dbg_out_buf, 4, SHCASM_SYSROF_TAG_FILES);
    for (loop_i = 1; loop_i <= source_files; loop_i++) {
        for (listed_source = g_request->file_tags;
             listed_source != 0 && listed_source->tag != loop_i;
             listed_source = listed_source->next) {
        }
        if (listed_source == 0) {
            report_message_at_source_line(0, 0, SHCASM_MSG_FILE_NUMBER_MISSING,
                                          0, 0);
            break;
        } else {
            g_dbg_out_buf[0] = 0;
            append_object_record_bytes(g_dbg_out_buf, 1,
                                       SHCASM_SYSROF_TAG_FILES);
            if (get_full_path(listed_source->name, source_path) != 0) {
                g_dbg_out_buf[0] = (char)SHCASM_STRLEN(source_path);
                SHCASM_STRCPY(g_dbg_out_buf + 1, source_path);
            } else {
                // len counts the name's NUL. From R01 on, the record leaves the
                // NUL out.
#if SHC_RELEASE >= 5101
                g_dbg_out_buf[0] = (char)(listed_source->len - 1);
#else
                g_dbg_out_buf[0] = (char)listed_source->len;
#endif
                SHCASM_STRCPY(g_dbg_out_buf + 1, listed_source->name);
            }
            append_object_record_bytes(g_dbg_out_buf,
                                       (g_dbg_out_buf[0] & 0xff) + 1,
                                       SHCASM_SYSROF_TAG_FILES);
        }
    }
    zero_halfword = 0;
    store_u16_big_endian(&zero_halfword, g_dbg_out_buf);
    append_object_record_bytes(g_dbg_out_buf, 2, SHCASM_SYSROF_TAG_FILES);
}

// Fields of an opening scope record. A function's has SCOPE_FRAME in front of
// the word 0x1001 that ends it: a byte of the bits below, then the offset of
// PR's slot and the address past the stack switch, if the bits say so.
#define SCOPE_OPTIMIZED 1
#define SCOPE_SECTION 2
#define SCOPE_START 4
#define SCOPE_LENGTH 8
#define SCOPE_NESTED 12
#define SCOPE_FRAME 13
#define SCOPE_RECORD_BYTES 15

#define FRAME_SAVES_PR 0x80
#define FRAME_INTERRUPT 0x40
#define FRAME_SWITCHES_STACK 0x20

#define SCOPE_KIND (g_dbg_out_buf[0] & SHCASM_SCOPE_KIND_MASK)

// The tracker's scope that the writer is in. Each scope goes off its parent's
// list as it closes, so that the next one to open is always the first.
#define TRACKED_SCOPE (g_debug_scope_stack[g_debug_scope_depth])
#define ENTER_FIRST_CHILD()                                                    \
    {                                                                          \
        g_debug_scope_stack[g_debug_scope_depth + 1] = TRACKED_SCOPE->child;   \
        g_debug_scope_depth++;                                                 \
    }
#define LEAVE_SCOPE()                                                          \
    {                                                                          \
        g_debug_scope_stack[g_debug_scope_depth - 1]->child =                  \
            TRACKED_SCOPE->sibling;                                            \
        TRACKED_SCOPE = g_debug_scope_stack[g_debug_scope_depth - 1]->child;   \
        g_debug_scope_depth--;                                                 \
    }

// Open a scope that .db1 lacks, for the first child of the one the writer is
// in, and close it. length holds the bytes it covers.
#define OPEN_WRITERS_SCOPE(kind, length)                                       \
    {                                                                          \
        g_dbg_out_buf[0] = (kind);                                             \
        g_dbg_out_buf[SCOPE_OPTIMIZED] = (char)g_request->optimize;            \
        store_u16_big_endian(                                                  \
            &find_symbol_by_id(g_debug_function_label)->section_num,           \
            g_dbg_out_buf + SCOPE_SECTION);                                    \
        ENTER_FIRST_CHILD();                                                   \
        store_u32_big_endian(&TRACKED_SCOPE->start_addr,                       \
                             g_dbg_out_buf + SCOPE_START);                     \
        (length) = TRACKED_SCOPE->end_addr - TRACKED_SCOPE->start_addr;        \
        store_u32_big_endian(&(length), g_dbg_out_buf + SCOPE_LENGTH);         \
        g_dbg_out_buf[SCOPE_NESTED] = 1;                                       \
        store_u16_big_endian(&g_dbg_const_1001, g_dbg_out_buf + SCOPE_FRAME);  \
        append_object_record_bytes(g_dbg_out_buf, SCOPE_RECORD_BYTES,          \
                                   SHCASM_SYSROF_TAG_SCOPE);                   \
        SHCASM_END_RECORD_GROUP();                                             \
    }
#define CLOSE_WRITERS_SCOPE(kind)                                              \
    {                                                                          \
        LEAVE_SCOPE();                                                         \
        g_dbg_out_buf[0] = (char)((kind) | SHCASM_SCOPE_END);                  \
        append_object_record_bytes(g_dbg_out_buf, 1, SHCASM_SYSROF_TAG_SCOPE); \
        SHCASM_END_RECORD_GROUP();                                             \
    }

void SHC_CDECL emit_debug_block_record(void)
{
    short text_size;
    short aux_id;
    int pr_offset;
    int extra_len;
    char unused_name[256];
    int got;
    shc_cmn_section *each_sec;
    int found_close;
    int span;
    char closing_kind;

    g_dbg_out_buf[0] = *g_dbg_in_ptr++;
    g_dbg_out_buf[SCOPE_OPTIMIZED] = (char)g_request->optimize;
    if ((g_dbg_out_buf[0] & SHCASM_SCOPE_END) == 0) {
        if (SCOPE_KIND == SHCASM_SCOPE_FUNCTION && g_dbg_skip_func == 1) {
            found_close = 0;
            while (found_close == 0) {
                READ_DB1_RECORD(got);
                if ((g_dbg_in_buf[0] & SHCASM_SYSROF_TAG_MASK) ==
                    SHCASM_SYSROF_TAG_SYMBOL) {
                    text_size = (unsigned char)g_dbg_in_buf[DB1_HEAD_BYTES + 3];
                    if (text_size != 0) {
                        SHCASM_READ_BYTES(g_dbg_rec_input, unused_name,
                                          text_size);
                    }
                } else if ((g_dbg_in_buf[0] & SHCASM_SYSROF_TAG_MASK) ==
                               SHCASM_SYSROF_TAG_SCOPE &&
                           (g_dbg_in_buf[DB1_HEAD_BYTES] &
                            SHCASM_SCOPE_KIND_MASK) == SHCASM_SCOPE_FUNCTION) {
                    free_debug_symbol_table();
                    found_close = 1;
                }
            }
            return;
        }
        // Every scope counts, though with optimization most aren't written. A
        // live symbol's record gives the scope that declares it.
        g_dbg_block_index++;
        if (g_request->optimize == 0 || SCOPE_KIND == SHCASM_SCOPE_FILE ||
            SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
            if (SCOPE_KIND == SHCASM_SCOPE_FILE) {
                g_dbg_out_buf[SCOPE_SECTION] = 0;
                g_dbg_out_buf[SCOPE_SECTION + 1] = 0;
            } else {
                store_u16_big_endian(
                    &find_symbol_by_id(g_debug_function_label)->section_num,
                    g_dbg_out_buf + SCOPE_SECTION);
            }
            ENTER_FIRST_CHILD();
            store_u32_big_endian(&TRACKED_SCOPE->start_addr,
                                 g_dbg_out_buf + SCOPE_START);
            if (SCOPE_KIND == SHCASM_SCOPE_FILE) {
                span = 0;
                for (each_sec = g_request->section_list; each_sec != 0;
                     each_sec = each_sec->next) {
                    span = (int)((unsigned int)each_sec->sizes[SHCASM_CODE] +
                                 span);
                }
            } else {
                span = TRACKED_SCOPE->end_addr - TRACKED_SCOPE->start_addr;
            }
            store_u32_big_endian(&span, g_dbg_out_buf + SCOPE_LENGTH);
            g_dbg_out_buf[SCOPE_NESTED] = *g_dbg_in_ptr++;
            extra_len = 0;
            if (SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
                aux_id = find_symbol_by_id(g_debug_function_label)->aux_index;
                if ((g_aux_record_table[aux_id].flags & SHC_AUX_NO_PR_SAVE) ||
                    (g_aux_record_table[aux_id].flags & SHC_AUX_INTERRUPT)) {
                    g_dbg_out_buf[SCOPE_FRAME] = 0;
                    extra_len = 1;
                } else {
#if SHC_RELEASE >= 5104
                    short saved;
#endif
                    g_dbg_out_buf[SCOPE_FRAME] = (char)FRAME_SAVES_PR;
                    // PR lies below the general and floating registers. The
                    // entry pushes MACH, MACL, FPUL and FPSCR after it, so from
                    // R04 on they don't count. Before R04 they do, and each one
                    // saved puts the offset 4 bytes too low.
#if SHC_RELEASE >= 5104
                    saved = count_saved_registers(aux_id);
                    if (g_aux_record_table[aux_id].mac_mask & SHC_SAVE_MACH) {
                        saved--;
                    }
                    if (g_aux_record_table[aux_id].mac_mask & SHC_SAVE_MACL) {
                        saved--;
                    }
                    if (g_aux_record_table[aux_id].sys_mask & SHC_SAVE_FPUL) {
                        saved--;
                    }
                    if (g_aux_record_table[aux_id].sys_mask & SHC_SAVE_FPSCR) {
                        saved--;
                    }
                    pr_offset = -((saved + 1) * 4);
#else
                    pr_offset = -((count_saved_registers(aux_id) + 1) * 4);
#endif
                    store_u32_big_endian(&pr_offset,
                                         g_dbg_out_buf + SCOPE_FRAME + 1);
                    extra_len = 5;
                }
                if (g_aux_record_table[aux_id].flags & SHC_AUX_INTERRUPT) {
                    g_dbg_out_buf[SCOPE_FRAME] |= FRAME_INTERRUPT;
                    if (g_aux_record_table[aux_id].flags & SHC_AUX_SP_MASK) {
                        g_dbg_out_buf[SCOPE_FRAME] |= FRAME_SWITCHES_STACK;
                        SHCASM_READ_BYTES(g_dbg_prolog_stream,
                                          g_dbg_out_buf + SCOPE_FRAME +
                                              extra_len,
                                          SHCASM_DEBUG_ADDRESS_BYTES);
                        g_aux_record_table[aux_id].prolog_count--;
                        extra_len += SHCASM_DEBUG_ADDRESS_BYTES;
                    }
                }
            }
            store_u16_big_endian(g_dbg_in_ptr,
                                 g_dbg_out_buf + SCOPE_FRAME + extra_len);
            g_dbg_in_ptr += 2;
            g_dbg_out_ptr += extra_len + SCOPE_RECORD_BYTES;
            append_object_record_bytes(g_dbg_out_buf,
                                       extra_len + SCOPE_RECORD_BYTES, DB1_TAG);
        }
        if (SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
            emit_debug_prolog_records();
            if (g_request->optimize != 0) {
                OPEN_WRITERS_SCOPE(SHCASM_SCOPE_BLOCK, span);
            }
            if (g_dbg_tables_loaded == 0) {
                load_debug_symbol_tables();
                g_dbg_tables_loaded = 1;
            }
        }
    } else {
        g_dbg_block_index--;
        if (g_request->optimize != 0 && SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
            closing_kind = g_dbg_out_buf[0];
            emit_debug_live_range_records();
            CLOSE_WRITERS_SCOPE(SHCASM_SCOPE_BLOCK);
            g_dbg_out_buf[0] = closing_kind;
        }
        if (g_request->optimize == 0 || SCOPE_KIND == SHCASM_SCOPE_FILE ||
            SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
            LEAVE_SCOPE();
            g_dbg_out_ptr++;
        }
        // The originals make the same test again for the record. With one test
        // for both, every release is shorter, by 25 to 49 bytes.
        if (g_request->optimize == 0 || SCOPE_KIND == SHCASM_SCOPE_FILE ||
            SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
            append_object_record_bytes(g_dbg_out_buf, 1, DB1_TAG);
        }
        if (SCOPE_KIND == SHCASM_SCOPE_FUNCTION) {
            free_debug_symbol_table();
            free_debug_location_table();
            g_dbg_tables_loaded = 0;
        }
    }
}

void SHC_CDECL emit_debug_live_range_records(void)
{
    shcasm_debug_sym *sym;
    unsigned char name_count;
    short var_num;
    unsigned char char_no;
    int piece_end;
    int block_size;
    shcasm_debug_loc *loc;
    short lreg_id;

    while (TRACKED_SCOPE->child != 0) {
        OPEN_WRITERS_SCOPE(SHCASM_SCOPE_LIVE_BLOCK, block_size);
        for (;;) {
            SHCASM_READ_BYTES(g_dbg_live_stream, &var_num, 2);
            if (var_num == -1) {
                break;
            }
            SHCASM_READ_BYTES(g_dbg_live_stream, &lreg_id, 2);
            if (var_num > g_request->initial_symbol_count &&
                var_num <= g_request->symbol_count) {
                continue;
            }
            piece_end = 0;
            sym = g_debug_symbol_hash[var_num % SHCASM_DEBUG_HASH_SIZE];
            while (sym->sym_id != var_num) {
                sym = sym->next;
            }
            loc = g_debug_location_hash[lreg_id % SHCASM_DEBUG_HASH_SIZE];
            while (loc->logical_reg != lreg_id) {
                loc = loc->next;
            }
            g_dbg_out_buf[piece_end++] = sym->kind_bits;
            store_u16_big_endian(&sym->sym_id, g_dbg_out_buf + piece_end);
            piece_end += 2;
            append_object_record_bytes(g_dbg_out_buf, piece_end,
                                       SHCASM_SYSROF_TAG_SYMBOL);
            piece_end = 0;
            for (name_count = 0; sym->name[name_count] != 0; name_count++) {
            }
            g_dbg_out_buf[piece_end++] = (char)name_count;
            char_no = 0;
            while (name_count--) {
                g_dbg_out_buf[piece_end++] = sym->name[char_no++];
            }
            append_object_record_bytes(g_dbg_out_buf, piece_end,
                                       SHCASM_SYSROF_TAG_SYMBOL);
            piece_end = 0;
            store_u16_big_endian(&sym->block_idx, g_dbg_out_buf + piece_end);
            piece_end += 2;
            if (sym->kind_bits & SHCASM_DBG_HAS_LOCATION) {
                g_dbg_out_buf[piece_end++] = loc->loc_type;
                store_u32_big_endian(sym->size_bytes,
                                     g_dbg_out_buf + piece_end);
                piece_end += 4;
                if (loc->loc_type == SHCASM_LOC_FRAME_OFFSET) {
                    store_u32_big_endian(&loc->location.frame_offset,
                                         g_dbg_out_buf + piece_end);
                    piece_end += 4;
                } else {
                    // Unlike emit_debug_symbol_record, this names a DR register
                    // as an FR one in every release.
                    if (loc->location.reg_no < SHC_REG_FR0) {
                        g_dbg_out_buf[piece_end + 1] = 'R';
                        stock_sprintf(g_dbg_out_buf + piece_end + 2,
                                      g_str_fmt_d_0, loc->location.reg_no);
                        g_dbg_out_buf[piece_end] =
                            (char)((loc->location.reg_no >= 10) + 2);
                        piece_end += (loc->location.reg_no >= 10) + 3;
                    } else {
                        g_dbg_out_buf[piece_end + 1] = 'F';
                        g_dbg_out_buf[piece_end + 2] = 'R';
                        stock_sprintf(g_dbg_out_buf + piece_end + 3,
                                      g_str_fmt_d_1, loc->location.reg_no % 16);
                        g_dbg_out_buf[piece_end] =
                            (char)(((loc->location.reg_no % 16) >= 10) + 3);
                        piece_end += ((loc->location.reg_no % 16) >= 10) + 4;
                    }
                }
            }
            store_u16_big_endian(sym->file_bytes, g_dbg_out_buf + piece_end);
            piece_end += 2;
            store_u16_big_endian(sym->line_bytes, g_dbg_out_buf + piece_end);
            piece_end += 2;
            store_u16_big_endian(&g_dbg_const_1001, g_dbg_out_buf + piece_end);
            piece_end += 2;
            if (SHCASM_DBG_KIND(sym->kind_bits) == SHCASM_DBG_PARAMETER) {
                // Where the parameter arrives is in its own record.
                g_dbg_out_buf[piece_end++] = sym->ext->variadic;
                g_dbg_out_buf[piece_end++] = 0;
            }
            append_object_record_bytes(g_dbg_out_buf, piece_end,
                                       SHCASM_SYSROF_TAG_SYMBOL);
            SHCASM_END_RECORD_GROUP();
        }
        CLOSE_WRITERS_SCOPE(SHCASM_SCOPE_LIVE_BLOCK);
    }
}

void SHC_CDECL emit_debug_prolog_records(void)
{
    char encoded_id[2];
    short debug_id;
    char encoded_count[4];
    int entries_remaining;

    entries_remaining =
        g_aux_record_table[find_symbol_by_id(g_debug_function_label)->aux_index]
            .prolog_count;
    debug_id = (short)(g_debug_function_label - SHCASM_LAST_RUNTIME_SYMBOL);
    store_u16_big_endian(&debug_id, encoded_id);
    g_dbg_out_buf[0] = encoded_id[0];
    g_dbg_out_buf[1] = encoded_id[1];
    store_u32_big_endian(&entries_remaining, encoded_count);
    g_dbg_out_buf[2] = encoded_count[0];
    g_dbg_out_buf[3] = encoded_count[1];
    g_dbg_out_buf[4] = encoded_count[2];
    g_dbg_out_buf[5] = encoded_count[3];
    append_object_record_bytes(g_dbg_out_buf, 6, SHCASM_SYSROF_TAG_PROLOG);
    while (entries_remaining--) {
        SHCASM_READ_BYTES(g_dbg_prolog_stream, g_dbg_out_buf,
                          SHCASM_PROLOG_ENTRY_BYTES);
        append_object_record_bytes(g_dbg_out_buf, SHCASM_PROLOG_ENTRY_BYTES,
                                   SHCASM_SYSROF_TAG_PROLOG);
    }
    SHCASM_END_RECORD_GROUP();
}

// Put the counted name of register number at g_dbg_out_ptr: R0 to R15, FR0 to
// FR15 or DR0 to DR14. R10 takes every number past R15's for an FR
// register.
#if SHC_RELEASE == 5010
#define IS_GENERAL_REGISTER(number) ((number) < SHC_REG_FR0)
#define PUT_FLOAT_LETTERS(number)                                              \
    {                                                                          \
        g_dbg_out_ptr[1] = 'F';                                                \
        g_dbg_out_ptr[2] = 'R';                                                \
    }
#else
#define IS_GENERAL_REGISTER(number)                                            \
    ((number) >= SHC_REG_R0 && (number) <= SHC_REG_SP)
#define PUT_FLOAT_LETTERS(number)                                              \
    {                                                                          \
        if ((number) >= SHC_REG_FR0 && (number) <= SHC_REG_FR15) {             \
            g_dbg_out_ptr[1] = 'F';                                            \
            g_dbg_out_ptr[2] = 'R';                                            \
        } else if ((number) >= SHC_REG_DR0 && (number) <= SHC_REG_DR14) {      \
            g_dbg_out_ptr[1] = 'D';                                            \
            g_dbg_out_ptr[2] = 'R';                                            \
        }                                                                      \
    }
#endif
#define PUT_REGISTER_NAME(number, general_format, float_format)                \
    {                                                                          \
        if (IS_GENERAL_REGISTER(number)) {                                     \
            g_dbg_out_ptr[1] = 'R';                                            \
            stock_sprintf(g_dbg_out_ptr + 2, (general_format), (number));      \
            g_dbg_out_ptr[0] = (char)(((number) >= 10) + 2);                   \
            g_dbg_out_ptr += ((number) >= 10) + 3;                             \
        } else {                                                               \
            PUT_FLOAT_LETTERS(number);                                         \
            stock_sprintf(g_dbg_out_ptr + 3, (float_format), (number) % 16);   \
            g_dbg_out_ptr[0] = (char)((((number) % 16) >= 10) + 3);            \
            g_dbg_out_ptr += (((number) % 16) >= 10) + 4;                      \
        }                                                                      \
    }

// Copy a byte of the .db1 record, and set copied to it. VC6, in R04 to R13,
// steps g_dbg_in_ptr after it reloads the copy only where the step is a
// statement of its own. VC4 steps it before.
#if SHC_VC6
#define COPY_BYTE_TO(copied)                                                   \
    {                                                                          \
        *g_dbg_out_ptr = *g_dbg_in_ptr;                                        \
        (copied) = *g_dbg_out_ptr++;                                           \
        g_dbg_in_ptr++;                                                        \
    }
#else
#define COPY_BYTE_TO(copied)                                                   \
    {                                                                          \
        *g_dbg_out_ptr = *g_dbg_in_ptr++;                                      \
        (copied) = *g_dbg_out_ptr++;                                           \
    }
#endif

// Set entry to the assembler's symbol for the label ID asm_no, or null.
#define FIND_ASSEMBLER_ENTRY(entry)                                            \
    {                                                                          \
        (entry) = g_symbol_hash[asm_no % SHCASM_SYMBOL_HASH_SIZE];             \
        while ((entry) != 0 && (entry)->sym_id.id != asm_no) {                 \
            (entry) = (entry)->hash_next;                                      \
        }                                                                      \
    }

#define IS_EXTERN_AND_REFERENCED(entry)                                        \
    (((entry)->kind == SHC_AS_EXTERN_OBJECT ||                                 \
      (entry)->kind == SHC_AS_EXTERN_FUNCTION) &&                              \
     !((entry)->scope_flags & SHC_AS_UNREFERENCED))

// Whether a register holds the object that entry names.
#define IS_HELD_IN_REGISTER(entry)                                             \
    ((entry) != 0 &&                                                           \
     ((entry)->kind == SHC_AS_CONST_LABEL ||                                   \
      (entry)->kind == SHC_AS_DATA_LABEL ||                                    \
      (entry)->kind == SHC_AS_BSS_LABEL ||                                     \
      (entry)->kind == SHC_AS_EXTERN_OBJECT) &&                                \
     (entry)->reg_no != SHCASM_SYM_IN_MEMORY)

// Whether .db2 gives the location of a symbol: a parameter, or a variable in a
// register or the frame.
#define IS_LOCATED_BY_DB2(kind, loc_type)                                      \
    ((kind) == SHCASM_DBG_PARAMETER ||                                         \
     ((kind) == SHCASM_DBG_VARIABLE &&                                         \
      ((loc_type) == SHCASM_LOC_REGISTER ||                                    \
       (loc_type) == SHCASM_LOC_FRAME_OFFSET)))

// A word of the .db1 record, loaded a byte at a time. VC6, in R04 to R13,
// clears and decrements the whole longword around it.
// VC4 does so to the word.
typedef union shcasm_debug_word {
    short number;
#if SHC_VC6
    int wide;
    char bytes[4];
#define DEBUG_WORD_VALUE wide
#else
    char bytes[2];
#define DEBUG_WORD_VALUE number
#endif
} shcasm_debug_word;

// A parameter's last byte in its .db1 record, and the flag of a member that is
// a bit-field, whose offset in bits follows its size and offset in bytes.
#define DB1_VARIADIC 0x11
#define MEMBER_BIT_FIELD 0x80

// Copy a frame offset into home_fields, from at on.
#define COPY_FRAME_OFFSET(at, value)                                           \
    {                                                                          \
        home_fields[at] = (value).bytes[0];                                    \
        home_fields[(at) + 1] = (value).bytes[1];                              \
        home_fields[(at) + 2] = (value).bytes[2];                              \
        home_fields[(at) + 3] = (value).bytes[3];                              \
    }

// Set parameter_base to what a parameter's fields lie further on by.
#define SET_PARAMETER_BASE()                                                   \
    {                                                                          \
        if (home_fields[SHCASM_DB2_LOC_TYPE] == SHCASM_LOC_FRAME_OFFSET) {     \
            parameter_base = SHCASM_DB2_OFFSET_SHIFT;                          \
        } else {                                                               \
            parameter_base = 0;                                                \
        }                                                                      \
    }

// The size of a symbol, and the next byte of a parameter's fields. In R03,
// VC4.1 loads g_dbg_in_ptr between the store of g_dbg_out_ptr and its reload,
// and it does so only from the copies of the two pointers below and from the
// pointer to g_dbg_out_ptr.
#if SHC_VC4 && SHC_RELEASE == 5103
#define COPY_SYMBOL_SIZE()                                                     \
    {                                                                          \
        char *input;                                                           \
        char *output;                                                          \
        char **cursor = &g_dbg_in_ptr;                                         \
        memcpy(&input, cursor, sizeof input);                                  \
        memcpy(&output, &g_dbg_out_ptr, sizeof output);                        \
        store_u32_big_endian(input, output);                                   \
        g_dbg_in_ptr += 4;                                                     \
        g_dbg_out_ptr += 4;                                                    \
    }
#define PUT_PARAMETER_BYTE(value)                                              \
    {                                                                          \
        char **cursor = &g_dbg_out_ptr;                                        \
        *(*cursor)++ = (value);                                                \
    }
#else
#define COPY_SYMBOL_SIZE() COPY_LONG()
#define PUT_PARAMETER_BYTE(value) (*g_dbg_out_ptr++ = (value))
#endif

void SHC_CDECL emit_debug_symbol_record(void)
{
    int nameless;
    shcasm_debug_sym *current_symbol;
    shcasm_debug_word file_number;
    shcasm_sym_entry *assembler_entry;
    int added;
    char debug_kind;
    short name_size;
    // Unused. It takes its place in R26's and R28's stack frames.
    int unused_word;
    char with_storage;
    int parameter_base;
    int reg_num;
    shcasm_debug_word db2_halfword;
    short asm_no;
    // Where the symbol is, laid out as its .db2 entry is.
    char home_fields[256];
    short count_to_copy;
    char read_name[256];
    char location_mode;

    (void)unused_word;
#if !defined(_MSC_VER)
    // The original leaves both unset. It tests assembler_entry even where the
    // location's code has it look none up.
    assembler_entry = 0;
    location_mode = 0;
#endif
    if (g_dbg_nesting_depth == 0) {
        g_dbg_skip_emit = 0;
    }
    current_symbol = 0;
    added = 0;
    COPY_BYTE_TO(debug_kind);
    with_storage = (char)(debug_kind & SHCASM_DBG_HAS_LOCATION);
    debug_kind = (char)SHCASM_DBG_KIND(debug_kind);
    store_u16_big_endian(g_dbg_in_ptr, g_dbg_out_ptr);
    db2_halfword.DEBUG_WORD_VALUE = 0;
    db2_halfword.bytes[0] = g_dbg_in_ptr[0];
    db2_halfword.bytes[1] = g_dbg_in_ptr[1];
    asm_no = (short)(db2_halfword.number + SHCASM_LAST_RUNTIME_SYMBOL);
    if (debug_kind == SHCASM_DBG_FUNCTION && g_dbg_tables_loaded == 0) {
        g_debug_function_label = asm_no;
    }
    g_dbg_in_ptr += 2;
    g_dbg_out_ptr += 2;
    count_to_copy = (unsigned char)*g_dbg_in_ptr;
    if (with_storage != 0) {
        location_mode = g_dbg_in_ptr[1];
        if (debug_kind == SHCASM_DBG_FUNCTION &&
            (location_mode == SHCASM_LOC_GLOBAL ||
             location_mode == SHCASM_LOC_STATIC)) {
            g_dbg_skip_func = 0;
        }
        if (!IS_LOCATED_BY_DB2(debug_kind, location_mode)) {
            if (location_mode == SHCASM_LOC_GLOBAL ||
                location_mode == SHCASM_LOC_EXTERN) {
#if SHC_RELEASE == 5010
                assembler_entry = find_symbol_by_id(asm_no);
                if (location_mode == SHCASM_LOC_EXTERN &&
                    !IS_EXTERN_AND_REFERENCED(assembler_entry)) {
#else
                FIND_ASSEMBLER_ENTRY(assembler_entry);
                if (assembler_entry == 0) {
                    g_dbg_skip_emit = 1;
                    g_dbg_skip_func = 1;
                }
                if (location_mode == SHCASM_LOC_EXTERN &&
                    assembler_entry != 0 &&
                    !IS_EXTERN_AND_REFERENCED(assembler_entry)) {
#endif
                    g_dbg_skip_emit = 1;
                }
            } else if (location_mode == SHCASM_LOC_STATIC) {
                FIND_ASSEMBLER_ENTRY(assembler_entry);
                if (assembler_entry == 0) {
                    g_dbg_skip_emit = 1;
                    g_dbg_skip_func = 1;
                }
            }
            if (IS_HELD_IN_REGISTER(assembler_entry)) {
                g_dbg_skip_emit = 1;
            }
#if SHC_RELEASE >= 5031
            if (debug_kind == SHCASM_DBG_DWI_SYMBOL) {
                g_dbg_skip_emit = 1;
#if !defined(_MSC_VER)
                // The original writes through null for a symbol that the
                // assembler lacks.
                if (assembler_entry != 0)
#endif
                {
                    g_dwi_symbol_count++;
                    assembler_entry->scope_flags |= SHCASM_SYM_IN_DWI;
                }
            }
#endif
        }
    }
    APPEND_UNLESS_SKIPPED(DB1_TAG);
    g_dbg_out_ptr = g_dbg_out_buf;
    COPY_BYTE();
    name_size = count_to_copy;
    // The originals test count_to_copy twice. With an else in place of the
    // second test, every release differs.
    nameless = 0;
    if (count_to_copy == 0) {
        nameless = 1;
    }
    if (count_to_copy != 0) {
        SHCASM_READ_BYTES(g_dbg_rec_input, read_name, count_to_copy);
    }
    stock_strncpy(g_dbg_out_ptr, read_name, count_to_copy);
    g_dbg_out_ptr += count_to_copy;
    APPEND_UNLESS_SKIPPED(DB1_TAG);
    g_dbg_out_ptr = g_dbg_out_buf;
    store_u16_big_endian(&g_dbg_block_index, g_dbg_out_ptr);
    g_dbg_out_ptr += 2;
    if (with_storage != 0) {
        g_dbg_in_ptr++;
        if (IS_LOCATED_BY_DB2(debug_kind, location_mode)) {
            if (nameless == 0 && g_dbg_tables_loaded == 0 &&
                g_dbg_skip_func == 0) {
                load_debug_symbol_tables();
                g_dbg_tables_loaded = 1;
            }
            for (current_symbol = g_debug_symbol_hash[db2_halfword.number %
                                                      SHCASM_DEBUG_HASH_SIZE];
                 current_symbol != 0 &&
                 current_symbol->sym_id != db2_halfword.number;
                 current_symbol = current_symbol->next) {
            }
            if (current_symbol == 0) {
                current_symbol =
                    (shcasm_debug_sym *)pool_alloc(sizeof(shcasm_debug_sym));
                current_symbol->kind_bits =
                    (char)((debug_kind << 1) | SHCASM_DBG_HAS_LOCATION);
                current_symbol->sym_id = db2_halfword.number;
                current_symbol->loc_type = 0;
                current_symbol->next =
                    g_debug_symbol_hash[db2_halfword.number %
                                        SHCASM_DEBUG_HASH_SIZE];
                g_debug_symbol_hash[db2_halfword.number %
                                    SHCASM_DEBUG_HASH_SIZE] = current_symbol;
                added = 1;
            } else {
                added = 0;
            }
            if (name_size != 0) {
                current_symbol->name =
                    store_string_in_pool(name_size, read_name);
            }
            current_symbol->block_idx = g_dbg_block_index;
            // A prototype's parameter has no name and no .db2 entry. It goes
            // out at frame offset 0. Its last .db1 byte says whether it ends a
            // variadic function's parameters.
            if (nameless != 0) {
                home_fields[0] = 10;
                home_fields[SHCASM_DB2_KIND] = SHCASM_DBG_PARAMETER;
                home_fields[SHCASM_DB2_ID] = 0;
                home_fields[SHCASM_DB2_ID + 1] = 0;
                home_fields[SHCASM_DB2_LOC_TYPE] = SHCASM_LOC_FRAME_OFFSET;
                home_fields[SHCASM_DB2_LOCATION] = 0;
                home_fields[SHCASM_DB2_LOCATION + 1] = 0;
                home_fields[SHCASM_DB2_LOCATION + 2] = 0;
                home_fields[SHCASM_DB2_LOCATION + 3] = 0;
                home_fields[SHCASM_DB2_OFFSET_SHIFT + SHCASM_DB2_VARIADIC] =
                    g_dbg_in_buf[DB1_VARIADIC];
                home_fields[SHCASM_DB2_OFFSET_SHIFT +
                            SHCASM_DB2_INCOMING_FLAGS] = 0;
            } else {
                home_fields[SHCASM_DB2_LOC_TYPE] = current_symbol->loc_type;
                if (home_fields[SHCASM_DB2_LOC_TYPE] ==
                    SHCASM_LOC_FRAME_OFFSET) {
                    COPY_FRAME_OFFSET(SHCASM_DB2_LOCATION,
                                      current_symbol->location);
                } else if (home_fields[SHCASM_DB2_LOC_TYPE] ==
                           SHCASM_LOC_REGISTER) {
                    home_fields[SHCASM_DB2_LOCATION] =
                        current_symbol->location.reg_no;
                }
                if (debug_kind == SHCASM_DBG_PARAMETER) {
                    if (added == 0) {
                        SET_PARAMETER_BASE();
                        home_fields[parameter_base + SHCASM_DB2_VARIADIC] =
                            current_symbol->ext->variadic;
                        home_fields[parameter_base +
                                    SHCASM_DB2_INCOMING_FLAGS] =
                            current_symbol->ext->incoming_flags;
                        if (home_fields[parameter_base +
                                        SHCASM_DB2_INCOMING_FLAGS] &
                            SHCASM_HAS_INCOMING) {
                            if (home_fields[parameter_base +
                                            SHCASM_DB2_INCOMING_FLAGS] &
                                SHCASM_INCOMING_REGISTER) {
                                home_fields[parameter_base +
                                            SHCASM_DB2_INCOMING] =
                                    current_symbol->ext->incoming.reg_no;
                            } else {
                                COPY_FRAME_OFFSET(
                                    parameter_base + SHCASM_DB2_INCOMING,
                                    current_symbol->ext->incoming);
                            }
                        }
                    } else {
                        parameter_base = 0;
                        home_fields[SHCASM_DB2_VARIADIC] = 0;
                        home_fields[SHCASM_DB2_INCOMING_FLAGS] = 0;
                    }
                }
            }
            *g_dbg_out_ptr++ = home_fields[SHCASM_DB2_LOC_TYPE];
            // A symbol that .db2 lacks goes out with a size of 0.
            if (added == 0 || nameless == 1) {
                store_u32_big_endian(g_dbg_in_ptr, g_dbg_out_ptr);
            } else {
                g_dbg_out_ptr[0] = 0;
                g_dbg_out_ptr[1] = 0;
                g_dbg_out_ptr[2] = 0;
                g_dbg_out_ptr[3] = 0;
            }
            current_symbol->size_bytes[0] = g_dbg_in_ptr[0];
            current_symbol->size_bytes[1] = g_dbg_in_ptr[1];
            current_symbol->size_bytes[2] = g_dbg_in_ptr[2];
            current_symbol->size_bytes[3] = g_dbg_in_ptr[3];
            g_dbg_in_ptr += 4;
            g_dbg_out_ptr += 4;
            if (home_fields[SHCASM_DB2_LOC_TYPE] == SHCASM_LOC_FRAME_OFFSET) {
                store_u32_big_endian(home_fields + SHCASM_DB2_LOCATION,
                                     g_dbg_out_ptr);
                g_dbg_out_ptr += 4;
            } else if (home_fields[SHCASM_DB2_LOC_TYPE] ==
                       SHCASM_LOC_REGISTER) {
                reg_num = home_fields[SHCASM_DB2_LOCATION] & 0xff;
                PUT_REGISTER_NAME(reg_num, g_str_fmt_d_2, g_str_fmt_d_3);
            }
        } else if (IS_HELD_IN_REGISTER(assembler_entry)) {
            // g_dbg_skip_emit is set already, so this goes nowhere.
            *g_dbg_out_ptr++ = SHCASM_LOC_REGISTER;
            COPY_SYMBOL_SIZE();
            reg_num = assembler_entry->reg_no;
            PUT_REGISTER_NAME(reg_num, g_str_fmt_d_4, g_str_fmt_d_5);
        } else {
            *g_dbg_out_ptr++ = location_mode;
            COPY_SYMBOL_SIZE();
            if (location_mode == SHCASM_LOC_GLOBAL ||
                location_mode == SHCASM_LOC_STATIC) {
                FIND_ASSEMBLER_ENTRY(assembler_entry);
                if (assembler_entry == 0) {
                    g_dbg_out_ptr[-5] = 0; // The location code.
                } else {
                    store_u16_big_endian(&assembler_entry->section_num,
                                         g_dbg_out_ptr);
                    g_dbg_out_ptr += 2;
                    store_u32_big_endian(&assembler_entry->addr.value,
                                         g_dbg_out_ptr);
                    g_dbg_out_ptr += 4;
                }
            }
            if (location_mode == SHCASM_LOC_GLOBAL ||
                location_mode == SHCASM_LOC_EXTERN) {
                APPEND_UNLESS_SKIPPED(DB1_TAG);
                g_dbg_out_ptr = g_dbg_out_buf;
#if SHC_RELEASE != 5010
                if (assembler_entry != 0)
#endif
                {
                    g_dbg_out_ptr[1] = '_';
                    SHCASM_STRCPY(g_dbg_out_ptr + 2, assembler_entry->name);
                    g_dbg_out_ptr[0] =
                        (char)(SHCASM_STRLEN(assembler_entry->name) + 1);
                    g_dbg_out_ptr += SHCASM_STRLEN(assembler_entry->name) + 2;
                }
                APPEND_UNLESS_SKIPPED(DB1_TAG);
                g_dbg_out_ptr = g_dbg_out_buf;
            }
        }
    }
    if (debug_kind == SHCASM_DBG_MEMBER) {
        g_dbg_out_ptr[0] = g_dbg_in_ptr[0];
        store_u32_big_endian(g_dbg_in_ptr + 1, g_dbg_out_ptr + 1);
        store_u32_big_endian(g_dbg_in_ptr + 5, g_dbg_out_ptr + 5);
        if (g_dbg_out_ptr[0] & MEMBER_BIT_FIELD) {
            store_u32_big_endian(g_dbg_in_ptr + 9, g_dbg_out_ptr + 9);
            g_dbg_in_ptr += 4;
            g_dbg_out_ptr += 4;
        }
        g_dbg_in_ptr += 9;
        g_dbg_out_ptr += 9;
    } else if (debug_kind == SHCASM_DBG_ENUMERATOR) {
        COPY_BYTE_TO(count_to_copy);
        while (count_to_copy--) {
            COPY_BYTE();
        }
    }
    file_number.DEBUG_WORD_VALUE = 0;
    file_number.bytes[0] = g_dbg_in_ptr[0];
    file_number.bytes[1] = g_dbg_in_ptr[1];
    // .db1 numbers the source files from 1, and the object file from 0.
    file_number.DEBUG_WORD_VALUE--;
    if (current_symbol != 0) {
        current_symbol->file_bytes[0] = file_number.bytes[0];
        current_symbol->file_bytes[1] = file_number.bytes[1];
    }
    store_u16_big_endian(&file_number.number, g_dbg_out_ptr);
    g_dbg_in_ptr += 2;
    g_dbg_out_ptr += 2;
    if (current_symbol != 0) {
        current_symbol->line_bytes[0] = g_dbg_in_ptr[0];
        current_symbol->line_bytes[1] = g_dbg_in_ptr[1];
    }
    COPY_WORD();
    COPY_WORD();
    if (debug_kind == SHCASM_DBG_TAG) {
        COPY_BYTE();
    } else if (debug_kind == SHCASM_DBG_PARAMETER) {
        SET_PARAMETER_BASE();
        *g_dbg_out_ptr++ = home_fields[parameter_base + SHCASM_DB2_VARIADIC];
        PUT_PARAMETER_BYTE(
            home_fields[parameter_base + SHCASM_DB2_INCOMING_FLAGS]);
        if (home_fields[parameter_base + SHCASM_DB2_INCOMING_FLAGS] &
            SHCASM_HAS_INCOMING) {
            if (home_fields[parameter_base + SHCASM_DB2_INCOMING_FLAGS] &
                SHCASM_INCOMING_REGISTER) {
                reg_num =
                    home_fields[parameter_base + SHCASM_DB2_INCOMING] & 0xff;
                PUT_REGISTER_NAME(reg_num, g_str_fmt_d_6, g_str_fmt_d_7);
            } else {
                store_u32_big_endian(home_fields + parameter_base +
                                         SHCASM_DB2_INCOMING,
                                     g_dbg_out_ptr);
                g_dbg_out_ptr += 4;
            }
        }
    }
    APPEND_UNLESS_SKIPPED(DB1_TAG);
}

void SHC_CDECL emit_debug_array_type_record(void)
{
    int dimensions_left;

    store_u32_big_endian(g_dbg_in_ptr, g_dbg_out_ptr);
    g_dbg_in_ptr += 4;
    // As in COPY_BYTE_TO, VC6 steps g_dbg_in_ptr last, and VC4 first.
#if SHC_VC6
    g_dbg_out_ptr[4] = *g_dbg_in_ptr;
    dimensions_left = g_dbg_out_ptr[4];
    g_dbg_in_ptr++;
#else
    g_dbg_out_ptr[4] = *g_dbg_in_ptr++;
    dimensions_left = g_dbg_out_ptr[4];
#endif
    g_dbg_out_ptr += 5;
    while (dimensions_left--) {
        COPY_BYTE();
        COPY_BYTE();
        COPY_LONG();
        COPY_BYTE();
        COPY_LONG();
    }
    COPY_WORD();
    APPEND_UNLESS_SKIPPED(DB1_TAG);
}

// The base types whose record has the symbol number of a tag: a tagged type's,
// and one that SHCFRT doesn't write.
#define BASE_TYPE_10 10
#define BASE_TYPE_TAGGED 11

void SHC_CDECL emit_debug_base_type_record(void)
{
    g_dbg_out_buf[0] = *g_dbg_in_ptr++;
    store_u32_big_endian(g_dbg_in_ptr, g_dbg_out_buf + 1);
    g_dbg_in_ptr += 4;
    g_dbg_out_buf[5] = *g_dbg_in_ptr++;
    g_dbg_out_ptr += 6;
    if (g_dbg_out_buf[0] == BASE_TYPE_10 ||
        g_dbg_out_buf[0] == BASE_TYPE_TAGGED) {
        COPY_WORD();
    }
    COPY_WORD();
    APPEND_UNLESS_SKIPPED(DB1_TAG);
}

void SHC_CDECL emit_debug_simple_record(int tag)
{
    int kind;

    kind = tag & SHCASM_SYSROF_TAG_MASK;
    if (kind != SHCASM_SYSROF_TAG_POINTER_TYPE) {
        COPY_BYTE();
    }
    if (kind == SHCASM_SYSROF_TAG_POINTER_TYPE ||
        (g_dbg_out_buf[0] & SHCASM_SCOPE_END) == 0) {
        if (kind == SHCASM_SYSROF_TAG_FUNCTION_TYPE) {
            COPY_BYTE();
        }
        COPY_WORD();
    }
    APPEND_UNLESS_SKIPPED(tag);
    if (kind == SHCASM_SYSROF_TAG_TYPE) {
        if (g_dbg_out_buf[0] == 0) {
            g_dbg_nesting_depth++;
        } else if (--g_dbg_nesting_depth == 0) {
            g_dbg_skip_emit = 0;
        }
    }
}

void SHC_CDECL emit_debug_line_number_records(void)
{
    char call_count_bytes[2];
    unsigned short lines_left;
    short calls_left;

    lines_left = g_dbg_line_entry_count;
    store_u16_big_endian(&g_dbg_line_entry_count, g_dbg_out_buf);
    append_object_record_bytes(g_dbg_out_buf, 2, SHCASM_SYSROF_TAG_LINES);
    while (lines_left--) {
        SHCASM_READ_BYTES(g_dbg_line_stream, g_dbg_out_buf,
                          SHCASM_LINE_ENTRY_BYTES);
        call_count_bytes[0] = g_dbg_out_buf[SHCASM_LINE_CALL_COUNT_OFFSET];
        call_count_bytes[1] = g_dbg_out_buf[SHCASM_LINE_CALL_COUNT_OFFSET + 1];
        store_u16_big_endian(call_count_bytes, &calls_left);
        append_object_record_bytes(g_dbg_out_buf, SHCASM_LINE_ENTRY_BYTES,
                                   SHCASM_SYSROF_TAG_LINES);
        while (calls_left--) {
            SHCASM_READ_BYTES(g_dbg_line_stream, g_dbg_out_buf,
                              SHCASM_DEBUG_ADDRESS_BYTES);
            append_object_record_bytes(g_dbg_out_buf,
                                       SHCASM_DEBUG_ADDRESS_BYTES,
                                       SHCASM_SYSROF_TAG_LINES);
        }
    }
    store_u16_big_endian(&g_dbg_const_1001, g_dbg_out_buf);
    append_object_record_bytes(g_dbg_out_buf, 2, SHCASM_SYSROF_TAG_LINES);
}
