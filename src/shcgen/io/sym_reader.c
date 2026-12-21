// Reads SYM, the symbol file SHCFRT writes. read_symbol_table takes the
// records in the file's order, and the functions below it read what follows a
// function's or a scope's fixed fields. lookup_builtin_function_id tells the
// builtins among the external functions.
#include "shcgen_addr.h"
#include "shcgen_crt.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_sym_io.h"

void SHC_CDECL read_symbol_table(void)
{
    unsigned char sym_type;
    signed char storage_class;
    short unused_internal_number;
    short sym_index;
    int aggregate_size;
    shcgen_label_ref *ref;

#define SYMBOL g_symbol_table[sym_index]
#define TABLE_BYTES                                                            \
    ((unsigned int)((g_request->symbol_count + SHCGEN_SYMBOL_BIAS + 1) *       \
                    (int)sizeof *g_symbol_table))
    g_function_count = 0;
    g_symbol_table = stock_malloc(TABLE_BYTES);
    if (g_symbol_table == 0) {
        report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
    }
    zero_words(g_symbol_table, (int)(TABLE_BYTES >> 2));
#undef TABLE_BYTES
    // Records run to the end of SYM, and no record's number is checked against
    // symbol_count. An entry no record names stays zeroed.
    while (read_count_or_fail(&sym_index, 2, g_sym_file) != 0) {
        read_bytes_or_fail(&storage_class, 1, g_sym_file);
        sym_index = (short)(sym_index + SHCGEN_SYMBOL_BIAS);
        // flags keeps any SHCGEN_SYM_REFERENCED that an interrupt function
        // read earlier set on its stack symbol.
        SYMBOL.flags |= SHCGEN_SYM_PRESENT;
        SYMBOL.sclass = storage_class;
        // These four classes carry SHCFRT's internal number before the
        // name. SHCGEN picks the entry by symbol number and never uses
        // the internal one.
        if (storage_class == SHCGEN_SCLASS_FILE_STATIC ||
            storage_class == SHCGEN_SCLASS_BLOCK_STATIC ||
            storage_class == SHCGEN_SCLASS_STRING ||
            storage_class == SHCGEN_SCLASS_LABEL) {
            read_bytes_or_fail(&unused_internal_number, 2, g_sym_file);
        }
        SYMBOL.name = read_symbol_name();
        read_bytes_or_fail(&sym_type, 1, g_sym_file);
        SYMBOL.type = sym_type;
        if ((sym_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
            (sym_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
            read_bytes_or_fail(&aggregate_size, 4, g_sym_file);
            SYMBOL.info.size = aggregate_size;
        }
        read_bytes_or_fail(&SYMBOL.has_initializer, 1, g_sym_file);
        read_bytes_or_fail(&SYMBOL.sym_flags, 1, g_sym_file);
        read_bytes_or_fail(&SYMBOL.attr, 1, g_sym_file);
#if SHC_RELEASE >= 5101
        read_bytes_or_fail(&SYMBOL.extra_flags, 1, g_sym_file);
#endif
        read_bytes_or_fail(&SYMBOL.section_id, 2, g_sym_file);
        read_bytes_or_fail(&SYMBOL.reg, 1, g_sym_file);

        if ((sym_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FUNCTION) {
            if (storage_class == SHCGEN_SCLASS_GLOBAL ||
                storage_class == SHCGEN_SCLASS_FILE_STATIC) {
                read_function_info(&SYMBOL);
            } else {
                SYMBOL.info.builtin_id =
                    lookup_builtin_function_id(SYMBOL.name);
                if (SYMBOL.info.builtin_id != 0) {
                    SYMBOL.flags |= SHCGEN_SYM_BUILTIN;
                }
            }
        } else if ((storage_class == SHCGEN_SCLASS_GLOBAL ||
                    storage_class == SHCGEN_SCLASS_FILE_STATIC) &&
                   SYMBOL.name != 0 &&
                   is_unreserved_symbol_name(sym_index) == 0) {
            report_stage_message(SHCGEN_MSG_RESERVED_NAME, 1, 0, 0,
                                 SYMBOL.name);
        }
        if (storage_class == SHCGEN_SCLASS_SCOPE) {
            read_scope_info(&SYMBOL);
        } else if (storage_class == SHCGEN_SCLASS_STRING) {
            read_bytes_or_fail(&SYMBOL.detail.string_length, 4, g_sym_file);
        }
        // reg is the register #pragma global_register gives the symbol, or
        // -1 for none. Without one the symbol gets a direct memory operand
        // on its own label. The operand has no GBR base marker, even in $G0
        // or $G1.
        if (storage_class == SHCGEN_SCLASS_STRING ||
            storage_class == SHCGEN_SCLASS_FILE_STATIC ||
            storage_class == SHCGEN_SCLASS_BLOCK_STATIC ||
            storage_class == SHCGEN_SCLASS_GLOBAL ||
            storage_class == SHCGEN_SCLASS_EXTERN) {
            // This entry is SYMBOL, but the originals index it again through
            // abs(). With SYMBOL, VC4.1's function has 1105 bytes, not 1124, in
            // R26. VC6's function has 1168, not 1201.
            if (g_symbol_table[SHCGEN_ABS_INDEX((int)sym_index)].reg != -1) {
                fill_ea(&SYMBOL.storage, SHC_EA_REG,
                        g_symbol_table[SHCGEN_ABS_INDEX((int)sym_index)].reg,
                        -1, 0, 0, 0);
            } else {
                ref = alloc_zeroed((int)sizeof *ref);
                if (ref == 0) {
                    report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
                    continue;
                }
                fill_label_ref(ref, sym_index, 0);
                fill_ea(&SYMBOL.storage, SHCGEN_EA_DIRECT_MEMORY, -1, -1, 0, 0,
                        ref);
            }
        }
    }
    g_request->aux_count = (int)g_function_count;
#undef SYMBOL
}

void SHC_CDECL read_function_info(shcgen_sym_entry *sym)
{
    int unused_return_size;

    sym->func_index = g_function_count++;
    read_bytes_or_fail(&sym->ret_type, 1, g_sym_file);
    if ((sym->ret_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) {
        read_bytes_or_fail(&unused_return_size, 4, g_sym_file);
    }
    read_bytes_or_fail(&sym->prototype_count, 1, g_sym_file);
    sym->info.params = read_parameter_list();
    sym->detail.labels = read_function_label_list();
    sym->interrupt = read_interrupt_options(sym);
}

// The bytes of the blocks, of slots numbers each, that hold count numbers.
#define BLOCK_BYTES(count, slots, blocks)                                      \
    ((unsigned int)(((count) + ((slots) - 1)) / (slots)) *                     \
     (unsigned int)sizeof *(blocks))

shcgen_param_block *SHC_CDECL read_parameter_list(void)
{
    shcgen_param_block *blocks;
    unsigned char remaining;
    int block_count;
    int slot;

    blocks = 0;
    read_bytes_or_fail(&remaining, 1, g_sym_file);
    if (remaining != 0) {
        slot = 0;
        // The frame allocator fills state and home later.
        blocks = stock_malloc(
            BLOCK_BYTES(remaining, SHCGEN_PARAM_BLOCK_SLOTS, blocks));
        if (blocks == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        } else {
            zero_words(blocks,
                       (int)(BLOCK_BYTES((unsigned int)remaining,
                                         SHCGEN_PARAM_BLOCK_SLOTS, blocks) /
                             sizeof(unsigned int)));
            block_count = 0;
            while (remaining != 0) {
                for (slot = 0; (unsigned int)slot < SHCGEN_PARAM_BLOCK_SLOTS &&
                               remaining != 0;
                     remaining--, slot++) {
                    read_bytes_or_fail(&blocks[block_count].symno[slot], 2,
                                       g_sym_file);
                    blocks[block_count].symno[slot] =
                        (short)(blocks[block_count].symno[slot] +
                                SHCGEN_SYMBOL_BIAS);
                    read_bytes_or_fail(&blocks[block_count].address_taken[slot],
                                       1, g_sym_file);
                    if (blocks[block_count].address_taken[slot] != 0) {
                        g_symbol_table[blocks[block_count].symno[slot]].flags |=
                            SHCGEN_SYM_ADDRESS_TAKEN;
                    }
                }
                block_count++;
            }
            block_count--;
            if ((unsigned int)slot < SHCGEN_PARAM_BLOCK_SLOTS) {
                blocks[block_count].symno[slot] = -1;
            }
            for (slot = 0; slot < block_count; slot++) {
                blocks[slot].next = &blocks[slot + 1];
            }
        }
    }
    return blocks;
}

shcgen_label_block *SHC_CDECL read_function_label_list(void)
{
    shcgen_label_block *blocks;
    short remaining;
    int block;
    int slot;
    int i;

    blocks = 0;
    read_bytes_or_fail(&remaining, 2, g_sym_file);
    if (remaining != 0) {
        slot = 0;
        blocks = stock_malloc(
            BLOCK_BYTES(remaining, SHCGEN_LABEL_BLOCK_SLOTS, blocks));
        if (blocks == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        } else {
            zero_words(
                blocks,
                (int)(BLOCK_BYTES(remaining, SHCGEN_LABEL_BLOCK_SLOTS, blocks) /
                      sizeof(unsigned int)));
            block = 0;
            while (remaining != 0) {
                for (slot = 0; (unsigned int)slot < SHCGEN_LABEL_BLOCK_SLOTS &&
                               remaining != 0;
                     remaining--, slot++) {
                    read_bytes_or_fail(&blocks[block].symno[slot], 2,
                                       g_sym_file);
                    blocks[block].symno[slot] =
                        (short)(blocks[block].symno[slot] + SHCGEN_SYMBOL_BIAS);
                }
                block++;
            }
            block--;
            if ((unsigned int)slot < SHCGEN_LABEL_BLOCK_SLOTS) {
                blocks[block].symno[slot] = -1;
            }
            for (i = 0; i < block; i++) {
                blocks[i].next = &blocks[i + 1];
            }
        }
    }
    return blocks;
}

shcgen_interrupt_options *SHC_CDECL
read_interrupt_options(const shcgen_sym_entry *sym)
{
    shcgen_interrupt_options *interrupt;

    interrupt = 0;
    if ((sym->sym_flags & SHCGEN_SYMFLAG_INTERRUPT) != 0) {
        interrupt = stock_malloc(sizeof *interrupt);
        if (interrupt == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        } else {
            zero_words(interrupt,
                       (int)(sizeof *interrupt / sizeof(unsigned int)));
            read_bytes_or_fail(&interrupt->flags, 1, g_sym_file);
            if ((interrupt->flags & SHCGEN_INTR_SP) != 0) {
                if ((interrupt->flags & SHCGEN_INTR_SP_SYMBOL) != 0) {
                    read_bytes_or_fail(&interrupt->sp.symno, 2, g_sym_file);
                    interrupt->sp.symno =
                        (short)(interrupt->sp.symno + SHCGEN_SYMBOL_BIAS);
                    g_symbol_table[interrupt->sp.symno].flags |=
                        SHCGEN_SYM_REFERENCED;
                } else {
                    read_bytes_or_fail(&interrupt->sp.val, 4, g_sym_file);
                }
            }
            if ((interrupt->flags & SHCGEN_INTR_TN) != 0) {
                read_bytes_or_fail(&interrupt->tn, 4, g_sym_file);
            }
        }
    }
    return interrupt;
}

void SHC_CDECL read_scope_info(shcgen_sym_entry *scope)
{
    scope->info.children = read_scope_child_list();
    scope->detail.locals = read_scope_local_list();
}

shcgen_child_block *SHC_CDECL read_scope_child_list(void)
{
    shcgen_child_block *blocks;
    short remaining;
    int block_count;
    int i;
    int slot;

    SHCGEN_HOST_INIT(slot, 0);
    blocks = 0;
    read_bytes_or_fail(&remaining, 2, g_sym_file);
    if (remaining != 0) {
        blocks = stock_malloc(
            BLOCK_BYTES(remaining, SHCGEN_CHILD_BLOCK_SLOTS, blocks));
        if (blocks == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        } else {
            zero_words(
                blocks,
                (int)(BLOCK_BYTES(remaining, SHCGEN_CHILD_BLOCK_SLOTS, blocks) /
                      sizeof(unsigned int)));
            block_count = 0;
            while (remaining != 0) {
                for (slot = 0; (unsigned int)slot < SHCGEN_CHILD_BLOCK_SLOTS &&
                               remaining != 0;
                     remaining--, slot++) {
                    read_bytes_or_fail(&blocks[block_count].symno[slot], 2,
                                       g_sym_file);
                    blocks[block_count].symno[slot] =
                        (short)(blocks[block_count].symno[slot] +
                                SHCGEN_SYMBOL_BIAS);
                }
                block_count++;
            }
            block_count--;
            if ((unsigned int)slot < SHCGEN_CHILD_BLOCK_SLOTS) {
                blocks[block_count].symno[slot] = -1;
            }
            for (i = 0; i < block_count; i++) {
                blocks[i].next = &blocks[i + 1];
            }
        }
    }
    return blocks;
}

shcgen_local_block *SHC_CDECL read_scope_local_list(void)
{
    shcgen_local_block *blocks;
    short remaining;
    int block_count;
    int slot;

    SHCGEN_HOST_INIT(slot, 0);
    blocks = 0;
    read_bytes_or_fail(&remaining, 2, g_sym_file);
    if (remaining != 0) {
        blocks = stock_malloc(
            BLOCK_BYTES(remaining, SHCGEN_LOCAL_BLOCK_SLOTS, blocks));
        if (blocks == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        } else {
            zero_words(
                blocks,
                (int)(BLOCK_BYTES(remaining, SHCGEN_LOCAL_BLOCK_SLOTS, blocks) /
                      sizeof(unsigned int)));
            block_count = 0;
            while (remaining != 0) {
                for (slot = 0; (unsigned int)slot < SHCGEN_LOCAL_BLOCK_SLOTS &&
                               remaining != 0;
                     remaining--, slot++) {
                    read_bytes_or_fail(&blocks[block_count].symno[slot], 2,
                                       g_sym_file);
                    blocks[block_count].symno[slot] =
                        (short)(blocks[block_count].symno[slot] +
                                SHCGEN_SYMBOL_BIAS);
                    read_bytes_or_fail(&blocks[block_count].address_taken[slot],
                                       1, g_sym_file);
                    if (blocks[block_count].address_taken[slot] != 0) {
                        g_symbol_table[blocks[block_count].symno[slot]].flags |=
                            SHCGEN_SYM_ADDRESS_TAKEN;
                    }
                }
                block_count++;
            }
            block_count--;
            if ((unsigned int)slot < SHCGEN_LOCAL_BLOCK_SLOTS) {
                blocks[block_count].symno[slot] = -1;
            }
            for (slot = 0; slot < block_count; slot++) {
                blocks[slot].next = &blocks[slot + 1];
            }
        }
    }
    return blocks;
}

// A block of g_string_pool_block, and the buffer that a name is read into. The
// length byte allows 255, so a name of 253 to 255 bytes overruns the buffer.
#define NAME_BLOCK_BYTES 256
#define NAME_BUFFER_BYTES 252

char *SHC_CDECL read_symbol_name(void)
{
    unsigned char name_length;
    char name_buf[NAME_BUFFER_BYTES];
    int i;
    char *name;

    name = 0;
    read_bytes_or_fail(&name_length, 1, g_sym_file);
    if (name_length != 0) {
        read_bytes_or_fail(name_buf, (unsigned int)name_length, g_sym_file);
        if (g_string_pool_block == 0 ||
            g_string_pool_cursor + name_length + 1 >
                g_string_pool_block + NAME_BLOCK_BYTES) {
            g_string_pool_block = stock_malloc(NAME_BLOCK_BYTES);
            if (g_string_pool_block == 0) {
                report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
            } else {
                g_string_pool_cursor = g_string_pool_block;
            }
        }
        name = g_string_pool_cursor;
        for (i = 0; i < (int)name_length; i++) {
            *g_string_pool_cursor++ = name_buf[i];
        }
        *g_string_pool_cursor++ = '\0';
    }
    return name;
}

int SHC_CDECL lookup_builtin_function_id(const char *name)
{
    int id;
    short row;

    id = 0;
    if (stock_strncmp(name, "_builtin_", SHCGEN_BUILTIN_PREFIX_LENGTH) == 0) {
        for (row = 0; g_builtin_table[row].name != 0 && id == 0; row++) {
            if (strcmp(name + SHCGEN_BUILTIN_PREFIX_LENGTH,
                       g_builtin_table[row].name) == 0) {
                id = g_builtin_table[row].id;
            }
        }
    }
    return id;
}
