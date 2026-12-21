// The .DWF file's .comment with its header, the patches that finish the
// file, the writer of bytes that the sections share, and a string's
// addition to its section.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_sysrof.h"

#if defined(_MSC_VER)
// The two file offsets as the originals hold them, in one block, which
// finish_elf_output alone reads.
typedef struct asmsh_elf_positions {
    unsigned int start[2];
} asmsh_elf_positions;
extern asmsh_elf_positions g_elf_positions;
#define OBJECT_NAME g_file_state.object_name
#define DEBUG_START g_elf_positions.start[0]
#define LINE_START g_elf_positions.start[1]
#else
#define OBJECT_NAME g_object_name
#define DEBUG_START g_elf_debug_start
#define LINE_START g_elf_line_start
#endif

// Write an unsigned byte to file. R10's originals pass it as a signed char
// masked to 8 bits, which VC4.0 at /Od builds as MOVSX and AND.
#if SHC_VC4 && SHC_RELEASE == 5010
#define PUT_BYTE(byte, file) fputc((signed char)(byte) & 0xff, (file))
#else
#define PUT_BYTE(byte, file) fputc((byte), (file))
#endif

// The bytes of the buffer the module's name goes through.
#define COMMENT_NAME_BYTES 132

// R26's original reads the program's length from memory at each use, which
// VC4.0 at /O2 does only for a volatile read. R10's code is the same either
// way.
#if SHC_VC4
#define PROGRAM_LENGTH (*(volatile short *)&g_program_length)
#else
#define PROGRAM_LENGTH g_program_length
#endif

int SHC_CDECL write_elf_comment(void)
{
    unsigned char text[COMMENT_NAME_BYTES];
    int position, count, rc, n, index, from;

    position = ftell(g_elf_file);
    rc = fputc(0, ELF_STREAM);
    if (rc == EOF) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    count = 1;
    for (index = 0; index < STAMP_BYTES; index++) {
        rc = fputc((signed char)g_module_stamp[index] & 0xff, ELF_STREAM);
        if (rc == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
    }
    rc = fputc(0, ELF_STREAM);
    if (rc == EOF) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    count += STAMP_BYTES + 1;
    if (PROGRAM_LENGTH) {
        n = PROGRAM_LENGTH & 0xff;
        // Both originals keep a second counter, from, equal to index.
        // Without from, R10's code is 19 bytes shorter and R26's 9.
        for (index = 0, from = 0; index < n; index++, from++) {
            text[from] = g_program_name[index];
            rc = fputc((signed char)text[index] & 0xff, ELF_STREAM);
            if (rc == EOF) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
            count++;
        }
    } else {
        for (index = 0; OBJECT_NAME[index]; index++) {
        }
        from = split_source_path(OBJECT_NAME, index);
        n = ((unsigned int)from >> 8) & 0xff;
        from = index - ((from & 0xff) + n);
        for (index = 0; index < n; index++) {
            text[index] = OBJECT_NAME[from];
            rc = fputc((signed char)text[index] & 0xff, ELF_STREAM);
            if (rc == EOF) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
            count++;
            from++;
        }
    }
    rc = fputc(0, ELF_STREAM);
    if (rc == EOF) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    count++;
    rc = write_elf_section_header(ELF_COMMENT, position, count);
    if (rc) {
        return rc;
    }
    return 0;
}

// The offsets a line table's patches go to. R10's original loads the
// sibling's offset before the start it is added to, and the other two
// after theirs. VC4.0 at /Od builds that order only from these reads of the
// record's words.
#if SHC_VC4 && SHC_RELEASE == 5010
#define SIBLING_AT(table) ((&(table)->file)[2])
#define TABLE_AT(table) (((unsigned int *)(table))[4])
#define SIZE_AT(table) (((unsigned int *)(table))[6])
#else
#define SIBLING_AT(table) ((table)->sibling_at)
#define TABLE_AT(table) ((table)->table_at)
#define SIZE_AT(table) ((table)->size_at)
#endif

int SHC_CDECL finish_elf_output(void)
{
    asmsh_line_table *current;
    int debug_pos, file_offset;
    int ret;
    unsigned char bytes[4];
    int i;
    UNUSED_LOCAL(int unused_word);

    current = g_elf_line_head;
    while (current) {
        int size;
        UNUSED_LOCAL(unsigned char unused);
        if (current->sibling_at) {
            debug_pos = SIBLING_AT(current) + DEBUG_START;
            ret = fseek(g_elf_file, debug_pos, SEEK_SET);
            if (ret) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
            size = (int)current->sibling;
            ELF_WORD(bytes, 0, size);
            for (i = 0; i < 4; i++) {
                ret = PUT_BYTE(bytes[i], ELF_STREAM);
                if (ret == EOF) {
                    report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                    return 1;
                }
            }
        }
        if (current->table_at) {
            debug_pos = DEBUG_START + TABLE_AT(current);
            ret = fseek(g_elf_file, debug_pos, SEEK_SET);
            if (ret) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
            size = (int)current->table;
            ELF_WORD(bytes, 0, size);
            for (i = 0; i < 4; i++) {
                ret = PUT_BYTE(bytes[i], ELF_STREAM);
                if (ret == EOF) {
                    report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                    return 1;
                }
            }
        }
        if (current->size) {
            file_offset = LINE_START + SIZE_AT(current);
            ret = fseek(g_elf_file, file_offset, SEEK_SET);
            if (ret) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
            size = (int)current->size;
            ELF_WORD(bytes, 0, size);
            for (i = 0; i < 4; i++) {
                ret = PUT_BYTE(bytes[i], ELF_STREAM);
                if (ret == EOF) {
                    report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                    return 1;
                }
            }
        }
        current = current->next;
    }
    ret = fclose(g_elf_file);
    if (ret == EOF) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    if (ELF_SPILL(section_names).spill) {
        ret = fclose(ELF_SPILL(section_names).spill);
        if (ret == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
        remove(ELF_SPILL(section_names).path);
    }
    if (ELF_SPILL(debug_strings).spill) {
        ret = fclose(ELF_SPILL(debug_strings).spill);
        if (ret == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
        remove(ELF_SPILL(debug_strings).path);
    }
    if (ELF_SPILL(debug_relocs).spill) {
        ret = fclose(ELF_SPILL(debug_relocs).spill);
        if (ret == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
        remove(ELF_SPILL(debug_relocs).path);
    }
    if (ELF_SPILL(line_relocs).spill) {
        ret = fclose(ELF_SPILL(line_relocs).spill);
        if (ret == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
        remove(ELF_SPILL(line_relocs).path);
    }
    free(ELF_SPILL(section_names).start);
    free(ELF_SPILL(debug_strings).start);
    free(ELF_SPILL(debug_relocs).entries);
    free(ELF_SPILL(line_relocs).entries);
    return 0;
}

int SHC_CDECL write_elf_bytes(FILE *file, const unsigned char *bytes,
                              int length)
{
    int i;

    for (i = 0; i < length; i++) {
        UNUSED_LOCAL(unsigned char unused);
        if (PUT_BYTE(*bytes, file) == EOF) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
        bytes++;
    }
    return 0;
}

int SHC_CDECL add_elf_string(signed char section, const char *string,
                             int *index)
{
    int i;
    unsigned char *start, *destination;
    FILE *stream;
    char *file_name;
    unsigned int written;
    unsigned char *current;
    unsigned int total_size;

    if (section == STRINGS_DEBUG) {
        start = ELF_SPILL(debug_strings).start;
        destination = ELF_SPILL(debug_strings).end;
        stream = ELF_SPILL(debug_strings).spill;
        file_name = ELF_SPILL(debug_strings).path;
        written = g_elf_debug_total;
    } else {
        start = ELF_SPILL(section_names).start;
        destination = ELF_SPILL(section_names).end;
        stream = ELF_SPILL(section_names).spill;
        file_name = ELF_SPILL(section_names).path;
        written = g_elf_names_total;
    }
    total_size = strlen(string) + 1;
    if ((int)(destination - start) + total_size > ELF_STRING_BYTES) {
        if (!stream) {
            select_output_path(section + (PATH_SPILLS - 1));
            strcpy(file_name, g_elf_temp_path);
            stream = open_binary(file_name, "wb");
            if (!stream) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
        }
        for (i = 0; i < destination - start; i++) {
            current = start + i;
            if (fputc((signed char)*current & 0xff, stream) == EOF) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
        }
        destination = start;
    }
    strcpy((char *)destination, string);
    *index = (int)written;
    destination += total_size;
    written += total_size;
    if (section == STRINGS_DEBUG) {
        ELF_SPILL(debug_strings).start = start;
        ELF_SPILL(debug_strings).end = destination;
        ELF_SPILL(debug_strings).spill = stream;
        g_elf_debug_total = written;
    } else {
        ELF_SPILL(section_names).start = start;
        ELF_SPILL(section_names).end = destination;
        ELF_SPILL(section_names).spill = stream;
        g_elf_names_total = written;
    }
    return 0;
}
