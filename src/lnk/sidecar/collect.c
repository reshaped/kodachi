// The sidecar's tables: each module's stamp, dependencies, sections and
// exported symbols, and the areas of the START groups.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// NEXT_RECORD(last) moves to the next record, past its type and length, once
// a field ends at the checksum. Unless last is set, it must be a
// DEPENDENCY_RECORD.
#define NEXT_RECORD(last)                                                      \
    if (g_record_bytes - g_dependency_offset == 1) {                           \
        if (read_record(g_library_data))                                       \
            rof_input_error(LNK_CANNOT_READ);                                  \
        if (!(last) && (g_library_data[0] & RECORD_TYPE) != DEPENDENCY_RECORD) \
            rof_input_error(LNK_ILLEGAL_FILE_FORMAT);                          \
        g_dependency_offset = 2;                                               \
    }

// RECORD_IS_LAST() is 1 when the record in g_library_data has RECORD_LAST set.
// Both originals shift its type as a signed byte, with MOVSX and SAR. VC4.1
// and VC5.0 do so only from the cast.
#define RECORD_IS_LAST() (((signed char)g_library_data[0] >> 7) & 1)

void SHC_CDECL read_dependencies(int index)
{
    char dest[256];
    lnk_module *modules = g_module_table;
    int *files;
    int slot;
    unsigned short i, count;

    g_dependency_offset = 0;
    dependency_byte();
    dependency_byte();
    dependency_word();
    count = dependency_word();
    for (i = 0; i < count; i++) {
        slot = resize_table(LNK_DEPENDENCY_TABLE, 1);
        files = g_dependency_table;
        dependency_byte();
        dependency_name(dest);
        files[slot] = store_string(dest);
        if (!i) {
            modules[index].first_dependency = slot;
            modules[index].dependency_count = count;
        }
    }
    dependency_word();
}

unsigned char SHC_CDECL dependency_byte(void)
{
    int last = RECORD_IS_LAST();
    unsigned char value = g_library_data[g_dependency_offset++];

    NEXT_RECORD(last)
    return value;
}

unsigned short SHC_CDECL dependency_word(void)
{
    int last = RECORD_IS_LAST();
    unsigned short value;

#if SHC_VC5
    // VC5.0 builds R26's word only from the masked signed chars, with MOV and
    // AND 0xFF for each byte. The unsigned bytes make it use MOVZX. VC4.1
    // builds R10's code only from the unsigned bytes, with MOVZX for the high
    // byte. The masked signed chars make it use MOVSX.
    value = (((signed char)g_library_data[g_dependency_offset] & 255) << 8) +
            ((signed char)g_library_data[g_dependency_offset + 1] & 255);
#else
    value = (g_library_data[g_dependency_offset] << 8) +
            g_library_data[g_dependency_offset + 1];
#endif
    g_dependency_offset += 2;
    NEXT_RECORD(last)
    return value;
}

void SHC_CDECL dependency_name(char *dest)
{
    int last = RECORD_IS_LAST();
    int length = g_library_data[g_dependency_offset];

    strncpy(dest, (const char *)g_library_data + g_dependency_offset + 1,
            length);
    dest[length] = 0;
    g_dependency_offset += length + 1;
    NEXT_RECORD(last)
}

void SHC_CDECL append_module_stamp(int index)
{
    lnk_module *modules = g_module_table;
    int *files = g_index_modules;
    char *names = g_string_table;
    lnk_stamp_block *block, *tail;
    lnk_index_entry *entry;

    if (g_stamp_pos + 1 > LNK_STAMP_ENTRIES) {
        block = stock_malloc(sizeof(lnk_stamp_block));
        if (!block) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        block->next = 0;
        block->count = 0;
        // VC5.0 builds R26's link only through tail, here and in the four
        // functions below that add a block. Linking through the global itself,
        // here g_stamp_tail, makes each function a byte or two longer.
        tail = g_stamp_tail;
        tail->next = block;
        g_stamp_tail = block;
        g_stamp_pos = 0;
    }
    block = g_stamp_tail;
    entry = &block->entries[g_stamp_pos];
    entry->name = intern_side_name(names + modules[index].name + 1);
    parse_rof_date((const char *)modules[index].date, entry->date);
    entry->file = intern_side_name(names + files[modules[index].debug_file]);
    g_stamp_pos++;
    g_stamp_count++;
    block->count++;
}

void SHC_CDECL append_dependencies(int index)
{
    // VC4.1 builds R10's code only with names first among these locals: it
    // stores g_string_table to the stack before it finds the module. R26's
    // order makes it store it after. VC5.0 builds R26's code only from the
    // other order. This one makes it swap the base and index of one LEA.
#if SHC_VC4
    char *names = g_string_table;
    int *files = g_dependency_table;
    lnk_module *modules = g_module_table;
    int count = modules[index].dependency_count;
    int first = modules[index].first_dependency;
    int name = modules[index].name;
#else
    lnk_module *modules = g_module_table;
    int *files = g_dependency_table;
    int first = modules[index].first_dependency;
    int count = modules[index].dependency_count;
    int name = modules[index].name;
    char *names = g_string_table;
#endif
    lnk_dependency_block *block, *tail;
    lnk_dependency_entry *entry;
    int i;

    for (i = 0; i < count; i++) {
        if (g_dependency_pos + 1 > LNK_DEPENDENCY_ENTRIES) {
            block = stock_malloc(sizeof(lnk_dependency_block));
            if (!block) {
                report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                fatal_exit();
            }
            block->next = 0;
            block->count = 0;
            tail = g_dependency_tail;
            tail->next = block;
            g_dependency_tail = block;
            g_dependency_pos = 0;
        }
#if SHC_VC4
        // R10's original loads g_dependency_tail again here. VC4.1 makes that
        // load only through the volatile read.
        block = *(lnk_dependency_block *volatile *)&g_dependency_tail;
#else
        block = g_dependency_tail;
#endif
        entry = &block->entries[g_dependency_pos];
        entry->name = intern_side_name(names + files[first + i]);
        entry->module = intern_side_name(names + name + 1);
        g_dependency_pos++;
        g_dependency_count++;
        block->count++;
    }
}

void SHC_CDECL append_side_sections(int index)
{
    lnk_module *modules = g_module_table;
    lnk_input_section *sections = g_input_sections;
    int first;
    unsigned short count;
    int name;
    char *names = g_string_table;
    lnk_sidecar_sections *block, *tail;
    lnk_sidecar_section *entry;
    unsigned short i, ordinal;
    int current, copy;
#if SHC_VC5
    char *section_name;
#endif

    first = modules[index].first_section;
    count = modules[index].section_count;
    name = modules[index].name;
    for (i = 0, current = first; i < count;
         current = sections[current].next, i++) {
        sections[current].sidecar_index = i;
    }
    for (i = 0, current = first; i < count;
         current = sections[current].next, i++) {
        copy = sections[current].rom_copy;
        if (copy != NO_ROM_COPY && copy != IS_ROM_COPY) {
            ordinal = sections[current].sidecar_index;
            sections[current].sidecar_index = sections[copy].sidecar_index;
            sections[copy].sidecar_index = ordinal;
        }
    }
    for (i = 0, current = first; i < count;
         current = sections[current].next, i++) {
        if (g_side_section_pos + 1 > LNK_SIDE_SECTION_ENTRIES) {
            block = stock_malloc(sizeof(lnk_sidecar_sections));
            if (!block) {
                report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                fatal_exit();
            }
            block->next = 0;
            block->count = 0;
            tail = g_side_section_tail;
            tail->next = block;
            g_side_section_tail = block;
            g_side_section_pos = 0;
        }
#if SHC_VC4
        // R10 reads the tail from memory here, before the two names are
        // saved. VC4.1 does so only through the volatile read.
        block = *(lnk_sidecar_sections *volatile *)&g_side_section_tail;
#else
        block = g_side_section_tail;
#endif
        entry = &block->entries[g_side_section_pos];
#if SHC_VC5
        // VC5.0 builds R26's code only through section_name. Without it,
        // VC5.0 stores g_string_table at entry and swaps EBX and EDI. VC4.1
        // builds R10's code only by adding 1 within the call. section_name
        // makes it keep names + 1 in a stack slot of its own.
        section_name = names + 1;
        entry->name = intern_side_name(section_name + sections[current].name);
#else
        entry->name = intern_side_name(names + sections[current].name + 1);
#endif
        entry->module = intern_side_name(names + 1 + name);
        entry->address = sections[current].address;
        // For a section of size 0, R10 gives its address as its last. R26
        // gives the address before it.
#if SHC_RELEASE == 5010
        if (!sections[current].size) {
            entry->last = sections[current].address;
        } else {
            entry->last =
                sections[current].address + sections[current].size - 1;
        }
#else
        entry->last = sections[current].address + sections[current].size - 1;
#endif
        entry->index = sections[current].sidecar_index;
        g_side_section_pos++;
        g_side_section_count++;
        block->count++;
    }
}

void SHC_CDECL append_side_symbols(int index)
{
    int symbol_name;
    int module_name;
    const char *names;
    lnk_module *modules;
    int *exports;
    lnk_symbol *symbols;
    lnk_symbol_info *info;
    lnk_sidecar_symbols *block, *tail;
    lnk_sidecar_symbol *entry;
    int pos;
    unsigned short i;
    unsigned int value;
    unsigned char kind;
    short special;
    const char *name, *text;

    names = g_string_table;
    modules = g_module_table;
    exports = g_export_table;
    symbols = g_symbol_table;
    info = g_symbol_aux_table;
    if (!modules[index].state) {
        module_name = modules[index].name;
        pos = modules[index].first_export;
        for (i = 0; i < modules[index].exports; pos++, i++) {
            if (g_side_symbol_pos + 1 > LNK_SIDE_SYMBOL_ENTRIES) {
                block = stock_malloc(sizeof(lnk_sidecar_symbols));
                if (!block) {
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                }
                block->next = 0;
                block->count = 0;
                tail = g_side_symbol_tail;
                tail->next = block;
                g_side_symbol_tail = block;
                g_side_symbol_pos = 0;
            }
            if ((symbols[exports[pos]].state & SYMBOL_DEFINED) &&
                !(symbols[exports[pos]].state & SYMBOL_LISTED)) {
                symbol_name = symbols[exports[pos]].name;
                symbols[exports[pos]].state |= SYMBOL_LISTED;
#if SHC_VC4
                // R10 reads the tail from memory here, after the mark. VC4.1
                // does so only through the volatile read.
                block = *(lnk_sidecar_symbols *volatile *)&g_side_symbol_tail;
#else
                block = g_side_symbol_tail;
#endif
                entry = &block->entries[g_side_symbol_pos];
                name = names + symbol_name + 1;
                if (MODULE_LANGUAGE(modules[symbols[exports[pos]].module]) ==
                    LANGUAGE_CPP) {
                    if (!demangle_sidecar(name, &text, &special)) {
                        name = text;
                    } else {
                        name++;
                    }
                }
                if (MODULE_LANGUAGE(modules[symbols[exports[pos]].module]) ==
                    LANGUAGE_C) {
                    name++;
                }
                entry->name = intern_side_name(name);
                entry->module = intern_side_name(names + module_name + 1);
                switch (info[exports[pos]].kind) {
                case EXPORT_CONSTANT:
                    kind = SIDE_SYMBOL_CONSTANT;
                    value = symbols[exports[pos]].value;
                    break;
                case EXPORT_DATA:
                    kind = SIDE_SYMBOL_DATA;
                    if (MODULE_LANGUAGE(
                            modules[symbols[exports[pos]].module]) ==
                            LANGUAGE_CPP &&
                        special == 1) {
                        kind = SIDE_SYMBOL_SPECIAL;
                    }
                    if (symbols[exports[pos]].state & SYMBOL_HAS_VALUE) {
                        value = symbols[exports[pos]].value;
                    } else {
                        value = info[exports[pos]].offset;
                    }
                    break;
                case EXPORT_ENTRY:
                    kind = SIDE_SYMBOL_ENTRY;
                    if (symbols[exports[pos]].state & SYMBOL_HAS_VALUE) {
                        value = symbols[exports[pos]].value;
                    } else {
                        value = info[exports[pos]].offset;
                    }
                    break;
#if !defined(_MSC_VER)
                default:
                    // For another kind, the originals write the kind and
                    // value of this call's previous symbol. With no previous
                    // symbol the two are unset. The native build writes no
                    // entry.
                    continue;
#endif
                }
                entry->value = value;
                entry->kind = kind;
                g_side_symbol_pos++;
                g_side_symbol_count++;
                block->count++;
            }
        }
    }
}

int SHC_CDECL intern_side_name(const char *name)
{
    int hash, offset;
    short found = 0;
    char *copy;
    lnk_side_name_key *key, *last, *node;

    hash = symbol_hash(name);
    if (!g_side_name_keys[hash]) {
        node = stock_malloc(sizeof(lnk_side_name_key));
        if (!node) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        node->next = 0;
        g_side_name_keys[hash] = node;
#if SHC_VC4
        // R10's original saves the name and returns here, in a copy of the
        // lines at the end. VC4.1 builds that copy only from this arm.
        // Without it, VC4.1 jumps to the lines at the end. VC5.0 builds
        // R26's single copy only without this arm. With it, VC5.0 emits a
        // second copy here.
        offset = save_side_name(name, &copy);
        node->offset = offset;
        node->name = copy;
        return offset;
#endif
    } else {
        key = g_side_name_keys[hash];
        // Both originals set found, leave the loop, and test found on the way
        // to the one return. With a return in the loop, VC4.1 and VC5.0 build
        // a shorter function. It is 19 bytes shorter in R10 and 26 in R26.
        while (key) {
            if (!strcmp(name, key->name)) {
                found = 1;
                offset = key->offset;
                break;
            }
            last = key;
            key = key->next;
        }
        if (found) {
            goto done;
        }
        node = stock_malloc(sizeof(lnk_side_name_key));
        if (!node) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        node->next = 0;
        last->next = node;
    }
    offset = save_side_name(name, &copy);
    node->offset = offset;
    node->name = copy;
done:
    return offset;
}

int SHC_CDECL save_side_name(const char *name, char **copy)
{
    int length, offset;
#if !SHC_VC4
    char *dest;
#endif
    lnk_data_block *block, *tail;

    length = strlen(name) + 1;
    if (length + g_side_name_pos > LNK_CHUNK_CAPACITY) {
        block = stock_malloc(sizeof(lnk_data_block));
        if (!block) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        block->next = 0;
        block->length = 0;
        tail = g_side_name_tail;
        tail->next = block;
        g_side_name_tail = block;
        g_side_name_pos = 0;
    }
#if SHC_VC4
    // R10 loads g_side_name_tail once, and g_side_name_pos again after strcpy.
    // VC4.1 does so only from this arm. R26's arm makes it form the address
    // once, before the copy. It also holds the tail in EBP, where R10 has EDX.
    // VC5.0 builds R26's code only from the other arm. This one makes it
    // reload g_side_name_pos after the copy too.
    block = *(lnk_data_block *volatile *)&g_side_name_tail;
    strcpy((char *)block->data + g_side_name_pos, name);
    *copy = (char *)block->data + g_side_name_pos;
#else
    block = g_side_name_tail;
    dest = (char *)block->data + g_side_name_pos;
    *copy = strcpy(dest, name);
#endif
    offset = g_side_name_bytes;
    g_side_name_pos += length;
    g_side_name_bytes += length;
    block->length += length;
    return offset;
}

// Fill in area for the START group at starts[i].address. count is how many
// of the group's entries named a section. Cut the colon that ends
// g_area_names, and intern the rest as the area's name.
static SHC_INLINE void finish_area(lnk_area *area, int i,
                                   const lnk_start *starts, int count)
{
    short length;

    length = 0;
    while (g_area_names[length]) {
        length++;
    }
    if (length) {
        g_area_names[length - 1] = 0;
    }
    area->address = starts[i].address;
    area->last = area_end(starts[i].address);
    area->count = count;
    area->name = intern_side_name(g_area_names);
}

void SHC_CDECL build_areas(void)
{
    int i, count, groups, n, pending;
    lnk_area *area;
#if SHC_VC4
    lnk_area *first;
#endif
    lnk_start *starts;

    if (!g_start_count) {
        return;
    }
    groups = count_start_groups();
    if (!groups) {
        return;
    }
    area = stock_malloc(sizeof(lnk_area) * groups);
    if (!area) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
#if SHC_VC4
    // R10's original stores the allocation in g_area_table and g_areas from
    // one reload off the stack. The volatile read of base makes that reload.
    // area stays the cursor over the rows.
    {
        lnk_area *base = area;
        first = *(lnk_area *volatile *)&base;
    }
    g_area_table = first;
    g_areas = first;
    g_area_count = groups;
    for (i = 0, starts = g_start_table; i < g_start_count; i++) {
#else
    g_area_count = groups;
    g_area_table = area;
    g_areas = area;
    starts = g_start_table;
    for (i = 0; i < g_start_count; i++) {
#endif
        if (starts[i].group == 1) {
            count = 0;
            g_area_names[0] = 0;
            if (starts[i].placed != (START_EMPTY | START_DISSOLVED)) {
                count = collect_area_names(starts[i].first, starts[i].count,
                                           g_area_names);
            }
            n = 1;
            pending = 0;
            while (i + n < g_start_count) {
                if (starts[i + n].group == 1 &&
                    starts[i].address == starts[i + n].address) {
                    if (starts[i + n].placed !=
                        (START_EMPTY | START_DISSOLVED)) {
                        count += collect_area_names(starts[i + n].first,
                                                    starts[i + n].count,
                                                    g_area_names);
                    }
                    pending = 1;
                    n++;
                } else {
                    if (count) {
                        finish_area(area, i, starts, count);
                        area++;
                        i += n - 1;
                    }
                    pending = 0;
                    break;
                }
            }
            if (pending == 1) {
                if (count) {
                    finish_area(area, i, starts, count);
                }
                i += n - 1;
            }
        }
    }
}

unsigned int SHC_CDECL area_end(int address)
{
    unsigned int i;
    unsigned int end = 0;
#if SHC_VC4
    // R10's original loads g_start_records once, on entry, and keeps it in
    // ESI. VC4.1 does so only with the volatile read.
    lnk_start_record *records = *(lnk_start_record *volatile *)&g_start_records;
#else
    lnk_start_record *records = g_start_records;
#endif

    for (i = 0; i < g_start_record_count; i++) {
        if (records[i].address == address) {
#if SHC_RELEASE == 5010
            if (!records[i].size) {
                end = address;
            } else {
                end = (unsigned int)records[i].size + address - 1;
            }
#else
            end = (unsigned int)records[i].size + address - 1;
#endif
            break;
        }
    }
    return end;
}

int SHC_CDECL collect_area_names(int first, int count, char *text)
{
    char *names = g_string_table;
    int *sections = g_section_table;
    int added = 0;
    int i, n;
    unsigned long length, needed;

    for (i = 0; i < count; i++) {
        if (find_output_section(sections[first + i], 0, 0) != -1) {
            length = strlen(text);
            needed = strlen(names + sections[first + i] + 1) + 1;
            length += needed;
            if (length > AREA_NAMES_SIZE - 1) {
                report_error(LNK_PROGRAM_ERROR, g_path_error, 0, 0);
                fatal_exit();
            } else {
                strcat(text, names + sections[first + i] + 1);
                strcat(text, g_area_comma);
                added = 1;
            }
        }
    }
    n = 0;
    while (text[n]) {
        n++;
    }
    if (n) {
        text[n - 1] = 0;
    }
    if (strlen(text) + 1 > AREA_NAMES_SIZE - 1) {
        report_error(LNK_PROGRAM_ERROR, g_path_error, 0, 0);
        fatal_exit();
    } else if (*text) {
        strcat(text, g_area_colon);
    }
    return added;
}
