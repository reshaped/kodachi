// The module indexes that lie beside objects and libraries: a .RCT read
// whole, a .LCT read and recast as one, and the lookup of a module's debug
// file in the index read last.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// The bytes kept for a .RCT's leading attribute records.
#define INDEX_RECORDS_SIZE 1024

void SHC_CDECL read_library_index(lnk_index *index, void *file,
                                  const char *name)
{
    unsigned char *records;
    int offset, final, length, i, start;
    lnk_index_header *header;
    lnk_index_entry *entries;
    char *names;

    index->records = (unsigned char *)stock_malloc(INDEX_RECORDS_SIZE);
    if (!index->records) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    records = index->records;
    final = 0;
    offset = 0;
    do {
        start = offset;
        // records holds INDEX_RECORDS_SIZE bytes, and the originals read each
        // record into it unchecked. Leading records that total more run past
        // its end. A length under 2 asks for a wrapped count of bytes. The
        // native build reports LNK_PROGRAM_ERROR for either.
#if !defined(_MSC_VER)
        if (start > INDEX_RECORDS_SIZE - 2) {
            report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
            fatal_exit();
        }
#endif
        if (stock_fread(records + start, 2, 1, file) != 1) {
            report_error(LNK_CANNOT_READ, name, 0, 0);
            fatal_exit();
        }
        if ((records[start] & RECORD_TYPE) == ATTRIBUTE_RECORD) {
            length = records[start + 1];
#if !defined(_MSC_VER)
            if (length < 2 || length > INDEX_RECORDS_SIZE - start) {
                report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
                fatal_exit();
            }
#endif
            if (stock_fread(records + start + 2, length - 2, 1, file) != 1) {
                report_error(LNK_CANNOT_READ, name, 0, 0);
                fatal_exit();
            }
            final = records[start] & RECORD_LAST;
            offset += length;
        } else {
            report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
            fatal_exit();
        }
    } while (!final);

    for (i = 0; i < INDEX_KEY_SIZE; ++i) {
        if (records[i + ATTRIBUTE_KEY] != g_index_key[i]) {
            report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
            fatal_exit();
        }
    }
    index->header = (lnk_index_header *)stock_malloc(sizeof(lnk_index_header));
    if (!index->header) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    header = index->header;
#if SHC_RELEASE == 5010
    read_library_header(header, name, file);
#else
    if (stock_fread(header, sizeof(*header), 1, file) != 1) {
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
#endif
    // The native build also reports LNK_PROGRAM_ERROR for a count whose
    // entries' size overflows.
#if !defined(_MSC_VER)
    if (header->modules > (unsigned int)-1 / sizeof(*entries)) {
        report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
        fatal_exit();
    }
#endif
    index->entries = (lnk_index_entry *)stock_malloc(header->modules *
                                                     sizeof(lnk_index_entry));
    if (!index->entries) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    entries = index->entries;
    index->names = (char *)stock_malloc(header->name_size);
    if (!index->names) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    names = index->names;
#if SHC_RELEASE == 5010
    read_library_entries(entries, name, file, header->modules);
#else
    if (stock_fread(entries, sizeof(*entries), header->modules, file) !=
        header->modules) {
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
#endif
    if (stock_fread(names, 1, header->name_size, file) != header->name_size) {
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
}

void SHC_CDECL free_input_index(void)
{
    if (g_input_index.records) {
        stock_free(g_input_index.records);
        g_input_index.records = 0;
    }
    if (g_input_index.header) {
        stock_free(g_input_index.header);
        g_input_index.header = 0;
    }
    if (g_input_index.entries) {
        stock_free(g_input_index.entries);
        g_input_index.entries = 0;
    }
    if (g_input_index.names) {
        stock_free(g_input_index.names);
        g_input_index.names = 0;
    }
}

int SHC_CDECL find_index_module(const char *symbol)
{
    char *names = g_input_index.names;
    short found = 0;
#if SHC_VC4
    // R10's original loads header after it clears found, and compares i with
    // header->modules at each pass. VC4.1 does so only through the volatile
    // read. A plain read makes it load entries first, and compare through a
    // pointer to header->modules.
    lnk_index_header *header = ((volatile lnk_index *)&g_input_index)->header;
#else
    lnk_index_header *header = g_input_index.header;
#endif
    lnk_index_entry *entry = g_input_index.entries;
    unsigned int i;
    int slot;

    for (i = 0; i < header->modules; ++i, ++entry) {
        if (!strcmp(symbol, names + entry->name)) {
            const char *path = names + entry->file;
            int *dest;
            slot = resize_table(LNK_INDEX_MODULES, 1);
            // Both originals load g_index_modules before they call
            // store_string. VC4.1 and VC5.0 do so only through dest.
            dest = &g_index_modules[slot];
            *dest = store_string(path);
            found = 1;
            break;
        }
    }
    if (!found) {
        return -1;
    }
    return slot;
}

void SHC_CDECL read_module_index(lnk_index *index, void *file, const char *name,
                                 const unsigned char *date)
{
    lnk_module_index_header *header;
    lnk_index_header *output;
    lnk_module_index source;
    lnk_module_index_entry *entry;
    lnk_index_entry *dest, *entries;
    unsigned int i, j;

    load_module_index(&source, file, name);
    header = source.header;
    entry = source.entries;
    for (i = 0; i < DATE_SIZE; i++) {
        if (header->date[i] != date[i]) {
            report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
            fatal_exit();
        }
    }

    entries = stock_malloc(sizeof(lnk_index_entry) * header->count);
    if (!entries) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    dest = entries;
    for (i = 0; i < header->count; i++, entry++, dest++) {
        dest->name = entry->name;
        for (j = 0; j < sizeof(entry->key); j++) {
            dest->date[j] = entry->key[j];
        }
        dest->file = entry->file;
    }
    output = stock_malloc(sizeof(lnk_index_header));
    if (!output) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    // The linker reads only modules and name_size from an index header.
    // index->records keeps the .LCT header. names_offset counts that header as
    // the leading records of a .RCT.
    output->mark = LNK_INDEX_MARK;
    output->modules = header->count;
    output->sections = 0;
    output->symbols = 0;
    output->dependencies = 0;
    output->areas = 0;
    output->name_size = header->name_size;
    output->names_offset = sizeof(lnk_module_index_header) +
                           sizeof(lnk_index_header) +
                           sizeof(lnk_index_entry) * header->count;
    index->records = (unsigned char *)source.header;
    index->header = output;
    index->entries = entries;
    index->names = source.names;
    stock_free(source.entries);
}

void SHC_CDECL load_module_index(lnk_module_index *index, void *file,
                                 const char *name)
{
    lnk_module_index_header *header;
    lnk_module_index_entry *entry;
    char *names;

    index->header = stock_malloc(sizeof(lnk_module_index_header));
    if (!index->header) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    header = index->header;
#if SHC_RELEASE == 5010
    read_module_header(header, name, file);
#else
    if (stock_fread(header, sizeof(lnk_module_index_header), 1, file) != 1) {
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
#endif
    // The native build reports LNK_PROGRAM_ERROR for a count whose entries'
    // size overflows.
#if !defined(_MSC_VER)
    if (header->count > (unsigned int)-1 / sizeof(*entry)) {
        report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
        fatal_exit();
    }
#endif
    index->entries =
        stock_malloc(sizeof(lnk_module_index_entry) * header->count);
    if (!index->entries) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    entry = index->entries;
#if SHC_RELEASE == 5010
    read_module_entries(entry, name, file, header->count);
#else
    if (stock_fread(entry, sizeof(lnk_module_index_entry), header->count,
                    file) != header->count) {
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
#endif
    index->names = stock_malloc(header->name_size);
    if (!index->names) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    names = index->names;
    if (stock_fread(names, 1, header->name_size, file) != header->name_size) {
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
}
