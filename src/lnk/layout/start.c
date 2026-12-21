// START: the output sections it names, placed at its addresses, and its
// groups, sections that share one address.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_listing.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// Each original loads g_start_records once, ahead of the loop's first count
// test. VC4.1 keeps the load there only through a volatile read. VC5.0 keeps
// it there without one.
#if SHC_VC4
#define START_RECORDS (*(lnk_start_record *volatile *)&g_start_records)
#else
#define START_RECORDS g_start_records
#endif

void SHC_CDECL sort_start_groups(void)
{
    int index, i, j, count;
    unsigned int min, address;
    lnk_start temp;

    g_placement_starts = g_start_table;
    count = g_start_count;
    for (i = 0; i < count; ++i) {
        j = i + 1;
        index = i;
        min = g_placement_starts[i].address +
              ((unsigned int)g_placement_starts[i].bank << BANK_SHIFT);
        for (; j < count; ++j) {
            address = g_placement_starts[j].address +
                      ((unsigned int)g_placement_starts[j].bank << BANK_SHIFT);
            if (min > address) {
                index = j;
                min = address;
            }
        }
        if (i != index) {
            copy_block(&g_placement_starts[i], &temp, sizeof(temp));
            copy_block(&g_placement_starts[index], &g_placement_starts[i],
                       sizeof(temp));
            copy_block(&temp, &g_placement_starts[index], sizeof(temp));
        }
    }
}

void SHC_CDECL apply_start_groups(lnk_output_section *buffer)
{
    unsigned int limits[5];
    char text[12];
#if SHC_VC4
    // R10's original loads buffer from the stack for each section it
    // indexes. VC4.1 builds that code in apply_start_groups only with the int
    // copy base.
    int base;
#endif
    unsigned int address;
    int starts, i, j, k, count, used, first, width;
    short seen;
    lnk_output_section *section;

    limits[0] = 0;
    limits[1] = 0xff;
    limits[2] = 0xffff;
    limits[3] = 0xffffff;
    limits[4] = 0xffffffff;
    g_placement_names = g_section_table;
    g_placement_outputs = g_output_sections;
    g_placement_starts = g_start_table;
    g_placement_inputs = g_input_sections;
    starts = g_start_count;
    count = g_output_section_count;
    g_output_names = g_string_table;
    sort_start_groups();
    used = 0;
    for (i = 0; i < starts; ++i) {
        if (!g_banked_address && g_placement_starts[i].relative == 1) {
            report_error(LNK_PAGE_WITHOUT_PAGES, 0, 0, 0);
            fatal_exit();
        }
        address = (unsigned int)g_placement_starts[i].address;
        width = g_address_width / 8;
        if (width != 4 && address > limits[width]) {
            report_error(LNK_SECTION_OVERFLOW,
                         g_output_names +
                             g_placement_names[g_placement_starts[i].first] + 1,
                         0, 0);
            fatal_exit();
        }
        address += (unsigned int)g_placement_starts[i].bank << BANK_SHIFT;
        first = g_placement_starts[i].first;
#if SHC_VC4
        // VC4.1 and VC5.0 each clear j and seen in the order written. R10's
        // original clears j first, and R26's seen.
        j = 0;
        seen = 0;
#else
        seen = 0;
        j = 0;
#endif
        for (; j < g_placement_starts[i].count; ++j, ++first) {
            k = find_output_section(g_placement_names[first], 0, buffer);
            if (k == -1) {
                report_error(LNK_SECTION_NOT_FOUND,
                             g_output_names + g_placement_names[first] + 1, 0,
                             0);
                continue;
            }
#if SHC_VC4
            base = (int)buffer;
            section = (lnk_output_section *)(base + k * sizeof(*section));
#else
            section = &buffer[k];
#endif
            if ((section->attributes & TYPE_MASK) == TYPE_DUMMY ||
                section->number != SECTION_RELOCATABLE) {
                report_error(LNK_ILLEGAL_START_SECTION,
                             g_output_names + section->name + 1, 0, 0);
                fatal_exit();
                // fatal_exit never returns. In both originals a jump to the
                // next pass follows the call. VC4.1 and VC5.0 emit that jump
                // only with this continue.
                continue;
            }
            section->placed = g_placement_starts[i].group;
            if (!seen) {
                if (address % section->alignment) {
                    if (g_banked_address == 1) {
                        format_address(address, text);
                    } else {
                        stock_sprintf(
                            text, g_layout_hex,
                            (unsigned long)(unsigned int)g_placement_starts[i]
                                .address);
                    }
                    report_error(LNK_ILLEGAL_START_ALIGNMENT, text, 0, 0);
                    fatal_exit();
                }
                section->address = address;
                section->fixed = 1;
                seen = 1;
            }
            section->info = OUTPUT_START_NAMED;
            copy_block(section, &g_placement_outputs[used++], sizeof(*section));
            section->number = NUMBER_COPIED;
            for (++k; k < count; ++k) {
#if SHC_VC4
                base = (int)buffer;
                section = (lnk_output_section *)(base + k * sizeof(*section));
#else
                section = &buffer[k];
#endif
                if ((section->attributes & TYPE_MASK) == TYPE_DUMMY ||
                    !section->number) {
                    break;
                }
                if (compare_names(g_output_names + g_placement_names[first],
                                  g_output_names + section->name)) {
                    break;
                }
                section->info = OUTPUT_START_NAMED;
                copy_block(section, &g_placement_outputs[used++],
                           sizeof(*section));
                section->number = NUMBER_COPIED;
            }
        }
    }
    for (k = 0; k < count; ++k) {
        section = &buffer[k];
        if (section->number != NUMBER_COPIED) {
            section->info = OUTPUT_START_UNNAMED;
            copy_block(section, &g_placement_outputs[used++], sizeof(*section));
            section->number = NUMBER_COPIED;
        }
    }
}

int SHC_CDECL has_start_group(void)
{
    int i, result = 0;
    lnk_start *start;
    // The loop makes this test too, and both originals make it twice. Without
    // it here, the function has 45 bytes by VC4.1 and 48 by VC5.0, not 50.
    if (g_start_count) {
        start = g_start_table;
        for (i = 0; i < g_start_count; ++i) {
            if (start[i].group == 1) {
                result = 1;
                break;
            }
        }
    }
    return result;
}

void SHC_CDECL check_start_groups(void)
{
    unsigned int other, groups;
    lnk_start *starts = g_start_table;
    unsigned int index;
    int matched;
    lnk_start_record *records;
    unsigned int n, size;
    int i, length, first;
    lnk_start_record *copy;

    sort_start_records();
    groups = count_start_groups();
    if (groups) {
        for (i = 0; i < g_start_count; ++i) {
            if (starts[i].group == 1) {
                first = starts[i].first;
                size = measure_start_sections(starts[i].count, first);
                length = 1;
                matched = 0;
                for (; i + length < g_start_count; ++length) {
                    if (starts[i + length].group == 1 &&
                        starts[i].address == starts[i + length].address) {
                        other = measure_start_sections(
                            starts[i + length].count, starts[i + length].first);
                        if (size < other) {
                            size = other;
                        }
                        matched = 1;
                    } else {
                        set_start_size(starts[i].address, size);
                        i += length - 1;
                        matched = 0;
                        break;
                    }
                }
                if (matched == 1) {
                    set_start_size(starts[i].address, size);
                    i += length - 1;
                }
            }
        }

        copy = stock_malloc(groups * sizeof(*copy));
        if (!copy) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        records = START_RECORDS;
        // VC4.1 and VC5.0 clear the two in the order written, and both
        // originals clear index first.
        index = 0;
        n = 0;
        for (; index < g_start_record_count; ++index) {
            if (records[index].group == 1 && n < groups) {
                copy_block(&records[index], &copy[n], sizeof(*copy));
                ++n;
            }
        }
        check_start_overlap(copy, groups);
        stock_free(copy);
    }
}

int SHC_CDECL count_start_groups(void)
{
    unsigned int i;
    lnk_start_record *record = START_RECORDS;
    int count = 0;
    for (i = 0; i < g_start_record_count; ++i) {
        if (record[i].group == 1) {
            ++count;
        }
    }
    return count;
}

void SHC_CDECL check_start_overlap(const lnk_start_record *records,
                                   unsigned int count)
{
    unsigned int i, j;

#if !defined(_MSC_VER)
    if (!count) {
        return;
    }
#endif
    for (i = 0, j = 1; i < count - 1; ++i, ++j) {
        if (records[i].size && records[j].size) {
            unsigned int limit =
                (unsigned int)records[i].address + records[i].size - 1;
            if ((unsigned int)records[j].address <= limit) {
                report_error(LNK_ADDRESS_SPACE_DUPLICATE, 0, 0, 0);
            }
        }
    }
}

unsigned int SHC_CDECL measure_start_sections(int count, int first)
{
    int i, index;
    unsigned int size;
    lnk_output_section *sections;
    int *names;

    sections = g_output_sections;
    // VC4.1 and VC5.0 clear i and size in the order written, and both originals
    // clear i first.
    i = 0;
    names = g_section_table;
    size = 0;
    for (; i < count; ++i) {
        index = find_output_section(names[first + i], 0, 0);
        if (index != -1) {
            lnk_output_section *section = &sections[index];
            size += section->size;
            if (i != count - 1) {
                // VC4.1 builds R10's code only with the rounding done in
                // aligned. With size rounded directly, VC4.1 compares count
                // with ESI ahead of the loop, where R10 has EDI.
                unsigned int aligned = size;
                // An alignment of 0 divides by zero in the originals. The
                // native build leaves the total unrounded instead.
#if !defined(_MSC_VER)
                if (!section->alignment) {
                    continue;
                }
#endif
                // A total within one alignment of 2^32 wraps here, and
                // rounds up to 0.
                while (aligned % section->alignment) {
                    ++aligned;
                }
                size = aligned;
            }
        }
    }
    return size;
}

void SHC_CDECL set_start_size(unsigned int address, unsigned int size)
{
    unsigned int i;
    lnk_start_record *records = START_RECORDS;

    for (i = 0; i < g_start_record_count; ++i) {
        if ((unsigned int)records[i].address == address) {
            records[i].size = size;
            break;
        }
    }
}

void SHC_CDECL sort_start_records(void)
{
    unsigned int min, index;
    lnk_start_record temp;
    unsigned int j;
    lnk_start_record *records;
    unsigned int count, i;

    records = g_start_records;
    count = g_start_record_count;
    for (i = 0; i < count; ++i) {
        j = i + 1;
        index = i;
        min = records[i].address;
        for (; j < count; ++j) {
            unsigned int other = records[j].address;
            if (min > other) {
                index = j;
                min = other;
            }
        }
        if (i != index) {
            copy_block(&records[i], &temp, sizeof(temp));
            copy_block(&records[index], &records[i], sizeof(temp));
            copy_block(&temp, &records[index], sizeof(temp));
        }
    }
}

int SHC_CDECL start_for_section(const char *name, const lnk_start *start,
                                int count)
{
    int i, j;
    int *sections = g_section_table;
    const char *strings = g_string_table;

    for (i = 0; i < count; ++i) {
        for (j = 0; j < start[i].count; ++j) {
            int off = sections[start[i].first + j];
            if (!strcmp(name, strings + 1 + off)) {
                return i;
            }
        }
    }
    return -1;
}

void SHC_CDECL prune_start_groups(void)
{
    lnk_start *starts = g_start_table;
    int *names = g_section_table;
    int i, j, first, found, empty, length, matched, k;

    for (i = 0; i < g_start_count; ++i) {
        j = 0;
        first = starts[i].first;
        found = 0;
        for (; j < starts[i].count; j++, ++first) {
            if (find_output_section(names[first], 0, 0) != -1) {
                found = 1;
            }
        }
        if (!found) {
            starts[i].placed |= START_EMPTY;
        }
    }
    // Neither original resets empty between groups. It counts the marked
    // entries of every group so far. One entry that names no section thus
    // counts against each later group too.
    empty = 0;
    for (i = 0; i < g_start_count; ++i) {
        if (starts[i].group == 1) {
            empty += starts[i].placed;
            length = 1;
            matched = 0;
            while (i + length < g_start_count) {
                if (starts[i + length].group == 1 &&
                    starts[i].address == starts[i + length].address) {
                    empty += starts[i + length].placed;
                    ++length;
                    matched = 1;
                } else {
                    if (length - empty < 2) {
                        clear_start_group(starts[i].address);
                        for (k = 0; k < length; ++k) {
                            starts[i + k].placed |= START_DISSOLVED;
                        }
                    }
                    i += length - 1;
                    matched = 0;
                    break;
                }
            }
            if (matched == 1) {
                if (length - empty < 2) {
                    clear_start_group(starts[i].address);
                    for (k = 0; k < length; ++k) {
                        starts[i + k].placed |= START_DISSOLVED;
                    }
                }
                i += length - 1;
            }
        }
    }
}

void SHC_CDECL clear_start_group(unsigned int address)
{
    unsigned int i;
    lnk_start_record *records = START_RECORDS;

    for (i = 0; i < g_start_record_count; ++i) {
        if ((unsigned int)records[i].address == address) {
            records[i].group = 0;
            break;
        }
    }
}
