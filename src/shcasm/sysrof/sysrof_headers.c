// The object file's header records: its record kinds, module, unit and
// sections. Also the runtime helpers' symbols.

#include "shcasm_crt.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// The size of a counted module name, its count included. Before R03 the count
// reads as a plain char, so that a name of 128 bytes or more gives a size of 0
// or less, and append_object_record_bytes leaves it out.
#if SHC_RELEASE >= 5103
#define MODULE_NAME_SIZE(counted) ((unsigned char)(counted)[0] + 1)
#else
#define MODULE_NAME_SIZE(counted) ((counted)[0] + 1)
#endif

// The bytes of g_record_kind_table_dbg and _nodbg that the record takes.
#define KIND_TABLE_BYTES 30

// Fields of the module header record, by offset. Its version is "0200". The
// word that counts its units holds 1.
#define MODULE_BYTE_ORDER 0
#define MODULE_BIG_ENDIAN 0x20
#define MODULE_LITTLE_ENDIAN 0x28
#define MODULE_TIMESTAMP 1
#define MODULE_UNITS 13
#define MODULE_VERSION 16
#define MODULE_CPU 20
#define MODULE_CPU_SH 8
#define MODULE_FIELD_WIDTH 21
#define MODULE_FOUR_BYTE_FIELDS 0x20
#define MODULE_ADDRESS_BITS 22

// Fields of the unit record.
#define UNIT_SECTIONS 1
#define UNIT_IMPORTS 3
#define UNIT_EXPORTS 5

// The bytes of g_unit_record that the record takes. The originals work them out
// from the addresses of the first and the last as the program runs. In R10 and
// R32 to R03, VC4.1 folds that to a push of 7 without the casts.
#if defined(_MSC_VER)
#define UNIT_FIRST ((unsigned int)g_unit_record)
#define UNIT_LAST ((unsigned int)(g_unit_record + UNIT_EXPORTS + 1))
#define UNIT_HEAD_BYTES                                                        \
    ((int)(UNIT_LAST >= UNIT_FIRST ? (UNIT_LAST - UNIT_FIRST + 1)              \
                                   : (UNIT_FIRST - UNIT_LAST + 1)))
#else
#define UNIT_HEAD_BYTES 7
#endif

// Fields of the section record. The last two bytes are the same for every
// section.
#define SECTION_ADDRESS 1
#define SECTION_SIZE 5
#define SECTION_ALIGNMENT 9
#define SECTION_CONTENTS 13
#define SECTION_IS_CODE 0
#define SECTION_IS_DATA 0x10
#define SECTION_ATTRIBUTES 14

void SHC_CDECL emit_runtime_routine_imports(void)
{
    char routine_mask;
    short j;
    short byte_index;
    shcasm_sym_entry *routine_symbol;
    short helper_number;
    char *needed_bytes;
    char *import_bytes;
    char wanted;

    needed_bytes = g_runtime_routines_used;
    import_bytes = g_runtime_routine_imported;
    for (byte_index = 0; byte_index < SHCASM_RUNTIME_BITMAP_BYTES;
         byte_index++) {
        wanted = *needed_bytes;
        routine_mask = (char)0x80;
        for (j = 0; j < 8; j++) {
            if (wanted & routine_mask) {
                helper_number = (short)(byte_index * 8 + j + 1);
                routine_symbol =
                    create_symbol_entry(SHC_AS_EXTERN_FUNCTION,
                                        SHC_AS_EXTERN_LINKAGE, helper_number);
                routine_symbol->addr.value = 0;
                routine_symbol->name = g_runtime_routine_names[helper_number];
                routine_symbol->aux_index = 0;
                routine_symbol->u24.long_pool_addr = 0;
                if (!(*import_bytes & routine_mask)) {
                    emit_import_symbol(helper_number);
                } else {
                    routine_symbol->obj_index =
                        g_runtime_routine_import_index[helper_number];
                }
            }
            routine_mask = (char)((routine_mask >> 1) & 0x7f);
        }
        needed_bytes++;
        import_bytes++;
    }
}

void SHC_CDECL emit_object_module_header_record(void)
{
    short unit_count;
    char counted[SHCASM_FILE_NAME_SIZE];

    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        return;
    }
    if ((char)g_request->little_endian == 0) {
        g_module_header_record[MODULE_BYTE_ORDER] = MODULE_BIG_ENDIAN;
    } else {
        g_module_header_record[MODULE_BYTE_ORDER] = MODULE_LITTLE_ENDIAN;
    }
    SHCASM_STORE_TIMESTAMP(g_module_header_record + MODULE_TIMESTAMP);
    unit_count = 1;
    store_u16_big_endian(&unit_count, g_module_header_record + MODULE_UNITS);
    g_module_header_record[MODULE_UNITS + 2] = 0;
    g_module_header_record[MODULE_VERSION] = '0';
    g_module_header_record[MODULE_VERSION + 1] = '2';
    g_module_header_record[MODULE_VERSION + 2] = '0';
    g_module_header_record[MODULE_VERSION + 3] = '0';
    g_module_header_record[MODULE_CPU] = MODULE_CPU_SH;
    g_module_header_record[MODULE_FIELD_WIDTH] = MODULE_FOUR_BYTE_FIELDS;
    g_module_header_record[MODULE_ADDRESS_BITS] = 32;
    g_module_header_record[23] = 0;
    g_module_header_record[24] = 0;
    g_module_header_record[25] = 0;
    g_module_header_record[26] = 0;
    g_module_header_record[27] = 0;
    append_object_record_bytes(g_module_header_record,
                               (int)sizeof(g_module_header_record),
                               SHCASM_SYSROF_TAG_MODULE);
    get_module_name(counted);
    append_object_record_bytes(counted, MODULE_NAME_SIZE(counted),
                               SHCASM_SYSROF_TAG_MODULE);
    copy_to_counted_string(counted, g_arch_tag_sh);
    append_object_record_bytes(counted, counted[0] + 1,
                               SHCASM_SYSROF_TAG_MODULE);
}

void SHC_CDECL emit_object_unit_record(void)
{
    char counted[SHCASM_FILE_NAME_SIZE];

    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        return;
    }
    g_unit_record[0] = 0x40;
    store_u16_big_endian(&g_section_count, g_unit_record + UNIT_SECTIONS);
    store_u16_big_endian(&g_import_symbol_count, g_unit_record + UNIT_IMPORTS);
    store_u16_big_endian(&g_export_symbol_count, g_unit_record + UNIT_EXPORTS);
    append_object_record_bytes(g_unit_record, UNIT_HEAD_BYTES,
                               SHCASM_SYSROF_TAG_UNIT);
    get_module_name(counted);
    append_object_record_bytes(counted, MODULE_NAME_SIZE(counted),
                               SHCASM_SYSROF_TAG_UNIT);
    if (SHCASM_SOURCE_IS_C(g_request)) {
        copy_to_counted_string(counted, g_object_language_tag_c);
    } else {
        copy_to_counted_string(counted, g_object_language_tag_cpp);
    }
    append_object_record_bytes(counted, counted[0] + 1, SHCASM_SYSROF_TAG_UNIT);
    append_object_record_bytes(g_module_header_record + MODULE_TIMESTAMP,
                               SHCASM_TIMESTAMP_DIGITS, SHCASM_SYSROF_TAG_UNIT);
}

void SHC_CDECL emit_section_definition_record(short kind, shc_cmn_section *sec)
{
    int address_or_alignment;
    char name[SHCASM_SECTION_NAME_SIZE];
    short attrs;
    char char_count;

    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        return;
    }
    SHCASM_END_RECORD_GROUP();
    g_section_record[0] = 0x40;
    address_or_alignment = 0;
    store_u32_big_endian(&address_or_alignment,
                         g_section_record + SECTION_ADDRESS);
#if SHC_RELEASE >= 5031
    char_count = build_section_name(name, sec, kind);
#endif
#if SHC_RELEASE == 5010
    if (g_request->align16 != 0 && kind == SHCASM_CODE) {
        address_or_alignment = 16;
    } else if (kind != SHCASM_CODE && (short)(sec->kind % 2) == 0) {
        address_or_alignment = 8;
#else
    if ((g_request->extra_assembler & SHCASM_CODE_ALIGN32) &&
        kind == SHCASM_CODE) {
        address_or_alignment = 32;
    } else if ((char)g_request->align16 != 0 && kind == SHCASM_CODE) {
        address_or_alignment = 16;
#if SHC_RELEASE >= 5103
    } else if (sec->alignment[kind] == 8 || sec->alignment[kind] == 32) {
        address_or_alignment = sec->alignment[kind];
#else
#if SHC_RELEASE == 5101
    } else if (sec->alignment[kind] == 32) {
        address_or_alignment = sec->alignment[kind];
#endif
    } else if (g_request->cpu == SHCASM_CPU_SH4 &&
               kind != SHCASM_CODE
#if SHC_RELEASE >= 5031
               // Each comparison takes in the name's NUL.
               &&
               memcmp(name, g_str_data_init_prefix, sizeof("D_INIT_")) != 0 &&
               memcmp(name, g_str_data_end_prefix, sizeof("D_END_")) != 0
#endif
    ) {
        address_or_alignment = 8;
#endif
#endif
    } else {
        address_or_alignment = 4;
    }
    store_u32_big_endian(&address_or_alignment,
                         g_section_record + SECTION_ALIGNMENT);
    store_u32_big_endian(&sec->sizes[kind], g_section_record + SECTION_SIZE);
    switch (kind) {
    case SHCASM_CODE:
        g_section_record[SECTION_CONTENTS] = SECTION_IS_CODE;
        break;
    case SHCASM_CONST:
    case SHCASM_DATA:
    case SHCASM_BSS:
        g_section_record[SECTION_CONTENTS] = SECTION_IS_DATA;
        break;
    }
    attrs = (short)0xffc0;
    store_u16_big_endian(&attrs, g_section_record + SECTION_ATTRIBUTES);
    append_object_record_bytes(g_section_record, (int)sizeof(g_section_record),
                               SHCASM_SYSROF_TAG_SECTION);
#if SHC_RELEASE < 5031
    char_count = build_section_name(name, sec, kind);
#endif
    append_object_record_byte(char_count, SHCASM_SYSROF_TAG_SECTION);
    append_object_record_bytes(name, char_count, SHCASM_SYSROF_TAG_SECTION);
}

void SHC_CDECL get_module_name(char *dst)
{
    char *stop;
    char *scan_cursor;
    char *output_path;
    char file[SHCASM_FILE_NAME_SIZE];

    output_path = g_request->output_path;
    if (copy_path_file_name(file, output_path) == -1) {
        report_message_at_source_line(0, 0, SHCASM_MSG_PATH_MISSING, 0, 0);
    }
    scan_cursor = file;
    while (*scan_cursor != '\0' && *scan_cursor != '.') {
        scan_cursor++;
    }
    stop = scan_cursor;
    *dst = (char)(stop - file);
    dst++;
    scan_cursor = file;
    while (scan_cursor < stop) {
        *dst = *scan_cursor;
        scan_cursor++;
        dst++;
    }
}

#define STORE_MONTH(tens, units)                                               \
    do {                                                                       \
        dst[0] = (tens);                                                       \
        dst[1] = (units);                                                      \
    } while (0)

void SHC_CDECL month_name_to_digits(char *dst, const char *src)
{
    if (src[0] == 'J') {
        if (src[1] == 'u') {
            if (src[2] == 'n') {
                STORE_MONTH('0', '6');
            } else {
                STORE_MONTH('0', '7');
            }
        } else {
            STORE_MONTH('0', '1');
        }
    } else if (src[0] == 'M') {
        if (src[1] == 'a') {
            if (src[2] == 'r') {
                STORE_MONTH('0', '3');
            } else {
                STORE_MONTH('0', '5');
            }
        }
    } else if (src[0] == 'A') {
        if (src[1] == 'p') {
            STORE_MONTH('0', '4');
        } else {
            STORE_MONTH('0', '8');
        }
    } else if (src[0] == 'F') {
        STORE_MONTH('0', '2');
    } else if (src[0] == 'S') {
        STORE_MONTH('0', '9');
    } else if (src[0] == 'O') {
        STORE_MONTH('1', '0');
    } else if (src[0] == 'N') {
        STORE_MONTH('1', '1');
    } else {
        STORE_MONTH('1', '2');
    }
}

void SHC_CDECL emit_object_record_kind_table(void)
{
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        return;
    }
    append_object_record_bytes(g_request->debug_enabled
                                   ? g_record_kind_table_dbg
                                   : g_record_kind_table_nodbg,
                               KIND_TABLE_BYTES, SHCASM_SYSROF_TAG_KINDS);
}

void SHC_CDECL copy_to_counted_string(char *dst, const char *src)
{
    short length;
    char *cursor;
    const char *source;

    // Every original copies through source, a second pointer to src. Without
    // source, every release differs.
    cursor = dst + 1;
    source = src;
    length = 0;
    while (*source != '\0') {
        *cursor = *source;
        source++;
        cursor++;
        length++;
    }
    *dst = (char)length;
}
