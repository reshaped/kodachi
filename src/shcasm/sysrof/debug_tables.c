// The current function's entries in the .db2 file, and the string pool that
// holds the names of its symbols.

#include "shcasm_debug.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

// A logical register's entry in .db2, by offset. It has no kind.
#define REGISTER_ID 1
#define REGISTER_LOC_TYPE 3
#define REGISTER_LOCATION 4

#define COPY_INT_BYTES(dst, src)                                               \
    do {                                                                       \
        (dst)[0] = (src)[0];                                                   \
        (dst)[1] = (src)[1];                                                   \
        (dst)[2] = (src)[2];                                                   \
        (dst)[3] = (src)[3];                                                   \
    } while (0)

// Make a negative frame offset of the current function count each register that
// the function saves, and not one word for them all.
#define COUNT_SAVED_REGISTERS(offset, function)                                \
    do {                                                                       \
        if ((offset) < 0) {                                                    \
            (offset) += 4;                                                     \
            (function) = find_symbol_by_id(g_debug_function_label)->aux_index; \
            (offset) -= count_saved_registers(function) * 4;                   \
            if ((g_aux_record_table[function].flags & SHC_AUX_NO_PR_SAVE) ==   \
                0) {                                                           \
                (offset) -= 4;                                                 \
            }                                                                  \
        }                                                                      \
    } while (0)

void SHC_CDECL load_debug_symbol_tables(void)
{
    shcasm_debug_loc *register_home;
    short extension_offset;
    short symbol_count;
    char entry_bytes[0x100];
    shcasm_debug_sym *new_variable;
    // Nothing uses unused_int or unread_value. They take their places in R26's
    // and R28's stack frames.
    int unused_int;
    short lregs_left;
    short func_index;
    int unread_value;

    (void)unused_int;
    (void)unread_value;
    SHCASM_READ_BYTES(g_debug_symbol_input, entry_bytes, 2);
    ((char *)&symbol_count)[0] = entry_bytes[0];
    ((char *)&symbol_count)[1] = entry_bytes[1];
    while (symbol_count--) {
        SHCASM_READ_BYTES(g_debug_symbol_input, entry_bytes, 1);
        SHCASM_READ_BYTES(g_debug_symbol_input, entry_bytes + 1,
                          SHCASM_DEBUG_LENGTH(entry_bytes[0]));
        new_variable = (shcasm_debug_sym *)pool_alloc(sizeof(shcasm_debug_sym));
        new_variable->kind_bits = (char)((entry_bytes[SHCASM_DB2_KIND] << 1) |
                                         SHCASM_DBG_HAS_LOCATION);
        ((char *)&new_variable->sym_id)[0] = entry_bytes[SHCASM_DB2_ID];
        ((char *)&new_variable->sym_id)[1] = entry_bytes[SHCASM_DB2_ID + 1];
        new_variable->loc_type = entry_bytes[SHCASM_DB2_LOC_TYPE];
        if (new_variable->loc_type == SHCASM_LOC_FRAME_OFFSET) {
            COPY_INT_BYTES(new_variable->location.bytes,
                           entry_bytes + SHCASM_DB2_LOCATION);
            COUNT_SAVED_REGISTERS(new_variable->location.frame_offset,
                                  func_index);
            extension_offset = SHCASM_DB2_OFFSET_SHIFT;
        } else {
            new_variable->location.reg_no = entry_bytes[SHCASM_DB2_LOCATION];
            extension_offset = 0;
        }
        if (SHCASM_DBG_KIND(new_variable->kind_bits) == SHCASM_DBG_PARAMETER) {
            new_variable->ext =
                (shcasm_debug_ext *)pool_alloc(sizeof(shcasm_debug_ext));
            new_variable->ext->variadic =
                entry_bytes[extension_offset + SHCASM_DB2_VARIADIC];
            new_variable->ext->incoming_flags =
                entry_bytes[extension_offset + SHCASM_DB2_INCOMING_FLAGS];
            if (new_variable->ext->incoming_flags & SHCASM_HAS_INCOMING) {
                if (new_variable->ext->incoming_flags &
                    SHCASM_INCOMING_REGISTER) {
                    new_variable->ext->incoming.reg_no =
                        entry_bytes[extension_offset + SHCASM_DB2_INCOMING];
                } else {
                    new_variable->ext->incoming.bytes[0] =
                        entry_bytes[extension_offset + SHCASM_DB2_INCOMING];
                    new_variable->ext->incoming.bytes[1] =
                        entry_bytes[extension_offset + SHCASM_DB2_INCOMING + 1];
                    new_variable->ext->incoming.bytes[2] =
                        entry_bytes[extension_offset + SHCASM_DB2_INCOMING + 2];
                    new_variable->ext->incoming.bytes[3] =
                        entry_bytes[extension_offset + SHCASM_DB2_INCOMING + 3];
                }
            }
        }
        new_variable->next =
            g_debug_symbol_hash[new_variable->sym_id % SHCASM_DEBUG_HASH_SIZE];
        g_debug_symbol_hash[new_variable->sym_id % SHCASM_DEBUG_HASH_SIZE] =
            new_variable;
    }

    SHCASM_READ_BYTES(g_debug_symbol_input, entry_bytes, 2);
    ((char *)&lregs_left)[0] = entry_bytes[0];
    ((char *)&lregs_left)[1] = entry_bytes[1];
    while (lregs_left--) {
        SHCASM_READ_BYTES(g_debug_symbol_input, entry_bytes, 1);
        SHCASM_READ_BYTES(g_debug_symbol_input, entry_bytes + 1,
                          SHCASM_DEBUG_LENGTH(entry_bytes[0]));
        register_home =
            (shcasm_debug_loc *)pool_alloc(sizeof(shcasm_debug_loc));
        ((char *)&register_home->logical_reg)[0] = entry_bytes[REGISTER_ID];
        ((char *)&register_home->logical_reg)[1] = entry_bytes[REGISTER_ID + 1];
        register_home->loc_type = entry_bytes[REGISTER_LOC_TYPE];
        if (register_home->loc_type == SHCASM_LOC_FRAME_OFFSET) {
            COPY_INT_BYTES(register_home->location.bytes,
                           entry_bytes + REGISTER_LOCATION);
            COUNT_SAVED_REGISTERS(register_home->location.frame_offset,
                                  func_index);
        } else {
            register_home->location.reg_no = entry_bytes[REGISTER_LOCATION];
        }
        register_home->next = g_debug_location_hash[register_home->logical_reg %
                                                    SHCASM_DEBUG_HASH_SIZE];
        g_debug_location_hash[register_home->logical_reg %
                              SHCASM_DEBUG_HASH_SIZE] = register_home;
    }
}

void SHC_CDECL free_debug_symbol_table(void)
{
    shcasm_str_block *pool_block;
    shcasm_str_block *next_pool;
    shcasm_debug_sym *following;
    shcasm_debug_sym *entry;
    short index;

    for (index = 0; index < SHCASM_DEBUG_HASH_SIZE; index++) {
        entry = g_debug_symbol_hash[index];
        while (entry != 0) {
            if (entry->ext != 0) {
                pool_free(entry->ext, sizeof(shcasm_debug_ext));
            }
            following = entry->next;
            pool_free(entry, sizeof(shcasm_debug_sym));
            entry = following;
        }
        g_debug_symbol_hash[index] = 0;
    }
    pool_block = g_string_pool_blocks;
    while (pool_block != 0) {
        next_pool = pool_block->next;
        pool_free(pool_block, sizeof(shcasm_str_block));
        pool_block = next_pool;
    }
    g_string_pool_blocks = 0;
    g_string_pool_pos = 0;
    g_string_pool_end = 0;
}

void SHC_CDECL free_debug_location_table(void)
{
    shcasm_debug_loc *location;
    shcasm_debug_loc *next_location;
    short index;

    for (index = 0; index < SHCASM_DEBUG_HASH_SIZE; index++) {
        location = g_debug_location_hash[index];
        while (location != 0) {
            next_location = location->next;
            pool_free(location, sizeof(shcasm_debug_loc));
            location = next_location;
        }
        g_debug_location_hash[index] = 0;
    }
}

#if SHC_RELEASE >= 5104
#define NAME_LENGTH unsigned char
#else
#define NAME_LENGTH char
#endif

char *SHC_CDECL store_string_in_pool(NAME_LENGTH len, const char *text)
{
    shcasm_str_block *pool_block;
    char *copy;

    copy = 0;
    if (len != 0) {
        if (g_string_pool_blocks == 0 ||
            g_string_pool_pos + len + 1 > g_string_pool_end) {
            pool_block =
                (shcasm_str_block *)pool_alloc(sizeof(shcasm_str_block));
            pool_block->next = g_string_pool_blocks;
            g_string_pool_blocks = pool_block;
            g_string_pool_pos = pool_block->data;
            g_string_pool_end =
                g_string_pool_pos + SHCASM_DEBUG_STRING_BLOCK_SIZE;
        }
        copy = g_string_pool_pos;
        while (len--) {
            *g_string_pool_pos++ = *text++;
        }
        *g_string_pool_pos = '\0';
        g_string_pool_pos++;
    }
    return copy;
}
