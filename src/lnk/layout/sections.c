// Layout: the output sections gathered from the inputs, then ordered, placed
// and checked, and the exports given their values.
#include "shc_release.h"
// R10's sort_output_sections, find_output_section and partition_sections
// match only with g_output_section_count met before the headers' names.
// Without it, VC4.1 swaps the operands wherever the first two compare an
// index with g_output_section_count. It also swaps the base and index of
// partition_sections' store of NUMBER_COPIED.
#if SHC_VC4
extern int g_output_section_count;
#endif
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_listing.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// The most modules a link may number.
#define MODULE_LIMIT 65535

void SHC_CDECL warn_unplaced_sections(void)
{
    int i;

    g_unplaced_outputs = g_output_sections;
    g_names = g_string_table;
    for (i = 0; i < g_output_section_count; ++i) {
        if (g_unplaced_outputs[i].info == OUTPUT_START_UNNAMED &&
            g_unplaced_outputs[i].number == SECTION_RELOCATABLE &&
            (g_unplaced_outputs[i].attributes & TYPE_MASK) != TYPE_DUMMY &&
            g_unplaced_outputs[i].first_input != -1) {
            report_error(LNK_NO_START_ADDRESS,
                         g_names + g_unplaced_outputs[i].name + 1, 0, 0);
        }
    }
}

void SHC_CDECL layout_sections(void)
{
    int size;
    lnk_output_section *buffer;

    prune_start_groups();
    if (g_autopage == LNK_OPTION_ON && !g_banked_address) {
        report_error(LNK_AUTOPAGE_WITHOUT_PAGES, 0, 0, 0);
        fatal_exit();
    }
    if (g_banked_address == 1 && has_start_group()) {
        report_error(LNK_DUPLICATE_PAGE_START, 0, 0, 0);
        fatal_exit();
    }
    if (!g_output_section_count) {
        if (g_start_count) {
            apply_start_groups(0);
        }
        return;
    }
    size = g_output_section_count * sizeof(*buffer);
    buffer = stock_malloc(size);
    if (!buffer) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    partition_sections(buffer);
    if (g_start_count) {
        apply_start_groups(buffer);
    } else {
        copy_block(buffer, g_output_sections, size);
    }
    place_sections();
    resolve_output_symbols();
    sort_output_sections(buffer);
    stock_free(buffer);
    if (g_form != LNK_FORM_RELOCATABLE) {
        check_section_overlap();
    }
    if (g_start_count) {
        check_start_groups();
    }
    if (g_cpu_seen == 1) {
        check_cpu_ranges();
    }
    if (g_banked_address == 1 && g_autopage != LNK_OPTION_ON) {
        check_section_banks();
    }
    map_output_sections();
}

// Give each input of a shared output section the size of its largest input.
// The section takes that size too. Absolute sections, number 0, keep their
// sizes. VC4.1 keeps place_sections' registers only with this pass in a
// function of its own. Inline, the pass makes it hold g_output_sections in
// EBX, where R10 has EDX. VC5.0 builds R26's code alike either way.
static SHC_INLINE void size_shared_sections(lnk_output_section *output,
                                            int count)
{
    int index, i;
    lnk_input_section *input;
    unsigned int size;

    for (i = 0; i < count; ++i, ++output) {
        if ((output->attributes & ACCESS_MASK) == ACCESS_SHARED &&
            output->number) {
            size = 0;
            for (index = output->first_input; index != -1;
                 index = input->next_in_output) {
                input = &g_input_sections[index];
                if (input->size > size) {
                    size = input->size;
                }
            }
            for (index = output->first_input; index != -1;
                 index = input->next_in_output) {
                input = &g_input_sections[index];
                input->size = size;
            }
            output->size = size;
        }
    }
}

void SHC_CDECL place_sections(void)
{
    // limits[w] is the highest address w bytes can hold. VC4.1 builds R10's
    // wrap and maximum tests only from this order of the locals. With address
    // and size first, it swaps the operands of three of those compares. VC5.0
    // builds R26's code alike from either order.
    unsigned int limits[5];
    unsigned int alignment, page, end, maximum, address, size;
    int form, autopage, width, count, i, index;
    short wrapped;
    lnk_output_section *output;
    lnk_input_section *input;
    const char *name;

    limits[0] = 0;
    limits[1] = 0xff;
    limits[2] = 0xffff;
    limits[3] = 0xffffff;
    limits[4] = 0xffffffff;
    form = g_form;
    if (!form) {
        form = LNK_FORM_ABSOLUTE;
    }
    autopage = g_autopage;
    if (autopage == LNK_OPTION_OFF) {
        autopage = 0;
    }
    address = 0;
    width = g_address_width / 8;
    wrapped = 0;

    count = g_output_section_count;
    size_shared_sections(g_output_sections, count);
    output = g_output_sections;
    i = 0;
    maximum = 0;
    for (; i < count; ++i, ++output) {
        name = g_string_table + output->name + 1;
        alignment = output->alignment;
        if ((output->attributes & TYPE_MASK) == TYPE_DUMMY || !output->number ||
            output->first_input == -1) {
            break;
        }
        if (output->fixed == 1) {
            address = output->address;
        } else if (form == LNK_FORM_ABSOLUTE) {
            // At the first section the originals read placed from before the
            // table. The native build skips the test there.
#if !defined(_MSC_VER)
            if (i != 0 && output[-1].placed == 1 && !output->placed) {
#else
            if (output[-1].placed == 1 && !output->placed) {
#endif
                address = maximum;
            }
            while (address % alignment) {
                ++address;
            }
            output->address = address;
        } else {
            address = 0;
        }
        // The loop for shared sections sets index again. Both originals
        // still load it here for every section. Loading it in the other branch
        // instead shortens R10's function by 2 bytes and R26's by 4.
        index = output->first_input;
        if (g_banked_address == 1) {
            if (address & ABOVE_BANKS) {
                report_error(LNK_PAGE_OVERFLOW, 0, 0, 0);
                fatal_exit();
            }
        } else if (width != 4 && address > limits[width]) {
            report_error(LNK_SECTION_OVERFLOW, name, 0, 0);
            fatal_exit();
        }
        // Both originals raise maximum at the end of each branch. With one
        // test after the branches, the function is 20 bytes shorter in R10 and
        // 4 in R26.
        if ((output->attributes & ACCESS_MASK) == ACCESS_SHARED) {
            size = output->size;
            if (autopage == LNK_OPTION_ON) {
                page = address & BANK_MASK;
                end = (address & OFFSET_MASK) + size;
                if (size) {
                    --end;
                }
                if (end & BANK_MASK) {
                    address = page + BANK_SIZE;
                    output->address = address;
                }
                if (address & ABOVE_BANKS) {
                    report_error(LNK_PAGE_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                }
            }
            for (index = output->first_input; index != -1;
                 index = input->next_in_output) {
                input = &g_input_sections[index];
                input->address = address;
            }
            if (!size) {
                output->limit = address;
                continue;
            }
            if (wrapped == 1) {
                report_error(LNK_SECTION_OVERFLOW, name, 0, 0);
                fatal_exit();
            }
            end = address + size;
            if (end < address) {
                if (!end && width == 4) {
                    if (!output->placed) {
                        wrapped = 1;
                    }
                } else {
                    report_error(LNK_SECTION_OVERFLOW, name, 0, 0);
                    fatal_exit();
                }
            }
            address += output->size;
            output->limit = address - 1;
            if (output->placed == 1 && maximum < address) {
                maximum = address;
            }
        } else {
            for (; index != -1; index = input->next_in_output) {
                input = &g_input_sections[index];
                // An input with a size is aligned to the section's alignment,
                // or under ALIGN_SECTION to its own.
                if (input->size) {
                    if (wrapped == 1) {
                        report_error(LNK_SECTION_OVERFLOW, name, 0, 0);
                        fatal_exit();
                    }
                    if (g_align_section) {
                        alignment = input->alignment;
                    }
                    while (address % alignment) {
                        ++address;
                    }
                }
                if (autopage == LNK_OPTION_ON) {
                    page = address & BANK_MASK;
                    end = input->size + (address & OFFSET_MASK);
                    if (input->size) {
                        --end;
                    }
                    if (end & BANK_MASK) {
                        address = page + BANK_SIZE;
                        if (output->first_input == index) {
                            output->address = address;
                        }
                    }
                    if (address & ABOVE_BANKS) {
                        report_error(LNK_PAGE_OVERFLOW, 0, 0, 0);
                        fatal_exit();
                    }
                }
                input->address = address;
                if (address + input->size < address) {
                    if (!(address + input->size) && width == 4) {
                        if (!output->placed) {
                            wrapped = 1;
                        }
                    } else {
                        report_error(LNK_SECTION_OVERFLOW, name, 0, 0);
                        fatal_exit();
                    }
                }
                address += input->size;
            }
            if (!wrapped && address == output->address) {
                output->limit = address;
                output->size = 0;
            } else {
                output->limit = address - 1;
                output->size = address - output->address;
            }
            if (output->placed == 1 && maximum < address) {
                maximum = address;
            }
        }
    }
    if (i) {
        if (address) {
            --address;
        }
        if (g_banked_address == 1) {
            if (address & ABOVE_BANKS) {
                report_error(LNK_PAGE_OVERFLOW, 0, 0, 0);
                fatal_exit();
            }
        } else if (width != 4 && address > limits[width]) {
            report_error(LNK_SECTION_OVERFLOW, name, 0, 0);
            fatal_exit();
        }
    }
    // Measuring stops at a DUMMY section or a section without inputs.
    for (; i < count; ++i, ++output) {
        if ((output->attributes & TYPE_MASK) == TYPE_DUMMY ||
            output->first_input == -1) {
            break;
        }
        if (!output->number) {
            measure_absolute_section(output);
        }
    }
}

void SHC_CDECL measure_absolute_section(lnk_output_section *output)
{
    int i = output->first_input;
#if SHC_VC4
    unsigned int limit, end, start, size;
    int used;
    lnk_input_section *section;
    short wrapped;
#else
    unsigned int start, limit, end, address, size;
    int used;
    short wrapped;
    lnk_input_section *section;
#endif

    limit = start = g_input_sections[i].address;
    output->address = start;
    used = 0;
    wrapped = 0;
    while (i != -1) {
        section = &g_input_sections[i];
#if SHC_VC4
        if (section->size) {
            // R10's original tests size in memory and reloads it after. It
            // keeps the address in i until it reads the next link. VC4.1
            // builds that only from this arm. R26's makes it load size once
            // and test EAX. VC5.0 builds R26's code only from the other arm.
            // This one makes it reload size too.
            size = *(volatile unsigned int *)&section->size;
            used = 1;
            i = (int)section->address;
            end = i + size - 1;
            if ((unsigned int)i > end) {
#else
        size = section->size;
        if (size) {
            address = section->address;
            used = 1;
            end = address + size - 1;
            if (end < address) {
#endif
                if (!wrapped) {
                    wrapped = 1;
                    limit = end;
                } else if (limit < end) {
                    limit = end;
                }
            } else if (!wrapped && limit < end) {
                limit = end;
            }
        }
        i = section->next_in_output;
    }
    output->limit = limit;
    if (start == limit && used != 1) {
        output->size = 0;
    } else {
        output->size = limit - start + 1;
    }
}

void SHC_CDECL resolve_output_symbols(void)
{
    unsigned int limits[5];
    int width;
    int count, i, n, j, index, id, copy, error;
    int k, section_no;
    int *entry;
    lnk_module *module;
    lnk_input_section *section;
    lnk_symbol *symbol;
    lnk_symbol_info *info;
    unsigned int offset, value;
    const char *name;

    limits[0] = 0;
    limits[1] = 0xff;
    limits[2] = 0xffff;
    limits[3] = 0xffffff;
    limits[4] = 0xffffffff;
    width = g_address_width / 8;
    count = g_module_count;
    for (i = 0; i < count; ++i) {
        module = &g_module_table[i];
        n = module->exports;
        if (module->state || !n) {
            continue;
        }
        entry = &g_export_table[module->first_export];
        for (k = 0; k < n; ++entry, ++k) {
            index = *entry;
            symbol = &g_symbol_table[index];
            info = &g_symbol_aux_table[index];
            if (!(symbol->state & SYMBOL_HAS_VALUE)) {
                name = g_string_table + symbol->name + 1;
                section_no = info->section;
                id = module->first_section;
                for (j = 0; j < section_no; ++j) {
                    id = g_input_sections[id].next;
                }
                section = &g_input_sections[id];
                copy = section->rom_copy;
                if (copy != NO_ROM_COPY) {
                    if (copy == IS_ROM_COPY) {
                        const char *section_name =
                            g_string_table + section->name + 1;
                        report_error(LNK_ILLEGAL_ROM_SECTION, section_name, 0,
                                     0);
                        fatal_exit();
                    } else {
                        section = &g_input_sections[copy];
                        // VC4.1 and VC5.0 build the originals only with the
                        // number held in j. With the number stored directly,
                        // the function is 21 bytes shorter in R10 and 2 in
                        // R26.
                        j = section->number;
                    }
                    info->section = (unsigned short)j;
                }
                if (g_form == LNK_FORM_RELOCATABLE) {
                    symbol->value = info->offset;
                } else {
                    error = 0;
                    offset = info->offset;
                    value = section->address + offset;
                    if (g_banked_address == 1) {
                        if (value & ABOVE_BANKS) {
                            error = 1;
                        }
                    } else if (width == 4) {
                        if (value < offset) {
                            error = 1;
                        }
                    } else if (value > limits[width]) {
                        error = 1;
                    }
                    if (error == 1) {
                        symbol_error(LNK_SYMBOL_OVERFLOW, name, 0, 0,
                                     module->language);
                        fatal_exit();
                    }
                    symbol->value = value;
                }
                symbol->state |= SYMBOL_HAS_VALUE;
            }
        }
    }
}

void SHC_CDECL sort_output_sections(lnk_output_section *buffer)
{
    unsigned int current;
    int count, i;
    unsigned int address;
    int first;
    lnk_output_section *saved;
    unsigned int next;
    int used;
    lnk_output_section *section;
    int found;

#if !defined(_MSC_VER)
    // first is where the sort starts, and used counts the sections in
    // buffer. Under FORM=R the originals set both only when an
    // absolute section follows the SECTION_RELOCATABLE prefix. Otherwise they
    // are left unset. The native build starts them at 0, and returns at once
    // from an empty table.
    if (!g_output_section_count) {
        return;
    }
    section = buffer;
    first = used = 0;
#endif
    saved = buffer;
    count = g_output_section_count;
    if (g_form == LNK_FORM_RELOCATABLE) {
        for (i = 0; i < count; ++i) {
            section = &g_output_sections[i];
            if (section->number != SECTION_RELOCATABLE) {
                break;
            }
        }
        if (i == count) {
            return;
        }
        if (!section->number) {
            copy_block(g_output_sections, buffer, i * sizeof(*buffer));
            buffer += i;
            first = i;
            used = i;
        }
    } else {
        first = used = 0;
    }
    address = 0;
    next = 0;
    while (used < count) {
        for (i = first; i < count; ++i) {
            section = i + g_output_sections;
            if ((section->attributes & TYPE_MASK) == TYPE_DUMMY ||
                section->first_input == -1) {
                break;
            }
            if (section->address == address) {
                copy_block(section, buffer, sizeof(*buffer));
                ++buffer;
                ++used;
            }
        }
        // VC4.1 sets i and found in the order written, and R10's original sets
        // i first. VC5.0 builds R26's code from either order.
        i = first;
        found = 0;
        for (; i < count; ++i) {
            section = &g_output_sections[i];
            if ((section->attributes & TYPE_MASK) == TYPE_DUMMY ||
                section->first_input == -1) {
                break;
            }
            current = section->address;
            if (current > address && (!found || current < next)) {
                next = current;
                found = 1;
            }
        }
        if (address == next) {
            break;
        }
        address = next;
    }
    if (used < count) {
        copy_block(section, buffer, (count - used) * sizeof(*buffer));
    }
    copy_block(saved, g_output_sections, count * sizeof(*buffer));
}

void SHC_CDECL check_section_overlap(void)
{
    int count = g_output_section_count - 1;
    lnk_output_section *base = g_output_sections;
    int i, j;
    char first[12], last[12];

    for (i = 0, j = 1; i < count; ++i, ++j) {
        if ((base[j].attributes & TYPE_MASK) == TYPE_DUMMY ||
            base[j].first_input == -1) {
            break;
        }
        if (base[i].size && base[j].size && base[j].address <= base[i].limit &&
            !(base[i].placed == 1 && base[j].placed == 1)) {
            if (g_banked_address == 1) {
                format_address(base[j].address, first);
                format_address(base[i].limit, last);
            } else {
                stock_sprintf(first, g_layout_hex,
                              (unsigned long)base[j].address);
                stock_sprintf(last, g_layout_hex, (unsigned long)base[i].limit);
            }
            report_error(LNK_ADDRESS_SPACE_DUPLICATE, first, last, 0);
        }
    }
}

void SHC_CDECL check_cpu_ranges(void)
{
    int j, count;
    int error;
    lnk_output_section *section;
    unsigned int start, end, low, high;
    lnk_cpu_record *range;
    int i, ranges;
    const char *name;
    char first[12], last[12];

    ranges = g_cpu_record_count;
    section = g_output_sections;
    // VC4.1 and VC5.0 build both originals only with i cleared ahead of
    // count. With i = 0 in the for, VC4.1 loads count earlier, and VC5.0
    // stores count before i.
    i = 0;
    count = g_output_section_count;
    for (; i < count; ++i, ++section) {
        if ((section->attributes & TYPE_MASK) == TYPE_DUMMY ||
            section->first_input == -1) {
            break;
        }
        start = section->address;
        end = section->limit;
        range = g_cpu_record_table;
        for (j = 0; j < ranges; ++j, ++range) {
            low = range->first;
            high = range->last;
            if (end < low) {
                break;
            }
            if (start > high) {
                continue;
            }
            error = 0;
            if (range->kind == RANGE_INACCESSIBLE) {
                error = 1;
            } else if (end > high) {
                error = 2;
            }
            if (error) {
                name = g_string_table + section->name + 1;
                if (error == 2) {
                    if (g_cpucheck == 1) {
                        report_error(LNK_INVALID_MEMORY_MAP, 0, 0, 0);
                        fatal_exit();
                    } else {
                        stock_sprintf(first, g_layout_hex,
                                      (unsigned long)(high + 1));
                        stock_sprintf(last, g_layout_hex, (unsigned long)end);
                        report_error(LNK_SECTION_SPANS_AREAS, name, first,
                                     last);
                    }
                } else if (g_cpucheck == 1) {
                    report_error(LNK_INVALID_MEMORY_MAP, 0, 0, 0);
                    fatal_exit();
                } else {
                    report_error(LNK_INACCESSIBLE_RANGE, name, 0, 0);
                }
            }
        }
    }
}

void SHC_CDECL check_section_banks(void)
{
    int i = 0;
    int count = g_output_section_count;
    char *names = g_string_table;
    lnk_output_section *section = g_output_sections;
    unsigned int start, end, changed;

    for (; i < count; ++i, ++section) {
        if ((section->attributes & TYPE_MASK) == TYPE_DUMMY ||
            section->first_input == -1) {
            break;
        }
#if SHC_VC4
        // R10's original XORs with limit as the first operand. The volatile
        // read of address gets VC4.1 to that order.
        start = ((const volatile lnk_output_section *)section)->address;
#else
        start = section->address;
#endif
        end = section->limit;
        changed = start ^ end;
        if (changed & BANK_MASK) {
            report_error(LNK_SECTION_CROSSES_PAGE, names + section->name + 1, 0,
                         0);
        }
    }
}

void SHC_CDECL map_output_sections(void)
{
    int count = g_output_section_count;
    int *map, i;
    lnk_output_section *section;

    resize_table(LNK_SECTION_MAP, count);
    map = g_section_map;
    section = g_output_sections;
    for (i = 0; i < count; ++i, ++section) {
        map[section->original] = i;
    }
}

int SHC_CDECL find_output_section(int name, int index,
                                  const lnk_output_section *sections)
{
    int name_offset;
    const char *target;

    if (!sections) {
        sections = g_output_sections;
    }
    g_output_names = g_string_table;
    for (; index < g_output_section_count; index++) {
        if (sections[index].first_input == -1 ||
            sections[index].number == NUMBER_COPIED) {
            continue;
        }
        // VC4.1 builds R10's code only with target and name_offset. With one
        // call that forms both names, the function is 1 byte longer.
        target = g_output_names + name;
        name_offset = sections[index].name;
        if (compare_names(name_offset + g_output_names, target) == 0) {
            return index;
        }
    }
    return -1;
}

void SHC_CDECL partition_sections(lnk_output_section *buffer)
{
    int count, i, index, next;

    g_placement_outputs = g_output_sections;
    count = g_output_section_count;
    index = count - 1;
    for (i = count - 1; i >= 0; --i) {
        if (g_placement_outputs[i].first_input == -1) {
            copy_block(&g_placement_outputs[i], &buffer[index],
                       sizeof(*buffer));
            g_placement_outputs[i].number = NUMBER_COPIED;
            --index;
        }
    }
    for (i = count - 1; i >= 0; --i) {
        if (g_placement_outputs[i].number != NUMBER_COPIED &&
            (g_placement_outputs[i].attributes & TYPE_MASK) == TYPE_DUMMY) {
            copy_block(&g_placement_outputs[i], &buffer[index],
                       sizeof(*buffer));
            g_placement_outputs[i].number = NUMBER_COPIED;
            --index;
        }
    }
    for (i = count - 1; i >= 0; --i) {
        // The second test implies the first, but both originals make both.
        // VC4.1 and VC5.0 make only the tests that are written.
        if (g_placement_outputs[i].number != NUMBER_COPIED &&
            !g_placement_outputs[i].number) {
            copy_block(&g_placement_outputs[i], &buffer[index],
                       sizeof(*buffer));
            g_placement_outputs[i].number = NUMBER_COPIED;
            --index;
        }
    }
    // VC4.1 and VC5.0 clear the two in the order written, and both originals
    // clear i first.
    i = 0;
    index = 0;
    for (; i < count; ++i) {
        if (g_placement_outputs[i].number != NUMBER_COPIED) {
            copy_block(&g_placement_outputs[i], &buffer[index],
                       sizeof(*buffer));
            g_placement_outputs[i].number = NUMBER_COPIED;
            ++index;
#if SHC_VC4
            // VC4.1 builds R10's loop only from this shape, which finds the
            // next section in the loop's test and reaches it by a byte
            // offset. From the plain loop it builds a function 28 bytes
            // longer, with its registers assigned otherwise.
            next = i + 1;
            while ((next = find_output_section(g_placement_outputs[i].name,
                                               next, 0)) != -1) {
                unsigned int offset = next * sizeof(*buffer);
                copy_block((char *)g_placement_outputs + offset, &buffer[index],
                           sizeof(*buffer));
                ++index;
                ((lnk_output_section *)((char *)g_placement_outputs + offset))
                    ->number = NUMBER_COPIED;
                ++next;
            }
#else
            next = find_output_section(g_placement_outputs[i].name, i + 1, 0);
            while (next != -1) {
                copy_block(&g_placement_outputs[next], &buffer[index],
                           sizeof(*buffer));
                ++index;
                g_placement_outputs[next].number = NUMBER_COPIED;
                next = find_output_section(g_placement_outputs[i].name,
                                           next + 1, 0);
            }
#endif
        }
    }
}

void SHC_CDECL group_input_sections(void)
{
    int count, id, item, i, found, conflict, index, n;
    unsigned short attr, permissions, flags;
    lnk_input *input;
    lnk_module *module;
    lnk_input_section *section;
    lnk_output_section *output;
    const char *name;
    int saved;
    int inputs;

    number_rof_modules();
    input = g_input_table;
    for (inputs = g_input_count, count = 0; count < inputs; ++count, ++input) {
        if (!input->exchange) {
            id = input->first_module;
            while (id != -1) {
                module = &g_module_table[id];
                item = module->first_section;
                while (item != -1) {
                    section = &g_input_sections[item];
                    found = 0;
                    attr = (section->attributes >> 16) & 255;
                    permissions = (section->attributes >> 8) & 255;
                    flags = section->attributes & 255;
                    name = g_string_table + section->name;
                    n = g_output_section_count;
                    conflict = 0;
                    for (i = 0, output = g_output_sections; i < n;
                         ++i, ++output) {
                        if (!compare_names(name,
                                           g_string_table + output->name)) {
                            if ((unsigned short)section->relative ==
                                    output->number &&
                                section->alignment == output->alignment &&
                                attr == output->attributes &&
                                permissions == output->permissions &&
                                flags == output->flags) {
                                found = 1;
                                index = i;
                                break;
                            }
                            if (g_align_section == 1 &&
                                (unsigned short)section->relative ==
                                    output->number &&
                                section->alignment != output->alignment &&
                                attr == output->attributes &&
                                permissions == output->permissions &&
                                flags == output->flags) {
                                found = 1;
                                index = i;
                                break;
                            }
                            ++conflict;
                        }
                    }
                    if (conflict > 0 && !found) {
                        report_error(LNK_ATTRIBUTE_MISMATCH, name + 1, 0, 0);
                    }
                    if (!found) {
                        i = resize_table(LNK_OUTPUT_SECTIONS, 1);
                        section->output = i;
                        output = &g_output_sections[i];
                        output->name = section->name;
                        output->number = section->relative;
                        output->alignment = section->alignment;
                        output->attributes = attr;
                        output->permissions = permissions;
                        output->flags = flags;
                        // This store is dead. R10's original makes it, a
                        // 7-byte MOV, which VC4.1 leaves out without this
                        // line. VC5.0 builds R26's code either way.
                        output->limit = 0;
                        output->first_input = item;
                        output->rom_copy = NO_ROM_COPY;
                        output->original = i;
                        output->address = 0;
                        output->size = 0;
                        output->limit = 0;
                        output->info = 0;
                        output->program = 0;
                        output->placed = 0;
                        output->fixed = 0;
                    } else {
                        section->output = index;
                        output = &g_output_sections[index];
                        // Append item to the end of the output's chain. Both
                        // originals walk the chain in item itself. saved holds
                        // the item to append. With a separate cursor, VC4.1
                        // and VC5.0 make the frame 4 bytes larger.
                        saved = item;
                        item = output->first_input;
                        while (item != -1) {
                            section = &g_input_sections[item];
                            item = section->next_in_output;
                        }
                        item = saved;
                        section->next_in_output = item;
                        if (!output->number) {
                            order_input_section(output);
                        }
                        section = &g_input_sections[item];
                    }
                    item = section->next;
                }
                id = module->next;
            }
        }
    }
}

void SHC_CDECL order_input_section(lnk_output_section *output)
{
    int last;
    unsigned int address;
    int i;
    int previous;
    lnk_input_section *prev, *section;

    i = output->first_input;
    previous = -1;
    last = i;
    while (i != -1) {
        previous = last;
        last = i;
        i = g_input_sections[i].next_in_output;
    }
    prev = &g_input_sections[previous];
    section = &g_input_sections[last];
    address = section->address;
    if (prev->address > address) {
        prev->next_in_output = -1;
        i = output->first_input;
        previous = -1;
        while (i != -1) {
            prev = &g_input_sections[i];
            if (prev->address > address) {
                break;
            }
            previous = i;
            i = prev->next_in_output;
        }
        if (previous == -1) {
            section->next_in_output = output->first_input;
            output->first_input = last;
        } else {
            prev = &g_input_sections[previous];
            section->next_in_output = prev->next_in_output;
            prev->next_in_output = last;
        }
    }
}

// Walk the module chain from index, where *link holds index. Unlink each
// module that has left the link. Number the rest, counting up from
// *number.
static SHC_INLINE void number_chain(int *link, int *number, int index)
{
    lnk_module *module;

    while (index != -1) {
        module = &g_module_table[index];
        if (module->state) {
            *link = module->next;
        } else {
            module->number = (*number)++;
            link = &module->next;
        }
        index = module->next;
    }
}

void SHC_CDECL number_rof_modules(void)
{
    int i;
    lnk_input *input = g_input_table;
    int number = 0;
    int count = g_input_count;

    for (i = 0; i < count; ++i, ++input) {
        if (!input->exchange) {
            number_chain(&input->first_module, &number, input->first_module);
        }
    }
    if (number > MODULE_LIMIT) {
        report_error(LNK_TOO_MANY_UNITS, 0, 0, 0);
        fatal_exit();
    }
    g_output_modules = (short)number;
}

// A counted name is an unsigned length byte and that many bytes, NULs too.
#if SHC_VC4
// Return 0 if a's bytes after its length byte match b's, else result.
// VC4.1 orders this loop's tests as R10 does only in a function of its own,
// comparing the index with the length at the loop's head and foot. Inline,
// it tests the length first and compares only at the foot. VC5.0 builds
// R26's loop only inline. The helper makes it read b through an offset
// from a.
static SHC_INLINE int compare_name_payload(int result, const char *b,
                                           const char *a)
{
    int length, i;

    i = 0;
    length = (unsigned char)*a;
    for (; i < length; i++) {
        if (*++a != *++b) {
            break;
        }
    }
    if (i == length) {
        result = 0;
    }
    return result;
}

int SHC_CDECL compare_names(const char *a, const char *b)
{
    int result = -1;

    if (*b == *a) {
        result = compare_name_payload(result, b, a);
    }
    return result;
}
#else
int SHC_CDECL compare_names(const char *a, const char *b)
{
    int i, length, result;

    result = -1;
    if (*a == *b) {
        i = 0;
        length = (unsigned char)*a;
        for (; i < length; i++) {
            if (*++a != *++b) {
                break;
            }
        }
        if (i == length) {
            result = 0;
        }
    }
    return result;
}
#endif
