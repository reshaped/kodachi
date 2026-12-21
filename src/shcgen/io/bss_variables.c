// Gives storage to the static objects that have no initializer. The SUD
// initializer pass has placed the rest, and marked each SHCGEN_SYM_EMITTED.
#include "shcgen_asa_writer.h"
#include "shcgen_crt.h"
#include "shcgen_data.h"
#include "shcgen_io.h"
#include "shcgen_sym_io.h"

#if !defined(_MSC_VER)
// SUD stores numbers little-endian, as the original writes them from x86
// memory. These native writers keep that order on any host.
static void write_sud_le16(unsigned short val, shcgen_file *fp)
{
    unsigned char buf[2];

    buf[0] = (unsigned char)(val & 0xffU);
    buf[1] = (unsigned char)((val >> 8) & 0xffU);
    write_bytes_or_fail(buf, 2, fp);
}

static void write_sud_le32(unsigned int val, shcgen_file *fp)
{
    unsigned char buf[4];

    buf[0] = (unsigned char)(val & 0xffU);
    buf[1] = (unsigned char)((val >> 8) & 0xffU);
    buf[2] = (unsigned char)((val >> 16) & 0xffU);
    buf[3] = (unsigned char)((val >> 24) & 0xffU);
    write_bytes_or_fail(buf, 4, fp);
}

#define WRITE_LE16(v) write_sud_le16((unsigned short)(v), g_sud_file)
#define WRITE_LE32(v) write_sud_le32((unsigned int)(v), g_sud_file)
#else
#define WRITE_LE16(v) write_bytes_or_fail(&(v), 2, g_sud_file)
#define WRITE_LE32(v) write_bytes_or_fail(&(v), 4, g_sud_file)
#endif

// VC4 builds R10 to R03's original only with an abs() of sym_no, which is
// unsigned, and with the type in a local: 1141 bytes, not 1169, with VC6's
// spelling. R26 to R03's local shares allocation's stack. VC6 builds R04 to
// R13's only with the table's type byte read as a signed char in both
// switches.
#if SHC_VC6
#define BSS_INDEX sym_no
#define BSS_SYM_TYPE ((signed char)g_symbol_table[sym_no].type)
#else
#define BSS_INDEX abs((int)sym_no)
#if SHC_VC4 && SHC_RELEASE >= 5026
#define BSS_SYM_TYPE allocation.sym_type
#else
#define BSS_SYM_TYPE sym_type
#endif
#endif
#define BSS_TAG allocation.header[0]
#define BSS_WIDTH allocation.header[1]

void SHC_CDECL allocate_bss_variables_and_write_sud(void)
{
    unsigned int object_bytes;
    unsigned char record_tags[2];
    unsigned short sym_no;
    struct {
        signed char header[2];
        unsigned int unit_count;
#if SHC_VC4 && SHC_RELEASE >= 5026
        signed char sym_type;
#endif
    } allocation;
    int stack_adjustment;
    unsigned int old_offset;
#if SHC_RELEASE >= 5101
    unsigned int end_offset;
#endif
    unsigned int *offset;
    signed char storage_class;
#if !SHC_VC6 && !(SHC_VC4 && SHC_RELEASE >= 5026)
    signed char sym_type;
#endif

    stack_adjustment = 0;
    SHCGEN_HOST_INIT(BSS_WIDTH, SHCGEN_SUD_BYTE);
    SHCGEN_HOST_INIT(object_bytes, 0);
    SHCGEN_HOST_INIT(allocation.unit_count, 0);
    record_tags[0] = SHC_OP_BSS;
    record_tags[1] = SHC_OP_LABEL;
    g_current_section = 0;
    BSS_TAG = SHC_OP_DS;
    for (sym_no = SHCGEN_SYMBOL_BIAS + 1;
         (int)sym_no <= g_request->symbol_count + SHCGEN_SYMBOL_BIAS;
         sym_no++) {
        storage_class = g_symbol_table[sym_no].sclass;
        if ((g_symbol_table[sym_no].flags & SHCGEN_SYM_PRESENT) != 0 &&
            (g_symbol_table[sym_no].flags & SHCGEN_SYM_EMITTED) == 0 &&
            g_symbol_table[sym_no].has_initializer == 0 &&
            (storage_class == SHCGEN_SCLASS_FILE_STATIC ||
             storage_class == SHCGEN_SCLASS_GLOBAL ||
             storage_class == SHCGEN_SCLASS_BLOCK_STATIC) &&
            (g_symbol_table[BSS_INDEX].type & SHCGEN_TY_BASE_MASK) !=
                SHCGEN_TY_FUNCTION &&
            (g_symbol_table[BSS_INDEX].type & SHCGEN_TY_BASE_MASK) !=
                SHCGEN_TY_VOID) {
            if (g_current_section == 0 ||
                g_current_section->id != g_symbol_table[sym_no].section_id) {
                write_bytes_or_fail(&record_tags[0], 1, g_sud_file);
                g_current_section = find_section_record(
                    g_request, (int)g_symbol_table[sym_no].section_id);
                WRITE_LE16(g_current_section->id);
            }
            if (g_symbol_table[BSS_INDEX].reg == -1) {
#if !SHC_VC6
                BSS_SYM_TYPE = g_symbol_table[BSS_INDEX].type;
#endif
                switch (BSS_SYM_TYPE & SHCGEN_TY_BASE_MASK) {
                case SHCGEN_TY_CHAR:
                    BSS_WIDTH = SHCGEN_SUD_BYTE;
                    allocation.unit_count = 1;
                    object_bytes = 1;
                    break;
                case SHCGEN_TY_SHORT:
                    BSS_WIDTH = SHCGEN_SUD_WORD;
                    allocation.unit_count = 1;
                    object_bytes = 2;
                    break;
                case SHCGEN_TY_INT:
                case SHCGEN_TY_LONG:
                case SHCGEN_TY_FLOAT:
                case SHCGEN_TY_POINTER:
                    BSS_WIDTH = SHCGEN_SUD_LONG;
                    allocation.unit_count = 1;
                    object_bytes = 4;
                    break;
                case SHCGEN_TY_DOUBLE:
                case SHCGEN_TY_LONG_DOUBLE:
                    BSS_WIDTH = SHCGEN_SUD_LONG;
                    allocation.unit_count = 2;
                    object_bytes = 8;
                    break;
                case SHCGEN_TY_STRUCT:
                case SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_2:
                case SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_4:
                case SHCGEN_TY_ARRAY:
                case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_2:
                case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_4:
                    object_bytes =
                        (unsigned int)g_symbol_table[sym_no].info.size;
                    switch ((int)BSS_SYM_TYPE & SHCGEN_AGGREGATE_ALIGN_MASK) {
                    case 0:
                        BSS_WIDTH = SHCGEN_SUD_BYTE;
                        allocation.unit_count = object_bytes;
                        break;
                    case SHCGEN_AGGREGATE_ALIGN_2:
                        BSS_WIDTH = SHCGEN_SUD_WORD;
                        allocation.unit_count = object_bytes >> 1;
                        break;
                    case SHCGEN_AGGREGATE_ALIGN_4:
                        BSS_WIDTH = SHCGEN_SUD_LONG;
                        allocation.unit_count = object_bytes >> 2;
                        break;
                    default:
                        report_stage_message(SHCGEN_MSG_BAD_BSS_ALIGNMENT, 1, 0,
                                             0, 0);
                        break;
                    }
                    break;
                default:
                    report_stage_message(SHCGEN_MSG_BAD_BSS_TYPE, 1, 0, 0, 0);
                    break;
                }
                // Both GBR bases take data_loc, each in an arm of its own, as
                // in the originals. With one test of both, VC4.1's function has
                // 1149 bytes, not 1169, in R26. VC6's function has 1168, not
                // 1169.
                if ((g_symbol_table[sym_no].attr & SHCGEN_ATTR_GBR_BASE) != 0) {
                    offset = &g_current_section->data_loc;
                    BSS_TAG = SHC_OP_DZ;
                } else if ((g_symbol_table[sym_no].attr &
                            SHCGEN_ATTR_GBR_BASE1) != 0) {
                    offset = &g_current_section->data_loc;
                    BSS_TAG = SHC_OP_DZ;
                } else {
                    offset = &g_current_section->bss_loc;
                    BSS_TAG = SHC_OP_DS;
                }
                SHCGEN_RAISE_ALIGNMENT(g_current_section, SHCGEN_BSS_ALIGNMENT,
                                       g_symbol_table[sym_no].extra_flags,
                                       g_symbol_table[sym_no].attr);
                // A byte-width object needs no padding but what
                // SHCGEN_ATTR_ALIGN8 or SHCGEN_EXTRA_ALIGN32 asks for, and R10
                // gives it none.
                if (BSS_WIDTH == SHCGEN_SUD_WORD || BSS_WIDTH == SHCGEN_SUD_LONG
#if SHC_RELEASE != 5010
                    || (((g_symbol_table[sym_no].attr & SHCGEN_ATTR_ALIGN8) != 0
#if SHC_RELEASE >= 5101
                         || (g_symbol_table[sym_no].extra_flags &
                             SHCGEN_EXTRA_ALIGN32) != 0
#endif
                         ) &&
                        BSS_WIDTH == SHCGEN_SUD_BYTE)
#endif
                ) {
                    write_bss_alignment_padding((int)BSS_WIDTH, offset,
                                                (unsigned int)sym_no);
                }
                // The ASA label reads the same counter, so it goes out before
                // the counter moves past the object.
                g_symbol_table[BSS_INDEX].section_offset = (int)*offset;
                write_asa_record(SHC_AS_BSS_LABEL, (int)sym_no);
                write_bytes_or_fail(&record_tags[1], 1, g_sud_file);
                WRITE_LE16(sym_no);
                WRITE_LE32(stack_adjustment);
                old_offset = *offset;
                // From R01 on the source keeps the end in a local. VC4 builds
                // R03's original only with it and R10's only without: 5 of 1249
                // and 5 of 1169 bytes differ otherwise.
#if SHC_RELEASE >= 5101
                end_offset = old_offset + object_bytes;
                *offset = end_offset;
                if (old_offset > end_offset) {
#else
                *offset += object_bytes;
                if (old_offset > *offset) {
#endif
                    report_stage_message(SHCGEN_MSG_SECTION_OVERFLOW, 1, 0, 0,
                                         0);
                }
                write_bytes_or_fail(allocation.header, sizeof allocation.header,
                                    g_sud_file);
                WRITE_LE32(allocation.unit_count);
                // VC6 builds R04 to R13's original only with the flag set in
                // each arm: 1152 bytes, not 1169, with it set once. VC4 builds
                // R10 to R03's only with it set once.
#if SHC_VC6
                g_symbol_table[sym_no].flags |= SHCGEN_SYM_EMITTED;
#endif
            } else {
                write_asa_record(SHC_AS_BSS_LABEL, (int)sym_no);
#if SHC_VC6
                g_symbol_table[sym_no].flags |= SHCGEN_SYM_EMITTED;
#endif
            }
#if !SHC_VC6
            g_symbol_table[sym_no].flags |= SHCGEN_SYM_EMITTED;
#endif
        }
    }
}
#undef BSS_SYM_TYPE
#undef BSS_INDEX
#undef BSS_TAG
#undef BSS_WIDTH
#undef WRITE_LE16
#undef WRITE_LE32

// Write a SUD reserve record of one unit of width code straight to
// g_sud_file.
#define WRITE_PAD(code)                                                        \
    do {                                                                       \
        pad.header[1] = (code);                                                \
        pad.count = 1;                                                         \
        write_bytes_or_fail(pad.header, 2, g_sud_file);                        \
        write_bytes_or_fail(&pad.count, 4, g_sud_file);                        \
    } while (0)

void SHC_CDECL write_bss_alignment_padding(int unit_class, unsigned int *offset,
                                           unsigned int symno)
{
    struct {
        char header[2];
        unsigned int count;
    } pad;
    unsigned int old_offset;

    old_offset = *offset;
    pad.header[0] = SHC_OP_DS;
    // R10 indexes the table by symno whole, and later releases by its low
    // 16 bits.
#if SHC_RELEASE == 5010
    if ((g_symbol_table[symno].attr & SHCGEN_ATTR_ALIGN8) != 0) {
#else
#if SHC_RELEASE >= 5101
    if ((g_symbol_table[symno & 0xffff].extra_flags & SHCGEN_EXTRA_ALIGN32) !=
        0) {
        SHCGEN_PAD_LONGWORDS(offset, WRITE_PAD)
        switch (*offset & 7) {
        case 0:
            break;
            SHCGEN_PAD_EIGHT_CASES(offset, WRITE_PAD);
        default:
            report_stage_message(SHCGEN_MSG_CANNOT_PAD, 1, 0, 0, 0);
            break;
        }
    } else
#endif
        if ((g_symbol_table[symno & 0xffff].attr & SHCGEN_ATTR_ALIGN8) != 0) {
#endif
        switch (old_offset & 7) {
        case 0:
            break;
#if SHC_RELEASE == 5010
        case 4:
            WRITE_PAD(SHCGEN_SUD_LONG);
            *offset += 4;
            break;
#else
            SHCGEN_PAD_EIGHT_CASES(offset, WRITE_PAD);
#endif
        default:
            report_stage_message(SHCGEN_MSG_CANNOT_PAD, 1, 0, 0, 0);
            break;
        }
    } else if (unit_class == SHCGEN_SUD_WORD) {
        if ((old_offset & 1) != 0) {
            WRITE_PAD(SHCGEN_SUD_BYTE);
            *offset += 1;
        }
    } else {
        switch (old_offset & 3) {
        case 0:
            break;
        case 1:
            WRITE_PAD(SHCGEN_SUD_BYTE);
            WRITE_PAD(SHCGEN_SUD_WORD);
            *offset += 3;
            break;
        case 2:
            WRITE_PAD(SHCGEN_SUD_WORD);
            *offset += 2;
            break;
        case 3:
            WRITE_PAD(SHCGEN_SUD_BYTE);
            *offset += 1;
            break;
        default:
            report_stage_message(SHCGEN_MSG_CANNOT_PAD, 1, 0, 0, 0);
            break;
        }
    }
    if (old_offset > *offset) {
        report_stage_message(SHCGEN_MSG_SECTION_OVERFLOW, 1, 0, 0, 0);
    }
}

#undef WRITE_PAD
