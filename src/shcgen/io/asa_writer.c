// Writes ASA: the labels, the function and extern records and the counts that
// SHCPEP and SHCASM read. write_asa_record picks each kind's writer. A label
// goes out as its code or data does, and write_asa_global_records writes the
// rest after the last function.
#include "shcgen_asa_writer.h"
#include "shcgen_io.h"

void SHC_CDECL write_asa_record(short kind, short symx)
{
    switch (kind) {
    case SHC_AS_FUNCTION_LABEL:
    case SHC_AS_LABEL:
    case SHC_AS_CASE_LABEL:
    case SHC_AS_DEFAULT_LABEL:
    case SHC_AS_NAMED_LABEL:
        write_asa_code_label_record(kind, symx);
        break;
    case SHC_AS_END_CODE:
        write_asa_end_code_record(kind);
        break;
    case SHC_AS_CONST_LABEL:
    case SHC_AS_DATA_LABEL:
    case SHC_AS_BSS_LABEL:
    case SHCGEN_ASA_FINISH_GLOBALS:
        write_asa_global_records(kind, symx);
        break;
    case SHC_AS_TRAILER:
        write_asa_trailer_record(kind);
        break;
    case SHC_AS_LABEL_COUNT:
        write_asa_label_count_record(kind);
        break;
    default:
        report_stage_message(SHCGEN_MSG_BAD_ASA_KIND, 1, 0, 0, 0);
        break;
    }
}

void SHC_CDECL write_asa_code_label_record(short kind, short symx)
{
    unsigned char rec_kind;

    rec_kind = (unsigned char)kind;
    if (kind == SHC_AS_FUNCTION_LABEL &&
        g_symbol_table[symx].sclass == SHCGEN_SCLASS_GLOBAL) {
        rec_kind |= SHC_AS_EXTERN_LINKAGE;
    }
    write_bytes_or_fail(&rec_kind, 1, g_asa_file);
    write_bytes_or_fail(&symx, 2, g_asa_file);
    write_bytes_or_fail(&g_current_section->id, 2, g_asa_file);
    write_bytes_or_fail(&g_current_section->location, 4, g_asa_file);
    if (kind == SHC_AS_NAMED_LABEL) {
        write_asa_symbol_name(g_symbol_table[symx].name);
    }
}

// The end code, label count and trailer writers write their kind from a local,
// as the originals do. With the parameter written directly, VC4.1's end code
// writer has 22 bytes, not 34. Its label count writer has 63, not 72. VC6's
// label count writer has 64 bytes, not 67. Every byte of VC6's end code writer
// differs.
void SHC_CDECL write_asa_end_code_record(char kind)
{
    char rec_kind;

    rec_kind = kind;
    write_bytes_or_fail(&rec_kind, 1, g_asa_file);
}

void SHC_CDECL write_asa_label_count_record(char kind)
{
    char rec_kind;
    short last_label;

    rec_kind = kind;
    write_bytes_or_fail(&rec_kind, 1, g_asa_file);
    // label_count covers the reserved numbers and every symbol, as well as
    // the code labels.
    last_label = (short)g_request->label_count;
    write_bytes_or_fail(&last_label, 2, g_asa_file);
}

void SHC_CDECL write_asa_global_records(short kind, short symx)
{
    int sym_index;
    signed char storage_class;

    if (kind == SHC_AS_CONST_LABEL || kind == SHC_AS_DATA_LABEL ||
        kind == SHC_AS_BSS_LABEL) {
        write_asa_data_label_record(kind, symx);
        return;
    }
#define SYMBOL_BASE_TYPE                                                       \
    (g_symbol_table[SHCGEN_ABS_INDEX(sym_index)].type & SHCGEN_TY_BASE_MASK)
    g_asa_external_count = 0;
    g_asa_defined_count = 0;
    for (sym_index = SHCGEN_SYMBOL_BIAS + 1;
         sym_index <= g_request->symbol_count + SHCGEN_SYMBOL_BIAS;
         sym_index++) {
        storage_class = g_symbol_table[sym_index].sclass;
        switch (storage_class) {
        case SHCGEN_SCLASS_GLOBAL:
            // Every global counts, even a function whose body is skipped.
            g_asa_defined_count++;
            // fall through
        case SHCGEN_SCLASS_FILE_STATIC:
            if (SYMBOL_BASE_TYPE == SHCGEN_TY_FUNCTION &&
                (g_symbol_table[sym_index].attr & SHCGEN_ATTR_SKIP_BODY) == 0) {
                write_asa_function_or_extern_record(SHC_AS_FUNCTION,
                                                    (short)sym_index);
            }
            break;
        case SHCGEN_SCLASS_EXTERN:
            // Every extern but a builtin function gets a record, used or not.
            // An unreferenced extern's record says so.
            if (SYMBOL_BASE_TYPE != SHCGEN_TY_FUNCTION ||
                (g_symbol_table[sym_index].flags & SHCGEN_SYM_BUILTIN) == 0) {
                g_asa_external_count++;
                if (SYMBOL_BASE_TYPE == SHCGEN_TY_FUNCTION) {
                    write_asa_function_or_extern_record(SHC_AS_EXTERN_FUNCTION,
                                                        (short)sym_index);
                } else {
                    write_asa_function_or_extern_record(SHC_AS_EXTERN_OBJECT,
                                                        (short)sym_index);
                }
            }
            break;
        default:
            break;
        }
    }
#undef SYMBOL_BASE_TYPE
    write_asa_record(SHC_AS_TRAILER, 0);
}

#define SYMBOL g_symbol_table[symx]
#define SYMBOL_HAS_SIZE                                                        \
    ((SYMBOL.type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||                \
     (SYMBOL.type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY)

// From R03 on, the type byte of a string literal, and of a block-static array
// whose first initializer is a string. Its kind is still SHCGEN_TY_ARRAY, so
// SHCPEP reads the size after it. That size is the array's, which can exceed
// the string's.
#define ASA_STRING_TYPE 0x98

void SHC_CDECL write_asa_data_label_record(short kind, short symx)
{
    unsigned char rec_kind;
    unsigned int section_offset;
#if SHC_RELEASE >= 5103
    unsigned char asa_type;
#endif

    SHCGEN_HOST_INIT(section_offset, 0);
    // Both GBR bases take data_loc, each in an arm of its own, as in the
    // originals. With one mask test of both bits, VC4.1's function has 304
    // bytes, not 312, in R26. In VC6's, 402 of its 430 bytes differ.
    if ((SYMBOL.attr & SHCGEN_ATTR_GBR_BASE) != 0) {
        section_offset = g_current_section->data_loc;
    } else if ((SYMBOL.attr & SHCGEN_ATTR_GBR_BASE1) != 0) {
        section_offset = g_current_section->data_loc;
    } else {
        switch (kind) {
        case SHC_AS_CONST_LABEL:
            section_offset = g_current_section->const_loc;
            break;
        case SHC_AS_DATA_LABEL:
            section_offset = g_current_section->data_loc;
            break;
        case SHC_AS_BSS_LABEL:
            section_offset = g_current_section->bss_loc;
            break;
        default:
            break;
        }
    }
    rec_kind = (unsigned char)kind;
    if (SYMBOL.sclass == SHCGEN_SCLASS_GLOBAL) {
        rec_kind |= SHC_AS_EXTERN_LINKAGE;
    }
    write_bytes_or_fail(&rec_kind, 1, g_asa_file);
    write_bytes_or_fail(&symx, 2, g_asa_file);
#if SHC_RELEASE >= 5103
    if ((SYMBOL.type & SHCGEN_TY_ARRAY) &&
        (SYMBOL.extra_flags & SHCGEN_EXTRA_STRING_INIT) &&
        (SYMBOL.sclass == SHCGEN_SCLASS_STRING ||
         SYMBOL.sclass == SHCGEN_SCLASS_BLOCK_STATIC)) {
        asa_type = ASA_STRING_TYPE;
        write_bytes_or_fail(&asa_type, 1, g_asa_file);
    } else {
        write_bytes_or_fail(&SYMBOL.type, 1, g_asa_file);
    }
    if (SYMBOL_HAS_SIZE) {
        write_bytes_or_fail(&SYMBOL.info.size, 4, g_asa_file);
    }
#endif
    write_bytes_or_fail(&g_current_section->id, 2, g_asa_file);
    write_bytes_or_fail(&section_offset, 4, g_asa_file);
    write_asa_symbol_name(SYMBOL.name);
    // The originals pass attr sign-extended, here and in
    // write_asa_function_or_extern_record. Unsigned, VC4.1's function has 313
    // bytes, not 312. VC6's function has 432, not 430.
    write_asa_attribute_byte((signed char)SYMBOL.attr);
#if SHC_RELEASE >= 5101
    write_asa_symbol_flags(symx);
#endif
    write_bytes_or_fail(&SYMBOL.reg, 1, g_asa_file);
}

#if SHC_RELEASE >= 5101
void SHC_CDECL write_asa_symbol_flags(int sym_index)
{
    signed char flags;
    short symx;

    symx = (short)sym_index;
    flags = 0;
#if SHC_RELEASE >= 5103
    if (SYMBOL.extra_flags & SHCGEN_EXTRA_ASA_REFERENCE) {
        flags = ASA_REFERENCE;
    }
#endif
    if (SYMBOL.attr & SHCGEN_ATTR_ALIGN8) {
        flags |= ASA_ALIGN8;
    }
    if (SYMBOL.extra_flags & SHCGEN_EXTRA_ALIGN32) {
        flags |= ASA_ALIGN32;
    }
#if SHC_RELEASE >= 5103
    if (SYMBOL.extra_flags & SHCGEN_EXTRA_STRING_INIT) {
        flags |= ASA_STRING_INIT;
    }
#endif
    write_bytes_or_fail(&flags, 1, g_asa_file);
}
#endif

// Bits of a FUNCTION record's flags byte. Before R03 it has only the first.
// ASA_UNSET takes extra_flags's bit 0x01, which nothing sets.
#define ASA_NO_PR_SAVE 0x01
#define ASA_FUNCTION_REFERENCE SHCGEN_EXTRA_ASA_REFERENCE
#define ASA_UNSET(extra_flags) (((extra_flags) & 0x01) << 2)
#define ASA_DROPPED_EXIT 0x10

// The bit of an interrupt function's sp= and tn= bytes that says a value
// follows. The sp= byte is an SHC_AS_SP_ value, or 0, and this its low bit,
// which says that the value is a symbol number.
#define ASA_HAS_VALUE 0x80
#define ASA_SP_IS_SYMBOL 0x01

// value's bits in mask, shifted down to their place in an ASA byte. VC6 builds
// R04 to R13's original, which loads value sign-extended, only with the casts:
// 4 of write_asa_function_or_extern_record's 1911 bytes differ otherwise. VC4.1
// builds R10 to R03's only without them.
#if SHC_VC6
#define ASA_FLAG_BITS(value, mask, shift)                                      \
    ((unsigned char)(((unsigned int)(signed char)(value) & (mask)) >> (shift)))
#else
#define ASA_FLAG_BITS(value, mask, shift)                                      \
    ((unsigned char)(((value) & (mask)) >> (shift)))
#endif

#define FUNCTION_AUX g_aux_records[SYMBOL.func_index]

void SHC_CDECL write_asa_function_or_extern_record(short kind, short symx)
{
    unsigned char rec_kind;
    short section_id;
    unsigned int section_offset;
    shcgen_remap_range *range;
    unsigned char ranges_left;
    unsigned char out_byte;
    unsigned char trap_number;
    int stack_pointer;
#if SHC_RELEASE >= 5103
    shcgen_call_record *call;
#if SHC_VC4
    shcgen_sym_entry *sym;
#endif
    int i;
#endif

    rec_kind = (unsigned char)kind;
    section_offset = 0;
    section_id = 0;
    if (SYMBOL.sclass == SHCGEN_SCLASS_GLOBAL ||
        SYMBOL.sclass == SHCGEN_SCLASS_EXTERN) {
        rec_kind |= SHC_AS_EXTERN_LINKAGE;
        if (SYMBOL.sclass == SHCGEN_SCLASS_EXTERN &&
            (SYMBOL.flags & SHCGEN_SYM_REFERENCED) == 0) {
            rec_kind |= SHC_AS_UNREFERENCED;
        }
    }
    write_bytes_or_fail(&rec_kind, 1, g_asa_file);
    write_bytes_or_fail(&symx, 2, g_asa_file);
#if SHC_RELEASE >= 5103
    write_bytes_or_fail(&SYMBOL.type, 1, g_asa_file);
    if (SYMBOL_HAS_SIZE) {
        write_bytes_or_fail(&SYMBOL.info.size, 4, g_asa_file);
    }
#endif
    if (kind == SHC_AS_EXTERN_OBJECT || kind == SHC_AS_EXTERN_FUNCTION) {
        // An extern's record has the section number and offset a data label's
        // has, both 0. The linker supplies its address.
        write_bytes_or_fail(&section_id, 2, g_asa_file);
        write_bytes_or_fail(&section_offset, 4, g_asa_file);
        // VC4.1 builds R03's original only with the entry's address in sym.
        // With SYMBOL.name, the function has 1956 bytes, not 1955.
#if SHC_VC4 && SHC_RELEASE >= 5103
        sym = &SYMBOL;
        write_asa_symbol_name(sym->name);
#else
        write_asa_symbol_name(SYMBOL.name);
#endif
    } else {
        write_bytes_or_fail(&FUNCTION_AUX.frame_size, 4, g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.max_frame, 4, g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.exit_sp_adjust, 4, g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.fpr_mask, 2, g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.gpr_mask, 2, g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.mac_mask, 1, g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.sys_mask, 1, g_asa_file);
        // ASA counts the ranges in one byte, and only that many follow, so a
        // remap_count of 256 writes none.
        ranges_left = (unsigned char)FUNCTION_AUX.remap_count;
        write_bytes_or_fail(&ranges_left, 1, g_asa_file);
        range = FUNCTION_AUX.remap_list;
        while (ranges_left > 0) {
            write_bytes_or_fail(&range->var_reg, 1, g_asa_file);
            write_bytes_or_fail(&range->scratch_reg, 1, g_asa_file);
            write_bytes_or_fail(&range->start, 4, g_asa_file);
            write_bytes_or_fail(&range->end, 4, g_asa_file);
            ranges_left--;
            range = range->next;
        }
        out_byte =
            (unsigned char)((FUNCTION_AUX.flags & SHC_AUX_NO_PR_SAVE) != 0
                                ? ASA_NO_PR_SAVE
                                : 0);
#if SHC_RELEASE >= 5103
        out_byte |=
            (unsigned char)(SYMBOL.extra_flags & ASA_FUNCTION_REFERENCE);
        out_byte |= (unsigned char)ASA_UNSET(SYMBOL.extra_flags);
        // VC6 and VC4.1 each build the original only with their own spelling
        // here. With the other, 1 of VC6's 1911 bytes differs and VC4.1's R03
        // is 1957 bytes, not 1955.
#if SHC_VC6
        out_byte |=
            ASA_FLAG_BITS(FUNCTION_AUX.flags, SHCGEN_AUX_DROPPED_EXIT, 3);
#else
        out_byte |= (unsigned char)(((FUNCTION_AUX.flags &
                                      SHCGEN_AUX_DROPPED_EXIT) != 0)
                                        ? ASA_DROPPED_EXIT
                                        : 0);
#endif
#endif
        write_bytes_or_fail(&out_byte, 1, g_asa_file);
        out_byte = ASA_FLAG_BITS(SYMBOL.sym_flags, SHCGEN_SYMFLAG_INTERRUPT, 4);
        write_bytes_or_fail(&out_byte, 1, g_asa_file);
        if (out_byte != 0) {
            // The originals load flags sign-extended here too. Reading flags
            // unsigned changes 1 byte in VC4.1's builds of R10 to R03. VC6
            // builds R04 and later either way.
            out_byte = (unsigned char)((unsigned char)(*(signed char *)&SYMBOL
                                                            .interrupt->flags &
                                                       SHCGEN_INTR_SP)
                                       << 6);
            if ((out_byte & ASA_HAS_VALUE) != 0) {
                out_byte |= ASA_FLAG_BITS(SYMBOL.interrupt->flags,
                                          SHCGEN_INTR_SP_ADDRESS, 2);
                out_byte |= ASA_FLAG_BITS(SYMBOL.interrupt->flags,
                                          SHCGEN_INTR_SP_SYMBOL, 2);
            }
            write_bytes_or_fail(&out_byte, 1, g_asa_file);
            if ((out_byte & ASA_HAS_VALUE) != 0) {
                // A symbol number takes four bytes too, sign-extended from
                // its short.
                if ((out_byte & ASA_SP_IS_SYMBOL) != 0) {
                    stack_pointer = (int)SYMBOL.interrupt->sp.symno;
                } else {
                    stack_pointer = SYMBOL.interrupt->sp.val;
                }
                write_bytes_or_fail(&stack_pointer, 4, g_asa_file);
            }
            // VC4.1 builds R10 to R03's original only with ?: here. With flags
            // shifted, as above, the function is a byte shorter.
            out_byte =
                (unsigned char)((SYMBOL.interrupt->flags & SHCGEN_INTR_TN)
                                    ? ASA_HAS_VALUE
                                    : 0);
            write_bytes_or_fail(&out_byte, 1, g_asa_file);
            if ((out_byte & ASA_HAS_VALUE) != 0) {
                trap_number = (unsigned char)SYMBOL.interrupt->tn;
                write_bytes_or_fail(&trap_number, 1, g_asa_file);
            }
        } else {
            // Any other function writes both bytes 0.
            out_byte = 0;
            write_bytes_or_fail(&out_byte, 1, g_asa_file);
            write_bytes_or_fail(&out_byte, 1, g_asa_file);
        }
        write_asa_symbol_name(SYMBOL.name);
        write_bytes_or_fail(&FUNCTION_AUX.end_serial, 4, g_asa_file);
    }
    // attr goes sign-extended here too. With attr unsigned, VC4.1's function
    // has 1564 bytes, not 1563. VC6's function has 1913, not 1911.
    write_asa_attribute_byte((signed char)SYMBOL.attr);
    if (kind == SHC_AS_FUNCTION) {
#if SHC_RELEASE >= 5103
        call = FUNCTION_AUX.calls;
#endif
        write_bytes_or_fail(FUNCTION_AUX.used_routines, SHC_AS_ROUTINE_BYTES,
                            g_asa_file);
        write_bytes_or_fail(&FUNCTION_AUX.r0_var_reg, 1, g_asa_file);
#if SHC_RELEASE >= 5103
        write_bytes_or_fail(&FUNCTION_AUX.call_count, 2, g_asa_file);
        for (i = 0; i < FUNCTION_AUX.call_count; i++) {
            write_bytes_or_fail(&call->flags, 4, g_asa_file);
            write_bytes_or_fail(&call->reg_mask, 4, g_asa_file);
            write_bytes_or_fail(&call->label, 2, g_asa_file);
            call = call->next;
        }
#endif
    } else {
#if SHC_RELEASE >= 5101
        write_asa_symbol_flags(symx);
#endif
        write_bytes_or_fail(&SYMBOL.reg, 1, g_asa_file);
    }
}

void SHC_CDECL write_asa_trailer_record(signed char kind)
{
    signed char rec_kind;
    unsigned int i;
    unsigned int bit;
    int bit_index;

    rec_kind = kind;
    write_bytes_or_fail(&rec_kind, 1, g_asa_file);
    // The originals read each byte sign-extended. Unsigned, VC4.1's function
    // has 144 bytes, not 143. VC6's function has 145, not 144.
    for (i = 0; i < sizeof g_used_routine_bits; i++) {
        bit = 1;
        for (bit_index = 0; bit_index < 8; bit_index++) {
            if ((bit & (unsigned int)((
                           const signed char *)g_used_routine_bits)[i]) != 0) {
                g_asa_external_count++;
            }
            bit <<= 1;
        }
    }
    write_bytes_or_fail(&g_asa_defined_count, 2, g_asa_file);
    write_bytes_or_fail(&g_asa_external_count, 2, g_asa_file);
    write_bytes_or_fail(g_used_routine_bits, sizeof g_used_routine_bits,
                        g_asa_file);
}

void SHC_CDECL write_asa_symbol_name(const char *name)
{
    unsigned char length;

    if (name != 0) {
        length = (unsigned char)string_length(name);
        write_bytes_or_fail(&length, 1, g_asa_file);
        write_bytes_or_fail(name, (unsigned int)length, g_asa_file);
    } else {
        length = 0;
        write_bytes_or_fail(&length, 1, g_asa_file);
    }
}

int SHC_CDECL string_length(const char *name)
{
    int bytes;

    bytes = 0;
    while (name[bytes] != '\0') {
        bytes++;
    }
    return bytes;
}

void SHC_CDECL write_asa_attribute_byte(unsigned char attr)
{
    unsigned char out_attr;

    out_attr = 0;
    if ((attr & SHCGEN_ATTR_GBR_BASE) != 0) {
        out_attr |= SHCGEN_ATTR_GBR_BASE;
    }
    if ((attr & SHCGEN_ATTR_GBR_BASE1) != 0) {
        out_attr |= SHCGEN_ATTR_GBR_BASE1;
    }
    if ((attr & SHCGEN_ATTR_ABS16) != 0) {
        out_attr |= SHCGEN_ATTR_ABS16;
    }
    if ((attr & SHCGEN_ATTR_NOREGSAVE) != 0) {
        out_attr |= SHCGEN_ATTR_NOREGSAVE;
    }
    if ((attr & SHCGEN_ATTR_NOREGALLOC) != 0) {
        out_attr |= SHCGEN_ATTR_NOREGALLOC;
    }
    if ((attr & SHCGEN_ATTR_REGSAVE) != 0) {
        out_attr |= SHCGEN_ATTR_REGSAVE;
    }
    write_bytes_or_fail(&out_attr, 1, g_asa_file);
}
