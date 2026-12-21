// From R04 the loader includes these definitions to keep the string
// block private to that translation unit.
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

#if SHC_RELEASE < 5104 || defined(SHCPEP_ASA_LOADER)

#define STRING_BLOCK_BYTES 256

void SHC_CDECL read_asa_bytes(void *buf, int len)
{
    if (read_file_bytes(g_asa_fp, buf, len) == -1) {
        report_compiler_message(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    }
}

char *SHC_CDECL read_asa_counted_string(void)
{
    unsigned char len;
    char *text = 0;

    read_asa_bytes(&len, 1);
    if (len != 0) {
        // VC4.1 and VC6 add the length and NUL to the current address.
        // Testing the room left gives a subtraction. Native builds
        // use it to keep the arithmetic within the block.
#if SHC_VC4 || SHC_VC6
        if (g_asa_str_base == 0 || g_asa_str_cur + len + 1 > g_asa_str_end) {
#else
        if (g_asa_str_base == 0 || g_asa_str_end - g_asa_str_cur <= len) {
#endif
            g_asa_str_base = stock_malloc(STRING_BLOCK_BYTES);
            if (g_asa_str_base == 0) {
                report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
            }
            g_asa_str_cur = g_asa_str_base;
            g_asa_str_end = g_asa_str_base + STRING_BLOCK_BYTES;
        }
        text = g_asa_str_cur;
        read_asa_bytes(text, len);
        g_asa_str_cur += len;
        *g_asa_str_cur++ = '\0';
    }
    return text;
}

shcpep_symbol *SHC_CDECL find_symbol_record(short labno)
{
    shcpep_symbol *sym;

    sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
    while (sym != 0 && sym->labno != labno) {
        sym = sym->hash_next;
    }
    return sym;
}

shcpep_symbol *SHC_CDECL create_symbol_record(char kind, unsigned char flags,
                                              short labno)
{
    shcpep_sym_block *block;
    shcpep_symbol *sym;
    shcpep_symbol *tail;
    shcpep_symbol **bucket;

    if (g_sym_block_head == 0) {
        block = stock_malloc(sizeof(*block));
        g_sym_block_head = block;
        if (block == 0) {
            report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
        }
        memset(block, 0, sizeof(*block));
    } else {
        block = g_sym_block_head;
        while (block->next != 0) {
            block = block->next;
        }
        if (block->count >= SHCPEP_SYMBOLS_PER_BLOCK) {
            block->next = stock_malloc(sizeof(*block));
            if (block->next == 0) {
                report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
            }
            block = block->next;
            memset(block, 0, sizeof(*block));
        }
    }
    sym = &block->syms[block->count];
    sym->kind = kind;
    sym->flags = flags;
    sym->labno = labno;
    bucket = &g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
    if (*bucket != 0) {
        tail = *bucket;
        while (tail->hash_next != 0) {
            tail = tail->hash_next;
        }
        tail->hash_next = sym;
    } else {
        *bucket = sym;
    }
    block->count++;
    g_sym_block_head->total_count++;
    return sym;
}
#endif
