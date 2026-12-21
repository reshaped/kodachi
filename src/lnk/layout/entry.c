// The link's entry point: ENTRY's symbol, an input's own entry, or the start
// of the first CODE section.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

void SHC_CDECL resolve_entry(void)
{
#if SHC_VC5
    lnk_input_section *sections;
    int dest, count, saved, found, i, n, index, first, bad;
#else
    int mapped, dest, found, i, n, index, first, bad;
    int count;
#endif
    const char *name;
    lnk_input *input;
    lnk_input_section *section;
    lnk_output_section *output;
    lnk_symbol *symbol;
    lnk_symbol_info *info;
    lnk_module *module;
    unsigned int address;

#if !defined(_MSC_VER)
    // resolve_entry reads symbol, info and module only where bad stays clear,
    // and each such path sets all three. The native compiler can't see that,
    // and would warn of an unset value.
    symbol = NULL;
    info = NULL;
    module = NULL;
#endif
    if (g_entry_seen == 1) {
        // Both originals load g_entry_id before g_string_table. VC5.0 keeps
        // that order in R26's resolve_entry only through i.
        i = g_entry_id;
        name = g_string_table + i;
        bad = 0;
        i = defined_symbol(name);
        if (i == -1) {
            bad = 1;
        } else {
            symbol = &g_symbol_table[i];
            info = &g_symbol_aux_table[i];
            if (!(symbol->state & SYMBOL_DEFINED)) {
                bad = 1;
            } else {
                module = &g_module_table[symbol->module];
                if (module->state) {
                    bad = 1;
                }
            }
        }
        if (!bad) {
            g_has_entry = 1;
            if (g_form == LNK_FORM_RELOCATABLE) {
                // A relocatable output records the symbol's module, section and
                // offset. A constant has no offset, so it reports
                // LNK_CANNOT_SET_ENTRY and records 0.
                g_entry_module = module->number;
                g_entry_section = info->section;
                if (info->kind != EXPORT_CONSTANT) {
                    address = info->offset;
                } else {
                    report_error(LNK_CANNOT_SET_ENTRY, 0, 0, 0);
                    address = 0;
                }
            } else {
                // An absolute output takes the symbol's value. A symbol in a
                // section the ROM option added takes its offset into the
                // section ROM copied instead.
                if (info->kind != EXPORT_CONSTANT) {
#if SHC_VC5
                    // VC5.0 builds R26's walk only from this arm. From R10's
                    // loop, it holds g_input_sections in ESI, where R26 has
                    // EDI.
                    first = module->first_section;
                    index = first;
                    sections = g_input_sections;
                    n = info->section;
                    for (i = 0; i < n; ++i) {
                        section = sections + index;
                        index = section->next;
                    }
                    section = sections + index;
                    if (section->rom_copy == IS_ROM_COPY) {
                        dest = index;
                        if (dest != first) {
                            do {
                                section = &sections[first];
                                // dest holds the added section's index.
                                // Each pass sends the next link through dest
                                // into first, and saved restores dest. VC5.0
                                // folds those copies away, and the round
                                // trip gives the walk R26's registers.
                                index = section->rom_copy;
                                saved = dest;
                                dest = section->next;
                                first = dest;
                                dest = saved;
                            } while (dest != index);
                        }
#else
                    n = info->section;
                    first = module->first_section;
                    index = first;
                    for (; n > 0; --n) {
                        index = g_input_sections[index].next;
                    }
                    section = &g_input_sections[index];
                    dest = index;
                    if (section->rom_copy == IS_ROM_COPY) {
                        if (first != dest) {
                            do {
                                section = &g_input_sections[first];
                                first = section->next;
                                mapped = section->rom_copy;
                            } while (mapped != dest);
                        }
#endif
                        address = section->address + info->offset;
                    } else {
                        address = symbol->value;
                    }
                } else {
                    address = symbol->value;
                }
            }
            if (g_banked_address == 1) {
                g_entry_bank = address >> BANK_SHIFT;
                g_entry_address = address & OFFSET_MASK;
            } else {
                g_entry_address = address;
            }
            return;
        }
        symbol_error(LNK_ILLEGAL_SYMBOL_NAME, name + 1, 0, 0, 1);
    }

    found = 0;
#if SHC_VC4
    // R10's original clears i before it loads g_input_table. VC4.1 does so
    // only from this loop on count. From the plain loop it loads the table
    // first.
    i = 0;
    count = g_input_count;
    input = g_input_table;
    for (; count > i; ++i, ++input) {
#else
    input = g_input_table;
    for (i = 0; i < g_input_count; ++i, ++input) {
#endif
        if (input->has_entry != 1) {
            continue;
        }
        module = &g_module_table[input->entry_module];
        if (module->state) {
            continue;
        }
        if (found) {
            report_error(LNK_ENTRY_REDEFINED, 0, 0, 0);
            break;
        }
        g_has_entry = 1;
        g_entry_module = module->number;
        g_entry_section = input->entry_section;
        if (g_form == LNK_FORM_RELOCATABLE) {
            g_entry_bank = input->entry_bank;
            g_entry_address = input->entry_address;
        } else {
            n = input->entry_section;
            index = module->first_section;
            for (; n > 0; --n) {
                index = g_input_sections[index].next;
            }
            section = &g_input_sections[index];
            if (g_banked_address == 1) {
                address = (input->entry_bank << BANK_SHIFT) & BANK_MASK;
                address += section->address + input->entry_address;
                g_entry_bank = (address >> BANK_SHIFT) & 255;
                g_entry_address = address & OFFSET_MASK;
            } else {
                g_entry_address = section->address + input->entry_address;
            }
        }
        found = 1;
    }
    if (!found) {
        if (g_form == LNK_FORM_RELOCATABLE) {
            g_has_entry = 0;
        } else {
            count = g_output_section_count;
            output = g_output_sections;
            for (i = 0; i < count; ++i, ++output) {
                if ((output->attributes & TYPE_MASK) == TYPE_CODE) {
                    if (output->first_input != -1) {
                        g_has_entry = 1;
                        if (g_banked_address == 1) {
                            g_entry_bank = output->address >> BANK_SHIFT;
                            g_entry_address = output->address & OFFSET_MASK;
                        } else {
                            g_entry_address = output->address;
                        }
                    }
                    break;
                }
            }
        }
    }
}
