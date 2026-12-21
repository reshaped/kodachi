// elf_convert: a finished ELF file copied little-endian, its headers, line
// table and DWARF 1 entries byte by byte.
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"

// The section names are copied this many bytes at a time.
#define NAMES_CHUNK 80

// putc on g_elf_output, spelled as the C library's macro expands it.
#define ELF_PUTC(c)                                                            \
    (--g_elf_output->count >= 0                                                \
         ? (int)(*g_elf_output->ptr++ = (unsigned char)(c))                    \
         : stock_flsbuf((c), g_elf_output))

// Where e_shoff lies in the ELF header, and sh_offset in a section header.
#define E_SHOFF_AT 32
#define SH_OFFSET_AT 16

void SHC_CDECL elf_convert(const char *input, const char *output)
{
    unsigned short programs, sections;
    unsigned int section_offset, i, size;
    int saved;
    short cmp;

    g_elf_input = elf_open(input, g_elf_read_mode);
    g_elf_output = (lnk_stream *)elf_open(output, g_elf_write_mode);
    g_elf_buffer = (unsigned char *)stock_malloc(ELF_BUFFER_SIZE);
    if (!g_elf_buffer) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    elf_load(ELF_HEADER_SIZE);
    elf_header(&programs, &sections, &section_offset);
    if (programs) {
        g_segments =
            (lnk_segment *)stock_malloc(programs * sizeof(lnk_segment));
        if (!g_segments) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
    }
    for (i = 0; i < programs; ++i) {
        elf_load(PROGRAM_HEADER_SIZE);
        elf_program(i);
    }
    for (i = 0; i < programs; ++i) {
        elf_padding(i);
        elf_copy_segment(i);
    }
    if (sections) {
        saved = stock_ftell(g_elf_input);
        if (saved == -1) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        // The section names are the last section, where build_section_header
        // puts them.
        size = elf_seek_section(sections - 1);
        elf_load_names(size);
        if (stock_fseek(g_elf_input, saved, FILE_START)) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        for (i = 0; i < sections; ++i) {
            cmp = elf_compare_section(i, g_debug_name);
            if (cmp == 0) {
                size = elf_seek_section(i);
                g_elf_offset = 0;
                while (g_elf_offset < size) {
                    elf_debug_entry();
                }
                break;
            }
        }
        for (i = 0; i < sections; ++i) {
            cmp = elf_compare_section(i, g_line_name);
            if (cmp == 0) {
                size = elf_seek_section(i);
                g_elf_offset = 0;
                while (g_elf_offset < size) {
                    elf_lines();
                }
                break;
            }
        }
        if (stock_fseek(g_elf_input, section_offset, FILE_START)) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        for (i = 0; i < sections; ++i) {
            elf_load(SECTION_HEADER_SIZE);
            elf_section();
        }
        size = elf_seek_section(sections - 1);
        while (size > NAMES_CHUNK) {
            elf_load(NAMES_CHUNK);
            elf_write_string(NAMES_CHUNK, g_elf_buffer);
            size -= NAMES_CHUNK;
        }
        elf_load(size);
        elf_write_string((unsigned short)size, g_elf_buffer);
    }
    elf_close(g_elf_input);
    elf_close(g_elf_output);
}

void *SHC_CDECL elf_open(const char *name, const char *mode)
{
    void *file;

    file = stock_fopen(name, mode);
    if (!file) {
        report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
        fatal_exit();
    }
    return file;
}

void SHC_CDECL elf_close(void *file)
{
    if (stock_fclose(file) == -1) {
        report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
        fatal_exit();
    }
}

void SHC_CDECL elf_load(unsigned int size)
{
    unsigned int count;

    if (size >= g_elf_capacity) {
        stock_free(g_elf_buffer);
        g_elf_capacity = (size / ELF_BUFFER_SIZE + 1) * ELF_BUFFER_SIZE;
        g_elf_buffer = (unsigned char *)stock_malloc(g_elf_capacity);
        if (!g_elf_buffer) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
    }
    count = stock_fread(g_elf_buffer, 1, size, g_elf_input);
    if (count != size) {
        report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
        fatal_exit();
    }
    g_elf_pos = 0;
}

unsigned int SHC_CDECL elf_read(unsigned int size, unsigned char *dest)
{
    unsigned int i;

    if (size >= g_elf_capacity) {
        report_error(LNK_PROGRAM_ERROR, g_buffer_error, 0, 0);
        fatal_exit();
    }
    for (i = 0; i < size; ++i) {
        *dest = g_elf_buffer[g_elf_pos++];
        ++dest;
    }
    g_elf_offset += size;
    return i;
}

unsigned char SHC_CDECL elf_read8(void)
{
    unsigned char value;

    if (g_elf_pos + 1 >= g_elf_capacity) {
        report_error(LNK_PROGRAM_ERROR, g_buffer_error, 0, 0);
        fatal_exit();
    }
    value = g_elf_buffer[g_elf_pos++];
    ++g_elf_offset;
    return value;
}

unsigned short SHC_CDECL elf_read16(void)
{
    if (g_elf_pos + 2 >= g_elf_capacity) {
        report_error(LNK_PROGRAM_ERROR, g_buffer_error, 0, 0);
        fatal_exit();
    }
    g_elf_half.bytes[1] = g_elf_buffer[g_elf_pos++];
    g_elf_half.bytes[0] = g_elf_buffer[g_elf_pos++];
    g_elf_offset += 2;
    return g_elf_half.value;
}

unsigned int SHC_CDECL elf_read32(void)
{
    if (g_elf_pos + 4 >= g_elf_capacity) {
        report_error(LNK_PROGRAM_ERROR, g_buffer_error, 0, 0);
        fatal_exit();
    }
    g_elf_word.bytes[3] = g_elf_buffer[g_elf_pos++];
    g_elf_word.bytes[2] = g_elf_buffer[g_elf_pos++];
    g_elf_word.bytes[1] = g_elf_buffer[g_elf_pos++];
    g_elf_word.bytes[0] = g_elf_buffer[g_elf_pos++];
    g_elf_offset += 4;
    return g_elf_word.value;
}

void SHC_CDECL elf_write(unsigned int size, const unsigned char **src)
{
    unsigned int i;
    const unsigned char *p;

    p = *src;
    for (i = 0; i < size; ++i) {
        ELF_PUTC(*p);
        ++p;
    }
}

void SHC_CDECL elf_write8(unsigned char value)
{
    ELF_PUTC(value);
}

void SHC_CDECL elf_write16(const unsigned short *src)
{
    unsigned short value;

    value = *src;
    ELF_PUTC(value & 0xff);
    ELF_PUTC(value >> 8);
}

void SHC_CDECL elf_write32(const unsigned int *src)
{
    unsigned int value;

    value = *src;
    ELF_PUTC(value & 0xff);
    ELF_PUTC((value >> 8) & 0xff);
    ELF_PUTC((value >> 16) & 0xff);
    ELF_PUTC(value >> 24);
}

void SHC_CDECL elf_header(unsigned short *programs, unsigned short *sections,
                          unsigned int *section_offset)
{
    const unsigned char *ident;
    unsigned int word;
    unsigned short half;

    elf_read(EI_NIDENT, g_elf_ident);
    ident = g_elf_ident;
    elf_write(EI_NIDENT, &ident);
    half = elf_read16();
    elf_write16(&half);
    half = elf_read16();
    elf_write16(&half);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    *section_offset = word;
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    half = elf_read16();
    elf_write16(&half);
    half = elf_read16();
    elf_write16(&half);
    half = elf_read16();
    *programs = half;
    elf_write16(&half);
    half = elf_read16();
    elf_write16(&half);
    half = elf_read16();
    *sections = half;
    elf_write16(&half);
    half = elf_read16();
    elf_write16(&half);
}

void SHC_CDECL elf_program(unsigned int index)
{
    unsigned int word;

    g_segment = &g_segments[index];
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    g_segment->offset = word;
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    g_segment->size = word;
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
}

void SHC_CDECL elf_section(void)
{
    unsigned int word;

    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
    word = elf_read32();
    elf_write32(&word);
}

void SHC_CDECL elf_lines(void)
{
    unsigned int size, first, word;
    unsigned short half;

    first = g_elf_offset;
    elf_load(4);
    size = elf_read32();
    elf_write32(&size);
    elf_load(4);
    word = elf_read32();
    elf_write32(&word);
    while (g_elf_offset < first + size) {
        elf_load(LINE_ENTRY_SIZE);
        word = elf_read32();
        elf_write32(&word);
        half = elf_read16();
        elf_write16(&half);
        word = elf_read32();
        elf_write32(&word);
    }
}

void SHC_CDECL elf_padding(unsigned int index)
{
    unsigned int previous, start, count, i, offset;

    if (index == 0) {
        start = stock_ftell(g_elf_input);
        if (start == (unsigned int)-1) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
    } else {
        previous = index - 1;
        g_padding_segment = &g_segments[previous];
        offset = g_padding_segment->offset;
        while (!offset && previous) {
            --previous;
            g_padding_segment = &g_segments[previous];
            offset = g_padding_segment->offset;
        }
        if (!offset) {
            start = stock_ftell(g_elf_input);
            if (start == (unsigned int)-1) {
                report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
                fatal_exit();
            }
        } else {
            start = offset + g_padding_segment->size;
        }
    }
    g_padding_segment = &g_segments[index];
    offset = g_padding_segment->offset;
    if (offset) {
        count = offset - start;
#if SHC_VC5
        // R26's original tests count twice, by JE for the if and by JBE for
        // the loop's first test. VC5.0 makes the JBE only with the if. VC4.1
        // adds the same JBE to R10's code with it.
        if (count) {
            for (i = 0; i < count; ++i) {
                elf_write8(0);
            }
        }
#else
        for (i = 0; i < count; ++i) {
            elf_write8(0);
        }
#endif
    }
}

void SHC_CDECL elf_copy_segment(unsigned int index)
{
    unsigned int offset, size;
    int saved;
    unsigned int count;
    unsigned char *data;
    const unsigned char *p;

    g_copy_segment = &g_segments[index];
    offset = g_copy_segment->offset;
    size = g_copy_segment->size;
    if (size) {
        saved = stock_ftell(g_elf_input);
        if (saved == -1) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        if (stock_fseek(g_elf_input, offset, FILE_START)) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        data = (unsigned char *)stock_malloc(size);
        if (!data) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        count = stock_fread(data, 1, size, g_elf_input);
        if (count != size) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        p = data;
        elf_write(size, &p);
#if !defined(_MSC_VER)
        // The originals leak data.
        stock_free(data);
#endif
        if (stock_fseek(g_elf_input, saved, FILE_START)) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
    }
}

unsigned int SHC_CDECL elf_seek_section(unsigned int index)
{
    unsigned int i, offset, size;

    if (stock_fseek(g_elf_input, 0, FILE_START)) {
        report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
        fatal_exit();
    }
    elf_load(ELF_HEADER_SIZE);
    elf_read(E_SHOFF_AT, g_lookup_prefix);
    offset = elf_read32();
    if (stock_fseek(g_elf_input, offset, FILE_START)) {
        report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
        fatal_exit();
    }
    for (i = 0; i <= index; ++i) {
        elf_load(SECTION_HEADER_SIZE);
    }
    elf_read(SH_OFFSET_AT, g_lookup_prefix);
    offset = elf_read32();
    size = elf_read32();
    if (stock_fseek(g_elf_input, offset, FILE_START)) {
        report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
        fatal_exit();
    }
    return size;
}

short SHC_CDECL elf_compare_section(unsigned int index, const char *name)
{
    unsigned int i, offset;
    short result;

    if (stock_fseek(g_elf_input, 0, FILE_START)) {
        report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
        fatal_exit();
    }
    elf_load(ELF_HEADER_SIZE);
    elf_read(E_SHOFF_AT, g_name_prefix);
    offset = elf_read32();
    if (stock_fseek(g_elf_input, offset, FILE_START)) {
        report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
        fatal_exit();
    }
    for (i = 0; i <= index; ++i) {
        elf_load(SECTION_HEADER_SIZE);
    }
    result = 1;
    offset = elf_read32();
    if (g_section_names) {
        result = (short)strcmp(g_section_names + offset, name);
    }
    return result;
}

void SHC_CDECL elf_write_string(unsigned short size, const unsigned char *src)
{
    elf_write(size, &src);
}

void SHC_CDECL elf_debug_entry(void)
{
    unsigned int end, word, remaining, n;
    unsigned short tag, half, attribute;
    unsigned char code, op, form, data[8];
    const unsigned char *p;

    end = g_elf_offset;
    elf_load(4);
    remaining = elf_read32();
    elf_write32(&remaining);
    end += remaining;
    if (remaining == 4) {
        return;
    }

    elf_load(remaining - 4);
    tag = elf_read16();
    elf_write16(&tag);
    while (g_elf_offset < end) {
        half = elf_read16();
        elf_write16(&half);
        attribute = ATTRIBUTE_NAME(half);
        form = half & FORM_MASK;
        // FORM_ADDR, FORM_REF and FORM_DATA4 read alike, but they stay
        // separate cases for R10's and R26's elf_debug_entry. VC4.1 then keeps
        // a copy of the read for each, as R10's original does. VC5.0 shares
        // their reads with the block cases' last reads, as R26's original
        // does. Merged, VC4.1 keeps one copy, and VC5.0 gives the case one of
        // its own.
        switch (form) {
        case FORM_ADDR:
            word = elf_read32();
            elf_write32(&word);
            break;
        case FORM_REF:
            word = elf_read32();
            elf_write32(&word);
            break;
        case FORM_BLOCK2:
            half = elf_read16();
            elf_write16(&half);
            if ((attribute == ATTRIBUTE_NAME(AT_LOCATION) ||
                 attribute == ATTRIBUTE_NAME(AT_RETURN_ADDR)) &&
                half > 0) {
                remaining = half;
                while (remaining > 0) {
                    op = elf_read8();
                    elf_write8(op);
                    --remaining;
                    // Every operation but OP_ADD is read with a 4-byte
                    // operand. DWARF 1's two dereferences, 5 and 6, have
                    // none, so an expression holding one is misread.
                    if (op != OP_ADD) {
                        word = elf_read32();
                        elf_write32(&word);
                        remaining -= 4;
                    }
                }
                break;
            }
            if (attribute == ATTRIBUTE_NAME(AT_SUBSCR_DATA) && half > 0) {
                op = elf_read8();
                elf_write8(op);
                while (op == FMT_FT_C_C || op == FMT_UT_C_C) {
                    if (op == FMT_FT_C_C) {
                        half = elf_read16();
                        elf_write16(&half);
                    } else if (op == FMT_UT_C_C) {
                        word = elf_read32();
                        elf_write32(&word);
                    }
                    word = elf_read32();
                    elf_write32(&word);
                    word = elf_read32();
                    elf_write32(&word);
                    op = elf_read8();
                    elf_write8(op);
                }
                half = elf_read16();
                elf_write16(&half);
                form = half & FORM_MASK;
                attribute = ATTRIBUTE_NAME(half);
                if (attribute == ATTRIBUTE_NAME(AT_USER_DEF_TYPE) &&
                    form == FORM_REF) {
                    word = elf_read32();
                    elf_write32(&word);
                    break;
                } else if (attribute == ATTRIBUTE_NAME(AT_FUND_TYPE) &&
                           form == FORM_DATA2) {
                    half = elf_read16();
                    elf_write16(&half);
                    break;
                } else if (attribute == ATTRIBUTE_NAME(AT_MOD_FUND_TYPE) ||
                           attribute == ATTRIBUTE_NAME(AT_MOD_U_D_TYPE)) {
                    half = elf_read16();
                    elf_write16(&half);
                }
            }
            if (attribute == ATTRIBUTE_NAME(AT_MOD_FUND_TYPE) && half > 0) {
                remaining = half;
                while (remaining > 2) {
                    op = elf_read8();
                    elf_write8(op);
                    --remaining;
                }
                half = elf_read16();
                elf_write16(&half);
            } else if (attribute == ATTRIBUTE_NAME(AT_MOD_U_D_TYPE) &&
                       half > 0) {
                remaining = half;
                while (remaining > 4) {
                    op = elf_read8();
                    elf_write8(op);
                    --remaining;
                }
                if (remaining == 4) {
                    word = elf_read32();
                    elf_write32(&word);
                }
            } else {
                while (half) {
                    code = elf_read8();
                    elf_write8(code);
                    --half;
                }
            }
            break;
        case FORM_BLOCK4:
            word = elf_read32();
            elf_write32(&word);
            if (attribute == ATTRIBUTE_NAME(AT_ADDRESS_RANGES)) {
                while (word > 0) {
                    remaining = elf_read32();
                    elf_write32(&remaining);
                    remaining = elf_read32();
                    elf_write32(&remaining);
                    word -= 8;
                }
            } else if (attribute == ATTRIBUTE_NAME(AT_ELEMENT_LIST)) {
                while (word > 0) {
                    remaining = elf_read32();
                    elf_write32(&remaining);
                    word -= 4;
                    code = elf_read8();
                    elf_write8(code);
                    if (!code) {
                        break;
                    }
                    --word;
                    n = 0;
                    while (code) {
                        code = elf_read8();
                        elf_write8(code);
                        ++n;
                    }
                    word -= n;
                }
            } else {
                while (word) {
                    code = elf_read8();
                    elf_write8(code);
                    --word;
                }
            }
            break;
        case FORM_DATA2:
            half = elf_read16();
            elf_write16(&half);
            break;
        case FORM_DATA4:
            word = elf_read32();
            elf_write32(&word);
            break;
        case FORM_DATA8:
            elf_read(8, data);
            p = data;
            elf_write(8, &p);
            break;
        case FORM_STRING:
            code = elf_read8();
            elf_write8(code);
            while (code) {
                code = elf_read8();
                elf_write8(code);
            }
            break;
        }
    }
}

void SHC_CDECL elf_load_names(unsigned int size)
{
    if (size) {
        g_section_names = (char *)stock_malloc(size);
        if (!g_section_names) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        if (stock_fread(g_section_names, 1, size, g_elf_input) != size) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
    }
}
