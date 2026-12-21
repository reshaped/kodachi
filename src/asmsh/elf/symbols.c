// The symbols' entries in .debug, one writer for each kind.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_number.h"

// The entries' sizes: a label's or an address's, an EQU value's, and an
// import's. A register's and a section name's are an address's.
#define ADDRESS_ENTRY_BYTES 37
#define VALUE_ENTRY_BYTES 34
#define IMPORT_ENTRY_BYTES 27

// The first 18 bytes of g_elf_symbol's entry in record, with tag: its size,
// its sibling, base plus the symbol's sibling, and its name. The writer
// returns the status of a relocation or a string that fails. Each writer
// declares the locals this reads and sets.
#define WRITE_SYMBOL_HEADER(tag)                                               \
    do {                                                                       \
        size = sizeof(record);                                                 \
        ELF_WORD(record, 0, size);                                             \
        ELF_HALF(record, 4, tag);                                              \
        g_elf_debug_size += ENTRY_HEAD_BYTES;                                  \
        ELF_HALF(record, 6, AT_SIBLING);                                       \
        sibling = base + symbol->sibling;                                      \
        ELF_WORD(record, 8, sibling);                                          \
        offset = g_elf_name_offsets[ELF_DEBUG - 1];                            \
        status = add_elf_relocation(ELF_DEBUG, offset);                        \
        if (status) {                                                          \
            return status;                                                     \
        }                                                                      \
        g_elf_debug_size += WORD_ATTRIBUTE_BYTES;                              \
        ELF_HALF(record, 12, AT_NAME);                                         \
        strncpy(name, (const char *)symbol->name, symbol->length);             \
        name[symbol->length] = 0;                                              \
        status = add_elf_string(STRINGS_DEBUG, name, &offset);                 \
        if (status) {                                                          \
            return status;                                                     \
        }                                                                      \
        status = add_elf_relocation(ELF_DEBUG,                                 \
                                    g_elf_name_offsets[ELF_STR_DEBUG - 1]);    \
        if (status) {                                                          \
            return status;                                                     \
        }                                                                      \
        ELF_WORD(record, 14, offset);                                          \
        g_elf_debug_size += WORD_ATTRIBUTE_BYTES;                              \
    } while (0)

int SHC_CDECL write_elf_symbols(int base)
{
    int status = 0, i, entry_kind;

    while (g_elf_symbol) {
        entry_kind = g_elf_symbol->kind;
        switch (entry_kind) {
        case ELF_IMPORT:
            status = write_elf_import(base);
            break;
        case ELF_REGISTER:
            status = write_elf_register(base);
            break;
        case ELF_ADDRESS:
            status = write_elf_local_address(base);
            break;
        case ELF_VALUE:
            status = write_elf_local_value(base);
            break;
        case ELF_GLOBAL_ADDRESS:
            status = write_elf_global_address(base);
            break;
        case ELF_SECTION_NAME:
            status = write_elf_section_name(base);
            break;
        case ELF_GLOBAL_VALUE:
            status = write_elf_global_value(base);
            break;
        case ELF_COMMON_ADDRESS:
            // The originals' jump table has an arm of its own here.
            status = write_elf_local_address(base);
        }
        g_elf_symbol = g_elf_symbol->listed;
    }
    if (g_elf_symbol_head || g_elf_scope_head) {
        for (i = 0; i < NULL_ENTRY_BYTES - 1; i++) {
            fputc(0, g_elf_file);
        }
        fputc(NULL_ENTRY_BYTES, g_elf_file);
        g_elf_debug_size += NULL_ENTRY_BYTES;
    }
    return status;
}

// The low word of a symbol's offset in its section. R10's original copies
// it to a second asmsh_value, and stores its bytes from there. R26's reads
// it through a pointer, so VC4.0 loads it again after each byte it stores.
//
// R26's also stores the offset's first byte before some of the location's
// constant bytes. VC4.0 at /O2 keeps the stores in the order written, and
// moves the stack's cleanup after value_subtract to suit, so only that
// order builds R26's code.
#if SHC_VC4 && SHC_RELEASE == 5010
#define OFFSET_LOW low_copy.low
#elif SHC_VC4
#define OFFSET_LOW *low
#else
#define OFFSET_LOW offset_in_section.low
#endif

int SHC_CDECL write_elf_local_address(int base)
{
    char name[NAME_LIMIT + 5];
    asmsh_symbol *symbol = g_elf_symbol;
    asmsh_value offset_in_section;
#if SHC_VC4 && SHC_RELEASE == 5010
    asmsh_value low_copy;
#elif SHC_VC4
    const unsigned int *low = &offset_in_section.low;
#endif
    int size;
    unsigned char record[ADDRESS_ENTRY_BYTES];
    short id;
    int sibling;
    int offset, status;

    WRITE_SYMBOL_HEADER(TAG_LOCAL_VARIABLE);
    value_subtract(&symbol->value, &symbol->section->base, &offset_in_section);
#if SHC_VC4 && SHC_RELEASE == 5010
    low_copy.low = offset_in_section.low;
#endif
#if SHC_VC4 && SHC_RELEASE != 5010
    record[18] = 0;
    record[20] = 0;
    record[23] = (unsigned char)((int)OFFSET_LOW >> 24);
    record[19] = AT_LOCATION;
    record[21] = LOCATION_BYTES;
    record[22] = OP_ADDR;
    record[24] = (unsigned char)((int)OFFSET_LOW >> 16);
    record[25] = (unsigned char)((int)OFFSET_LOW >> 8);
    record[26] = (unsigned char)OFFSET_LOW;
#else
    ELF_HALF(record, 18, AT_LOCATION);
    ELF_HALF(record, 20, LOCATION_BYTES);
    record[22] = OP_ADDR;
    ELF_WORD(record, 23, (int)OFFSET_LOW);
#endif
    offset = symbol->section->name_offset;
    status = add_elf_relocation(ELF_DEBUG, offset);
    g_elf_debug_size += LOCATION_ATTRIBUTE_BYTES;
    id = symbol->section_id;
    ELF_HALF(record, 27, AT_SECTION_ID);
    ELF_HALF(record, 29, (unsigned short)id);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    ELF_HALF(record, 31, AT_BYTE_SIZE);
    ELF_WORD(record, 33, 0);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    status = write_elf_bytes(g_elf_file, record, size);
    return status;
}

int SHC_CDECL write_elf_register(int base)
{
    char name[NAME_LIMIT + 5];
    unsigned char record[ADDRESS_ENTRY_BYTES];
    asmsh_symbol *symbol = g_elf_symbol;
    short fund_type;
    int sibling;
    int offset, status;
    UNUSED_LOCAL(short idle);
    signed char storage_size, counted, first_bit;
    int size;
    int num;
    int set_registers;
    UNUSED_LOCAL(int empty_slot);

    WRITE_SYMBOL_HEADER(TAG_LOCAL_VARIABLE);
    set_registers = (int)symbol->value.low;
    if ((symbol->flags & (SYMBOL_ALIAS | SYMBOL_REGISTER)) ==
        (SYMBOL_ALIAS | SYMBOL_REGISTER)) {
        fund_type = FT_SIGNED_INTEGER;
        storage_size = 4;
        num = 0;
        while (num < REGISTER_BITS) {
            if (set_registers & 1) {
                break;
            }
            set_registers >>= 1;
            num++;
        }
        // The originals test for a .FREG name, and then for a bit in each part
        // of its mask. Where no test holds, they use four locals they never
        // set. A native build takes the last arm each time instead.
#if defined(_MSC_VER)
    } else if ((symbol->flags & (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)) ==
               (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)) {
#else
    } else {
#endif
        if (set_registers & 0xff000000U) {
            fund_type = FT_DOUBLE;
            storage_size = 8;
            first_bit = 24;
            num = HIGH_DOUBLE_REGISTERS;
        } else if (set_registers & 0xff0000) {
            fund_type = FT_DOUBLE;
            storage_size = 8;
            first_bit = 16;
            num = DOUBLE_REGISTERS;
#if defined(_MSC_VER)
        } else if (set_registers & 0xffff) {
#else
        } else {
#endif
            fund_type = FT_FLOAT;
            storage_size = 4;
            first_bit = 0;
            num = FLOAT_REGISTERS;
        }
        while (first_bit > 0) {
            set_registers >>= 1;
            --first_bit;
        }
        counted = 0;
        while (counted < REGISTER_BITS) {
            if (set_registers & 1) {
                break;
            }
            num++;
            counted++;
            set_registers >>= 1;
        }
    }
    ELF_HALF(record, 18, AT_LOCATION);
    ELF_HALF(record, 20, LOCATION_BYTES);
    record[22] = OP_REG;
    ELF_WORD(record, 23, num);
    g_elf_debug_size += LOCATION_ATTRIBUTE_BYTES;
    ELF_HALF(record, 27, AT_FUND_TYPE);
    ELF_HALF(record, 29, fund_type);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    ELF_HALF(record, 31, AT_BYTE_SIZE);
    ELF_HALF(record, 33, 0);
    record[35] = 0;
    record[36] = storage_size;
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    status = write_elf_bytes(g_elf_file, record, size);
    return status;
}

int SHC_CDECL write_elf_local_value(int base)
{
    char name[NAME_LIMIT + 5];
    int size;
    asmsh_value value;
    unsigned char record[VALUE_ENTRY_BYTES];
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original loads the section's id here, and writes nothing of
    // it.
    int id;
#endif
    asmsh_symbol *symbol = g_elf_symbol;
    int sibling;
    int offset, status;

#if SHC_VC4 && SHC_RELEASE == 5010
    id = (short)symbol->section_id;
#endif
    WRITE_SYMBOL_HEADER(TAG_LOCAL_VARIABLE);
    value.low = symbol->value.low;
    ELF_HALF(record, 18, AT_CONST_VALUE);
    ELF_WORD(record, 20, (int)value.low);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(record, 24, AT_FUND_TYPE);
    ELF_HALF(record, 26, FT_SIGNED_INTEGER);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    ELF_HALF(record, 28, AT_BYTE_SIZE);
    ELF_WORD(record, 30, 4);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    status = write_elf_bytes(g_elf_file, record, size);
    return status;
}

int SHC_CDECL write_elf_section_name(int base)
{
    char name[NAME_LIMIT + 5];
    int size;
    unsigned char record[ADDRESS_ENTRY_BYTES];
    asmsh_symbol *symbol = g_elf_symbol;
    UNUSED_LOCAL(signed char idle);
    UNUSED_LOCAL(signed char blank);
    short id;
    int sibling;
    asmsh_value offset_in_section;
    unsigned char *cursor;
    int relocation;
#if SHC_VC4 && SHC_RELEASE == 5010
    asmsh_value low_copy;
#elif SHC_VC4
    const unsigned int *low = &offset_in_section.low;
#endif
    int offset, status;

    WRITE_SYMBOL_HEADER(TAG_LOCAL_VARIABLE);
    value_subtract(&symbol->value, &symbol->section->base, &offset_in_section);
#if SHC_VC4 && SHC_RELEASE == 5010
    low_copy.low = offset_in_section.low;
#endif
#if SHC_VC4 && SHC_RELEASE != 5010
    record[18] = 0;
    record[19] = AT_LOCATION;
    record[23] = (unsigned char)((int)OFFSET_LOW >> 24);
    record[20] = 0;
    record[21] = LOCATION_BYTES;
    record[22] = OP_ADDR;
    record[24] = (unsigned char)((int)OFFSET_LOW >> 16);
    record[25] = (unsigned char)((int)OFFSET_LOW >> 8);
    record[26] = (unsigned char)OFFSET_LOW;
#else
    ELF_HALF(record, 18, AT_LOCATION);
    ELF_HALF(record, 20, LOCATION_BYTES);
    record[22] = OP_ADDR;
    ELF_WORD(record, 23, (int)OFFSET_LOW);
#endif
    relocation = symbol->section->name_offset;
    status = add_elf_relocation(ELF_DEBUG, relocation);
    g_elf_debug_size += LOCATION_ATTRIBUTE_BYTES;
    id = symbol->section_id;
    ELF_HALF(record, 27, AT_SECTION_ID);
    ELF_HALF(record, 29, (unsigned short)id);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    ELF_HALF(record, 31, AT_BYTE_SIZE);
    ELF_WORD(record, 33, 0);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    status = write_elf_bytes(g_elf_file, record, size);
    if (g_elf_code_section && symbol->section == g_elf_code_section &&
        !g_elf_relocated) {
        // The symbol words of .rel.debug's second and third relocations,
        // which are the unit's two addresses until the buffer spills.
        cursor = g_debug_relocs.entries + 12;
        *cursor++ = (unsigned char)(relocation >> 24);
        *cursor++ = (unsigned char)(relocation >> 16);
        *cursor++ = (unsigned char)(relocation >> 8);
        *cursor++ = (unsigned char)relocation;
        cursor += 4;
        *cursor++ = (unsigned char)(relocation >> 24);
        *cursor++ = (unsigned char)(relocation >> 16);
        *cursor++ = (unsigned char)(relocation >> 8);
        *cursor++ = (unsigned char)relocation;
        g_elf_relocated = 1;
    }
    return status;
}

int SHC_CDECL write_elf_global_value(int base)
{
    char name[NAME_LIMIT + 5];
    int size;
    asmsh_value value;
    unsigned char record[VALUE_ENTRY_BYTES];
    UNUSED_LOCAL(int idle);
    asmsh_symbol *symbol = g_elf_symbol;
    int sibling;
    int offset, status;

    WRITE_SYMBOL_HEADER(TAG_GLOBAL_VARIABLE);
    value.low = symbol->value.low;
    ELF_HALF(record, 18, AT_CONST_VALUE);
    ELF_WORD(record, 20, (int)value.low);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(record, 24, AT_FUND_TYPE);
    ELF_HALF(record, 26, FT_SIGNED_INTEGER);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    ELF_HALF(record, 28, AT_BYTE_SIZE);
    ELF_WORD(record, 30, 4);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    status = write_elf_bytes(g_elf_file, record, size);
    return status;
}

int SHC_CDECL write_elf_global_address(int base)
{
    char name[NAME_LIMIT + 5];
    asmsh_symbol *symbol = g_elf_symbol;
    asmsh_value offset_in_section;
#if SHC_VC4 && SHC_RELEASE == 5010
    asmsh_value low_copy;
#elif SHC_VC4
    const unsigned int *low = &offset_in_section.low;
#endif
    int size;
    unsigned char record[ADDRESS_ENTRY_BYTES];
    short id;
    int sibling;
    int offset, status;

    WRITE_SYMBOL_HEADER(TAG_GLOBAL_VARIABLE);
    value_subtract(&symbol->value, &symbol->section->base, &offset_in_section);
#if SHC_VC4 && SHC_RELEASE == 5010
    low_copy.low = offset_in_section.low;
#endif
#if SHC_VC4 && SHC_RELEASE != 5010
    record[18] = 0;
    record[20] = 0;
    record[23] = (unsigned char)((int)OFFSET_LOW >> 24);
    record[19] = AT_LOCATION;
    record[21] = LOCATION_BYTES;
    record[22] = OP_ADDR;
    record[24] = (unsigned char)((int)OFFSET_LOW >> 16);
    record[25] = (unsigned char)((int)OFFSET_LOW >> 8);
    record[26] = (unsigned char)OFFSET_LOW;
#else
    ELF_HALF(record, 18, AT_LOCATION);
    ELF_HALF(record, 20, LOCATION_BYTES);
    record[22] = OP_ADDR;
    ELF_WORD(record, 23, (int)OFFSET_LOW);
#endif
    offset = symbol->section->name_offset;
    status = add_elf_relocation(ELF_DEBUG, offset);
    g_elf_debug_size += LOCATION_ATTRIBUTE_BYTES;
    id = symbol->section_id;
    ELF_HALF(record, 27, AT_SECTION_ID);
    ELF_HALF(record, 29, (unsigned short)id);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    ELF_HALF(record, 31, AT_BYTE_SIZE);
    ELF_WORD(record, 33, 0);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    status = write_elf_bytes(g_elf_file, record, size);
    return status;
}

int SHC_CDECL write_elf_import(int base)
{
    char name[NAME_LIMIT + 5];
    int size;
    unsigned char record[IMPORT_ENTRY_BYTES];
    asmsh_symbol *symbol = g_elf_symbol;
    int sibling;
    int offset, status;

    WRITE_SYMBOL_HEADER(TAG_GLOBAL_VARIABLE);
    ELF_HALF(record, 18, AT_BYTE_SIZE);
    ELF_WORD(record, 20, 0);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(record, 24, AT_2168);
    record[26] = 0;
    g_elf_debug_size += ATTRIBUTE_NAME_BYTES + 1;
    status = write_elf_bytes(g_elf_file, record, size);
    return status;
}
