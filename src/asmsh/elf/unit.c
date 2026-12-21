// A section's header, a relocation's addition to its section, the compile
// unit's addresses, the scopes, and a source's absolute path.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_sysrof.h"

// A section header's types.
#define SHT_PROGBITS 1
#define SHT_STRTAB 3
#define SHT_REL 9

int SHC_CDECL write_elf_section_header(signed char section, int offset,
                                       int size)
{
    int type, section_align, entsize, sh_info, name_offset;
    unsigned char header[ELF_SECTION_HEADER_BYTES];
    long position;
    int rc;

    position = ftell(g_elf_file);
    type = 0;
    entsize = 0;
    sh_info = 0;
    name_offset = g_elf_name_offsets[section - 1];
    section_align = 0;
    // The arms that match stay apart: the originals' jump table has a
    // target for each section.
    switch (section) {
    case ELF_DEBUG:
        type = SHT_PROGBITS;
        section_align = 1;
        break;
    case ELF_LINE:
        type = SHT_PROGBITS;
        section_align = 1;
        break;
    case ELF_REL_DEBUG:
        type = SHT_REL;
        sh_info = ELF_DEBUG;
        entsize = ELF_RELOCATION_BYTES;
        section_align = 4;
        break;
    case ELF_REL_LINE:
        type = SHT_REL;
        sh_info = ELF_LINE;
        entsize = ELF_RELOCATION_BYTES;
        section_align = 4;
        break;
    case ELF_STR_DEBUG:
        // Both originals set entsize to 0 again in these two arms.
        // Without the stores, R10's code is 14 bytes shorter and R26's
        // 16.
        type = SHT_STRTAB;
        entsize = 0;
        section_align = 1;
        break;
    case ELF_SHSTRTAB:
        type = SHT_STRTAB;
        entsize = 0;
        section_align = 1;
        break;
    case ELF_COMMENT:
        type = SHT_PROGBITS;
        section_align = 1;
#if SHC_VC4 && SHC_RELEASE == 5010
        // An index past the table jumps to the last arm's exit in R10's
        // original, which VC4.0 at /Od builds only with this empty
        // default.
    default: {
    }
#endif
    }
    ELF_WORD(header, 0, name_offset);
    ELF_WORD(header, 4, type);
    ELF_WORD(header, 8, 0);
    ELF_WORD(header, 12, 0);
    ELF_WORD(header, 16, offset);
    ELF_WORD(header, 20, size);
    ELF_WORD(header, 24, 0);
    ELF_WORD(header, 28, sh_info);
    ELF_WORD(header, 32, section_align);
    ELF_WORD(header, 36, entsize);
    fseek(g_elf_file, g_elf_section_cursor, SEEK_SET);
    rc = (int)fwrite(header, sizeof(header), 1, g_elf_file);
    if (rc < 1) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    g_elf_section_cursor = ftell(g_elf_file);
    fseek(g_elf_file, position, SEEK_SET);
    return 0;
}

// R10's original reaches the relocation sections from the block's address,
// and keeps their capacity in a local. R26's names each section, and holds
// the capacity as a constant.
#if SHC_VC4 && SHC_RELEASE == 5010
#define RELOCATIONS(member) g_elf_spills.member
#define CAPACITY limit
#else
#define RELOCATIONS(member) g_##member
#define CAPACITY ELF_RELOCATION_LIMIT
#endif

int SHC_CDECL add_elf_relocation(signed char section, int symbol)
{
    unsigned char *start, *current;
    char *path;
    int destination, section_offset;
    UNUSED_LOCAL(int unused_word);
#if SHC_VC4 && SHC_RELEASE == 5010
    int limit = ELF_RELOCATION_LIMIT;
#endif
    int rc;

    if (section == ELF_DEBUG) {
        start = RELOCATIONS(debug_relocs).entries;
        destination = RELOCATIONS(debug_relocs).count;
        g_elf_spill = RELOCATIONS(debug_relocs).spill;
        path = RELOCATIONS(debug_relocs).path;
        section_offset = (int)g_elf_debug_size;
    } else {
        start = RELOCATIONS(line_relocs).entries;
        destination = RELOCATIONS(line_relocs).count;
        g_elf_spill = RELOCATIONS(line_relocs).spill;
        path = RELOCATIONS(line_relocs).path;
        section_offset = (int)g_elf_line_size;
    }
    if (destination > CAPACITY - 1) {
        if (!g_elf_spill) {
            select_output_path(section + (PATH_SPILLS + 1));
            strcpy(path, g_elf_temp_path);
            g_elf_spill = open_binary(path, "wb");
            if (!g_elf_spill) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
        }
        rc = (int)fwrite(start, ELF_RELOCATION_BYTES, CAPACITY, g_elf_spill);
        if (rc < CAPACITY) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            return 1;
        }
        destination = 0;
    }
    current = start + ELF_RELOCATION_BYTES * destination;
    *current++ = (unsigned char)(section_offset >> 24);
    *current++ = (unsigned char)(section_offset >> 16);
    *current++ = (unsigned char)(section_offset >> 8);
    *current++ = (unsigned char)section_offset;
    *current++ = (unsigned char)(symbol >> 24);
    *current++ = (unsigned char)(symbol >> 16);
    *current++ = (unsigned char)(symbol >> 8);
    *current++ = (unsigned char)symbol;
    ++destination;
    if (section == ELF_DEBUG) {
        RELOCATIONS(debug_relocs).entries = start;
        RELOCATIONS(debug_relocs).count = destination;
        RELOCATIONS(debug_relocs).spill = g_elf_spill;
    } else {
        RELOCATIONS(line_relocs).entries = start;
        RELOCATIONS(line_relocs).count = destination;
        RELOCATIONS(line_relocs).spill = g_elf_spill;
    }
    return 0;
}

int SHC_CDECL set_unit_low_pc(unsigned char *info)
{
    asmsh_section *section;
    int result;
    int value = 0;
    int target;

    section = g_elf_code_section;
    ELF_WORD(info, 14, value);
    if (!section) {
        return 0;
    }
    target = section->name_offset;
    result = add_elf_relocation(ELF_DEBUG, target);
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original returns no value when the add succeeds.
    if (result) {
        return result;
    }
#else
    return result;
#endif
}

int SHC_CDECL set_unit_high_pc(unsigned char *info)
{
    asmsh_section *section;
    int result;
    asmsh_value length;
    int value = 0;
    int target;

    section = g_elf_code_section;
    if (section) {
        value_subtract(&section->end, &section->base, &length);
        value = (int)length.low;
    }
    ELF_WORD(info, 20, value);
    if (!section) {
        return 0;
    }
    target = section->name_offset;
    result = add_elf_relocation(ELF_DEBUG, target);
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original returns no value when the add succeeds. With a plain
    // return of result, R10's code is 10 bytes shorter.
    if (result) {
        return result;
    }
#else
    return result;
#endif
}

void SHC_CDECL update_elf_scope(signed char mode)
{
    asmsh_elf_scope *prev, *scope_node;
    unsigned char depth;

    if (!g_elf_root_source && mode == SCOPE_PRIMARY) {
        return;
    }
    if (g_elf_scope_mode == SCOPE_LINE) {
        depth = g_elf_current_scope->depth;
        g_elf_current_scope = g_elf_current_scope->parent;
    }
    prev = g_elf_current_scope;
    if (mode == SCOPE_PRIMARY || mode == SCOPE_INCLUDE || mode == SCOPE_LINE) {
        scope_node = malloc(sizeof(*scope_node));
        if (!scope_node) {
            report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        }
        if (!g_elf_scope_head) {
            g_elf_scope_head = scope_node;
        }
        scope_node->file = 0;
        scope_node->parent = NULL;
        scope_node->child = NULL;
        scope_node->next = NULL;
        scope_node->tables = NULL;
        scope_node->depth = 0;
    }
    switch (mode) {
    case SCOPE_END:
        scope_node = prev->parent;
        break;
    case SCOPE_PRIMARY:
        scope_node->parent = NULL;
        scope_node->file = g_elf_root_source;
        if (scope_node != g_elf_scope_head) {
            prev = g_elf_scope_head;
            while (prev->next) {
                prev = prev->next;
            }
            prev->next = scope_node;
        }
        break;
    case SCOPE_INCLUDE:
    case SCOPE_LINE:
        scope_node->file = g_elf_source_id;
        scope_node->parent = prev;
        if (prev) {
            if (g_elf_scope_mode == SCOPE_LINE) {
                scope_node->depth = depth;
            } else {
                scope_node->depth = (signed char)scope_node->parent->depth + 1;
            }
            if (!prev->child) {
                prev->child = scope_node;
            } else {
                prev = prev->child;
                while (prev->next) {
                    prev = prev->next;
                }
                prev->next = scope_node;
            }
        } else if (scope_node != g_elf_scope_head) {
            prev = g_elf_scope_head;
            while (prev->next) {
                prev = prev->next;
            }
            prev->next = scope_node;
        }
    }
    g_elf_scope_mode = mode;
    g_elf_current_scope = scope_node;
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original jumps from the switch's last arm to this return,
    // which VC4.0 at /Od builds only when the return is written.
    return;
#endif
}

#if defined(_MSC_VER)
#include <ctype.h>
#include <direct.h>

// Copy the working directory at cwd to next, with a backslash after it
// unless it ends in one, as both of the originals' copies do.
#define COPY_WORKING_DIRECTORY()                                               \
    slashed = 0;                                                               \
    for (;;) {                                                                 \
        *next = *cwd;                                                          \
        value = (int)*next & 0xff;                                             \
        if (!value) {                                                          \
            if (!slashed) {                                                    \
                *next++ = '\\';                                                \
            }                                                                  \
            break;                                                             \
        } else if (SJIS_LEAD(value)) {                                         \
            ++next;                                                            \
            ++cwd;                                                             \
            *next = *cwd;                                                      \
            slashed = 0;                                                       \
        } else if (value == '\\') {                                            \
            slashed = 1;                                                       \
        } else {                                                               \
            slashed = 0;                                                       \
        }                                                                      \
        next++;                                                                \
        cwd++;                                                                 \
    }
#endif

int SHC_CDECL debug_source_path(const asmsh_source_file *file, char **out)
{
#if defined(_MSC_VER)
    // The originals build the path in block, from the working directory, and
    // then copy over it. The scan between writes through out at a lead
    // byte, and leaves g_elf_directory's first byte overwritten. Only the
    // last copy decides the result.
    char name_bytes[1024];
    char *source = name_bytes;
    short drive_number;
    int value;
    int len;
    char *block;
    char *resume;
    char *cwd;
    char *next;
    int slashed;

    len = 512;
    do {
        len *= 2;
        g_elf_directory = malloc(len);
        if (!g_elf_directory) {
            report_error(ASMSH_INTERNAL_ERROR_961, NULL);
            return 2;
        }
    } while (!_getcwd(g_elf_directory, len));
    len = strlen(g_elf_directory);
    strncpy(source, (const char *)file->path, file->length);
    source[file->length] = 0;
    if (!*source) {
        return 1;
    }
    block = malloc(len);
    next = block;
    cwd = g_elf_directory;
    if (source[1] == ':') {
        if (source[2] == '\\') {
            strcpy(block, source);
        } else {
            drive_number = (short)toupper((int)*source) - '@';
            COPY_WORKING_DIRECTORY()
            strcpy(block, source + 2);
        }
    } else if (*source == '\\') {
        *next++ = g_elf_directory[0];
        *next++ = g_elf_directory[1];
        strcpy(block, source);
    } else {
        COPY_WORKING_DIRECTORY()
        strcpy(block, source);
    }
    cwd = g_elf_directory;
    next = block;
    resume = next + 2;
    for (;;) {
        *g_elf_directory = *next;
        if (!*g_elf_directory) {
            break;
        }
        if (*next == '\\' && next[1] == '.') {
            if (next[2] == '\\') {
                next += 2;
            } else if (next[2] == '.' && next[3] == '\\') {
                cwd = resume;
                next += 3;
            } else {
                next++;
                cwd++;
            }
        } else {
            value = (int)*next & 0xff;
            if (SJIS_LEAD(value)) {
                next++;
                if (!(**++out = *next)) {
                    break;
                }
            } else if (value == '\\') {
                resume = *out;
            }
            next++;
            cwd++;
        }
    }
    strcpy(g_elf_directory, block);
    *out = g_elf_directory;
    return 0;
#else
    char source[sizeof(file->path) + 1];
    const char *path;

    strncpy(source, (const char *)file->path, file->length);
    source[file->length] = 0;
    if (!*source) {
        return 1;
    }
    path = source;
    if (source[1] == ':' && source[2] != '\\') {
        path += 2;
    }
    g_elf_directory = malloc(strlen(path) + 1);
    if (!g_elf_directory) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    strcpy(g_elf_directory, path);
    *out = g_elf_directory;
    return 0;
#endif
}
