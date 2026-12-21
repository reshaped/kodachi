// Write the .iop file's symbols and calls.
#include "shcasm_crt.h"
#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_state.h"

// A symbol's first flags byte.
// Nothing outside the file can name it.
#define IOP_SYMBOL_NOT_EXPORTED 0x01
#define IOP_SYMBOL_INTERRUPT 0x02
// An initializer refers to it.
#define IOP_SYMBOL_REFERENCED 0x04
// Its function saves registers on entry.
#define IOP_SYMBOL_SAVES_REGISTERS 0x08
// #pragma regsave, noregsave and noregalloc.
#define IOP_SYMBOL_REGSAVE 0x10
#define IOP_SYMBOL_NOREGSAVE 0x20
#define IOP_SYMBOL_NOREGALLOC 0x80

// Its second, whose low bits are its alignment.
#define IOP_SYMBOL_FUNCTION 0x80
#define IOP_SYMBOL_ABS16 0x40
#define IOP_SYMBOL_ALIGN8 0x20
#define IOP_SYMBOL_ALIGN32 0x08

// The symbol's extra_flags and extra_kind that those bytes come from, beside
// its attr_flags. SHCGEN sets no extra_flags of 8, 32 or 64, which the switch
// below takes too.
#define SYM_EXTRA_ALIGN8 4
#define SYM_EXTRA_ALIGN32 16
#define SYM_KIND_REFERENCED 0x02

// The aux record's flags that no other source reads. Nothing upstream sets
// 0x200 or 0x400.
#define AUX_DROPPED_EXIT 0x0080
#define AUX_EXPANDED_TAIL_CALL 0x0100

// A type_code, as SHCGEN numbers the types: a kind in its top three bits, which
// a base type narrows. shcasm_types.h has the other kinds.
#define TYPE_INTEGER 0x00
#define TYPE_BASE_MASK 0xf8
#define TYPE_CHAR 0x00
#define TYPE_SHORT 0x08
#define TYPE_FLOATING 0x20
#define TYPE_FLOAT 0x28
#define TYPE_DOUBLE 0x30
#define TYPE_LONG_DOUBLE 0x38
#define TYPE_POINTER 0x40
#define TYPE_FUNCTION 0x48
// A string literal, all of whose bits are set in the type_code.
#define TYPE_STRING 0x98

// A symbol's type in the file: three flags, and one bit for its class.
#define IOP_TYPE_IN_REGISTER 0x8000
#define IOP_TYPE_EXTERNAL 0x4000
#define IOP_TYPE_HAS_SWITCH 0x2000
#define IOP_TYPE_CHAR 0x0001
#define IOP_TYPE_SHORT 0x0002
#define IOP_TYPE_INTEGER 0x0004
#define IOP_TYPE_FLOAT 0x0008
#define IOP_TYPE_DOUBLE 0x0010
#define IOP_TYPE_POINTER 0x0020
#define IOP_TYPE_ARRAY 0x0040
#define IOP_TYPE_STRUCT 0x0080
#define IOP_TYPE_FUNCTION 0x0400
#define IOP_TYPE_STRING 0x0800

// The bank of a symbol's register, above the low four bits that number it.
#define IOP_BANK_R 0x10
#define IOP_BANK_FR 0x20
#define IOP_BANK_DR 0x40
#define IOP_BANK_OTHER 0x80

// A function's flags byte.
#define IOP_FUNCTION_NO_PR_SAVE 0x08
#define IOP_FUNCTION_TAIL_CALL 0x04
#define IOP_FUNCTION_DROPPED_EXIT 0x02

// A call's flags byte. NO_CALLEE stands alone.
#define IOP_CALL_NO_CALLEE 0x80
#define IOP_CALL_EXTERNAL 0x20
#define IOP_CALL_NOT_EXPORTED 0x10
#define IOP_CALL_RUNTIME 0x08

// Write name, as shcasm_iop.h describes one, with the locals len and i.
#define PUT_NAME(name)                                                         \
    len = (char)strlen(name);                                                  \
    SHCASM_IOP_BYTE(len + 1);                                                  \
    SHCASM_IOP_BYTE('_');                                                      \
    for (i = 0; i < (unsigned char)len; i++) {                                 \
        SHCASM_IOP_BYTE((name)[i]);                                            \
    }

// Whether the first flags byte takes bits from the symbol's aux record. R03
// takes them for an external function too. That one's aux_index is 0, so it
// gets the first function's.
#if SHC_RELEASE >= 5104
#define HAS_AUX_FLAGS (g_iop_symbol_kind == SHC_AS_FUNCTION)
#else
#define HAS_AUX_FLAGS                                                          \
    (g_iop_symbol_kind == SHC_AS_FUNCTION ||                                   \
     g_iop_symbol_kind == SHC_AS_EXTERN_FUNCTION)
#endif

// VC6 builds the originals of R04 to R13 only with this function first.
short SHC_CDECL emit_iop_symbol_record(void)
{
    int value;
    // The section's number, then the type's class.
    short section_or_class;
    char *name;
    char len;
    int i;
    short index;
    unsigned short type;
    unsigned int mask;
    shcasm_aux_rec *aux;
    iop_register_uses *pushes;
    iop_register_use *push;
    unsigned char flags;
    iop_register_uses *pops;
    iop_register_use *pop;
    int offset;
    iop_literal_use *after;
    iop_literal_use *next;
    iop_literal_use **link;
    iop_literal_use *literal;
    iop_literal_uses *literals;
    iop_location *site;
    int count;

#if !defined(_MSC_VER)
    // Every read of these two follows a store, which a compiler can't see.
    index = 0;
    aux = 0;
#endif
    SHCASM_IOP_BYTE(SHCASM_IOP_TAG_SYMBOL);
    if (g_iop_symbol_kind == SHC_AS_EXTERN_OBJECT ||
        g_iop_symbol_kind == SHC_AS_EXTERN_FUNCTION) {
        section_or_class = -1;
#if SHC_RELEASE >= 5104
    } else if (g_iop_symbol_kind == SHC_AS_FUNCTION) {
        // R03 takes the function's own section_num, which nothing sets, and
        // writes 0.
        section_or_class =
            find_symbol_by_id(g_iop_symbol->sym_id.id)->section_num;
#endif
    } else {
        section_or_class = g_iop_symbol->section_num;
    }
    write_iop_short(section_or_class);
    if (g_iop_symbol_kind == SHC_AS_EXTERN_OBJECT ||
        g_iop_symbol_kind == SHC_AS_EXTERN_FUNCTION ||
        g_iop_symbol->sym_id.id == -1) {
        value = 0;
    } else {
        value = find_symbol_by_id(g_iop_symbol->sym_id.id)->addr.value;
    }
    write_iop_long(value);
    name = g_iop_symbol->name;
    if (name) {
        PUT_NAME(name);
    } else {
        SHCASM_IOP_BYTE(0);
    }

    flags = 0;
    if (HAS_AUX_FLAGS) {
        index = g_iop_symbol->aux_index;
        if (g_aux_record_table[index].save_mask_gp != 0 ||
            g_aux_record_table[index].save_mask_fp != 0 ||
            g_aux_record_table[index].sys_mask != 0) {
            flags |= IOP_SYMBOL_SAVES_REGISTERS;
        }
    }
    if (g_iop_symbol->attr_flags & SHCASM_SYM_ATTR_REGSAVE) {
        flags |= IOP_SYMBOL_REGSAVE;
    }
    if (g_iop_symbol->attr_flags & SHCASM_SYM_ATTR_NOREGSAVE) {
        flags |= IOP_SYMBOL_NOREGSAVE;
    }
    if (g_iop_symbol->attr_flags & SHCASM_SYM_ATTR_NOREGALLOC) {
        flags |= IOP_SYMBOL_NOREGALLOC;
    }
    if (HAS_AUX_FLAGS) {
        index = g_iop_symbol->aux_index;
        if (g_aux_record_table[index].flags & 0x200) {
            flags |= 0x40;
        }
    }
    if ((g_iop_symbol->scope_flags & SHC_AS_EXTERN_LINKAGE) == 0) {
        flags |= IOP_SYMBOL_NOT_EXPORTED;
    }
    if (g_iop_symbol_kind == SHC_AS_FUNCTION) {
        index = g_iop_symbol->aux_index;
        if (g_aux_record_table[index].flags & SHC_AUX_INTERRUPT) {
            flags |= IOP_SYMBOL_INTERRUPT;
        }
    }
    if (g_iop_symbol->extra_kind & SYM_KIND_REFERENCED) {
        flags |= IOP_SYMBOL_REFERENCED;
    }
    if (g_iop_symbol_kind == SHC_AS_FUNCTION) {
        index = g_iop_symbol->aux_index;
        if (g_aux_record_table[index].flags & 0x400) {
            flags |= IOP_SYMBOL_REFERENCED;
        }
    }
    SHCASM_IOP_BYTE(flags);
    flags = 0;
    if (g_iop_symbol->kind == SHC_AS_EXTERN_FUNCTION ||
        g_iop_symbol->kind == SHC_AS_FUNCTION) {
        flags |= IOP_SYMBOL_FUNCTION;
    }
    if (g_iop_symbol->attr_flags & SHCASM_SYM_ATTR_ABS16) {
        flags |= IOP_SYMBOL_ABS16;
    }
    switch ((char)g_iop_symbol->extra_flags) {
    case SYM_EXTRA_ALIGN8:
        flags |= IOP_SYMBOL_ALIGN8;
        break;
    case 8:
        flags |= 0x10;
        break;
    case SYM_EXTRA_ALIGN32:
        flags |= IOP_SYMBOL_ALIGN32;
        break;
    case 32:
        flags |= 4;
        break;
    case 64:
        flags |= 2;
        break;
    }
    SHCASM_IOP_BYTE(flags);

    type = 0;
    if ((g_iop_symbol->kind == SHC_AS_CONST_LABEL ||
         g_iop_symbol->kind == SHC_AS_DATA_LABEL ||
         g_iop_symbol->kind == SHC_AS_BSS_LABEL ||
         g_iop_symbol->kind == SHC_AS_EXTERN_OBJECT) &&
        g_iop_symbol->reg_no != SHCASM_SYM_IN_MEMORY) {
        type |= IOP_TYPE_IN_REGISTER;
    }
    if (g_iop_symbol->kind == SHC_AS_EXTERN_FUNCTION ||
        g_iop_symbol->kind == SHC_AS_EXTERN_OBJECT) {
        type |= IOP_TYPE_EXTERNAL;
    }
    if (g_iop_symbol_kind == SHC_AS_FUNCTION) {
        index = g_iop_symbol->aux_index;
        if (g_aux_record_table[index].flags & SHC_AUX_HAS_SWITCH) {
            type |= IOP_TYPE_HAS_SWITCH;
        }
    }
    // A type_code that no test matches leaves the section's number in the
    // type.
    if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_CHAR) {
        section_or_class = IOP_TYPE_CHAR;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_SHORT) {
        section_or_class = IOP_TYPE_SHORT;
    } else if ((g_iop_symbol->type_code & SHCASM_TYPE_KIND_MASK) ==
               TYPE_INTEGER) {
        section_or_class = IOP_TYPE_INTEGER;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_FLOATING) {
        section_or_class = IOP_TYPE_FLOAT;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_FLOAT) {
        section_or_class = IOP_TYPE_FLOAT;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_DOUBLE) {
        section_or_class = IOP_TYPE_DOUBLE;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_LONG_DOUBLE) {
        section_or_class = IOP_TYPE_DOUBLE;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_POINTER) {
        section_or_class = IOP_TYPE_POINTER;
    } else if ((g_iop_symbol->type_code & TYPE_STRING) == TYPE_STRING) {
        section_or_class = IOP_TYPE_STRING;
    } else if ((g_iop_symbol->type_code & SHCASM_TYPE_KIND_MASK) ==
               SHCASM_TYPE_ARRAY) {
        section_or_class = IOP_TYPE_ARRAY;
    } else if ((g_iop_symbol->type_code & SHCASM_TYPE_KIND_MASK) ==
               SHCASM_TYPE_STRUCT) {
        section_or_class = IOP_TYPE_STRUCT;
    } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_FUNCTION) {
        section_or_class = IOP_TYPE_FUNCTION;
    }
    type |= section_or_class;
    write_iop_short(type);

    // The size in bytes. A type_code that no test matches leaves the address
    // there.
    if ((g_iop_symbol_kind == SHC_AS_CONST_LABEL ||
         g_iop_symbol_kind == SHC_AS_DATA_LABEL ||
         g_iop_symbol_kind == SHC_AS_BSS_LABEL) &&
        g_iop_symbol->reg_no == SHCASM_SYM_IN_MEMORY) {
        if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_CHAR) {
            value = 1;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_SHORT) {
            value = 2;
        } else if ((g_iop_symbol->type_code & SHCASM_TYPE_KIND_MASK) ==
                   TYPE_INTEGER) {
            value = 4;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) ==
                   TYPE_FLOATING) {
            value = 4;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_FLOAT) {
            value = 4;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_DOUBLE) {
            value = 8;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) ==
                   TYPE_LONG_DOUBLE) {
            value = 8;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) == TYPE_POINTER) {
            value = 4;
        } else if ((g_iop_symbol->type_code & TYPE_STRING) == TYPE_STRING) {
            value = g_iop_symbol->type_value;
        } else if ((g_iop_symbol->type_code & SHCASM_TYPE_KIND_MASK) ==
                   SHCASM_TYPE_ARRAY) {
            value = g_iop_symbol->type_value;
        } else if ((g_iop_symbol->type_code & SHCASM_TYPE_KIND_MASK) ==
                   SHCASM_TYPE_STRUCT) {
            value = g_iop_symbol->type_value;
        } else if ((g_iop_symbol->type_code & TYPE_BASE_MASK) ==
                   TYPE_FUNCTION) {
            value = g_iop_symbol->type_value;
        }
        write_iop_long(value);
    }
    if ((g_iop_symbol_kind == SHC_AS_CONST_LABEL ||
         g_iop_symbol_kind == SHC_AS_DATA_LABEL ||
         g_iop_symbol_kind == SHC_AS_BSS_LABEL ||
         g_iop_symbol_kind == SHC_AS_EXTERN_OBJECT) &&
        g_iop_symbol->reg_no != SHCASM_SYM_IN_MEMORY) {
        flags = 0;
        if (g_iop_symbol->reg_no >= SHC_REG_R0 &&
            g_iop_symbol->reg_no <= SHC_REG_SP) {
            flags = IOP_BANK_R;
        } else if (g_iop_symbol->reg_no >= SHC_REG_FR0 &&
                   g_iop_symbol->reg_no <= SHC_REG_FR15) {
            flags = IOP_BANK_FR;
        } else if (g_iop_symbol->reg_no >= SHC_REG_DR0 &&
                   g_iop_symbol->reg_no <= SHC_REG_DR14) {
            flags = IOP_BANK_DR;
        } else if (g_iop_symbol->reg_no > SHC_REG_DR14) {
            flags = IOP_BANK_OTHER;
        }
        flags |= g_iop_symbol->reg_no & 15;
        SHCASM_IOP_BYTE(flags);
    }
    if (g_iop_symbol_kind != SHC_AS_FUNCTION) {
        return 0;
    }

    // The registers the function saves: R0 to R15, then FR0 to FR15.
#if SHC_VC4
    // VC4.1 builds R03's original only with both masks read through volatile.
    // Without it, it swaps the registers of offset and link in the sort
    // below.
    mask = *(volatile unsigned short *)&g_aux_record_table[index].save_mask_fp;
    offset =
        *(volatile unsigned short *)&g_aux_record_table[index].save_mask_gp;
    mask = (mask << 16) | offset;
#else
    // VC6 builds the originals of R04 to R13 only with save_mask_gp's load in a
    // block of its own.
    do {
        mask = (unsigned short)g_aux_record_table[index].save_mask_gp;
    } while (0);
    mask |= (unsigned int)(unsigned short)g_aux_record_table[index].save_mask_fp
            << 16;
#endif
    write_iop_long(mask);

    // The special registers it saves.
    mask = 0;
    index = g_iop_symbol->aux_index;
    if (g_aux_record_table[index].mac_mask & SHC_SAVE_MACL) {
        mask |= SHCASM_IOP_MASK_MACL;
    }
    if (g_aux_record_table[index].mac_mask & SHC_SAVE_MACH) {
        mask |= SHCASM_IOP_MASK_MACH;
    }
    if ((g_aux_record_table[index].flags & SHC_AUX_NO_PR_SAVE) == 0) {
        mask |= SHCASM_IOP_MASK_PR;
    }
    if (g_aux_record_table[index].sys_mask & SHC_SAVE_FPUL) {
        mask |= SHCASM_IOP_MASK_FPUL;
    }
    if (g_aux_record_table[index].sys_mask & SHC_SAVE_FPSCR) {
        mask |= SHCASM_IOP_MASK_FPSCR;
    }
    write_iop_long(mask);
    // The registers it uses.
    if (g_iop_symbol_id != -1) {
        aux =
            &g_aux_record_table[find_symbol_by_id(g_iop_symbol_id)->aux_index];
        write_iop_long(aux->iop.gp_mask);
        write_iop_long(aux->iop.fp_mask);
    } else {
        write_iop_long(0);
        write_iop_long(0);
    }

    // The sites of the saves, PR's last, then those of the restores, PR's
    // first. Each count is one byte, and the original tests it as a signed
    // char. So no site follows a count whose low byte is 0 or above 127.
    g_iop_byte = 0;
    if (g_iop_symbol_id != -1) {
        aux =
            &g_aux_record_table[find_symbol_by_id(g_iop_symbol_id)->aux_index];
        if (aux->iop.pushes) {
            for (push = aux->iop.pushes->head; push; push = push->next) {
                g_iop_byte++;
            }
        }
    }
    append_iop_bytes(g_iop_out, &g_iop_byte, 1);
    if (g_iop_byte > 0) {
        pushes = aux->iop.pushes;
        if (pushes) {
            for (push = pushes->head; push; push = push->next) {
                if (!push->is_pr) {
                    write_iop_long(push->offset);
                }
            }
            for (push = pushes->head; push; push = push->next) {
                if (push->is_pr) {
                    write_iop_long(push->offset);
                }
            }
        }
    }
    g_iop_byte = 0;
    if (g_iop_symbol_id != -1) {
        aux =
            &g_aux_record_table[find_symbol_by_id(g_iop_symbol_id)->aux_index];
        if (aux->iop.pops) {
            for (push = aux->iop.pops->head; push; push = push->next) {
                g_iop_byte++;
            }
        }
    }
    append_iop_bytes(g_iop_out, &g_iop_byte, 1);
    if (g_iop_byte > 0) {
        pops = aux->iop.pops;
        for (pop = pops->head; pop; pop = pop->next) {
            if (pop->is_pr) {
                write_iop_long(pop->offset);
            }
        }
        for (pop = pops->head; pop; pop = pop->next) {
            if (!pop->is_pr) {
                write_iop_long(pop->offset);
            }
        }
    }

    flags = 0;
    index = g_iop_symbol->aux_index;
    if (g_aux_record_table[index].flags & SHC_AUX_NO_PR_SAVE) {
        flags |= IOP_FUNCTION_NO_PR_SAVE;
    }
    if (g_aux_record_table[index].flags & AUX_EXPANDED_TAIL_CALL) {
        flags |= IOP_FUNCTION_TAIL_CALL;
    }
    if (g_aux_record_table[index].flags & AUX_DROPPED_EXIT) {
        flags |= IOP_FUNCTION_DROPPED_EXIT;
    }
    SHCASM_IOP_BYTE(flags);

    // The frame slots' displacements, sorted by offset and written as offsets
    // from the function. The sort relinks the nodes and leaves literals->head
    // and tail as they were, which nothing reads again.
    count = 0;
    if (g_iop_symbol_id != -1) {
        aux =
            &g_aux_record_table[find_symbol_by_id(g_iop_symbol_id)->aux_index];
        if (aux->iop.literals) {
            for (literal = aux->iop.literals->head; literal;
                 literal = literal->next) {
                count++;
            }
        }
    }
    write_iop_long(count);
    if (count > 0 && aux->iop.literals) {
        iop_literal_use *sorted;

        literals = aux->iop.literals;
        sorted = 0;
        for (literal = literals->head; literal; literal = next) {
            next = literal->next;
            offset = literal->offset;
            link = &sorted;
            after = *link;
            while (after && offset >= after->offset) {
                link = &after->next;
                after = *link;
            }
            *link = literal;
            literal->next = after;
        }
        for (literal = sorted; literal; literal = literal->next) {
#if SHC_VC6
            // VC6 builds the originals of R04 to R13 only through offset and
            // flags, and VC4.1 builds R03's only without them.
            offset = literal->offset -
                     find_symbol_by_id(g_iop_symbol->sym_id.id)->addr.value;
            write_iop_long(offset);
            flags = literal->flag;
            SHCASM_IOP_BYTE(flags);
#else
            write_iop_long(
                literal->offset -
                find_symbol_by_id(g_iop_symbol->sym_id.id)->addr.value);
            SHCASM_IOP_BYTE(literal->flag);
#endif
        }
    }

    count = 0;
    if (g_iop_symbol_id != -1) {
        aux =
            &g_aux_record_table[find_symbol_by_id(g_iop_symbol_id)->aux_index];
        if (aux->iop.bank_moves) {
            for (site = aux->iop.bank_moves->head; site; site = site->next) {
                count++;
            }
        }
    }
    write_iop_long(count);
    if (count > 0 && aux->iop.bank_moves) {
        for (site = aux->iop.bank_moves->head; site; site = site->next) {
            write_iop_long(site->offset);
        }
    }

    // The request's fpu_precision, and for an SH-4 that has neither, the sites
    // whose precision FPSCR decides.
    if (g_request->fpu_precision == SHCASM_PRECISION_SINGLE) {
        flags = SHCASM_PRECISION_SINGLE;
    } else if (g_request->fpu_precision == SHCASM_PRECISION_DOUBLE) {
        flags = SHCASM_PRECISION_DOUBLE;
    } else {
        flags = 0;
    }
    SHCASM_IOP_BYTE(flags);
    if (g_request->cpu == SHCASM_CPU_SH4 &&
        g_request->fpu_precision != SHCASM_PRECISION_SINGLE &&
        g_request->fpu_precision != SHCASM_PRECISION_DOUBLE) {
        count = 0;
        if (g_iop_symbol_id != -1) {
            aux = &g_aux_record_table[find_symbol_by_id(g_iop_symbol_id)
                                          ->aux_index];
            if (aux->iop.fp) {
                for (site = aux->iop.fp->head; site; site = site->next) {
                    count++;
                }
            }
        }
        write_iop_long(count);
        if (count > 0 && aux->iop.fp) {
            for (site = aux->iop.fp->head; site; site = site->next) {
                write_iop_long(site->offset);
            }
        }
    }
    return 0;
}

void SHC_CDECL emit_iop_symbol_records(void)
{
    for (g_iop_symbol_index = 0; g_iop_symbol_index < g_request->label_count;
         g_iop_symbol_index++) {
        g_iop_symbol_kind = g_symbol_base[g_iop_symbol_index].kind;
        if (g_iop_symbol_kind == SHC_AS_FUNCTION ||
            g_iop_symbol_kind == SHC_AS_EXTERN_OBJECT ||
            g_iop_symbol_kind == SHC_AS_EXTERN_FUNCTION ||
            g_iop_symbol_kind == SHC_AS_CONST_LABEL ||
            g_iop_symbol_kind == SHC_AS_DATA_LABEL ||
            g_iop_symbol_kind == SHC_AS_BSS_LABEL) {
            g_iop_symbol_id = g_symbol_base[g_iop_symbol_index].sym_id.id;
            g_iop_symbol = &g_symbol_base[g_iop_symbol_index];
            emit_iop_symbol_record();
        }
    }
}

void SHC_CDECL emit_iop_call_records(void)
{
    int i;

    for (i = 0; i < g_request->label_count; i++) {
        if (g_symbol_base[i].kind == SHC_AS_FUNCTION) {
            g_iop_symbol_id = g_symbol_base[i].sym_id.id;
            g_iop_symbol = &g_symbol_base[i];
            emit_iop_call_record();
        }
    }
}

// A call names no callee where its label is NO_LABEL. Neither does one whose
// label is 0 and whose masks are all ones.
#define NO_LABEL 0xffff
#define CALL_MASKS_ALL_ONES(call)                                              \
    ((call)->flags == 0xffffffffU && (call)->reg_mask == 0xffffffffU &&        \
     (call)->label == 0)

void SHC_CDECL emit_iop_call_record(void)
{
    int index;
    int i;
    char *name;
    char len;
    unsigned char flags;
    shcasm_aux_call *call;
    int call_no;

    SHCASM_IOP_BYTE(SHCASM_IOP_TAG_CALLS);
    name = g_iop_symbol->name;
    if (name) {
        PUT_NAME(name);
    } else {
        SHCASM_IOP_BYTE(0);
    }

    index = g_iop_symbol->aux_index;
    write_iop_long(g_aux_record_table[index].call_count);
    call = g_aux_record_table[index].calls;
    for (call_no = 0; call_no < g_aux_record_table[index].call_count;
         call_no++) {
        flags = 0;
        if (call->label != NO_LABEL) {
            if (CALL_MASKS_ALL_ONES(call)) {
                flags = IOP_CALL_NO_CALLEE;
            } else {
                if ((find_symbol_by_id(call->label)->scope_flags &
                     SHC_AS_EXTERN_LINKAGE) == 0) {
                    flags |= IOP_CALL_NOT_EXPORTED;
                }
                if (find_symbol_by_id(call->label)->kind ==
                    SHC_AS_EXTERN_FUNCTION) {
                    flags |= IOP_CALL_EXTERNAL;
                }
                if (find_symbol_by_id(call->label)->sym_id.id <=
                    SHCASM_LAST_RUNTIME_SYMBOL) {
                    flags |= IOP_CALL_RUNTIME;
                }
            }
        } else {
            flags = IOP_CALL_NO_CALLEE;
        }
        SHCASM_IOP_BYTE(flags);
        write_iop_long(call->reg_mask);
        write_iop_long(call->flags);
        if (call->label != NO_LABEL) {
            if (CALL_MASKS_ALL_ONES(call)) {
                SHCASM_IOP_BYTE(0);
            } else if ((name = find_symbol_by_id(call->label)->name) != 0) {
                PUT_NAME(name);
            } else {
                SHCASM_IOP_BYTE(0);
            }
        } else {
            SHCASM_IOP_BYTE(0);
        }
        call = call->next;
    }
}
