// The .DWF file's start: the symbols classified, the file opened with its
// headers, and the .debug section with its compile unit and scopes.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_sysrof.h"

// The ELF header's fields that are not 0.
#define ELFCLASS32 1
#define ELFDATA2MSB 2
#define EV_CURRENT 1
#define ET_REL 1
#define EM_SH 42

// A CODE section has no bit of its flags here set.
#define CODE_SECTION_BITS 0xff0000

// The compile unit's entry is UNIT_BYTES with one line table of file 0, or
// none. With more, a half counts the tables after the first, and a word
// refers to each. A scope's entry is the same, from SCOPE_BYTES.
// MORE_TABLES_AT is where the words start.
#define UNIT_BYTES 58
#define SCOPE_BYTES 24
#define MORE_TABLES_AT(entry_bytes) ((entry_bytes) + HALF_ATTRIBUTE_BYTES)

// The buffer the working directory is first read into, which doubles until
// the directory fits.
#define DIRECTORY_BYTES 1024

// The bytes of the object's path that are searched for its stem, and the
// most of the stem that the .DWF file's name takes.
#define SEARCHED_BYTES 256
#define STEM_LIMIT 128

#if defined(_MSC_VER)
#define OBJECT_NAME g_file_state.object_name
#else
#define OBJECT_NAME g_object_name
#endif

#if defined(_MSC_VER)
// The originals call the C runtime's _getcwd, which a native build stands
// in for.
#include <direct.h>
#define stock_getcwd _getcwd
#endif

// R10's original reads a symbol's flags at each test. Its READ_SECTION
// keeps the section in host_section, where READ_SECTION_FLAGS then finds it.
// R26's reads the flags once, into symbol_flags, which R10's frame still
// holds, and the section from the symbol at each test. VC4.0 builds each
// release's tests only from its own spelling: R26's code holds the flags in
// EDX and the kind in EBP, and R10's loads each from memory.
#if SHC_VC4 && SHC_RELEASE == 5010
#define READ_FLAGS symbol->flags
#define READ_SECTION (host_section = symbol->section)
#define READ_SECTION_FLAGS host_section->flags
#else
#define READ_FLAGS symbol_flags
#define READ_SECTION symbol->section
#define READ_SECTION_FLAGS symbol->section->flags
#endif

int SHC_CDECL classify_elf_symbols(void)
{
    asmsh_symbol *symbol, *last_local = NULL;
    asmsh_symbol *global_tail = NULL, *globals = NULL;
    signed char bucket;
    int classification, total, symbol_flags;
#if SHC_VC4 && SHC_RELEASE == 5010
    asmsh_section *host_section;
#endif

    for (bucket = 0; bucket < SYMBOL_BUCKETS; bucket++) {
        symbol = g_symbol_buckets[bucket];
        while (symbol) {
#if SHC_VC4 && SHC_RELEASE == 5010
            classification = ELF_NO_ENTRY;
#else
            symbol_flags = symbol->flags;
#endif
            if (READ_FLAGS & SYMBOL_LITERAL) {
                classification = ELF_NO_ENTRY;
            } else if (READ_FLAGS & SYMBOL_LOCAL) {
                classification = ELF_NO_ENTRY;
            } else if (!(READ_FLAGS & SYMBOL_DEBUG)) {
                classification = ELF_NO_ENTRY;
            } else if (READ_FLAGS & SYMBOL_IMPORT) {
                if ((signed char)symbol->used == 1) {
                    classification = ELF_IMPORT;
                } else {
                    classification = ELF_NO_ENTRY;
                }
            } else if ((READ_FLAGS & (SYMBOL_ALIAS | SYMBOL_REGISTER)) ==
                           (SYMBOL_ALIAS | SYMBOL_REGISTER) ||
                       (READ_FLAGS & (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)) ==
                           (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)) {
                classification = ELF_REGISTER;
            } else if (READ_FLAGS & SYMBOL_SECTION) {
                classification = ELF_SECTION_NAME;
            } else if (READ_FLAGS & SYMBOL_EQU) {
                if (!symbol->saved) {
                    if (READ_SECTION != NULL) {
                        classification = ELF_ADDRESS;
                    } else {
                        classification = ELF_VALUE;
                    }
                } else {
                    classification = ELF_NO_ENTRY;
                }
            } else if ((READ_FLAGS & SYMBOL_LABEL_MASK) == SYMBOL_DEFINED) {
                classification = ELF_ADDRESS;
            } else {
                classification = ELF_NO_ENTRY;
            }
            if (classification == ELF_SECTION_NAME && READ_SECTION != NULL &&
                (READ_SECTION_FLAGS & SECTION_TYPE) == SECTION_DUMMY) {
                classification = ELF_NO_ENTRY;
            }
            if (!symbol->origin) {
                classification = ELF_NO_ENTRY;
            }
            if (classification == ELF_ADDRESS) {
                if (READ_FLAGS & SYMBOL_EXPORT) {
                    classification = ELF_GLOBAL_ADDRESS;
                } else if (READ_SECTION != NULL &&
                           (READ_SECTION_FLAGS & SECTION_COMMON)) {
                    classification = ELF_COMMON_ADDRESS;
                }
            }
            if (classification == ELF_VALUE && (READ_FLAGS & SYMBOL_EXPORT)) {
                classification = ELF_GLOBAL_VALUE;
            }
            symbol->kind = classification;
            symbol->listed = NULL;
            if (classification == ELF_IMPORT ||
                classification == ELF_GLOBAL_ADDRESS ||
                classification == ELF_GLOBAL_VALUE) {
                if (global_tail) {
                    global_tail->listed = symbol;
                } else {
                    globals = symbol;
                }
                global_tail = symbol;
            } else if (classification == ELF_REGISTER ||
                       classification == ELF_ADDRESS ||
                       classification == ELF_VALUE ||
                       classification == ELF_SECTION_NAME ||
                       classification == ELF_COMMON_ADDRESS) {
                if (!last_local) {
                    g_elf_symbol_head = symbol;
                } else {
                    last_local->listed = symbol;
                }
                last_local = symbol;
            }
            // R10's original tests symbol->next before following it.
            // With an unconditional step, R10's code is 23 bytes shorter.
            if (symbol->next) {
                symbol = symbol->next;
            } else {
                break;
            }
        }
    }
    if (last_local) {
        last_local->listed = globals;
    } else {
        g_elf_symbol_head = globals;
    }
    symbol = g_elf_symbol_head;
    total = 0;
    while (symbol) {
        classification = symbol->kind;
        total += g_elf_record_sizes[classification];
        symbol->sibling = total;
        symbol = symbol->listed;
    }
    return 0;
}

#undef READ_FLAGS
#undef READ_SECTION
#undef READ_SECTION_FLAGS

int SHC_CDECL open_elf_output(void)
{
    char section_name[NAME_LIMIT + 5];
    int at, index, offset, status, end;
    asmsh_section *section;
    UNUSED_LOCAL(int unused);
    UNUSED_LOCAL(int untouched);
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original stores the length of the seven names in one word and 0
    // in another, and reads neither.
    int known_length, sum;
#endif
    asmsh_elf_scope *ancestor, *elf_scope;
    short source_no;
    asmsh_line_table *cursor, *list_end;
    char separator;
    asmsh_symbol *section_symbol;

    strcpy(g_elf_output_path, OBJECT_NAME);
    separator = '\\';
    end = 0;
    for (at = 0; at < SEARCHED_BYTES; at++) {
        if (g_elf_output_path[at] == separator) {
            end = at;
        }
    }
    for (index = end; index < SEARCHED_BYTES; index++) {
        if (g_elf_output_path[index] == '.' || !g_elf_output_path[index]) {
            g_elf_output_path[index] = 0;
            break;
        }
    }
    if (index >= STEM_LIMIT) {
        g_elf_output_path[STEM_LIMIT] = 0;
    }
    strcat(g_elf_output_path, g_elf_extension);
    g_elf_filename = g_elf_output_path;
    g_elf_file = open_binary(g_elf_filename, g_elf_write_mode);
    if (!g_elf_file) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    g_file_flags = (signed char)g_file_flags | FILE_ELF;
    ELF_SPILL(section_names).start = malloc(ELF_STRING_BYTES);
    if (!ELF_SPILL(section_names).start) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    ELF_SPILL(section_names).start[0] = 0;
    ELF_SPILL(section_names).end = ELF_SPILL(section_names).start + 1;
    ELF_SPILL(section_names).spill = NULL;
    ELF_SPILL(section_names).path[0] = 0;
    for (index = 0; index < ELF_COMMENT; index++) {
        strcpy((char *)ELF_SPILL(section_names).end,
               g_elf_section_names[index]);
        ELF_SPILL(section_names).end += strlen(g_elf_section_names[index]) + 1;
    }
#if SHC_VC4 && SHC_RELEASE == 5010
    known_length = 65;
#endif
    section = g_sections;
#if SHC_VC4 && SHC_RELEASE == 5010
    sum = 0;
#endif
    g_elf_names_total =
        ELF_SPILL(section_names).end - ELF_SPILL(section_names).start;
    while (section) {
        section_symbol = section->name;
        strncpy(section_name, (const char *)section_symbol->name,
                section_symbol->length);
        section_name[section_symbol->length] = 0;
        status = add_elf_string(STRINGS_NAMES, section_name, &offset);
        if (status) {
            return status;
        }
        section->name_offset = offset;
        section = section->next;
    }
    ELF_SPILL(debug_strings).start = malloc(ELF_STRING_BYTES);
    if (!ELF_SPILL(debug_strings).start) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    ELF_SPILL(debug_strings).start[0] = 0;
    ELF_SPILL(debug_strings).end = ELF_SPILL(debug_strings).start + 1;
    ELF_SPILL(debug_strings).spill = NULL;
    ELF_SPILL(debug_strings).path[0] = 0;
    g_elf_debug_total = 1;
    ELF_SPILL(debug_relocs).entries =
        malloc(ELF_RELOCATION_LIMIT * ELF_RELOCATION_BYTES);
    if (!ELF_SPILL(debug_relocs).entries) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    ELF_SPILL(debug_relocs).count = 0;
    ELF_SPILL(debug_relocs).spill = NULL;
    ELF_SPILL(debug_relocs).path[0] = 0;
    ELF_SPILL(line_relocs).entries =
        malloc(ELF_RELOCATION_LIMIT * ELF_RELOCATION_BYTES);
    if (!ELF_SPILL(line_relocs).entries) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    ELF_SPILL(line_relocs).count = 0;
    ELF_SPILL(line_relocs).spill = NULL;
    ELF_SPILL(line_relocs).path[0] = 0;
    section = g_sections;
    g_elf_code_section = NULL;
    while (section) {
        if (!(section->flags & CODE_SECTION_BITS)) {
            g_elf_code_section = section;
            break;
        }
        section = section->next;
    }
    section = g_sections;
    while (section) {
        cursor = g_elf_line_head;
        list_end = g_elf_line_head;
        while (cursor) {
            if ((unsigned int)(short)section->id == cursor->section) {
                break;
            }
            list_end = cursor;
            cursor = cursor->next;
        }
        if (!cursor) {
            status = append_line_table(section->name->file, list_end);
            if (status) {
                return status;
            }
        }
        section = section->next;
    }
    elf_scope = g_elf_scope_head;
    ancestor = g_elf_scope_head;
    while (elf_scope) {
        cursor = g_elf_line_head;
        list_end = g_elf_line_head;
        status = 0;
        while (cursor) {
            if ((unsigned short)elf_scope->file == cursor->file) {
                status = 1;
                break;
            }
            list_end = cursor;
            cursor = cursor->next;
        }
        ancestor = elf_scope;
        source_no = ancestor->file;
        elf_scope = elf_scope->child;
        if (!elf_scope) {
            while (!(elf_scope = ancestor->next)) {
                ancestor = ancestor->parent;
                if (!ancestor) {
                    break;
                }
            }
        }
        if (!status) {
            status = append_line_table(source_no, list_end);
            if (status) {
                return status;
            }
        }
    }
    cursor = g_elf_line_head;
    list_end = g_elf_line_head;
    while (cursor) {
        if (!cursor->file) {
            return 0;
        }
        list_end = cursor;
        cursor = cursor->next;
    }
    status = append_line_table(0, list_end);
    if (status) {
        return status;
    }
    return 0;
}

int SHC_CDECL write_elf_header(unsigned char *section_count)
{
    unsigned char header[ELF_HEADER_BYTES];

    g_elf_debug_start = 0;
    g_elf_line_start = 0;
    g_elf_debug_size = 0;
    g_elf_line_size = 0;
    header[0] = 0x7f;
    header[1] = 'E';
    header[2] = 'L';
    header[3] = 'F';
    header[4] = ELFCLASS32;
    header[5] = ELFDATA2MSB;
    header[6] = EV_CURRENT;
    header[7] = 0;
    ELF_WORD(header, 8, 0);
    ELF_WORD(header, 12, 0);
    ELF_HALF(header, 16, ET_REL);
    ELF_HALF(header, 18, EM_SH);
    ELF_WORD(header, 20, EV_CURRENT);
    ELF_WORD(header, 24, 0);
    ELF_WORD(header, 28, 0);
    ELF_WORD(header, 32, ELF_HEADER_BYTES);
    ELF_WORD(header, 36, 0);
    ELF_HALF(header, 40, ELF_HEADER_BYTES);
    ELF_HALF(header, 42, 0);
    ELF_HALF(header, 44, 0);
    ELF_HALF(header, 46, ELF_SECTION_HEADER_BYTES);
    ELF_HALF(header, 48, ELF_SECTION_HEADERS);
    ELF_HALF(header, 50, ELF_SHSTRTAB);
    *section_count = header[49];
    if (write_elf_bytes(g_elf_file, header, ELF_HEADER_BYTES) == 1) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    return 0;
}

int SHC_CDECL reserve_elf_sections(signed char count)
{
    int bytes, i;

    bytes = count * ELF_SECTION_HEADER_BYTES;
    g_elf_section_cursor = ftell(g_elf_file) + ELF_SECTION_HEADER_BYTES;
    for (i = 0; bytes > i; i++) {
        if (fputc(0, ELF_STREAM) == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
    }
    return 0;
}

int SHC_CDECL write_elf_debug(void)
{
    asmsh_line_table *first;
    UNUSED_LOCAL(int blank);
    int status;
    unsigned int symbol_base;

    g_elf_debug_size = 0;
    g_elf_symbol = g_elf_symbol_head;
    first = g_elf_line_head;
    while (first) {
        if (first->file == 0) {
            break;
        }
        first = first->next;
    }
    g_elf_debug_start = ftell(g_elf_file);
    status = write_elf_unit(first);
    if (status) {
        return status;
    }
    status = write_elf_scopes();
    if (status) {
        return status;
    }
    symbol_base = g_elf_debug_size;
    status = write_elf_symbols(symbol_base);
    if (status) {
        return status;
    }
    if (first) {
        first->sibling = g_elf_debug_size;
    }
    status = write_elf_bytes(g_elf_file, g_elf_terminator, NULL_ENTRY_BYTES);
    if (status) {
        return status;
    }
    g_elf_debug_size += NULL_ENTRY_BYTES;
    status = write_elf_section_header(ELF_DEBUG, g_elf_debug_start,
                                      g_elf_debug_size);
    if (status) {
        return status;
    }
    if (g_section_names.spill) {
        fclose(g_section_names.spill);
    }
    if (g_debug_strings.spill) {
        fclose(g_debug_strings.spill);
    }
    if (g_debug_relocs.spill) {
        fclose(g_debug_relocs.spill);
    }
    return 0;
}

int SHC_CDECL write_elf_unit(asmsh_line_table *tables)
{
    char file_path[SOURCE_PATH_BYTES];
    unsigned char *entry;
    asmsh_line_table *cursor;
    asmsh_source_file *file;
    char *work_dir;
    short source_index = 0;
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original stores 261 here and never reads it.
    int ignored = 261;
#endif
    UNUSED_LOCAL(int unused);
    UNUSED_LOCAL(int padding);
    // directory_bytes is first the name's place in file_path, 0.
    int offset, line_table_count = 0, size, rc, directory_bytes, i;
    unsigned short section_id;

    if (!tables) {
        line_table_count = 1;
    } else {
        cursor = tables;
        while (cursor) {
            if (!cursor->file) {
                line_table_count++;
            }
            cursor = cursor->next;
        }
    }
    size = 0;
    if (line_table_count > 1) {
        size = MORE_TABLES_AT(UNIT_BYTES) +
               (line_table_count - 1) * WORD_ATTRIBUTE_BYTES;
    } else if (line_table_count == 1) {
        size = UNIT_BYTES;
    }
    entry = malloc(size);
    if (!entry) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    cursor = tables;
    ELF_WORD(entry, 0, size);
    ELF_HALF(entry, 4, TAG_COMPILE_UNIT);
    g_elf_debug_size += ENTRY_HEAD_BYTES;
    ELF_HALF(entry, 6, AT_SIBLING);
    ELF_WORD(entry, 8, 0);
    if (!tables) {
        entry[11] = UNIT_BYTES;
    }
    if (cursor) {
        cursor->sibling_at = g_elf_debug_size + ATTRIBUTE_NAME_BYTES;
    }
    offset = g_elf_name_offsets[ELF_DEBUG - 1];
    rc = add_elf_relocation(ELF_DEBUG, offset);
    if (rc) {
        return rc;
    }
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(entry, 12, AT_LOW_PC);
    set_unit_low_pc(entry);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(entry, 18, AT_HIGH_PC);
    set_unit_high_pc(entry);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    if (!g_elf_code_section) {
        section_id = -1;
    } else {
        section_id = g_elf_code_section->id;
    }
    ELF_HALF(entry, 24, AT_SECTION_ID);
    ELF_HALF(entry, 26, section_id);
    g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
    file = g_source_files;
    file_path[0] = 0;
    directory_bytes = 0;
    // R10's original walks the source files up to source_index, which is
    // always 0. Without the walk, its code is 36 bytes shorter.
    i = 0;
    while (source_index > i) {
        file = file->next;
        i++;
    }
    strncpy(&file_path[directory_bytes], (const char *)file->path,
            file->length);
    file_path[file->length + directory_bytes] = 0;
    ELF_HALF(entry, 28, AT_NAME);
    rc = add_elf_string(STRINGS_DEBUG, file_path, &offset);
    if (rc) {
        return rc;
    }
    rc = add_elf_relocation(ELF_DEBUG, g_elf_name_offsets[ELF_STR_DEBUG - 1]);
    if (rc) {
        return rc;
    }
    ELF_WORD(entry, 30, offset);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(entry, 34, AT_LANGUAGE);
    ELF_WORD(entry, 36, 0);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(entry, 40, AT_STMT_LIST);
    ELF_WORD(entry, 42, 0);
    if (cursor) {
        cursor->table_at = g_elf_debug_size + ATTRIBUTE_NAME_BYTES;
        offset = g_elf_name_offsets[ELF_LINE - 1];
        rc = add_elf_relocation(ELF_DEBUG, offset);
        if (rc) {
            return rc;
        }
    }
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    file_path[0] = 0;
    directory_bytes = DIRECTORY_BYTES / 2;
    do {
        directory_bytes *= 2;
        work_dir = malloc(directory_bytes);
        if (!work_dir) {
            report_error(ASMSH_INTERNAL_ERROR_961, NULL);
            return 2;
        }
    } while (!stock_getcwd(work_dir, directory_bytes));
    strcat(file_path, work_dir);
    ELF_HALF(entry, 46, AT_COMP_DIR);
    rc = add_elf_string(STRINGS_DEBUG, file_path, &offset);
    if (rc) {
        return rc;
    }
    rc = add_elf_relocation(ELF_DEBUG, g_elf_name_offsets[ELF_STR_DEBUG - 1]);
    if (rc) {
        return rc;
    }
    ELF_WORD(entry, 48, offset);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    ELF_HALF(entry, 52, AT_PRODUCER);
    rc = add_elf_string(STRINGS_DEBUG, g_elf_producer, &offset);
    if (rc) {
        return rc;
    }
    rc = add_elf_relocation(ELF_DEBUG, g_elf_name_offsets[ELF_STR_DEBUG - 1]);
    if (rc) {
        return rc;
    }
    ELF_WORD(entry, 54, offset);
    g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
    if (line_table_count > 1) {
        ELF_HALF(entry, UNIT_BYTES, AT_MORE_LINE_TABLES);
        ELF_HALF(entry, UNIT_BYTES + ATTRIBUTE_NAME_BYTES,
                 line_table_count - 1);
        g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
        for (i = 0; line_table_count - 1 > i; i++) {
            cursor = cursor->next;
            while (cursor) {
                if (!cursor->file) {
                    break;
                }
                cursor = cursor->next;
            }
            ELF_HALF(entry,
                     MORE_TABLES_AT(UNIT_BYTES) + i * WORD_ATTRIBUTE_BYTES,
                     AT_LINE_TABLE);
            ELF_WORD(entry,
                     MORE_TABLES_AT(UNIT_BYTES) + ATTRIBUTE_NAME_BYTES +
                         i * WORD_ATTRIBUTE_BYTES,
                     0);
            offset = g_elf_name_offsets[ELF_LINE - 1];
            rc = add_elf_relocation(ELF_DEBUG, offset);
            if (rc) {
                return rc;
            }
            cursor->table_at = g_elf_debug_size + ATTRIBUTE_NAME_BYTES;
            g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
        }
    }
    rc = write_elf_bytes(g_elf_file, entry, size);
    return rc;
}

// R10's original walks a scope's line tables from a copy of start, and
// counts them in number, the word that walks the source files. Its frame
// keeps a word for i. R26's walks them through start and counts them in i.
// VC4.0 builds each release's code only from its own spelling: from the
// other, R26's tests the count the other way round and swaps EBX and EDI.
#if SHC_VC4 && SHC_RELEASE == 5010
#define SCOPE_TABLE cursor
#define SCOPE_TABLE_NUMBER number
#else
#define SCOPE_TABLE start
#define SCOPE_TABLE_NUMBER i
#endif

// Byte at of the word that refers to the table, in a scope's entry.
#define TABLE_WORD_BYTE(at)                                                    \
    entry[MORE_TABLES_AT(SCOPE_BYTES) + ATTRIBUTE_NAME_BYTES + (at) +          \
          SCOPE_TABLE_NUMBER * WORD_ATTRIBUTE_BYTES]

int SHC_CDECL write_elf_scopes(void)
{
    char file_path[SOURCE_PATH_BYTES];
    short source_no;
    asmsh_line_table *start;
    asmsh_line_table *cursor;
    int line_table_count;
    asmsh_source_file *file;
    unsigned char *entry;
    int number;
    int size;
    int offset;
    asmsh_elf_scope *scope;
    int rc;
    int i;
    asmsh_elf_scope *done;
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original stores 261 here and never reads it.
    int ignored = 261;
#endif
    int name_at;

    done = g_elf_scope_head;
    scope = g_elf_scope_head;
    rc = 0;
    while (scope) {
        cursor = g_elf_line_head;
        source_no = scope->file;
        start = NULL;
        line_table_count = 0;
        while (cursor) {
            if (cursor->file == (unsigned int)source_no) {
                if (!start) {
                    start = cursor;
                    scope->tables = cursor;
                }
                line_table_count++;
            }
            cursor = cursor->next;
        }
        if (!start) {
            return 0;
        }
        size = 0;
        if (line_table_count > 1) {
            size = MORE_TABLES_AT(SCOPE_BYTES) +
                   (line_table_count - 1) * WORD_ATTRIBUTE_BYTES;
        } else if (line_table_count == 1) {
            size = SCOPE_BYTES;
        }
        entry = malloc(size);
        if (!entry) {
            report_error(ASMSH_INTERNAL_ERROR_961, NULL);
            return 2;
        }
#if SHC_VC4 && SHC_RELEASE == 5010
        cursor = start;
#endif
        ELF_WORD(entry, 0, size);
        ELF_HALF(entry, 4, TAG_SCOPE);
        g_elf_debug_size += ENTRY_HEAD_BYTES;
        ELF_HALF(entry, 6, AT_SIBLING);
        ELF_WORD(entry, 8, 0);
        SCOPE_TABLE->sibling_at = g_elf_debug_size + ATTRIBUTE_NAME_BYTES;
        offset = g_elf_name_offsets[ELF_DEBUG - 1];
        rc = add_elf_relocation(ELF_DEBUG, offset);
        if (rc) {
            return rc;
        }
        g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
        file = g_source_files;
        file_path[0] = 0;
        name_at = 0;
        number = 0;
        while (source_no > number) {
            file = file->next;
            number++;
        }
        strncpy(&file_path[name_at], (const char *)file->path, file->length);
        file_path[file->length + name_at] = 0;
        ELF_HALF(entry, 12, AT_NAME);
        file = g_source_files;
        rc = add_elf_string(STRINGS_DEBUG, file_path, &offset);
        if (rc) {
            return rc;
        }
        rc = add_elf_relocation(ELF_DEBUG,
                                g_elf_name_offsets[ELF_STR_DEBUG - 1]);
        if (rc) {
            return rc;
        }
        ELF_WORD(entry, 14, offset);
        g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
        ELF_HALF(entry, 18, AT_STMT_LIST);
        ELF_WORD(entry, 20, 0);
        SCOPE_TABLE->table_at = g_elf_debug_size + ATTRIBUTE_NAME_BYTES;
        offset = g_elf_name_offsets[ELF_LINE - 1];
        rc = add_elf_relocation(ELF_DEBUG, offset);
        if (rc) {
            return rc;
        }
        g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
        if (line_table_count > 1) {
            ELF_HALF(entry, SCOPE_BYTES, AT_MORE_LINE_TABLES);
            ELF_HALF(entry, SCOPE_BYTES + ATTRIBUTE_NAME_BYTES,
                     line_table_count - 1);
            g_elf_debug_size += HALF_ATTRIBUTE_BYTES;
            for (SCOPE_TABLE_NUMBER = 0;
                 line_table_count - 1 > SCOPE_TABLE_NUMBER;
                 SCOPE_TABLE_NUMBER++) {
                SCOPE_TABLE = SCOPE_TABLE->next;
                while (SCOPE_TABLE) {
                    if (SCOPE_TABLE->file == (unsigned int)source_no) {
                        break;
                    }
                    SCOPE_TABLE = SCOPE_TABLE->next;
                }
                ELF_HALF(entry,
                         MORE_TABLES_AT(SCOPE_BYTES) +
                             SCOPE_TABLE_NUMBER * WORD_ATTRIBUTE_BYTES,
                         AT_LINE_TABLE);
                TABLE_WORD_BYTE(0) = 0;
                TABLE_WORD_BYTE(1) = 0;
#if defined(_MSC_VER)
                // The originals multiply the third byte's offset, 32, where
                // they mean to add to it.
                entry[32 * SCOPE_TABLE_NUMBER * WORD_ATTRIBUTE_BYTES] = 0;
#else
                TABLE_WORD_BYTE(2) = 0;
#endif
                TABLE_WORD_BYTE(3) = 0;
                offset = g_elf_name_offsets[ELF_LINE - 1];
                rc = add_elf_relocation(ELF_DEBUG, offset);
                if (rc) {
                    return rc;
                }
                SCOPE_TABLE->table_at = g_elf_debug_size + ATTRIBUTE_NAME_BYTES;
                g_elf_debug_size += WORD_ATTRIBUTE_BYTES;
            }
        }
        rc = write_elf_bytes(g_elf_file, entry, size);
        done = scope;
        done->tables->sibling = g_elf_debug_size;
        scope = scope->child;
        if (!scope) {
            scope = done->next;
            if (!scope) {
                if (done->parent) {
                    rc = write_elf_bytes(g_elf_file, g_elf_scope_end,
                                         NULL_ENTRY_BYTES);
                    if (rc) {
                        return rc;
                    }
                    done->tables->sibling = g_elf_debug_size;
                    g_elf_debug_size += NULL_ENTRY_BYTES;
                }
                while (!scope) {
                    done = done->parent;
                    if (!done) {
                        break;
                    }
                    scope = done->next;
                    done->tables->sibling = g_elf_debug_size;
                    if (!scope && done->parent) {
                        rc = write_elf_bytes(g_elf_file, g_elf_scope_end,
                                             NULL_ENTRY_BYTES);
                        if (rc) {
                            return rc;
                        }
                        g_elf_debug_size += NULL_ENTRY_BYTES;
                    }
                }
            }
        }
    }
    return rc;
}
