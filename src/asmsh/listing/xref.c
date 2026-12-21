// The cross reference and the section list, the listing's last pages.
#include "asmsh/text.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_symbol.h"

// Two kinds the cross reference names, which nothing else in the
// assembler sets or tests.
#define SYMBOL_FRBC 0x40000
#define SYMBOL_FBCD 0x800000

// A symbol's row: its name, cut at NAME_COLUMNS, its section's name, its
// kind and its value. Then the lines that name it, REFERENCE_COLUMNS each,
// from two columns past the row.
#define NAME_COLUMNS 32
#define SECTION_COLUMN 33
#define SECTION_NAME_COLUMNS 8
#define KIND_COLUMN 42
#define KIND_COLUMNS 4
#define VALUE_COLUMN 47
#define VALUE_WIDTH 8
#define SYMBOL_ROW_END 55
#define REFERENCE_COLUMNS 6
#define REFERENCE_WIDTH 5
#define SYMBOL_ROW_COLUMNS 57

// A section's row: its name, ABS or REL, its type, and its size, with its
// base if it is located.
#define PLACEMENT_COLUMN 33
#define TYPE_COLUMN 36
#define TYPE_COLUMNS 7
#define SIZE_COLUMN 45
#define SIZE_WIDTH 9
#define BASE_COLUMN 63
#define RELATIVE_ROW_END 62
#define LOCATED_ROW_END 79

void SHC_CDECL print_symbols(void)
{
    short j;
    short i;
    int columns;
    unsigned char *buffer;
    char printed = 0;
    int unfinished;
    asmsh_symbol *node;

    columns = (g_page_width - SYMBOL_ROW_COLUMNS) / REFERENCE_COLUMNS;
    for (i = 0; i < SYMBOL_GROUPS; i++) {
        node = g_sorted_symbols[i];
        while (node) {
            if (!(node->flags & SYMBOL_LITERAL) &&
                !(node->flags & SYMBOL_LOCAL)) {
                printed = 1;
                for (j = 0; j < g_page_width; j++) {
                    g_listing_buffer_line[j] = ' ';
                }
                buffer = format_symbol(node, g_listing_buffer_line);
                unfinished = format_references(node, buffer + 2, columns);
                // The originals print each further row through one jump
                // back. VC4.0 at /Od builds R10's only from the goto.
            print_row:
                print_listing_line((const char *)g_listing_buffer_line,
                                   PAGE_SYMBOLS);
                if (unfinished) {
                    for (j = 0; j < g_page_width; j++) {
                        g_listing_buffer_line[j] = ' ';
                    }
                    unfinished = format_references(node, buffer + 2, columns);
                    goto print_row;
                }
            }
            node = node->sorted;
        }
    }
    if (!printed) {
        copy_bytes((const unsigned char *)TEXT_NO_SYMBOLS,
                   g_listing_buffer_line, sizeof(TEXT_NO_SYMBOLS));
        print_listing_line((const char *)g_listing_buffer_line, PAGE_SYMBOLS);
    }
}

void SHC_CDECL print_sections(void)
{
    asmsh_section *section;
    short i;

    section = g_sections;
    while (section) {
        for (i = 0; i < g_page_width; i++) {
            g_listing_buffer_line[i] = ' ';
        }
        format_section(section, g_listing_buffer_line);
        print_listing_line((const char *)g_listing_buffer_line, PAGE_SECTIONS);
        section = section->next;
    }
}

#define WRITE_KIND(text)                                                       \
    copy_bytes((const unsigned char *)(text), out + KIND_COLUMN, KIND_COLUMNS)

unsigned char *SHC_CDECL format_symbol(asmsh_symbol *symbol, unsigned char *out)
{
    asmsh_section *section;
    const asmsh_symbol *name;
    unsigned char *result;

    if (symbol->length > NAME_COLUMNS) {
        copy_bytes(symbol->name, out, NAME_COLUMNS);
        out[NAME_COLUMNS] = '*';
    } else {
        copy_bytes(symbol->name, out, symbol->length);
    }
    if (symbol->section) {
        section = symbol->section;
        name = section->name;
        if (name) {
            if (name->length >= SECTION_NAME_COLUMNS) {
                copy_bytes(name->name, out + SECTION_COLUMN,
                           SECTION_NAME_COLUMNS);
            } else {
                copy_bytes(name->name, out + SECTION_COLUMN, name->length);
            }
        } else {
            out[SECTION_COLUMN] = 'P';
        }
    }
    if (symbol->flags & SYMBOL_REDEFINED) {
        WRITE_KIND("MDEF");
    } else if (symbol->flags & SYMBOL_EXPORT) {
        WRITE_KIND("EXPT");
    } else if (symbol->flags & SYMBOL_IMPORT) {
        WRITE_KIND("IMPT");
    } else if (symbol->flags & SYMBOL_REGISTER) {
        WRITE_KIND("REG ");
    } else if (symbol->flags & SYMBOL_ASSIGN) {
        WRITE_KIND("ASGN");
    } else if (symbol->flags & SYMBOL_SECTION) {
        WRITE_KIND("SCT ");
    } else if (symbol->flags & SYMBOL_EQU) {
        WRITE_KIND("EQU ");
    } else if (symbol->flags & SYMBOL_FLOAT_REGISTER) {
        WRITE_KIND("FREG");
    } else if (symbol->flags & SYMBOL_FRBC) {
        WRITE_KIND("FRBC");
    } else if (symbol->flags & SYMBOL_FBCD) {
        WRITE_KIND("FBCD");
    } else if (!(symbol->flags & SYMBOL_DEFINED)) {
        WRITE_KIND("UDEF");
    }
    if (!(symbol->flags & (SYMBOL_FLOAT_REGISTER | SYMBOL_REGISTER))) {
        hex_field((const int *)&symbol->value, VALUE_WIDTH,
                  (char *)out + VALUE_COLUMN);
    }
    result = out + SYMBOL_ROW_END;
    return result;
}

int SHC_CDECL format_references(asmsh_symbol *symbol, unsigned char *out,
                                int count)
{
    unsigned char *next_column, *marker;
    short n;
    unsigned int value;
    int result;
    asmsh_references *block;

    if (g_reference_symbol != symbol) {
        g_reference_symbol = symbol;
        g_reference_block = symbol->references;
        g_reference_index = 0;
    }
    next_column = out;
    for (n = 0; n < count; n++) {
        block = g_reference_block;
        value = block->number[(int)g_reference_index] & ~REFERENCE_DEFINES;
        // Both originals write the number in each arm. Putting the write in
        // one place shortens R10's code by 23 bytes and R26's by 6.
        if (!(block->number[(int)g_reference_index] & REFERENCE_DEFINES)) {
            decimal_field(value, REFERENCE_WIDTH, (char *)next_column);
        } else {
            decimal_field(value, REFERENCE_WIDTH, (char *)next_column);
            marker = next_column + REFERENCE_WIDTH;
            *marker = '*';
        }
        next_column += REFERENCE_COLUMNS;
        g_reference_index++;
        if (g_reference_index == REFERENCE_LINES) {
            if (!block->next) {
                result = 0;
                goto end;
            }
            g_reference_block = block->next;
            g_reference_index = 0;
        } else if (!block->number[(int)g_reference_index]) {
            result = 0;
            goto end;
        }
    }
    result = 1;
    // Both exits with a result of 0 jump here, past the store of 1.
end:
    *next_column = 0;
    return result;
}

#define WRITE_TYPE(text)                                                       \
    copy_bytes((const unsigned char *)(text), out + TYPE_COLUMN, TYPE_COLUMNS)

void SHC_CDECL format_section(asmsh_section *section, unsigned char *out)
{
    asmsh_value len;
    unsigned int mode;
    unsigned char *output;
    int rc;
    const asmsh_symbol *name;

    name = section->name;
    if (name) {
        if (name->length > NAME_COLUMNS) {
            copy_bytes(name->name, out, NAME_COLUMNS);
            out[NAME_COLUMNS] = '*';
        } else {
            copy_bytes(name->name, out, name->length);
        }
    } else {
        *out = 'P';
    }
    if (section->flags & SECTION_LOCATED) {
        copy_bytes((const unsigned char *)"ABS", out + PLACEMENT_COLUMN, 3);
    } else {
        copy_bytes((const unsigned char *)"REL", out + PLACEMENT_COLUMN, 3);
    }
    mode = (section->flags >> 20) & 15;
    switch (mode) {
    case SECTION_CODE >> 20:
        WRITE_TYPE(TEXT_TYPE_CODE);
        break;
    case SECTION_DATA >> 20:
        WRITE_TYPE(TEXT_TYPE_DATA);
        break;
    case SECTION_STACK >> 20:
        WRITE_TYPE(TEXT_TYPE_STACK);
        break;
    case SECTION_DUMMY >> 20:
        WRITE_TYPE(TEXT_TYPE_DUMMY);
        break;
    case SECTION_COMMON >> 20:
        WRITE_TYPE(TEXT_TYPE_COMMON);
        break;
    }
    if (section->flags & SECTION_LOCATED) {
        // R10's original keeps the result, which nothing reads.
        rc = value_subtract(&section->end, &section->base, &len);
        (void)rc;
        hex_field((const int *)&len, SIZE_WIDTH, (char *)out + SIZE_COLUMN);
        hex_field((const int *)&section->base, VALUE_WIDTH,
                  (char *)out + BASE_COLUMN);
        output = out + LOCATED_ROW_END;
    } else {
        hex_field((const int *)&section->end, SIZE_WIDTH,
                  (char *)out + SIZE_COLUMN);
        output = out + RELATIVE_ROW_END;
    }
    *output = 0;
}
