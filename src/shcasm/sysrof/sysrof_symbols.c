// The symbols the object file or the assembly source imports and exports, and
// the section select records.

#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// Whether name is the runtime helper numbered helper.
#define NAMES_HELPER(name, helper)                                             \
    (g_runtime_routine_names[helper] != 0 &&                                   \
     SHCASM_STRLEN(name) == SHCASM_STRLEN(g_runtime_routine_names[helper]) &&  \
     SHCASM_STRCMP(name, g_runtime_routine_names[helper]) == 0)

// An import's entry is this byte and its counted name. An export's is its
// output section's number, a byte that says whether it is data or an entry
// point, its address and its counted name. A symbol that is neither a variable
// nor a label would lack the number and the byte. A symbol's name gets a '_' in
// front.
#define IMPORT_ENTRY 0xc0
#define EXPORT_ENTRY_POINT 0x00
#define EXPORT_DATA 0x20
#define EXPORT_HEAD_BYTES 7

// An entry whose name is no longer than this stays in one record. A longer name
// may leave the head of its entry behind, and goes on in the next record if it
// doesn't fit.
#define SHORT_NAME_CHARS 31

// The bytes that the record being built still has room for.
#define RECORD_ROOM                                                            \
    (g_output_channels[SHCASM_CHANNEL_OBJECT].end -                            \
     g_output_channels[SHCASM_CHANNEL_OBJECT].cur)

void SHC_CDECL emit_import_symbol(int symbol_id)
{
    char bit_pos;
    short byte_index;
    short import_length;
    shcasm_sym_entry *entry;
    short helper_number;
    short name_chars;
    char *symbol_name;

    entry = find_symbol_by_id((short)symbol_id);
    symbol_name = entry->name;
    if ((entry->kind & SHC_AS_TAG_MASK) == SHC_AS_EXTERN_OBJECT &&
        entry->reg_no != SHCASM_SYM_IN_MEMORY) {
        return;
    }
    for (helper_number = 1; helper_number <= SHCASM_LAST_RUNTIME_SYMBOL;
         helper_number++) {
        if (NAMES_HELPER(symbol_name, helper_number)) {
            byte_index = (short)((helper_number - 1) / 8);
            bit_pos = (char)(7 - ((helper_number - 1) % 8));
            g_runtime_routine_imported[byte_index] |= (char)(1 << bit_pos);
            g_runtime_routine_import_index[helper_number] = g_next_import_index;
            break;
        }
    }
    if (entry->scope_flags & SHC_AS_UNREFERENCED) {
        return;
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        name_chars = (short)SHCASM_STRLEN(symbol_name);
        // R26 and R28 add the entry's first byte separately. With one sum they
        // are 4 bytes shorter.
        import_length = (short)(name_chars + 2);
        import_length++;
        if ((name_chars <= SHORT_NAME_CHARS && RECORD_ROOM < import_length) ||
            RECORD_ROOM < 1) {
            SHCASM_SPLIT_RECORD(SHCASM_SYSROF_TAG_IMPORT);
        }
        append_object_record_byte(IMPORT_ENTRY, SHCASM_SYSROF_TAG_IMPORT);
        entry->obj_index = g_next_import_index;
        g_next_import_index++;
        if (RECORD_ROOM < name_chars + 2) {
            SHCASM_SPLIT_RECORD(SHCASM_SYSROF_TAG_IMPORT);
        }
        append_object_record_byte(name_chars + 1, SHCASM_SYSROF_TAG_IMPORT);
        append_object_record_byte('_', SHCASM_SYSROF_TAG_IMPORT);
        append_object_record_bytes(symbol_name, name_chars,
                                   SHCASM_SYSROF_TAG_IMPORT);
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_import_dir,
                           SHCASM_FIELD_MNEMONIC);
        put_char_at_column(SHCASM_CHANNEL_TEXT, '_', SHCASM_FIELD_OPERAND);
        put_text_at_column(SHCASM_CHANNEL_TEXT, symbol_name,
                           SHCASM_FIELD_OPERAND);
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
}

void SHC_CDECL emit_export_symbol(int symbol_id)
{
    shcasm_sym_entry *exported_label;
    short section;
    int be_address;
    short name_chars;
    char *symbol_name;

    exported_label = find_symbol_by_id((short)symbol_id);
    symbol_name = exported_label->name;
    if ((exported_label->kind & SHC_AS_TAG_MASK) >= SHC_AS_CONST_LABEL &&
        (exported_label->kind & SHC_AS_TAG_MASK) <= SHC_AS_BSS_LABEL &&
        exported_label->reg_no != SHCASM_SYM_IN_MEMORY) {
        return;
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        name_chars = (short)SHCASM_STRLEN(symbol_name);
        if ((name_chars <= SHORT_NAME_CHARS &&
             RECORD_ROOM < name_chars + EXPORT_HEAD_BYTES + 2) ||
            RECORD_ROOM < EXPORT_HEAD_BYTES) {
            SHCASM_SPLIT_RECORD(SHCASM_SYSROF_TAG_EXPORT);
        }
        switch (exported_label->kind & SHC_AS_TAG_MASK) {
        case SHC_AS_CONST_LABEL:
        case SHC_AS_DATA_LABEL:
        case SHC_AS_BSS_LABEL:
            section = exported_label->section_num;
            store_u16_big_endian(&section, &section);
            append_object_record_bytes(&section, 2, SHCASM_SYSROF_TAG_EXPORT);
            append_object_record_byte(EXPORT_DATA, SHCASM_SYSROF_TAG_EXPORT);
            break;
        case SHC_AS_FUNCTION_LABEL:
        case SHC_AS_LABEL:
        case SHC_AS_CASE_LABEL:
        case SHC_AS_DEFAULT_LABEL:
        case SHC_AS_NAMED_LABEL:
            section = exported_label->section_num;
            store_u16_big_endian(&section, &section);
            append_object_record_bytes(&section, 2, SHCASM_SYSROF_TAG_EXPORT);
            append_object_record_byte(EXPORT_ENTRY_POINT,
                                      SHCASM_SYSROF_TAG_EXPORT);
            break;
        case SHC_AS_END_CODE:
        default:
            break;
        }
        store_u32_big_endian(&exported_label->addr.value, &be_address);
        append_object_record_bytes(&be_address, 4, SHCASM_SYSROF_TAG_EXPORT);
        if (RECORD_ROOM < name_chars + 2) {
            SHCASM_SPLIT_RECORD(SHCASM_SYSROF_TAG_EXPORT);
        }
        append_object_record_byte(name_chars + 1, SHCASM_SYSROF_TAG_EXPORT);
        append_object_record_byte('_', SHCASM_SYSROF_TAG_EXPORT);
        append_object_record_bytes(symbol_name, name_chars,
                                   SHCASM_SYSROF_TAG_EXPORT);
        exported_label->obj_index = g_next_export_index;
        g_next_export_index++;
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_export_dir,
                           SHCASM_FIELD_MNEMONIC);
        put_char_at_column(SHCASM_CHANNEL_TEXT, '_', SHCASM_FIELD_OPERAND);
        put_text_at_column(SHCASM_CHANNEL_TEXT, symbol_name,
                           SHCASM_FIELD_OPERAND);
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
}

int SHC_CDECL build_section_select_record(char *out)
{
    short section;
    int length;
    short unit_no;
    char *begin;
    short current_kind;

    // R26 and R28 return the 0 through length. Returning 0 directly is 8
    // bytes shorter there.
    length = 0;
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        return length;
    }
    g_section_data_bytes = 0;
    begin = out;
    *out = (char)(SHCASM_SYSROF_TAG_SELECT | SHCASM_SYSROF_GROUP_END);
    out++;
    *out = 7; // The record's length, its checksum included.
    out++;
    unit_no = 0;
    store_u16_big_endian(&unit_no, out);
    out += 2;
    // R26 and R28 switch on a copy of the kind. Without the copy they are 7
    // bytes shorter.
    current_kind = g_current_section_kind;
    switch (current_kind) {
    case SHCASM_CODE:
        section = g_section_numbers[SHCASM_CODE];
        break;
    case SHCASM_CONST:
        section = g_section_numbers[SHCASM_CONST];
        break;
    case SHCASM_DATA:
        section = g_section_numbers[SHCASM_DATA];
        break;
    case SHCASM_BSS:
        section = g_section_numbers[SHCASM_BSS];
        break;
    default:
#if !defined(_MSC_VER)
        // For any other kind, the original writes section without setting
        // it.
        section = 0;
#endif
        break;
    }
    store_u16_big_endian(&section, out);
    out += 2;
    length = (int)(out - begin);
    return length;
}

void SHC_CDECL count_import_and_export_symbols(void)
{
    char named_set[SHCASM_RUNTIME_BITMAP_BYTES];
    char flag_pos;
    short map_slot;
    short this_routine;
    short i;
    short entry_code;
    char wanted_here;
    char *symbol_name;
    char *routines_used_bits;
    char *seen;
    char routine_mask;
    short j;

    for (i = 0; i < SHCASM_RUNTIME_BITMAP_BYTES; i++) {
        named_set[i] = 0;
    }
    for (i = 0; i < g_request->label_count; i++) {
        entry_code = g_symbol_base[i].kind;
        if (entry_code >= SHC_AS_CONST_LABEL &&
            entry_code <= SHC_AS_BSS_LABEL &&
            (g_symbol_base[i].scope_flags & SHC_AS_EXTERN_LINKAGE) &&
            g_symbol_base[i].reg_no != SHCASM_SYM_IN_MEMORY) {
            g_export_symbol_count--;
        } else if (entry_code == SHC_AS_EXTERN_OBJECT &&
                   g_symbol_base[i].reg_no != SHCASM_SYM_IN_MEMORY) {
            continue;
        } else if ((entry_code == SHC_AS_EXTERN_OBJECT ||
                    entry_code == SHC_AS_EXTERN_FUNCTION) &&
                   !(g_symbol_base[i].scope_flags & SHC_AS_UNREFERENCED)) {
            symbol_name = g_symbol_base[i].name;
            for (this_routine = 1; this_routine <= SHCASM_LAST_RUNTIME_SYMBOL;
                 this_routine++) {
                if (NAMES_HELPER(symbol_name, this_routine)) {
                    map_slot = (short)((this_routine - 1) / 8);
                    flag_pos = (char)(7 - ((this_routine - 1) % 8));
                    named_set[map_slot] |= (char)(1 << flag_pos);
                    break;
                }
            }
            g_import_symbol_count++;
        }
    }
    routines_used_bits = g_runtime_routines_used;
    seen = named_set;
    for (i = 0; i < SHCASM_RUNTIME_BITMAP_BYTES; i++) {
        wanted_here = *routines_used_bits;
        routine_mask = (char)0x80;
        for (j = 0; j < 8; j++) {
            if ((routine_mask & wanted_here) && !(*seen & routine_mask)) {
                g_import_symbol_count++;
            }
            routine_mask = (char)((routine_mask >> 1) & 0x7f);
        }
        routines_used_bits++;
        seen++;
    }
}
