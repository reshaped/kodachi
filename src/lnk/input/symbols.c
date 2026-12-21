// A module's imports and exports, read into the symbol table, and its
// relocations, scanned for the imports they use.
#include "lnk_command.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// Where scan_rof_relocations stands in a module's records. AFTER_RELOCATION
// is also where it starts.
#define AFTER_SELECTION 0
#define AFTER_DATA 1
#define AFTER_RELOCATION 2

int SHC_CDECL read_rof_imports(int module)
{
    lnk_symbol *sym;
    // R26's original keeps find_symbol's result in EAX and the symbol's
    // address in ESI. VC5.0 builds that from this arm and the two below it.
    // From the other arms, it moves the result to EDI at once and reaches the
    // symbol through its byte offset in EAX.
#if SHC_VC5
    int saved, attributes, prior, n, count, i, k, pos, length, index, next,
        result;
#define CHAIN_INDEX saved
#else
    int next, count, length, result, index, k, i, pos, n, attributes;
#define CHAIN_INDEX index
#endif
    unsigned char *entry;
    char *name;

    g_symbol_modules = g_module_table;
    count = g_symbol_modules[module].imports;
    pos = resize_table(LNK_IMPORT_TABLE, count);
    g_imports = g_import_table;
    g_symbol_modules[module].first_import = pos;
    for (k = 0; k < g_symbol_count; k++) {
        g_symbols[k].state &= ~SYMBOL_IMPORTED_HERE;
    }
    if ((g_library_data[0] & RECORD_TYPE) != IMPORT_RECORD) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    g_library_pos = RECORD_DATA_OFFSET;
    g_library_end = g_library_data[1] - 1;
    if (g_library_end <= RECORD_DATA_OFFSET) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    for (i = 0; i < count; pos++, i++) {
        result = read_import(&entry);
        if (result) {
            return result;
        }
        if (entry[IMPORT_ENTRY_NAME_OFFSET] > NAME_LIMIT) {
            length = NAME_LIMIT;
        } else {
            length = entry[IMPORT_ENTRY_NAME_OFFSET];
        }
        g_rof_symbol_name[0] = (char)length;
        k = 1;
        for (n = IMPORT_ENTRY_NAME_OFFSET + 1; k <= length; k++, n++) {
            g_rof_symbol_name[k] = (char)entry[n];
        }
        g_rof_symbol_name[k] = 0;
        if (entry[IMPORT_ENTRY_NAME_OFFSET] > NAME_LIMIT) {
            report_error(LNK_IDENTIFIER_TOO_LONG, g_rof_symbol_name + 1, 0, 0);
        }
        if (g_rename_seen) {
            name = apply_import_edits(module, g_rof_symbol_name);
        } else {
            name = g_rof_symbol_name;
        }
#if SHC_VC5
        prior = find_symbol(name);
        saved = prior;
        if (prior != -1) {
            index = prior;
            sym = &g_symbols[prior];
#else
        index = find_symbol(name);
        if (index != -1) {
            sym = &g_symbols[index];
#endif
            if (sym->state & SYMBOL_REFERENCED) {
                if (sym->state & SYMBOL_IMPORTED_HERE) {
                    return LNK_ILLEGAL_FILE_FORMAT;
                }
                sym->state |= SYMBOL_IMPORTED_HERE;
            } else {
                // An import of an unreferenced name takes its chain's first
                // definition, or else the chain's last symbol.
                if (!(sym->state & SYMBOL_DEFINED)) {
                    next = sym->first;
                    while (next != -1) {
                        CHAIN_INDEX = next;
                        sym = &g_symbols[CHAIN_INDEX];
                        if (sym->state & SYMBOL_DEFINED) {
                            break;
                        }
                        next = sym->first;
                    }
                    if ((g_symbols[CHAIN_INDEX].state & SYMBOL_REFERENCED) &&
                        (g_symbols[CHAIN_INDEX].state & SYMBOL_IMPORTED_HERE)) {
                        return LNK_ILLEGAL_FILE_FORMAT;
                    }
#if SHC_VC5
                    index = saved;
#endif
                }
                g_symbols[index].state |=
                    SYMBOL_REFERENCED | SYMBOL_IMPORTED_HERE;
                // VC5.0 builds R26's mask, an AND of ECX, only through the int
                // attributes, here and below. With the byte stored directly,
                // VC5.0 masks it in CL and widens it in DX.
                attributes = entry[0] & IMPORT_KIND_MASK;
                g_symbols[index].attributes = attributes;
            }
        } else {
            // VC5.0 builds R26's code only with g_new_symbol read for both
            // lines. With sym found through index, it swaps ESI and EDI, and
            // 15 of the function's 704 bytes differ.
            sym = &g_symbols[g_new_symbol];
            index = g_new_symbol;
            sym->state = SYMBOL_REFERENCED | SYMBOL_IMPORTED_HERE;
            next = library_lookup(name + 1);
            if (next != -1) {
                g_symbols[index].name = g_library_entries[next].name;
            } else {
                g_symbols[index].name = store_string(name);
            }
            attributes = entry[0] & IMPORT_KIND_MASK;
            g_symbols[index].attributes = attributes;
        }
        g_imports[pos].symbol = index;
        g_imports[pos].used = 0;
    }
    if (g_library_pos == g_library_end) {
        result = read_record(g_library_data);
        if (result == LNK_CANNOT_READ) {
            return result;
        }
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

#undef CHAIN_INDEX

// EXPORT_VALUE, EXPORT_FLAGS and EXPORT_STATE are where read_rof_exports
// builds an export's value and state. In R10 and the native build they are
// value's fields.
#if SHC_VC5
// In R26, EXPORT_FLAGS is the local flags[0]. R26's original reads
// value.value from memory on each pass of a constant's loop. It reads an
// export's state back from value.state. VC5.0 builds both from these volatile
// lvalues. Without the first, it holds value.value in EBP across the loop.
// Without the second, it also stores the flags in a word of their own and
// reads the state from there. That word adds 4 bytes to the frame.
#define EXPORT_VALUE (*(volatile int *)&value.value)
#define EXPORT_FLAGS flags[0]
#define EXPORT_STATE (*(volatile unsigned short *)&value.state)
#else
#define EXPORT_VALUE value.value
#define EXPORT_FLAGS value.state
#define EXPORT_STATE value.state
#endif

int SHC_CDECL read_rof_exports(int module)
{
    int section;
    lnk_symbol *symbols;
    lnk_symbol value;
    int i, position, prev, chain;
    unsigned int offset;
    int j, k, count, result, length, slot, index;
#if SHC_VC5
    // R26's original sets the flags with MOV BP,8. VC5.0 builds that from
    // this one-element array. From a short, it sets them with MOV EBP,8.
    unsigned short flags[1];
#endif
    unsigned char *entry, *src;
    char *name;
    lnk_symbol_info aux;

    g_symbol_modules = g_module_table;
    count = g_symbol_modules[module].exports;
    g_symbol_modules[module].first_export = g_export_count;
    if ((g_library_data[0] & RECORD_TYPE) != EXPORT_RECORD) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    g_library_pos = RECORD_DATA_OFFSET;
    g_library_end = g_library_data[1] - 1;
    if (g_library_end <= RECORD_DATA_OFFSET) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    for (i = 0; i < count; ++i) {
        result = read_export(&entry);
        if (result) {
            return result;
        }
        EXPORT_VALUE = 0;
        value.size = 0;
        aux.offset = 0;
#if SHC_VC5
        flags[0] = 0;
#endif
        switch (entry[EXPORT_ENTRY_KIND_OFFSET] & EXPORT_KIND_MASK) {
        case EXPORT_ENTRY:
        case EXPORT_DATA:
            // The originals read the value's bytes as chars and mask them.
            // With the unsigned bytes alone, VC5.0 makes the function 1 byte
            // shorter. VC4.1 builds R10's code from either.
            for (j = 0; j < g_field_width; ++j) {
                aux.offset =
                    (aux.offset << 8) +
                    (((char *)entry)[j + EXPORT_ENTRY_VALUE_OFFSET] & 255);
            }
            value.state = 0;
            break;
        case EXPORT_CONSTANT:
            value.size = (char)entry[EXPORT_ENTRY_VALUE_OFFSET];
#if !defined(_MSC_VER)
            if (entry[EXPORT_ENTRY_VALUE_OFFSET] > sizeof(value.bytes)) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
#endif
            if (entry[EXPORT_ENTRY_VALUE_OFFSET + 1] & 0x80) {
                EXPORT_VALUE = -1;
            }
            for (j = 1; j <= entry[EXPORT_ENTRY_VALUE_OFFSET]; ++j) {
#if SHC_VC4
                // R10's original shifts value.value and adds the byte to it
                // in memory. VC4.1 builds that from two statements. From one,
                // it shifts and adds in EBP, then stores the sum.
                EXPORT_VALUE = (int)((unsigned int)EXPORT_VALUE << 8);
                EXPORT_VALUE +=
                    (((char *)entry)[j + EXPORT_ENTRY_VALUE_OFFSET] & 255);
#else
                EXPORT_VALUE =
                    (int)(((unsigned int)EXPORT_VALUE << 8) +
                          (((char *)entry)[j + EXPORT_ENTRY_VALUE_OFFSET] &
                           255));
#endif
                value.bytes[j - 1] =
                    (((char *)entry)[j + EXPORT_ENTRY_VALUE_OFFSET] & 255);
            }
            EXPORT_FLAGS = SYMBOL_HAS_VALUE;
            break;
        default:
            j = 0;
            EXPORT_FLAGS = SYMBOL_HAS_VALUE;
            break;
        }
#if SHC_VC5
        value.state = flags[0];
#endif
        src = entry + j + EXPORT_ENTRY_VALUE_OFFSET;
        if (entry[j + EXPORT_ENTRY_VALUE_OFFSET] > NAME_LIMIT) {
            length = NAME_LIMIT;
        } else {
            length = entry[j + EXPORT_ENTRY_VALUE_OFFSET];
        }
        g_rof_symbol_name[0] = (char)length;
#if SHC_VC4
        // R10's original reads the name through a second index, which starts
        // at the name's first byte and steps beside k. VC4.1 builds that from
        // j. From the other arm's index, it adds k to entry on each pass.
        k = 1;
        for (j += EXPORT_ENTRY_VALUE_OFFSET + 1; k <= length; ++k, ++j) {
            g_rof_symbol_name[k] = (char)entry[j];
        }
#else
        for (k = 1; k <= length; ++k) {
            g_rof_symbol_name[k] =
                (char)entry[j + EXPORT_ENTRY_VALUE_OFFSET + k];
        }
#endif
        g_rof_symbol_name[k] = 0;
        if (*src > NAME_LIMIT) {
            report_error(LNK_IDENTIFIER_TOO_LONG, g_rof_symbol_name + 1, 0, 0);
        }
        if (g_rename_seen || g_delete_seen) {
            if (apply_export_edits(module, g_rof_symbol_name, &name) == -1) {
                continue;
            }
        } else {
            name = g_rof_symbol_name;
        }
        slot = resize_table(LNK_EXPORT_TABLE, 1);
        g_exports = g_export_table;
        result = find_symbol(name);
        if (result != -1) {
            index = result;
            // The chain's first definition keeps the slot. This export
            // becomes a new symbol at the chain's end, not marked defined.
            // With none, the chain's last symbol takes the export and slot.
            while (index != -1) {
                prev = index;
                if (g_symbols[index].state & SYMBOL_DEFINED) {
                    g_exports[slot] = index;
                    g_new_symbol = resize_table(LNK_SYMBOL_TABLE, 1);
                    g_symbols = g_symbol_table;
                    g_new_symbol = resize_table(LNK_SYMBOL_AUX_TABLE, 1);
                    g_symbol_aux = g_symbol_aux_table;
                    g_symbols[g_new_symbol].state = value.state;
                    g_symbols[g_new_symbol].next = -1;
                    g_symbols[g_new_symbol].first = -1;
                    g_symbols[g_new_symbol].name = g_symbols[index].name;
#if SHC_VC4
                    // R10's original loads g_symbols twice on each pass, for
                    // the step and for the test. VC4.1 builds the second load
                    // from the test's volatile read into symbols. Without the
                    // volatile or the assignment, it loads g_symbols once for
                    // both.
                    chain = index;
                    while (
                        (symbols = (*(lnk_symbol *volatile *)&g_symbols))[chain]
                            .first != -1) {
                        chain = g_symbols[chain].first;
                    }
                    g_symbols[chain].first = g_new_symbol;
#else
                    chain = index;
                    while (g_symbols[chain].first != -1) {
                        chain = g_symbols[chain].first;
                    }
                    g_symbols[chain].first = g_new_symbol;
#endif
                    prev = g_new_symbol;
                    break;
                }
                index = g_symbols[index].first;
            }
            if (index == -1) {
                g_symbols[prev].state |= EXPORT_STATE | SYMBOL_DEFINED;
                g_exports[slot] = prev;
            }
            index = prev;
        } else {
            index = g_new_symbol;
            g_symbols[index].state = EXPORT_STATE | SYMBOL_DEFINED;
            position = library_lookup(name + 1);
            if (position != -1) {
                g_symbols[index].name = g_library_entries[position].name;
            } else {
                g_symbols[index].name = store_string(name);
            }
            g_exports[slot] = index;
        }
        // R10's and R26's originals compute the byte offset once for both
        // stores, and load g_symbols again for the second. VC5.0 builds R26's
        // from this spelling. From g_symbols[index], it swaps ECX and EDX in
        // the second store. VC4.1 builds R10's from either spelling.
        offset = index * sizeof(lnk_symbol);
        ((lnk_symbol *)((char *)g_symbols + offset))->module = module;
        symbols = g_symbols;
        ((lnk_symbol *)((char *)symbols + offset))->value = value.value;
        section = entry[0] * 256 + entry[1];
        g_symbol_aux[index].section = (unsigned short)section;
        // VC5.0 masks the kind in ECX, as R26 does, only from the char. From
        // the unsigned byte, it masks CL and widens it with MOVZX.
        g_symbol_aux[index].kind =
            (char)entry[EXPORT_ENTRY_KIND_OFFSET] & EXPORT_KIND_MASK;
        g_symbol_aux[index].offset = aux.offset;
#if SHC_VC4
        // R10's original clears its count before it stores the size. It
        // counts in ESI, holds the size in EAX, and loops while the size is
        // greater, by JG. VC4.1 builds that from this loop. From R26's loop
        // over j, it counts in EAX, holds the size in ESI, and loops by JL.
        position = 0;
        g_symbols[index].size = value.size;
        while (value.size > position) {
            g_symbols[index].bytes[position] = value.bytes[position];
            ++position;
        }
#else
        g_symbols[index].size = value.size;
        for (j = 0; j < value.size; ++j) {
            g_symbols[index].bytes[j] = value.bytes[j];
        }
#endif
    }
    if (g_library_pos == g_library_end) {
        result = read_record(g_library_data);
        if (result == LNK_CANNOT_READ) {
            return result;
        }
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

#undef EXPORT_VALUE
#undef EXPORT_FLAGS
#undef EXPORT_STATE

#if SHC_VC4
// The module that a selection's module number picks, counted from first.
// R10 looks it up through this inline function, after read_be16
// returns. VC4.1 then holds first in a register across that call, as the
// original does.
static SHC_INLINE lnk_module *relocation_module(int first, int number)
{
    int index = number + first;
    return &g_module_table[index];
}
#endif

int SHC_CDECL scan_rof_relocations(int first)
{
    // R10's original holds state in BX, error in EDI and module in ESI.
    // VC4.1 builds that only from this arm's locals. From the other arm's, it
    // holds them in DI, ESI and EBX.
#if SHC_VC4
    short done, skipped;
    lnk_module *module;
    int error;
    short state = AFTER_RELOCATION;
    const unsigned char *p;

    error = 0;
    done = 0;
    skipped = 0;
#else
    int error = 0, index;
    short state = AFTER_RELOCATION, done = 0, skipped = 0;
    lnk_module *module;
    const unsigned char *p;
#endif

#if !defined(_MSC_VER)
    // A relocation before any selection finds module 0, and the native build
    // returns LNK_ILLEGAL_FILE_FORMAT for it below. The originals pass
    // mark_rof_imports an unset module.
    module = 0;
#endif
    // After a selection, only data, the debug record or the end record may
    // come. Data may not come first or after a relocation. A dropped module's
    // records are skipped and leave AFTER_SELECTION, so only the debug or end
    // record may follow.
    while (!error && !done) {
        // As in build.c's read_programs, VC4.1 builds R10's switch only from
        // the signed char.
        switch ((signed char)g_library_data[0] & RECORD_TYPE) {
        case SELECTION_RECORD:
            if (state == AFTER_SELECTION) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
            state = AFTER_SELECTION;
            p = g_library_data + RECORD_DATA_OFFSET;
#if SHC_VC4
            module = relocation_module(first, read_be16(&p));
#else
            index = read_be16(&p);
            index += first;
            module = g_module_table + index;
#endif
            if (module->state) {
                error = skip_section_records();
                skipped = 1;
            }
            break;
        case DATA_RECORD:
            if (state == AFTER_RELOCATION) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
            state = AFTER_DATA;
            break;
        case RELOCATION_RECORD:
#if !defined(_MSC_VER)
            if (!module) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
#endif
            if (state == AFTER_SELECTION) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
            state = AFTER_RELOCATION;
            error = mark_rof_imports(module);
            if (error) {
                return error;
            }
            break;
        case DEBUG_MODULE_RECORD:
        case END_RECORD:
            done = 1;
            break;
        default:
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        if (!skipped && !done && !error) {
            error = read_record(g_library_data);
        } else {
            skipped = 0;
        }
    }
    return error;
}

int SHC_CDECL mark_rof_imports(lnk_module *module)
{
    lnk_import *imports;
    int limit, pos, end;
    char slices;
    const unsigned char *p;
    int length;
    lnk_import *entry;

    end = g_library_data[1] - 1;
#if !defined(_MSC_VER)
    imports =
        module->first_import < 0 ? 0 : &g_import_table[module->first_import];
#else
    imports = &g_import_table[module->first_import];
#endif
    // An entry starts with a control byte, whose high nibble is its slice
    // count less one. The field's address follows, then two bytes per
    // slice. A length byte gives the expression's size.
    for (pos = RECORD_DATA_OFFSET; end > pos;) {
        // The casts leave the slice count and its double unchanged. The mask
        // drops the sign extension, and slices is at most 16. Both originals
        // shift the control byte as a signed char and double slices in 8 bits.
        // Without the shift's cast or the doubling's, VC4.1 makes the function
        // 4 bytes longer. Without the shift's, VC5.0 shifts with SHR. Without
        // the doubling's, it doubles slices with LEA.
        slices = (char)((((char)g_library_data[pos] >> 4) & 15) + 1);
        pos += (char)(slices * 2) + g_field_width + 1;
#if !defined(_MSC_VER)
        if (pos >= end) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        length = g_library_data[pos++];
        limit = pos + length;
#if !defined(_MSC_VER)
        if (limit > end) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        while (pos < limit) {
            switch (g_library_data[pos]) {
            case OPERAND_IMPORT:
                p = g_library_data + pos + 1;
#if !defined(_MSC_VER)
                if (!imports || pos + 3 > limit) {
                    return LNK_ILLEGAL_FILE_FORMAT;
                }
                length = read_be16(&p);
                if (length >= module->imports) {
                    return LNK_ILLEGAL_FILE_FORMAT;
                }
                entry = &imports[length];
#else
                entry = &imports[read_be16(&p)];
#endif
                entry->used = 1;
                pos += 3;
                break;
            case OPERAND_SECTION_ADDRESS:
            case OPERAND_OUTPUT_SIZE:
            case OPERAND_OUTPUT_ADDRESS:
                pos += 3;
                break;
            case OPERAND_LOCATION:
            case OPERATOR_ADD:
            case OPERATOR_SUBTRACT:
            case OPERATOR_MULTIPLY:
            case OPERATOR_DIVIDE:
            case OPERATOR_NEGATE:
            case OPERATOR_CHECK_EVEN:
            case EXPRESSION_END:
                ++pos;
                break;
            case OPERAND_CONSTANT:
            case OPERATOR_SHIFT_RIGHT:
            case OPERATOR_SHIFT_LEFT:
            case OPERATOR_MASK:
#if !defined(_MSC_VER)
                if (pos + 2 > limit) {
                    return LNK_ILLEGAL_FILE_FORMAT;
                }
                pos += g_library_data[pos + 1] + 2;
#else
                // The originals read the size signed, with MOVSX. A size from
                // 128 to 253 moves pos back.
                pos += (char)g_library_data[pos + 1] + 2;
#endif
                break;
            default:
                return LNK_ILLEGAL_FILE_FORMAT;
            }
        }
#if !defined(_MSC_VER)
        if (pos != limit) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
    }
    return 0;
}

int SHC_CDECL skip_section_records(void)
{
    int error = read_record(g_library_data);
    unsigned char type;

    while (!error) {
        type = g_library_data[0] & RECORD_TYPE;
        if (type != DATA_RECORD && type != RELOCATION_RECORD) {
            break;
        }
        error = read_record(g_library_data);
    }
    return error;
}
