// The tables made, grown and freed, the block copy they grow by, and the
// big-endian reads and writes of the record formats.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

#define BANK_BITS 0xff0000UL // Bits 16 to 23, an address's 64 KiB bank.

void SHC_CDECL free_tables(void)
{
    int i;
    for (i = 0; i < LNK_TABLE_COUNT; ++i) {
        if (g_tables[i].data) {
            stock_free(g_tables[i].data);
        }
    }
#if SHC_VC4
    // R10's original loads g_start_records for the test and again for
    // stock_free. The volatile read keeps VC4.1 from sharing the load.
    if (*(lnk_start_record *volatile *)&g_start_records) {
#else
    if (g_start_records) {
#endif
        stock_free(g_start_records);
    }
}

void SHC_CDECL initialize_tables(void)
{
    int i;

    for (i = 0; i < LNK_TABLE_COUNT; ++i) {
        g_layout[i].quantum = g_table_quantum[i];
        g_layout[i].stride = g_table_stride[i];
        g_layout[i].bytes = 0;
    }
#if !defined(_MSC_VER)
    // lnk_output_section's program pointer widens its record on 64-bit hosts.
    g_layout[LNK_OUTPUT_SECTIONS].quantum =
        (g_table_quantum[LNK_OUTPUT_SECTIONS] /
         g_table_stride[LNK_OUTPUT_SECTIONS]) *
        (int)sizeof(lnk_output_section);
    g_layout[LNK_OUTPUT_SECTIONS].stride = (int)sizeof(lnk_output_section);
#endif
    for (i = 0; i < LNK_TABLE_COUNT; ++i) {
        g_tables[i].blocks = 0;
        g_tables[i].data = 0;
        g_tables[i].capacity = 0;
        g_tables[i].count = 0;
#if !defined(_MSC_VER)
        lnk_bind_table(i);
#endif
    }
    // R26's original makes the -1 stores and the first three memsets below
    // ahead of these flags, and R10's where they stand. VC5.0 builds R26's
    // code alike from either place. VC4.1 builds R10's only from where they
    // stand. Moved ahead of the flags, they make it keep -1 in EDX, where
    // R10 keeps 0 in EDX and -1 in ESI.
    g_input_seen = 0;
    g_field_width = 0;
    g_banked_address = 0;
    g_autopage = 0;
    g_form = 0;
    g_debug = 0;
    g_cpu_seen = 0;
    g_rename_seen = 0;
    g_delete_seen = 0;
    g_print_mode = 0;
    g_entry_seen = 0;
    g_entry_id = -1;
    g_print_id = -1;
    g_output_id = -1;
    g_library_mode = 0;
    g_udf = 0;
    g_echo = 0;
    g_output_mode = 0;
    g_exclude = 0;
    g_saved_edit_count = 0;
    g_ref_head = -1;
    g_record_file = 0;
    g_object_file = 0;
    g_check_section = 0;
    g_align_section = 0;
    g_cpucheck = 0;
    g_udfcheck = 0;
    g_unresolved = 0;
    g_directory_seen = 0;
    g_enable_sdebug = 0;
    g_last_error = 0;
    g_record_bytes = 0;
    g_format_seen = 0;
    g_format = LNK_FORMAT_SYSROF;
    g_rof_formats = 0;
    g_debug_format = 0;
    g_saved_output_id = -1;
    g_fsymbol = 0;
    g_elf_endian = 0;
    g_program_padding = 0;
    memset(g_library_data, 0, 256);
    memset(g_library_heads, -1, sizeof(g_library_heads));
    memset(g_symbol_buckets, -1, sizeof(g_symbol_buckets));
    memset(g_library_date, 0, DATE_SIZE);
    memset(g_index_key, 0, INDEX_KEY_SIZE);
    g_start_records = 0;
    g_start_record_count = 0;
    g_start_capacity = 0;
}

void SHC_CDECL write_be16(unsigned char **cursor, int value)
{
    **cursor = (unsigned char)(value >> 8);
    (*cursor)++;
    **cursor = (unsigned char)value;
    (*cursor)++;
}

void SHC_CDECL write_be32(unsigned char **cursor, int value)
{
    **cursor = (unsigned char)((unsigned int)value >> 24);
    (*cursor)++;
    **cursor = (unsigned char)(value >> 16);
    (*cursor)++;
    **cursor = (unsigned char)(value >> 8);
    (*cursor)++;
    **cursor = (unsigned char)value;
    (*cursor)++;
}

#if !SHC_VC5
// Return the first offset from old where count / 2 bytes stay in one 64 KiB
// bank. The table's count is set to end after them. count is twice the
// string's length, so the string fits in what resize_table reserved.
static SHC_INLINE int place_string(int table, int count, int old)
{
    unsigned int done;
    unsigned int start, end;
    unsigned char *p;

    count /= 2;
    p = g_tables[table].data;
    done = 0;
    do {
        start = old + (unsigned int)(unsigned long)p;
        end = start + count - 1;
        if ((start ^ end) & BANK_BITS) {
            ++old;
        } else {
            done = 1;
            g_tables[table].count = old + count;
        }
    } while (!done);
    return old;
}
#endif

int SHC_CDECL resize_table(int table, int count)
{
#if SHC_VC4
    int blocks;
    char code[4];
    unsigned char *p, *new_data;
    int need, old;
    // R10's original multiplies table by 12 once, with LEA and SHL, for the
    // addresses of g_layout[table]'s fields. Without the volatile, VC4.1
    // multiplies it by 4 in two LEAs instead.
    int *volatile stride;
#elif SHC_VC5
    char code[4];
    int old, blocks, done, length;
    unsigned char *p;
    unsigned int start, end;
#else
    char code[4];
    int old, blocks;
    unsigned char *p;
#endif

    // The program error's text, 101, for a shrink below 0. The originals
    // build it on the stack at each call.
    code[0] = '1';
    code[1] = '0';
    code[2] = '1';
    code[3] = 0;
    if (count > 0) {
        if (!g_tables[table].blocks) {
#if SHC_VC4
            int quantum;
#endif
            old = 0;
            blocks = 1;
#if SHC_VC4
            // need and quantum serve only the loop. R10's original makes the
            // test CMP EDX,ECX and JLE. From need > quantum, VC4.1 makes it
            // CMP ECX,EDX and JGE.
            need = g_layout[table].stride * count;
            quantum = g_layout[table].quantum;
            if (g_layout[table].stride * count > g_layout[table].quantum) {
                do {
                    ++blocks;
                } while (blocks * quantum < need);
            }
#else
            while (blocks * g_layout[table].quantum <
                   count * g_layout[table].stride) {
                ++blocks;
            }
#endif
            g_layout[table].bytes = blocks * g_layout[table].quantum;
            p = (unsigned char *)stock_malloc(g_layout[table].bytes);
            if (!p) {
                report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                fatal_exit();
            }
            g_tables[table].blocks = (short)blocks;
            g_tables[table].data = p;
            if (!table) {
                g_saved_strings = 0;
            }
            g_tables[table].capacity =
                g_layout[table].bytes / g_layout[table].stride;
            g_tables[table].count += count;
        } else {
            if (!table) {
                count *= 2;
            }
            old = g_tables[table].count;
#if SHC_VC4
            // VC4.1 builds R10's growth only from this arm. From the other,
            // it multiplies table by 4 in two LEAs, as it does without the
            // volatile stride. It reads the string table for g_saved_strings
            // through its absolute address, where R10's original indexes
            // g_tables with ESI. It also swaps EDI and EDX in place_string's
            // search below.
            g_tables[table].count += count;
            if (g_tables[table].capacity < g_tables[table].count) {
                blocks = 1;
                stride = &g_layout[table].stride;
                while (g_tables[table].count * g_layout[table].stride >
                       g_layout[table].quantum * blocks +
                           g_layout[table].bytes) {
                    ++blocks;
                }
                new_data = (unsigned char *)stock_malloc(
                    g_layout[table].bytes + g_layout[table].quantum * blocks);
                if (!new_data) {
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                }
                copy_block(g_tables[table].data, new_data,
                           g_layout[table].bytes);
                if (!table) {
                    unsigned char *saved = g_saved_strings;

                    if (saved) {
                        stock_free(saved);
                    }
                    g_saved_strings = g_tables[table].data;
                } else {
                    stock_free(g_tables[table].data);
                }
                g_tables[table].data = new_data;
                g_layout[table].bytes += blocks * g_layout[table].quantum;
                g_tables[table].capacity = g_layout[table].bytes / *stride;
            }
#else
            g_tables[table].count += count;
            if (g_tables[table].count > g_tables[table].capacity) {
                blocks = 1;
                while (g_layout[table].bytes +
                           blocks * g_layout[table].quantum <
                       g_tables[table].count * g_layout[table].stride) {
                    ++blocks;
                }
                p = (unsigned char *)stock_malloc(
                    g_layout[table].bytes + blocks * g_layout[table].quantum);
                if (!p) {
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                }
                copy_block(g_tables[table].data, p, g_layout[table].bytes);
                if (!table) {
                    if (g_saved_strings) {
                        stock_free(g_saved_strings);
                    }
                    g_saved_strings = g_tables[LNK_STRING_TABLE].data;
                } else {
                    stock_free(g_tables[table].data);
                }
                g_tables[table].data = p;
                g_layout[table].bytes += blocks * g_layout[table].quantum;
                g_tables[table].capacity =
                    g_layout[table].bytes / g_layout[table].stride;
            }
#endif
            if (!table) {
#if SHC_VC5
                // R26 makes place_string's search in line, where count, no
                // longer needed, holds the data's address. VC5.0 makes R26's
                // code only while the search reuses count.
                length = count / 2;
                done = 0;
                count = (int)(unsigned long)g_tables[table].data;
                do {
                    start = (unsigned int)count + old;
                    end = start + length - 1;
                    if ((start ^ end) & BANK_BITS) {
                        ++old;
                    } else {
                        g_tables[LNK_STRING_TABLE].count = old + length;
                        done = 1;
                    }
                } while (!done);
#else
                old = place_string(table, count, old);
#endif
            }
        }
    } else {
        if (count + g_tables[table].count < 0) {
            report_error(LNK_PROGRAM_ERROR, code, 0, 0);
            fatal_exit();
#if !defined(_MSC_VER)
            // fatal_exit doesn't return, which its prototype can't say.
            // The native build returns here rather than read old unset.
            return 0;
#endif
        } else {
            old = g_tables[table].count;
            g_tables[table].count = old + count;
        }
    }
#if !defined(_MSC_VER)
    lnk_bind_table(table);
#endif
    return old;
}

void SHC_CDECL copy_block(const void *src, void *dest, int size)
{
#if SHC_VC5
    // VC5.0 builds R26's tail copy only through next, which steps i before the
    // copy. With dest[i] = src[i], VC5.0 steps one pointer and addresses the
    // other by its offset from the first. R10's arm makes VC5.0 step both
    // pointers.
    int i, offset, next;

    // As in R10, a word may start on a 2-byte boundary.
    if (!((unsigned long)src & 1) && !((unsigned long)dest & 1)) {
        for (i = 0; i < size / 4; ++i) {
            int word = *(const int *)src;

            *(int *)dest = word;
            dest = (unsigned char *)dest + 4;
            src = (const unsigned char *)src + 4;
        }
        // The loop makes this test too. Both originals make it twice. Without
        // it here, R26's function is 1 byte shorter, and R10's 8.
        if (size & 3) {
            i = 0;
            while (i < size % 4) {
                next = i + 1;
                i = next;
                ((unsigned char *)dest)[next - 1] =
                    ((const unsigned char *)src)[next - 1];
            }
        }
    } else {
        // VC5.0 keeps the original's indexed byte loop only while offset and
        // next are separate locals. Indexed by next - 1, the loop makes it
        // save EDI and walk one buffer through an offset from the other.
        i = 0;
        while (i < size) {
            next = i + 1;
            offset = next - 1;
            ((unsigned char *)dest)[offset] =
                ((const unsigned char *)src)[offset];
            ++i;
        }
    }
#else
    // VC4.1 builds R10's tail copy only by stepping both pointers, with DEC
    // and JNE. R26's arm makes it index both buffers and reserve a stack
    // slot.
    const unsigned char *source = src;
    int i;
    unsigned char *target = dest;

    // Words move wherever neither address is odd, so a word may start on a
    // 2-byte boundary. The native build moves each through memcpy, which
    // allows that on any host.
    if (!((unsigned long)source & 1) && !((unsigned long)target & 1)) {
        for (i = 0; i < size / 4; ++i) {
#if !defined(_MSC_VER)
            unsigned char word[4];

            memcpy(word, source, 4);
            memcpy(target, word, 4);
#else
            int word = *(const int *)source;
            *(int *)target = word;
#endif
            source += 4;
            target += 4;
        }
        // Tested twice, as in R26's arm.
        if (size & 3) {
            for (i = 0; i < size % 4; ++i) {
                *target++ = *source++;
            }
        }
    } else {
        for (i = 0; i < size; ++i) {
            *target++ = *source++;
        }
    }
#endif
}

unsigned int SHC_CDECL read_be32(const unsigned char **cursor)
{
    unsigned int value = 0;
    unsigned short i;
    const unsigned char *p = *cursor;

    for (i = 0; i < 3; i++) {
        value += p[i];
        value <<= 8;
    }
    value += p[3];
    *cursor += 4;
    return value;
}

unsigned short SHC_CDECL read_be16(const unsigned char **cursor)
{
#if SHC_VC5
    // VC5.0 builds R26's code only from the masked chars, with MOV and AND
    // 0xFF. The shorts make it use MOVZX.
    signed char high = (*cursor)[0];
    signed char low = (*cursor)[1];
    unsigned int value = ((high & 0xff) << 8) + (low & 0xff);
#else
    // VC4.1 builds R10's read only from unsigned shorts, with MOVZX into AX
    // and SI and a 16-bit add. R26's masked chars make it clear EAX and EBX
    // with XOR, load AL and BL, and add in 32 bits.
    unsigned short high = (*cursor)[0];
    unsigned short low = (*cursor)[1];
    unsigned short value = (high << 8) + low;
#endif

    *cursor += 2;
    return value;
}
