// Read the ELF32 file header and its program headers in either byte
// order.
#include "cnvs_elf.h"
#include <stdlib.h>

#define EI_DATA 5
#define ELFDATA2LSB 1

int SHC_CDECL read_elf_headers(cnvs_elf_header *header, cnvs_segment **segments)
{
    unsigned short segment_count;
    unsigned int index;
    cnvs_segment *table;

    open_input_stream(&g_input.buffered);
    if (g_error == 0) {
        if (read_elf_header(header) == 0) {
            segment_count = header->phnum;
            table = malloc(segment_count * sizeof(*table));
            *segments = table;
            if (table == NULL) {
                report_error(CNVS_OUT_OF_MEMORY, NULL);
            } else {
                for (index = 0; index < segment_count; index++) {
                    if (read_elf_segment(&table[index], header->phentsize) ==
                        1) {
                        break;
                    }
                }
            }
        }
        close_input_stream(&g_input.buffered);
    }
    return g_error != 0;
}

int SHC_CDECL read_elf_header(cnvs_elf_header *header)
{
    unsigned char *cursor;
    unsigned char *raw_header;
    int i;

    cursor = malloc(sizeof(*header));
    if (cursor == NULL) {
        report_error(CNVS_OUT_OF_MEMORY, NULL);
        return 1;
    }
    if ((int)fread(cursor, 1, sizeof(*header), g_input.buffered.stream) <
        (int)sizeof(*header)) {
#if !defined(_MSC_VER)
        free(cursor);
#endif
        if (!ferror(g_input.buffered.stream)) {
            report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
        } else {
            report_error(CNVS_READ_ERROR, g_input.buffered.path);
        }
        return 1;
    }
    raw_header = cursor;
    for (i = 0; i < (int)sizeof(header->ident); i++) {
        header->ident[i] = *cursor++;
    }
    // Any other encoding takes the big-endian path for the whole file.
    if (header->ident[EI_DATA] == ELFDATA2LSB) {
        g_little_endian = 1;
    } else {
        g_little_endian = 0;
    }
    header->type = elf_half(&cursor);
    header->machine = elf_half(&cursor);
    header->version = elf_word(&cursor);
    header->entry = elf_word(&cursor);
    header->phoff = elf_word(&cursor);
    header->shoff = elf_word(&cursor);
    header->flags = elf_word(&cursor);
    header->ehsize = elf_half(&cursor);
    header->phentsize = elf_half(&cursor);
    header->phnum = elf_half(&cursor);
    header->shentsize = elf_half(&cursor);
    header->shnum = elf_half(&cursor);
    header->shstrndx = elf_half(&cursor);
    free(raw_header);
    return 0;
}

int SHC_CDECL read_elf_segment(cnvs_segment *segment, unsigned short entry_size)
{
    unsigned char *cursor;
    unsigned char *raw_entry;
    int bytes_read;
    int length;

#if !defined(_MSC_VER)
    if (entry_size < sizeof(*segment)) {
        report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
        return 1;
    }
#endif
    length = entry_size;
    cursor = malloc(length);
    if (cursor == NULL) {
        report_error(CNVS_OUT_OF_MEMORY, NULL);
        return 1;
    }
    bytes_read = (int)fread(cursor, 1, length, g_input.buffered.stream);
    if (bytes_read < length) {
#if !defined(_MSC_VER)
        free(cursor);
#endif
        if (!ferror(g_input.buffered.stream)) {
            report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
        } else {
            report_error(CNVS_READ_ERROR, g_input.buffered.path);
        }
        return 1;
    }
    raw_entry = cursor;
    segment->type = elf_word(&cursor);
    segment->offset = elf_word(&cursor);
    segment->vaddr = elf_word(&cursor);
    segment->paddr = elf_word(&cursor);
    segment->filesz = elf_word(&cursor);
    segment->memsz = elf_word(&cursor);
    segment->flags = elf_word(&cursor);
    segment->align = elf_word(&cursor);
    free(raw_entry);
    return 0;
}

unsigned short SHC_CDECL elf_half(unsigned char **cursor)
{
    unsigned short value;

    if (!g_little_endian) {
        value = ((*cursor)[0] << 8) + (*cursor)[1];
    } else {
        value = ((*cursor)[1] << 8) + (*cursor)[0];
    }
    *cursor += 2;
    return value;
}

unsigned int SHC_CDECL elf_word(unsigned char **cursor)
{
    unsigned int value;
    int i;

    value = 0;
    if (!g_little_endian) {
        for (i = 0; i < 3; i++) {
            value += (*cursor)[i];
            value <<= 8;
        }
        value += (*cursor)[3];
    } else {
        value = (*cursor)[3];
        value = (value << 8) + (*cursor)[2];
        value = (value << 8) + (*cursor)[1];
        value = (value << 8) + (*cursor)[0];
    }
    *cursor += 4;
    return value;
}

SHC_STATIC_ASSERT_SIZEOF(cnvs_elf_header, 52);
SHC_STATIC_ASSERT_SIZEOF(cnvs_segment, 32);
