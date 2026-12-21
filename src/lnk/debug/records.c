// A debug file's .debug records relocated into the output's: addresses and
// line table offsets fixed, string offsets written as their strings, and
// references moved with the records they name.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_debug.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_tables.h"
#include "lnk_types.h"

void SHC_CDECL relocate_debug_records(lnk_debug_file *input)
{
    unsigned int size = measure_debug_records(input);

    input->debug_base += size;
    fix_debug_references(input);
    finish_debug_ranges(input);
    output_debug_records(input, size);
}

unsigned int SHC_CDECL measure_debug_records(lnk_debug_file *input)
{
#if SHC_VC4
    // VC4.1 builds R10's code only from this order of the locals, with i in
    // EDI and &relocs[i] in EBX. R26's order swaps the two registers. VC5.0
    // builds R26's code only from the other order. This one makes it clear
    // [ESP+0x10] before the loop's first test, not after it.
    unsigned int i;
    unsigned short index = 0;
    lnk_debug_reloc *relocs = input->debug_relocs;
    int delta = 0;
    unsigned int info, offset;
    int section;
    int shift = 0;
    unsigned int count = input->range_count;
    lnk_range_block *block = input->ranges;
#else
    lnk_debug_reloc *relocs = input->debug_relocs;
    int delta = 0, shift = 0;
    unsigned int count = input->range_count;
    unsigned short index = 0;
    lnk_range_block *block = input->ranges;
    unsigned int i, info, offset;
    int section;
#endif

    for (i = 0; i < input->debug_count; ++i) {
        info = relocs[i].info;
        section = debug_section_index(input->strings.text + info);
        offset = relocs[i].offset;
        switch (section) {
        case DEBUG_SECTION_DEBUG:
            break;
        case DEBUG_SECTION_LINE:
            fix_line_reference(input, input->debug + offset);
            break;
        case DEBUG_SECTION_STR_DEBUG:
            expand_debug_string(input, input->debug + offset, &delta,
                                &relocs[i]);
            adjust_debug_ranges(&count, &index, &block, relocs[i].offset, shift,
                                delta, input);
            shift += delta;
            break;
        case DEBUG_SECTION_ENUM_VAL:
            i += expand_enum_strings(input, input->debug + offset, &delta,
                                     &relocs[i], i);
            adjust_debug_ranges(&count, &index, &block, relocs[i].offset, shift,
                                delta, input);
            shift += delta;
            break;
        default:
            fix_debug_address(input, input->debug + offset,
                              input->strings.text + info);
            break;
        }
    }
    adjust_debug_ranges(&count, &index, &block, (unsigned int)-1, shift, 0,
                        input);
    return input->debug_size + shift;
}

void SHC_CDECL fix_line_reference(lnk_debug_file *input, unsigned char *data)
{
    lnk_cursor p;
    unsigned char found = 0;
    lnk_line_reloc *lines = input->line_relocs;
    unsigned int value, i;

    p.dest = data + 2;
    value = read_be32(&p.src);
    p.dest -= 4;
    for (i = 0; i < input->line_count; ++i) {
        if (value == lines[i].source) {
            value = lines[i].target;
            found = 1;
            break;
        }
    }
    if (!found) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    }
    write_be32(&p.dest, value);
}

void SHC_CDECL expand_debug_string(lnk_debug_file *input, unsigned char *data,
                                   int *delta, lnk_debug_reloc *reloc)
{
    lnk_cursor p;
    unsigned short attribute;
    const char *text;
    unsigned int off;
    int length;

    p.dest = data;
    attribute = read_be16(&p.src);
    attribute = (attribute & ATTRIBUTE_MASK) + FORM_STRING;
    p.dest -= 2;
    write_be16(&p.dest, attribute);
    off = read_be32(&p.src);
    text = input->debug_strings.text + off;
    reloc->text = (const unsigned char *)text;
    for (length = 0; text[length]; ++length)
        ;
    reloc->length = length;
    // The string and its NUL take the place of a 4-byte offset.
    *delta = length - 3;
}

void SHC_CDECL adjust_debug_ranges(unsigned int *remaining,
                                   unsigned short *index,
                                   lnk_range_block **start, unsigned int offset,
                                   int shift, int delta, lnk_debug_file *input)
{
    unsigned int count = *remaining;
    unsigned short i = *index;
    lnk_range_block *block = *start;
    unsigned char found = 0;
    unsigned int first, end;

    first = block->entries[i].offset;
    end = first + block->entries[i].size;
    if (first < offset && end > offset) {
        block->entries[i].output_size += delta;
        found = 1;
    } else {
        ++i;
        --count;
        while (count > 0) {
            for (; i < LNK_RANGE_ENTRIES; ++i) {
                first = block->entries[i].offset;
                end = first + block->entries[i].size;
                // Both originals add shift in each branch. One addition before
                // the test makes the function 3 bytes longer in R10 and 7
                // shorter in R26.
                if (first < offset && end < offset) {
                    block->entries[i].output_offset += shift;
                    found = 2;
                    if (--count == 0) {
                        break;
                    }
                } else {
                    block->entries[i].output_offset += shift;
                    block->entries[i].output_size += delta;
                    found = 1;
                    break;
                }
            }
            if (found == 1) {
                break;
            }
            block = block->next;
            i = 0;
        }
    }
    if (!found) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    }
    *remaining = count;
    *index = i;
    *start = block;
}

void SHC_CDECL fix_debug_address(lnk_debug_file *input, unsigned char *data,
                                 const char *name)
{
    lnk_cursor p;
    unsigned int length = 1;
    unsigned int address, count;
    unsigned char opcode;
    unsigned short attribute, form;
    lnk_input_section *section;
    unsigned int value, i;
    int index;

    p.dest = data;
    address = (unsigned int)-1;
    // length is 1 here. VC4.1 and VC5.0 build the same code from count = 1.
    count = length;
    attribute = read_be16(&p.src);
    form = attribute & FORM_MASK;
    attribute &= ATTRIBUTE_MASK;
    switch (attribute) {
    case AT_LOCATION:
        if (form == FORM_BLOCK2) {
            read_be16(&p.src);
        } else {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
            fatal_exit();
        }
        opcode = *p.src++;
        if (opcode != OP_ADDR) {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
            fatal_exit();
        }
        break;
    case AT_LOW_PC:
    case AT_HIGH_PC:
        break;
    case AT_ADDRESS_RANGES:
        if (form == FORM_BLOCK4) {
            length = read_be32(&p.src);
            if (length % 8) {
                report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
                fatal_exit();
            } else {
                count = length / 8;
            }
        } else {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
            fatal_exit();
        }
        break;
    default:
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
        break;
    }

    for (index = input->module->first_section; index != -1;
         index = section->next) {
        section = g_input_sections + index;
        if (!strcmp(name, g_string_table + section->name + 1)) {
            if (section->rom_copy != NO_ROM_COPY &&
                section->rom_copy != IS_ROM_COPY) {
                section = g_input_sections + section->rom_copy;
            }
            address = section->address;
            break;
        }
    }
    if (address == (unsigned int)-1) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    } else {
        for (i = count; i > 0; --i) {
            value = read_be32(&p.src);
            p.dest -= 4;
            write_be32(&p.dest, value + address);
#if !defined(_MSC_VER)
            // A lone address may end the section, with no length after
            // it. Stop before stepping past where one would be.
            if (i == 1) {
                break;
            }
#endif
            p.dest += 4;
        }
    }
}

unsigned int SHC_CDECL expand_enum_strings(lnk_debug_file *input,
                                           unsigned char *data, int *delta,
                                           lnk_debug_reloc *reloc,
                                           unsigned int index)
{
    const unsigned char *p = data;
    unsigned int size, off;
    const char *text;
    unsigned int i, count = 0;
    int length;
    const char *name;
    int shift = 0;
    unsigned char *dest = data;
    const unsigned char *item;

    size = read_be32(&p);
#if !defined(_MSC_VER)
    // The originals read one relocation past the table, and ignore it.
    if (index + 1 >= input->debug_count) {
        *delta = 0;
        return 0;
    }
#endif
    ++reloc;
    name = input->strings.text + reloc->info;
    item = input->debug + reloc->offset;
    i = index + 1;
    while (i < input->debug_count &&
           debug_section_index(name) == DEBUG_SECTION_ENUM_STR) {
        ++count;
        off = read_be32(&item);
        text = input->debug_strings.text + off;
        reloc->text = (const unsigned char *)text;
        for (length = 0; text[length]; ++length)
            ;
        reloc->length = length;
        // As in expand_debug_string, the string replaces a 4-byte offset.
        shift += length - 3;
        size += length - 3;

#if !defined(_MSC_VER)
        // The originals read the name of the relocation past the table's
        // last, and ignore it.
        if (i + 1 >= input->debug_count) {
            break;
        }
#endif
        item += 4;
        ++reloc;
        name = input->strings.text + reloc->info;
        ++i;
    }
    *delta = shift;
    write_be32(&dest, size);
    return count;
}

void SHC_CDECL fix_debug_references(lnk_debug_file *input)
{
    lnk_range_block *block = input->ranges;
    lnk_range_block **blocks;
    lnk_debug_reloc *reloc;
    unsigned int i, offset;
    int section;
    unsigned int info;

    blocks = calloc(input->range_blocks, sizeof(*blocks));
    for (i = 0; i < input->range_blocks; ++i) {
        blocks[i] = block;
        block = block->next;
    }
    reloc = input->debug_relocs;
    for (i = 0; i < input->debug_count; ++i) {
        info = reloc[i].info;
        section = debug_section_index(input->strings.text + info);
        offset = reloc[i].offset;
        if (section == DEBUG_SECTION_DEBUG) {
            fix_debug_reference(input, input->debug + offset, blocks);
        }
    }
    stock_free(blocks);
}

void SHC_CDECL fix_debug_reference(lnk_debug_file *input, unsigned char *data,
                                   lnk_range_block **blocks)
{
    lnk_cursor p;
    unsigned char found;
    unsigned int high, end, target, mid, last, top, low;
    lnk_range_block *block;
    unsigned int length;

#if !defined(_MSC_VER)
    // Each use of target follows a store or fatal_exit, which never returns.
    // The native compiler can't see that, and would warn of an unset value.
    target = 0;
#endif
    p.dest = data;
    found = 0;
    // VC4.1 builds R10's code only from a signed byte: it masks AL and widens
    // it with MOVSX. From the unsigned form, it widens the word into ECX and
    // masks that.
    switch ((signed char)(read_be16(&p.src) & FORM_MASK)) {
    case FORM_REF:
        target = read_be32(&p.src);
        p.dest -= 4;
        break;
    case FORM_BLOCK2:
        length = read_be16(&p.src);
        p.dest += length - 4;
        target = read_be32(&p.src);
        p.dest -= 4;
        break;
    // Both originals list these forms in the switch's jump table, though
    // they fail as any other form does.
    case FORM_BLOCK4:
    case FORM_DATA2:
    case FORM_DATA4:
    case FORM_DATA8:
    default:
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
        break;
    }
    // Binary-search the blocks, then the entries, for the record at target.
    block = blocks[0];
    if (input->range_count % LNK_RANGE_ENTRIES) {
        last = input->range_count % LNK_RANGE_ENTRIES - 1;
    } else {
        last = LNK_RANGE_ENTRIES - 1;
    }
#if SHC_VC4
    // R10 keeps the block count in top, and R26 the last block's index.
    // VC4.1 builds R10's test only from the count, as a SUB and a compare
    // with 1. The index makes it decrement once and compare mid with it in
    // memory. VC5.0 builds R26's code only from the index. The count makes
    // its frame 4 bytes smaller.
    top = input->range_blocks;
#else
    top = input->range_blocks - 1;
#endif
    low = 0;
    high = input->range_blocks - 1;
    while (low <= high) {
        mid = (low + high) / 2;
#if SHC_VC4
        end = top - mid == 1 ? last : LNK_RANGE_ENTRIES - 1;
#else
        end = mid == top ? last : LNK_RANGE_ENTRIES - 1;
#endif
        if (target >= blocks[mid]->entries[0].offset &&
            blocks[mid]->entries[end].offset >= target) {
            block = blocks[mid];
            found = 1;
            break;
        }
        if (blocks[mid]->entries[0].offset > target) {
            high = mid - 1;
        } else {
            low = mid + 1;
        }
    }
    if (!found) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    }

    found = 0;
    low = 0;
    while (low <= end) {
        mid = (low + end) / 2;
        if (block->entries[mid].offset == target) {
            write_be32(&p.dest, block->entries[mid].output_offset);
            found = 1;
            break;
        }
        if (block->entries[mid].offset < target) {
            low = mid + 1;
        } else {
            end = mid - 1;
        }
    }
    if (!found) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    }
}

void SHC_CDECL output_debug_records(lnk_debug_file *input, unsigned int size)
{
    unsigned char direct = 0;
    const unsigned char *src = input->debug;
    lnk_debug_reloc *r = input->debug_relocs;
    unsigned char *dest;
    char name[16];
    const char *dir;
    int id;
    unsigned int offset = 0, i;
    int section;
    unsigned int length;

    if (size + g_debug_spool.used > LNK_SPOOL_CAPACITY && g_debug_spool.used) {
        flush_debug_spool(&g_debug_spool, LNK_DEBUG_SPOOL);
    }
    if (size > LNK_SPOOL_CAPACITY) {
        direct = 1;
        // Both originals test the opened stream in each branch. With one test
        // after the branches, the function is 12 bytes shorter in R10 and 9 in
        // R26.
        if (!g_debug_spool.file) {
            temp_basename(name, g_debug_spool_ext);
            dir = stock_getenv(g_temp_env);
            if (dir) {
                id = temp_in_directory(dir, name);
            } else {
                id = temp_beside_output(name, g_output_id);
            }
            g_debug_spool.name = g_string_table + id;
            g_debug_spool.file =
                stock_fopen(g_debug_spool.name, g_elf_write_mode);
            if (!g_debug_spool.file) {
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
                fatal_exit();
            }
        } else {
            g_debug_spool.file = stock_fopen(g_debug_spool.name, g_append_mode);
            if (!g_debug_spool.file) {
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
                fatal_exit();
            }
        }
    }

    if (direct == 1) {
        for (i = 0; i < input->debug_count; ++i) {
            section = debug_section_index(input->strings.text + r[i].info);
            if (section == DEBUG_SECTION_STR_DEBUG) {
                // The tag's two bytes are added in the call, here and below,
                // not to length. Added to length, they make VC4.1 share one
                // call with the other section's.
                length = r[i].offset - offset;
                offset = r[i].offset + 6;
                write_debug_bytes(&src, length + 2, g_debug_spool.file);
                write_debug_bytes(&r[i].text, r[i].length + 1,
                                  g_debug_spool.file);
                src += 4;
            } else if (section == DEBUG_SECTION_ENUM_STR) {
                length = r[i].offset - offset;
                offset = r[i].offset + 4;
                write_debug_bytes(&src, length, g_debug_spool.file);
                write_debug_bytes(&r[i].text, r[i].length + 1,
                                  g_debug_spool.file);
                src += 4;
            }
        }
#if SHC_VC4
        // VC4.1 builds R10's code only from this test and the length stored
        // first. From the other arm, it holds the size in EAX, where R10 has
        // ECX, and loads the file before the SUB.
        if (input->debug_size > offset) {
            length = input->debug_size - offset;
            write_debug_bytes(&src, length, g_debug_spool.file);
        }
#else
        if (offset < input->debug_size) {
            write_debug_bytes(&src, input->debug_size - offset,
                              g_debug_spool.file);
        }
#endif
        g_debug_spool.stored += size;
        g_debug_spool.total += size;
    } else {
        dest = g_debug_spool.data + g_debug_spool.used;
        for (i = 0; i < input->debug_count; ++i) {
            section = debug_section_index(input->strings.text + r[i].info);
            if (section == DEBUG_SECTION_STR_DEBUG) {
                length = r[i].offset - offset;
                offset = r[i].offset + 6;
                copy_debug_bytes(&dest, &src, length + 2);
                copy_debug_bytes(&dest, &r[i].text, r[i].length + 1);
                src += 4;
            } else if (section == DEBUG_SECTION_ENUM_STR) {
                length = r[i].offset - offset;
                offset = r[i].offset + 4;
                copy_debug_bytes(&dest, &src, length);
                copy_debug_bytes(&dest, &r[i].text, r[i].length + 1);
                src += 4;
            }
        }
        if (offset < input->debug_size) {
            copy_debug_bytes(&dest, &src, input->debug_size - offset);
        }
        g_debug_spool.used += size;
        g_debug_spool.total += size;
    }

    if (direct == 1 && stock_fclose(g_debug_spool.file)) {
        report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
        fatal_exit();
    }
}

void SHC_CDECL flush_debug_spool(lnk_spool *spool, int kind)
{
    char name[16];
    const char *dir;
    int id;

    // Both originals test the opened stream in each branch. With one test
    // after the branches, the function is 14 bytes shorter in R10 and 8 in
    // R26.
    if (!spool->file) {
        if (kind == LNK_DEBUG_SPOOL) {
            temp_basename(name, g_debug_spool_ext);
        } else if (kind == LNK_LINE_SPOOL) {
            temp_basename(name, g_line_spool_ext);
        }
        dir = stock_getenv(g_temp_env);
        if (dir) {
            id = temp_in_directory(dir, name);
        } else {
            id = temp_beside_output(name, g_output_id);
        }
        spool->name = g_string_table + id;
        spool->file = stock_fopen(spool->name, g_elf_write_mode);
        if (!spool->file) {
            report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
            fatal_exit();
        }
    } else {
        spool->file = stock_fopen(spool->name, g_append_mode);
        if (!spool->file) {
            report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
            fatal_exit();
        }
    }
    if (stock_fwrite(spool->data, 1, spool->used, spool->file) != spool->used) {
        report_error(LNK_CANNOT_WRITE_STAGED, 0, 0, 0);
        fatal_exit();
    }
    if (stock_fclose(spool->file)) {
        report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
        fatal_exit();
    }
    spool->stored += spool->used;
    spool->used = 0;
}

void SHC_CDECL finish_debug_ranges(lnk_debug_file *input)
{
    unsigned int count;
    lnk_range_block *block;
    lnk_cursor p;
    unsigned int value, i;
    struct lnk_range *record;
    unsigned short tag;

    block = input->ranges;
    count = input->range_count;
    if (!input->last_module) {
        p.dest = input->debug + 4;
        tag = read_be16(&p.src);
        if (tag == TAG_COMPILE_UNIT) {
            if ((read_be16(&p.src) & ATTRIBUTE_MASK) == AT_SIBLING) {
                value = read_be32(&p.src);
                p.dest -= 4;
                write_be32(&p.dest, value + 4);
            } else {
                report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
                fatal_exit();
            }
        } else {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
            fatal_exit();
        }
    }
    while (block) {
        for (i = 0; i < LNK_RANGE_ENTRIES; ++i) {
            // Both originals load the entry's offset first and add input->debug
            // to it. VC4.1 does so only with the offset read through block.
            // VC5.0 does so only with the size read through record. Otherwise
            // each loads input->debug first.
            record = &block->entries[i];
            value = block->entries[i].offset;
            p.dest = input->debug + value;
            write_be32(&p.dest, record->output_size);
            if (--count == 0) {
                break;
            }
        }
        block = block->next;
    }
}
