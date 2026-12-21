// Write the .iop file: its header, its sections, and the lists that the
// collectors filled. iop_symbol_record.c writes its symbols and calls.
#define SHCASM_NO_NORETURN_EXIT
#include "shcasm_crt.h"
#include "shcasm_iop.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"
#include "shcasm_state.h"

// The header's CPU byte: the processor's number in the high half, and a bit for
// an FPU.
#define IOP_CPU_SH1 0x10
#define IOP_CPU_SH2 0x20
#define IOP_CPU_SH2E 0x28
#define IOP_CPU_SH3 0x30
#define IOP_CPU_SH3E 0x38
#define IOP_CPU_SH4 0x48

// A section record's kind.
#define IOP_SECTION_CODE 0x80
#define IOP_SECTION_CONST 0x40
#define IOP_SECTION_DATA 0x20
#define IOP_SECTION_BSS 0x10

// The bits of a pool entry's flags byte.
#define IOP_POOL_LITERAL 0x80
#define IOP_POOL_LONG 0x40

// A flow record's kind.
#define IOP_FLOW_BT 1
#define IOP_FLOW_BF 2
#define IOP_FLOW_BT_S 3
#define IOP_FLOW_BF_S 4
#define IOP_FLOW_BSR 5
#define IOP_FLOW_BRA 6
#define IOP_FLOW_RTS 7
#define IOP_FLOW_RTE 8
#define IOP_FLOW_TRAPA 9
#define IOP_FLOW_LABEL 10
// From R04 on, a label whose table_label is 1.
#define IOP_FLOW_TABLE_LABEL 11

// A pool reference that reads a frame slot's displacement.
#define IOP_POOL_REF_FRAME 0x80

iop_pool_entry_list g_iop_pool_entries;
iop_flow_site_list g_iop_flow_sites;
iop_indirect_branch_list g_iop_indirect_branches;
iop_pool_ref_list g_iop_pool_refs;
#if SHC_RELEASE >= 5104
iop_indirect_branch *g_iop_current_branch;
#endif
short g_iop_function_id;
int g_iop_literal_no;
int g_iop_last_literal_no;
signed char g_iop_byte;
short g_iop_symbol_index;
short g_iop_symbol_kind;
short g_iop_symbol_id;
shcasm_sym_entry *g_iop_symbol;

void SHC_CDECL emit_iop_file(void)
{
    open_iop_file();
    emit_iop_header();
    emit_iop_sections();
    emit_iop_symbol_records();
    emit_iop_call_records();
    emit_iop_pool_entries();
    emit_iop_flow_sites();
    emit_iop_indirect_branches();
    emit_iop_pool_refs();
    emit_iop_end();
    close_iop_file();
}

void SHC_CDECL init_iop_tables(void)
{
    g_iop_pool_entries.head = 0;
    g_iop_pool_entries.tail = 0;
    g_iop_pool_entries.count = 0;
    g_iop_flow_sites.head = 0;
    g_iop_flow_sites.tail = 0;
    g_iop_flow_sites.count = 0;
    g_iop_indirect_branches.head = 0;
    g_iop_indirect_branches.tail = 0;
    g_iop_indirect_branches.count = 0;
    g_iop_pool_refs.head = 0;
    g_iop_pool_refs.tail = 0;
    g_iop_pool_refs.count = 0;
    g_iop_function_id = 0;
    g_iop_literal_no = 0;
    g_iop_last_literal_no = 0;
#if SHC_RELEASE >= 5104
    g_iop_current_branch = 0;
#endif
}

void SHC_CDECL open_iop_file(void)
{
    g_iop_out = &g_iop_stream;
    g_iop_out->fp = stock_fopen(g_request->iop_path, g_str_mode_wb);
    if (g_iop_out->fp == 0) {
        report_message_by_code(g_request->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
}

void SHC_CDECL emit_iop_pool_entries(void)
{
    iop_pool_entry *entry;
    unsigned char flags;

    for (entry = g_iop_pool_entries.head; entry; entry = entry->next) {
        SHCASM_IOP_BYTE(SHCASM_IOP_TAG_POOL_ENTRY);
        write_iop_short(entry->section);
        write_iop_long(entry->offset);
        flags = entry->is_literal == 1 ? IOP_POOL_LITERAL : 0;
        if (entry->is_long) {
            flags |= IOP_POOL_LONG;
        }
        SHCASM_IOP_BYTE(flags);
        write_iop_short(entry->reference_count);
    }
}

void SHC_CDECL emit_iop_flow_sites(void)
{
    iop_flow_site *site;
    unsigned char kind;

#if !defined(_MSC_VER)
    // collect_iop_opcode lists only opcodes that the switch has, so the
    // original never reads kind unset.
    kind = 0;
#endif
    for (site = g_iop_flow_sites.head; site; site = site->next) {
        SHCASM_IOP_BYTE(SHCASM_IOP_TAG_FLOW);
        write_iop_short(site->section);
        write_iop_long(site->offset);
        switch ((unsigned char)site->opcode) {
        case SHC_OP_BT:
            kind = IOP_FLOW_BT;
            break;
        case SHC_OP_BF:
            kind = IOP_FLOW_BF;
            break;
        case SHC_OP_BT_S:
            kind = IOP_FLOW_BT_S;
            break;
        case SHC_OP_BF_S:
            kind = IOP_FLOW_BF_S;
            break;
        case SHC_OP_BSR:
            kind = IOP_FLOW_BSR;
            break;
        case SHC_OP_BRA:
            kind = IOP_FLOW_BRA;
            break;
        case SHC_OP_RTS:
            kind = IOP_FLOW_RTS;
            break;
        case SHC_OP_RTE:
            kind = IOP_FLOW_RTE;
            break;
        case SHC_OP_TRAPA:
            kind = IOP_FLOW_TRAPA;
            break;
        case SHC_OP_LABEL:
        case SHC_OP_CLABEL:
        case SHC_OP_DLABEL:
        case SHC_OP_FLABEL:
#if SHC_RELEASE >= 5104
            kind = site->table_label ? IOP_FLOW_TABLE_LABEL : IOP_FLOW_LABEL;
#else
            kind = IOP_FLOW_LABEL;
#endif
            break;
        }
        SHCASM_IOP_BYTE(kind);
    }
}

void SHC_CDECL emit_iop_indirect_branches(void)
{
    iop_indirect_branch *branch;

    for (branch = g_iop_indirect_branches.head; branch; branch = branch->next) {
        SHCASM_IOP_BYTE(SHCASM_IOP_TAG_INDIRECT);
        write_iop_short(branch->section);
        write_iop_long(branch->offset);
        SHCASM_IOP_BYTE(branch->kind);
#if SHC_RELEASE >= 5104
        if (branch->literal_addr == -1 || branch->load_addr == -1) {
            write_iop_long(-1);
            write_iop_long(-1);
            continue;
        }
#endif
        write_iop_long(branch->literal_addr);
        write_iop_long(branch->load_addr);
    }
}

void SHC_CDECL emit_iop_pool_refs(void)
{
    iop_pool_ref *reference;

    for (reference = g_iop_pool_refs.head; reference;
         reference = reference->next) {
        SHCASM_IOP_BYTE(SHCASM_IOP_TAG_POOL_REF);
        write_iop_short(reference->section);
        write_iop_long(reference->offset);
        if (reference->reads_frame != 0) {
            g_iop_byte = (signed char)IOP_POOL_REF_FRAME;
        } else {
            g_iop_byte = 0;
        }
        append_iop_bytes(g_iop_out, &g_iop_byte, 1);
    }
}

void SHC_CDECL emit_iop_end(void)
{
    SHCASM_IOP_BYTE(SHCASM_IOP_TAG_END);
}

void SHC_CDECL close_iop_file(void)
{
    flush_iop_bytes(g_iop_out);
    if (stock_fclose(g_iop_out->fp) != 0) {
        report_message_by_code(g_request->src_file, 0, SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
}

void SHC_CDECL write_iop_short(int value)
{
#if SHC_RELEASE >= 5104
    SHCASM_IOP_BYTE(value >> 8);
    SHCASM_IOP_BYTE(value);
#else
    unsigned short swapped;

    // R03 swaps the bytes and then shifts the swapped short, so the low byte
    // goes first.
    store_u16_big_endian(&value, &swapped);
    SHCASM_IOP_BYTE(swapped >> 8);
    SHCASM_IOP_BYTE(swapped);
#endif
}

void SHC_CDECL write_iop_long(int value)
{
#if SHC_RELEASE >= 5104
    SHCASM_IOP_BYTE(value >> 24);
    SHCASM_IOP_BYTE(value >> 16);
    SHCASM_IOP_BYTE(value >> 8);
    SHCASM_IOP_BYTE(value);
#else
    unsigned char bytes[4];

    store_u32_big_endian(&value, bytes);
    SHCASM_IOP_BYTE(bytes[0]);
    SHCASM_IOP_BYTE(bytes[1]);
    SHCASM_IOP_BYTE(bytes[2]);
    SHCASM_IOP_BYTE(bytes[3]);
#endif
}

void SHC_CDECL append_iop_bytes(shcasm_output_stream *out, const void *src,
                                int size)
{
    const char *bytes;
    int i;

    bytes = (const char *)src;
    for (i = 0; i < size; i++) {
        if (out->pos == SHCASM_IOP_BUFFER_BYTES) {
            flush_iop_bytes(out);
        }
        out->buf[out->pos] = bytes[i];
        out->pos++;
    }
}

void SHC_CDECL flush_iop_bytes(shcasm_output_stream *out)
{
    if (out->pos > 0) {
        if (write_file_bytes(out->fp, out->buf, out->pos)) {
            out->pos = 0;
        } else {
            report_message_by_code(g_request->src_file, 0,
                                   SHCASM_MSG_IOP_WRITE_FAILED, 0);
            stock_exit(SHCASM_EXIT_FATAL);
        }
    }
}

#define HEADER_BYTE(value)                                                     \
    do {                                                                       \
        byte = (unsigned char)(value);                                         \
        append_iop_bytes(g_iop_out, &byte, 1);                                 \
    } while (0)

void SHC_CDECL emit_iop_header(void)
{
    unsigned char byte;
    char month[2];
    unsigned char cpu;

    HEADER_BYTE(SHCASM_IOP_TAG_HEADER);
    // The request's timestamp is "DD-Mon-YYYY hh:mm:ss".
    HEADER_BYTE(g_request->timestamp[9]);
    HEADER_BYTE(g_request->timestamp[10]);
    iop_month_name_to_digits(month, g_request->timestamp + 3);
    append_iop_bytes(g_iop_out, month, 2);
    HEADER_BYTE(g_request->timestamp[0]);
    HEADER_BYTE(g_request->timestamp[1]);
    HEADER_BYTE(g_request->timestamp[12]);
    HEADER_BYTE(g_request->timestamp[13]);
    HEADER_BYTE(g_request->timestamp[15]);
    HEADER_BYTE(g_request->timestamp[16]);
    HEADER_BYTE(g_request->timestamp[18]);
    HEADER_BYTE(g_request->timestamp[19]);
    HEADER_BYTE(g_request->optimize != 0);
#if !defined(_MSC_VER)
    // The original leaves cpu unset for any other number.
    cpu = 0;
#endif
    switch (g_request->cpu) {
    case SHCASM_CPU_SH1:
        cpu = IOP_CPU_SH1;
        break;
    case SHCASM_CPU_SH2:
        cpu = (g_request->fpu_flags & SHCASM_FPU_PRESENT) ? IOP_CPU_SH2E
                                                          : IOP_CPU_SH2;
        break;
    case SHCASM_CPU_SH3:
        cpu = (g_request->fpu_flags & SHCASM_FPU_PRESENT) ? IOP_CPU_SH3E
                                                          : IOP_CPU_SH3;
        break;
    case SHCASM_CPU_SH4:
        cpu = IOP_CPU_SH4;
        break;
    }
    // No CPU byte has the bit that the original clears.
    HEADER_BYTE(cpu & 0xfb);
}

void SHC_CDECL iop_month_name_to_digits(char *dst, const char *src)
{
    if (src[0] == 'J') {
        if (src[1] == 'u') {
            if (src[2] == 'n') {
                dst[0] = '0';
                dst[1] = '6';
            } else {
                dst[0] = '0';
                dst[1] = '7';
            }
        } else {
            dst[0] = '0';
            dst[1] = '1';
        }
    } else if (src[0] == 'M') {
        if (src[1] == 'a') {
            if (src[2] == 'r') {
                dst[0] = '0';
                dst[1] = '3';
            } else {
                dst[0] = '0';
                dst[1] = '5';
            }
        }
    } else if (src[0] == 'A') {
        if (src[1] == 'p') {
            dst[0] = '0';
            dst[1] = '4';
        } else {
            dst[0] = '0';
            dst[1] = '8';
        }
    } else if (src[0] == 'F') {
        dst[0] = '0';
        dst[1] = '2';
    } else if (src[0] == 'S') {
        dst[0] = '0';
        dst[1] = '9';
    } else if (src[0] == 'O') {
        dst[0] = '1';
        dst[1] = '0';
    } else if (src[0] == 'N') {
        dst[0] = '1';
        dst[1] = '1';
    } else {
        dst[0] = '1';
        dst[1] = '2';
    }
}

void SHC_CDECL emit_iop_sections(void)
{
    int kind;
    shc_cmn_section *section;
    unsigned char byte;
    unsigned char kind_bit;

    // The switch below sets kind_bit for every kind. The originals still clear
    // it as the kind loop starts and after each use. Without the two stores,
    // every release differs.
    for (section = g_request->section_list; section != 0;
         section = section->next) {
        if (section->aux != 0) {
            for (kind_bit = kind = 0; kind <= SHCASM_BSS; kind++) {
                if (section->sizes[kind] != 0) {
                    byte = SHCASM_IOP_TAG_SECTION;
                    append_iop_bytes(g_iop_out, &byte, 1);
                    write_iop_short(SHCASM_SECTION_OBJ(section)->sec_num[kind]);
                    switch (kind) {
                    case SHCASM_CODE:
                        kind_bit = IOP_SECTION_CODE;
                        break;
                    case SHCASM_CONST:
                        kind_bit = IOP_SECTION_CONST;
                        break;
                    case SHCASM_DATA:
                        kind_bit = IOP_SECTION_DATA;
                        break;
                    case SHCASM_BSS:
                        kind_bit = IOP_SECTION_BSS;
                        break;
                    }
                    byte = kind_bit;
                    append_iop_bytes(g_iop_out, &byte, 1);
                    kind_bit = 0;
                }
            }
        }
    }
}
