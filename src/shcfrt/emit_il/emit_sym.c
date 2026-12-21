// Write the .sym records of scopes, labels, string literals and symbols, bind
// the built-in keywords, and keep each switch statement's tree of cases.
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"

void SHC_CDECL init_builtin_keywords(void)
{
    int i;
    char *copied;
    char *sym;

    for (i = 0; i < SHCFRT_KEYWORD_COUNT; i++) {
        copied =
            alloc_aligned_copy(g_kw_init_table[i].len, g_kw_init_table[i].name);
        sym = (char *)insert_sym(
            hash_ident_name(copied, g_kw_init_table[i].len),
            SHCFRT_BIND_KEYWORD, copied, g_kw_init_table[i].len, 0);
        // Under SHCFRT_PRECISION_SINGLE, the _d_ and _ld_ infinities and NaNs
        // take float's bits: its infinity is 7f 80, and its NaN 7f c0 00 01.
        // Under SHCFRT_PRECISION_DOUBLE, _f_infinity and _f_nan take
        // double's. Otherwise double_as_float gives _d_infinity and _d_nan
        // float's bits. R10 has only that last rule.
#if SHC_RELEASE >= 5026
        if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {
            if (strcmp(g_kw_init_table[i].name, "_d_infinity") == 0 ||
                strcmp(g_kw_init_table[i].name, "_ld_infinity") == 0) {
                g_kw_init_table[i].data[5] = 0x80;
            }
            if (strcmp(g_kw_init_table[i].name, "_d_nan") == 0 ||
                strcmp(g_kw_init_table[i].name, "_ld_nan") == 0) {
                g_kw_init_table[i].data[5] = 0xc0;
                g_kw_init_table[i].data[7] = 1;
                g_kw_init_table[i].data[11] = 0;
            }
        } else if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
            if (strcmp(g_kw_init_table[i].name, "_f_infinity") == 0) {
                g_kw_init_table[i].data[5] = 0xf0;
            }
            if (strcmp(g_kw_init_table[i].name, "_f_nan") == 0) {
                g_kw_init_table[i].data[5] = 0xf8;
                g_kw_init_table[i].data[7] = 0;
                g_kw_init_table[i].data[11] = 1;
            }
        } else
#endif
            if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0) {
            if (strcmp(g_kw_init_table[i].name, "_d_infinity") == 0) {
                g_kw_init_table[i].data[5] = 0x80;
            }
            if (strcmp(g_kw_init_table[i].name, "_d_nan") == 0) {
                g_kw_init_table[i].data[5] = 0xc0;
                g_kw_init_table[i].data[7] = 1;
                g_kw_init_table[i].data[11] = 0;
            }
        }
        copy_dwords(g_kw_init_table[i].data, sym + 2 * sizeof(void *), 4);
    }
}

void SHC_CDECL emit_pending_global_syms(void)
{
    shcfrt_sym *sym;

    for (sym = g_gbl_sym_head; sym != 0; sym = sym->blk_next) {
        if (sym->vtnamec < SHCFRT_NAME_TAG &&
            (sym->vrflag2 & VR2_NO_RECORD) == 0) {
            emit_sym_record(sym);
        }
    }
}

void SHC_CDECL emit_string_lit_rec(int label_no, int type_byte, int arr_len,
                                   int cstr_len)
{
    short sym_no;
    short lbl_s;
    unsigned char rec_kind;
    unsigned char zero_name;
    unsigned char tb;
    unsigned char init_flag;
    unsigned char fn_flags;
    unsigned char attr_flags;
#if SHC_RELEASE >= 5101
    unsigned char extra_flags;
#endif
    unsigned char reg_code;

    reg_code = SHCFRT_SYM_NO_REGISTER;
    alloc_sym_id();
    sym_no = (short)g_cmn_info->symbol_count;
    buf_write(g_buf_sym, &sym_no, 2);
    rec_kind = SHCFRT_SYM_STRING;
    buf_write(g_buf_sym, &rec_kind, 1);
    lbl_s = (short)label_no;
    buf_write(g_buf_sym, &lbl_s, 2);
    zero_name = 0;
    buf_write(g_buf_sym, &zero_name, 1);
    tb = (unsigned char)type_byte;
    buf_write(g_buf_sym, &tb, 1);
    buf_write(g_buf_sym, &arr_len, 4);
    init_flag = 0;
    buf_write(g_buf_sym, &init_flag, 1);
    fn_flags = 0;
    buf_write(g_buf_sym, &fn_flags, 1);
    attr_flags = 0;
    buf_write(g_buf_sym, &attr_flags, 1);
#if SHC_RELEASE >= 5101
    extra_flags = 0;
    buf_write(g_buf_sym, &extra_flags, 1);
#endif
    buf_write(g_buf_sym, &g_cur_secno, 2);
    buf_write(g_buf_sym, &reg_code, 1);
    buf_write(g_buf_sym, &cstr_len, 4);
}

#if SHC_RELEASE >= 5101
unsigned char SHC_CDECL fp_struct_arg_flags(shcfrt_sym *sym)
{
    unsigned char flags;
    unsigned char count;
    shcfrt_type *type;
    shcfrt_member *member;
    signed char tb;

    count = 0;
    flags = 0;
    if (sym->vtnamec == SHCFRT_NAME_OBJECT && sym->vrmode == VRMODE_AUTO &&
        (sym->vttypep->tbflag & TF_KIND) == TF_STRUCT &&
        TB_IS_RECORD(sym->vttypep->tbtype) && (sym->vttypep->tbtype & 7) == 0 &&
        (sym->vttypep->tbtype & 0x18) == 0x10) {
        member = resolve_struct_type(sym->vttypep)->link.members;
        while (member != 0) {
            if (count >= (signed char)g_cmn_info->structreg) {
                break;
            }
            count++;
            if ((member->stbitflg & 1) != 0) {
                break;
            }
            type = member->sttypep;
            if (type == 0) {
                break;
            }
            tb = effective_type(type);
            if ((tb & 7) != 0 ||
                (TB_BASE(tb) != TB_FLOAT && TB_BASE(tb) != TB_DOUBLE &&
                 TB_BASE(tb) != TB_LDOUBLE)) {
                break;
            }
            if (SHCFRT_IS_FLT(type->tbtype)) {
                member = member->stnextp;
            } else {
                break;
            }
        }
        if (member == 0) {
            flags = SHCFRT_EXTRA_FLOAT_STRUCT;
        }
    }
    return flags;
}
#endif

// emit_sym_record reads rec as a scope frame and as a label. VC4.1 builds
// R10's original only by casting rec at each use, and R03's only with rec
// kept in the locals scp and lbl. The other releases build from either.
#if SHC_VC4 && SHC_RELEASE == 5010
#define SCOPE_RECORD ((shcfrt_scope_frame *)rec)
#define LABEL_RECORD ((shcfrt_label_sym *)rec)
#define LABEL_CURSOR rec
#else
#define SCOPE_RECORD scp
#define LABEL_RECORD lbl
#define LABEL_CURSOR lbl
#endif

void SHC_CDECL emit_sym_record(void *rec)
{
    unsigned char reg_code;
    unsigned char address_taken;
    unsigned char init_flag;
    unsigned char name_len;
    char fn_flags;
    unsigned char attr_flags;
#if SHC_RELEASE >= 5101
    unsigned char extra_flags;
    unsigned char fp_arg_flags;
#endif
    unsigned char type_code;
    unsigned char rec_kind;
    unsigned char pragma_flags;
    unsigned char z_param;
    unsigned char tb;
    short member_count;
    short lbl_cnt;
    short sec_zero;
    int aggregate_size;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    shcfrt_scope_frame *scp;
    shcfrt_label_sym *lbl;
#endif
    shcfrt_sym *sym;
    shcfrt_sym *cur;
    shcfrt_type *tp;
    shcfrt_proto_arg *prm;
    shcfrt_pragma_interrupt *interrupt_pragma SHCFRT_NATIVE_INIT(0);
    shcfrt_pragma_attr *p_attr;
    shcfrt_pragma_name *p_abs16;
    char *name_p;
    short *cp;
    shcfrt_symbol_bucket *nr;
    int i;

    reg_code = SHCFRT_SYM_NO_REGISTER;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    scp = (shcfrt_scope_frame *)rec;
#endif
    // rec is a scope frame when it lies in g_scope_pool up to g_block_cur.
    // The native build compares the addresses as integers, since C orders
    // only pointers into one array.
#if !defined(_MSC_VER)
    if ((size_t)SCOPE_RECORD - (size_t)g_scope_pool <=
        (size_t)g_block_cur - (size_t)g_scope_pool) {
#else
    if (SCOPE_RECORD >= g_scope_pool && g_block_cur >= SCOPE_RECORD) {
#endif
        buf_write(g_buf_sym, &SCOPE_RECORD->scope_id, 2);
        rec_kind = SHCFRT_SYM_SCOPE;
        buf_write(g_buf_sym, &rec_kind, 1);
        name_len = 0;
        buf_write(g_buf_sym, &name_len, 1);
        type_code = 0;
        buf_write(g_buf_sym, &type_code, 1);
        init_flag = 0;
        buf_write(g_buf_sym, &init_flag, 1);
        fn_flags = 0;
        buf_write(g_buf_sym, &fn_flags, 1);
        attr_flags = 0;
        buf_write(g_buf_sym, &attr_flags, 1);
#if SHC_RELEASE >= 5101
        extra_flags = 0;
        buf_write(g_buf_sym, &extra_flags, 1);
#endif
        sec_zero = 0;
        buf_write(g_buf_sym, &sec_zero, 2);
        buf_write(g_buf_sym, &reg_code, 1);
        buf_write(g_buf_sym, &SCOPE_RECORD->child_cnt, 2);
        cp = SCOPE_RECORD->child_ids;
        for (i = 0; i < (int)SCOPE_RECORD->child_cnt; i++) {
            buf_write(g_buf_sym, cp, 2);
            cp++;
        }
        // Parameters belong to the function's record, even when they share
        // the outer block's symbol list with the locals.
        member_count = 0;
        for (cur = SCOPE_RECORD->sym_list; cur != 0; cur = cur->blk_next) {
            // VC4.1 builds R01's original only with the name class in its
            // own local. Without it, it swaps ECX and EDX in this loop.
#if SHC_VC4 && SHC_RELEASE == 5101
            int kind = cur->vtnamec;
            if (kind < SHCFRT_NAME_TAG && cur->vrmode > VRMODE_FILE_STATIC &&
#else
            if (cur->vtnamec < SHCFRT_NAME_TAG &&
                cur->vrmode > VRMODE_FILE_STATIC &&
#endif
                cur->vrmode != VRMODE_PARAM &&
                cur->vrmode != VRMODE_REG_PARAM) {
                member_count++;
            }
        }
        buf_write(g_buf_sym, &member_count, 2);
        if (member_count != 0) {
            for (cur = SCOPE_RECORD->sym_list; cur != 0; cur = cur->blk_next) {
                if (cur->vtnamec < SHCFRT_NAME_TAG &&
                    cur->vrmode > VRMODE_FILE_STATIC &&
                    cur->vrmode != VRMODE_PARAM &&
                    cur->vrmode != VRMODE_REG_PARAM) {
                    buf_write(g_buf_sym, &cur->vrsymtno, 2);
                    if ((cur->vrflag & VR_ADDRESS_TAKEN) == 0) {
                        address_taken = 0;
                    } else {
                        address_taken = 1;
                    }
                    buf_write(g_buf_sym, &address_taken, 1);
                }
            }
        }
        return;
    }
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    lbl = (shcfrt_label_sym *)rec;
#endif
    if (LABEL_RECORD->ltidcode == SHCFRT_BIND_LABEL) {
        buf_write(g_buf_sym, &LABEL_RECORD->ltsymtno, 2);
        rec_kind = SHCFRT_SYM_LABEL;
        buf_write(g_buf_sym, &rec_kind, 1);
        buf_write(g_buf_sym, &LABEL_RECORD->ltintrno, 2);
        name_len = (unsigned char)LABEL_RECORD->ltnamsp->name_len;
        buf_write(g_buf_sym, &name_len, 1);
        name_p = LABEL_RECORD->ltnamsp->name_ptr;
        buf_write(g_buf_sym, name_p, (int)name_len);
        type_code = 0;
        buf_write(g_buf_sym, &type_code, 1);
        init_flag = 0;
        buf_write(g_buf_sym, &init_flag, 1);
        fn_flags = 0;
        buf_write(g_buf_sym, &fn_flags, 1);
        attr_flags = 0;
        buf_write(g_buf_sym, &attr_flags, 1);
#if SHC_RELEASE >= 5101
        extra_flags = 0;
        buf_write(g_buf_sym, &extra_flags, 1);
#endif
        sec_zero = 0;
        buf_write(g_buf_sym, &sec_zero, 2);
        buf_write(g_buf_sym, &reg_code, 1);
        return;
    }
    sym = (shcfrt_sym *)rec;
    if (sym->vtnamec >= SHCFRT_NAME_TAG ||
        (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION &&
         sym->vrmode == VRMODE_FILE_STATIC)) {
        if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION &&
            sym->vrmode == VRMODE_FILE_STATIC && sym->function_used != 0) {
            emit_diag_by_file_id(sym->vtfileno, sym->vtlineno,
                                 SHCFRT_MSG_STATIC_NOT_DEFINED, 0);
        }
        return;
    }
    buf_write(g_buf_sym, &sym->vrsymtno, 2);
    buf_write(g_buf_sym, &sym->vrmode, 1);
    if (sym->vrmode == VRMODE_FILE_STATIC ||
        sym->vrmode == VRMODE_BLOCK_STATIC) {
        buf_write(g_buf_sym, &sym->vrintrno, 2);
        nr = sym->vtnamsp;
        name_len = (unsigned char)nr->name_len;
        name_p = nr->name_ptr;
        // A dummy static's name is mk_dnm's digits, which no source spells.
        // Its record gets an empty name, and vrintrno identifies it.
        if (name_p[0] >= '0' && name_p[0] <= '9') {
            name_len = 0;
            buf_write(g_buf_sym, &name_len, 1);
        } else {
            buf_write(g_buf_sym, &name_len, 1);
            buf_write(g_buf_sym, name_p, (int)name_len);
        }
    } else {
        name_len = (unsigned char)sym->vtnamsp->name_len;
        buf_write(g_buf_sym, &name_len, 1);
        name_p = sym->vtnamsp->name_ptr;
        buf_write(g_buf_sym, name_p, (int)name_len);
    }
#if SHC_RELEASE >= 5031
    type_code = (unsigned char)effective_type(sym->vttypep);
#else
    tp = sym->vttypep;
    type_code = tp->tbtype;
#endif
    tb = type_code;
    // A global or static array writes one type code for all its dimensions.
    // It takes TB_CONST from any dimension or from the element.
    if (TB_IS_ARRAY(tb) &&
        (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC ||
         sym->vrmode == VRMODE_BLOCK_STATIC)) {
#if SHC_RELEASE >= 5031
        tp = sym->vttypep->link.next_type;
#else
        tp = tp->link.next_type;
#endif
        while (tp != 0 && TB_IS_ARRAY(tp->tbtype)) {
            type_code |= (unsigned char)(tp->tbtype & TB_CONST);
            tp = tp->link.next_type;
        }
        type_code |= (unsigned char)(tp->tbtype & TB_CONST);
#if SHC_RELEASE == 5010
    } else if (TB_BASE(tb) == TB_LDOUBLE) {
        type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_DOUBLE);
    } else if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0 &&
               TB_BASE(tb) == TB_DOUBLE) {
        type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_FLOAT);
    }
#else
    } else if (SHCFRT_IS_LDBL(tb)) {
        type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_DOUBLE);
    } else if (SHCFRT_IS_DBL(tb)) {
        type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_DOUBLE);
    } else if (SHCFRT_IS_FLT(tb)) {
        type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_FLOAT);
    }
#endif
    if ((sym->vrflag & VR_INIT_COPY) != 0) {
        type_code &= (unsigned char)~TB_VOLATILE;
        type_code |= TB_CONST;
    }
    buf_write(g_buf_sym, &type_code, 1);
    tp = sym->vttypep;
    if (TB_IS_RECORD(tp->tbtype)) {
        buf_write(g_buf_sym, &resolve_struct_type(tp)->info_08.tbstsize, 4);
    } else if (TB_IS_ARRAY(tp->tbtype)) {
        SHCFRT_SET_ARRAY_BYTES(aggregate_size, tp);
        buf_write(g_buf_sym, &aggregate_size, 4);
    }
    if ((sym->vrflag & VR_INITIALIZED) == 0) {
        init_flag = 0;
    } else {
        init_flag = 1;
    }
    buf_write(g_buf_sym, &init_flag, 1);
    fn_flags = 0;
    // tp holds sym->vttypep already, and the originals load it again.
    // Without the load, the function's size changes by 6 to 17 bytes
    // under VC4.1. Under VC6, 1586 or 1587 of its 3053 bytes differ.
    tp = sym->vttypep;
    if (TB_BASE(tp->tbtype) == TB_FUNCTION && FN_NONFIXED(tp->info_08.fn)) {
        fn_flags = SHCFRT_CALL_NONFIXED;
    }
    if (TB_BASE(tp->tbtype) == TB_FUNCTION &&
        (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC) &&
        (tp->info_08.fn.tbfunflg & SHCFRT_CALL_TRAPA_CALLER) != 0) {
        fn_flags |= SHCFRT_CALL_TRAPA_CALLER;
    }
    if (TB_BASE(tp->tbtype) == TB_FUNCTION &&
        (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC) &&
        (tp->info_08.fn.tbfunflg & SHCFRT_CALL_LEAF) != 0) {
        fn_flags |= SHCFRT_CALL_LEAF;
    }
    if (TB_BASE(tp->tbtype) == TB_FUNCTION &&
        (tp->info_08.fn.tbfunflg & FN_VARIADIC) != 0) {
        fn_flags |= SHCFRT_CALL_VARIADIC;
    }
    if (TB_BASE(tp->tbtype) == TB_FUNCTION &&
        (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC)) {
        interrupt_pragma = find_pragma_intr_sym(sym->vtnamsp->name_ptr,
                                                (int)sym->vtnamsp->name_len);
        if (interrupt_pragma != 0) {
            fn_flags |= SHCFRT_CALL_INTERRUPT;
        }
    }
    if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION &&
        (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC) &&
        find_pragma_inlasm_sym(sym->vtnamsp->name_ptr,
                               (int)sym->vtnamsp->name_len) != 0) {
        fn_flags |= SHCFRT_CALL_INLINE_ASM;
    }
    // From R04 on, the original tests the storage class in CL and keeps the
    // function type in EAX. VC6 builds that only from this spelling, which
    // reads vrmode for VRMODE_GLOBAL through storage.
#if SHC_VC6
    {
        signed char *storage = &sym->vrmode;
        if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION &&
            (*storage == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC) &&
            (sym->vttypep->info_08.fn.tbfunflg &
             SHCFRT_CALL_INLINE_ASM_CALLER) != 0) {
            fn_flags |= (char)SHCFRT_CALL_INLINE_ASM_CALLER;
        }
    }
#else
    if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION &&
        (sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC) &&
        (sym->vttypep->info_08.fn.tbfunflg & SHCFRT_CALL_INLINE_ASM_CALLER) !=
            0) {
        fn_flags |= (char)SHCFRT_CALL_INLINE_ASM_CALLER;
    }
#endif
    buf_write(g_buf_sym, &fn_flags, 1);
    attr_flags = 0;
    if (sym->vtnamec == SHCFRT_NAME_OBJECT) {
        pragma_flags = (unsigned char)sym->vrflag2;
        if ((pragma_flags & VR2_GBR_BASE) != 0) {
            attr_flags = SHCFRT_ATTR_GBR_BASE;
            SHCFRT_SECTION_NO(sym) = SHCFRT_SECTION_GBR_BASE;
        } else if ((pragma_flags & VR2_GBR_BASE1) != 0) {
            attr_flags = SHCFRT_ATTR_GBR_BASE1;
            SHCFRT_SECTION_NO(sym) = SHCFRT_SECTION_GBR_BASE1;
        }
        // The originals set SHCFRT_ATTR_ABS16 from two tests, here and for a
        // function below. With the tests joined by ||, 28 bytes differ in
        // VC4.1's output and 29 in VC6's.
        if ((pragma_flags & VR2_ABS16) != 0) {
            attr_flags |= SHCFRT_ATTR_ABS16;
        } else if ((g_debug_flags & SHCFRT_DBG_ALL_ABS16) != 0) {
            attr_flags |= SHCFRT_ATTR_ABS16;
        }
        if ((pragma_flags & VR2_ALIGN8) != 0) {
            attr_flags |= SHCFRT_ATTR_ALIGN8;
#if SHC_RELEASE == 5010
            SHCFRT_SECTION_NO(sym)++;
#endif
        }
    }
    if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION) {
        p_attr = find_pragma_attr_sym(sym->vtnamsp->name_ptr,
                                      (int)sym->vtnamsp->name_len);
        p_abs16 = find_pragma_abs16_sym(sym->vtnamsp->name_ptr,
                                        (int)sym->vtnamsp->name_len);
        if (p_attr != 0) {
            // An interrupt function keeps noregsave and noregalloc only
            // beside regsave. Without regsave, noregsave goes. A noregalloc
            // goes in a leaf, and gains regsave in any other function. Each
            // change reports SHCFRT_MSG_INTERRUPT_OVERRIDE.
            if ((fn_flags & SHCFRT_CALL_INTERRUPT) != 0) {
                if ((p_attr->attr & SHCFRT_ATTR_NOREGSAVE) != 0 &&
                    (p_attr->attr & SHCFRT_ATTR_REGSAVE) == 0) {
                    p_attr->attr ^= SHCFRT_ATTR_NOREGSAVE;
                    report_cmn_message(g_cmn_info->src_file, 0,
                                       SHCFRT_MSG_INTERRUPT_OVERRIDE,
                                       sym->vtnamsp->name_ptr);
                }
                if ((p_attr->attr & SHCFRT_ATTR_NOREGALLOC) != 0 &&
                    (p_attr->attr & SHCFRT_ATTR_REGSAVE) == 0) {
                    if ((fn_flags & SHCFRT_CALL_LEAF) != 0) {
                        p_attr->attr ^= SHCFRT_ATTR_NOREGALLOC;
                    } else {
                        p_attr->attr |= SHCFRT_ATTR_REGSAVE;
                    }
                    report_cmn_message(g_cmn_info->src_file, 0,
                                       SHCFRT_MSG_INTERRUPT_OVERRIDE,
                                       sym->vtnamsp->name_ptr);
                }
            }
            attr_flags |=
                (unsigned char)(p_attr->attr & SHCFRT_ATTR_REGISTER_PRAGMAS);
        }
        if (p_abs16 != 0) {
            attr_flags |= SHCFRT_ATTR_ABS16;
        } else if ((g_debug_flags & SHCFRT_DBG_ALL_ABS16) != 0) {
            attr_flags |= SHCFRT_ATTR_ABS16;
        }
        if (sym->vrmode == VRMODE_FILE_STATIC) {
            attr_flags |= SHCFRT_ATTR_STATIC_FN;
        }
    }
    buf_write(g_buf_sym, &attr_flags, 1);
#if SHC_RELEASE >= 5101
    extra_flags = 0;
    if ((g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) {
        // fp_struct_arg_flags returns SHCFRT_EXTRA_FLOAT_STRUCT or 0. The
        // original copies its two bits one at a time.
        fp_arg_flags = fp_struct_arg_flags(sym);
        if ((fp_arg_flags & 8) != 0) {
            extra_flags |= 8;
        }
        if ((fp_arg_flags & 0x10) != 0) {
            extra_flags |= 0x10;
        }
    }
    if (sym->vtnamec == SHCFRT_NAME_OBJECT &&
        (sym->vrflag3 & VR3_ALIGN32) != 0) {
        extra_flags |= SHCFRT_EXTRA_ALIGN32;
    }
    buf_write(g_buf_sym, &extra_flags, 1);
#endif
    buf_write(g_buf_sym, &SHCFRT_SECTION_NO(sym), 2);
    if (sym->vtnamec == SHCFRT_NAME_OBJECT &&
        (sym->vrflag2 & VR2_GLOBAL_REG) != 0) {
        reg_code = (unsigned char)find_pragma_greg_sym(
                       sym->vtnamsp->name_ptr, (int)sym->vtnamsp->name_len)
                       ->reg_code;
    }
    buf_write(g_buf_sym, &reg_code, 1);
#if SHC_RELEASE >= 5031
    if (sym->vtnamec == SHCFRT_NAME_OBJECT &&
        sym->vrmode > VRMODE_FILE_STATIC && (sym->vrflag3 & VR3_USED) == 0 &&
        g_cmn_info->message_all != 0) {
        emit_diag_with_len_str(sym->vtfileno, sym->vtlineno,
                               SHCFRT_MSG_UNUSED_VARIABLE,
                               sym->vtnamsp->name_ptr, sym->vtnamsp->name_len);
    }
#endif
    if ((sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC) &&
        TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION) {
#if SHC_RELEASE >= 5031
        type_code = (unsigned char)effective_type(sym->vttypep->link.next_type);
#else
        type_code = sym->vttypep->link.next_type->tbtype;
#endif
#if SHC_RELEASE == 5010
        if (TB_BASE(type_code) == TB_LDOUBLE) {
            type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_DOUBLE);
        } else if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) !=
                       0 &&
                   TB_BASE(type_code) == TB_DOUBLE) {
            type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_FLOAT);
        }
#else
        if (SHCFRT_IS_LDBL(type_code)) {
            type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_DOUBLE);
        } else if (SHCFRT_IS_DBL(type_code)) {
            type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_DOUBLE);
        } else if (SHCFRT_IS_FLT(type_code)) {
            type_code = (unsigned char)((type_code & TB_QUAL_MASK) | TB_FLOAT);
        }
#endif
        buf_write(g_buf_sym, &type_code, 1);
        // A record and an array both write their size, from two tests. From
        // one test joined by ||, VC6 builds R04's emit_sym_record 13 bytes
        // short.
        if (TB_IS_RECORD(sym->vttypep->link.next_type->tbtype)) {
            aggregate_size = get_type_size(sym->vttypep->link.next_type);
            buf_write(g_buf_sym, &aggregate_size, 4);
        } else if (TB_IS_ARRAY(sym->vttypep->link.next_type->tbtype)) {
            aggregate_size = get_type_size(sym->vttypep->link.next_type);
            buf_write(g_buf_sym, &aggregate_size, 4);
        }
        prm = sym->vttypep->info_0c.proto_args;
        if (prm != 0 && TB_BASE(prm->pttypep->tbtype) != TB_VOID) {
            buf_write(g_buf_sym, &sym->vttypep->info_08.fn.tbpargno, 1);
            buf_write(g_buf_sym, &sym->vttypep->info_08.fn.tbargno, 1);
            for (i = 0; i != (int)sym->vttypep->info_08.fn.tbargno; i++) {
                buf_write(g_buf_sym, &prm->ptsymep->vrsymtno, 2);
                if ((prm->ptsymep->vrflag & VR_ADDRESS_TAKEN) == 0) {
                    address_taken = 0;
                } else {
                    address_taken = 1;
                }
                buf_write(g_buf_sym, &address_taken, 1);
                prm->ptsymep = 0;
                prm = prm->ptnext;
            }
        } else {
            z_param = 0;
            buf_write(g_buf_sym, &z_param, 1);
            buf_write(g_buf_sym, &z_param, 1);
        }
        // A goto names its label by symbol number. The function's record
        // lists the internal numbers of the labels no goto names.
        lbl_cnt = 0;
        for (LABEL_CURSOR = g_label_list; LABEL_CURSOR != 0;
             LABEL_CURSOR = LABEL_RECORD->list_next) {
            if (LABEL_RECORD->ltrefflg == 0) {
                lbl_cnt++;
            }
        }
        buf_write(g_buf_sym, &lbl_cnt, 2);
        for (LABEL_CURSOR = g_label_list; LABEL_CURSOR != 0;
             LABEL_CURSOR = LABEL_RECORD->list_next) {
            if (LABEL_RECORD->ltrefflg == 0) {
                buf_write(g_buf_sym, &LABEL_RECORD->ltintrno, 2);
            }
        }
        if (interrupt_pragma != 0) {
            buf_write(g_buf_sym, &interrupt_pragma->flags, 1);
            if ((interrupt_pragma->flags & SHCFRT_INTR_HAS_SP) != 0) {
                if ((interrupt_pragma->flags & SHCFRT_INTR_SP_SYMBOL) != 0) {
                    buf_write(g_buf_sym, &interrupt_pragma->sp.sym_id, 2);
                } else {
                    buf_write(g_buf_sym, &interrupt_pragma->sp.int_val, 4);
                }
            }
            if ((interrupt_pragma->flags & SHCFRT_INTR_HAS_TN) != 0) {
                buf_write(g_buf_sym, &interrupt_pragma->tn_val, 4);
            }
        }
    }
}

#undef SCOPE_RECORD
#undef LABEL_RECORD
#undef LABEL_CURSOR

int SHC_CDECL push_switch_table(void)
{
    shcfrt_switch_table *tbl;

    tbl = (shcfrt_switch_table *)stock_malloc(sizeof(*tbl));
    if (tbl != 0) {
        // The originals clear table_no and number the table after the push.
        // Without the clear, VC4.1 emits 119 bytes instead of 122, and 96 of
        // VC6's 119 bytes differ.
        tbl->table_no = 0;
        tbl->has_default = 0;
        tbl->default_label = 0;
        tbl->case_count = 0;
        tbl->root = 0;
        push_switch_stack(tbl);
        g_switch_id_seq++;
        tbl->table_no = g_switch_id_seq;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    return g_switch_id_seq;
}

shcfrt_switch_case *SHC_CDECL alloc_switch_case_node(void)
{
    shcfrt_switch_case *node;

    node = (shcfrt_switch_case *)stock_malloc(sizeof(*node));
    if (node != 0) {
        node->value = 0;
        node->label_no = 0;
        node->left = 0;
        node->right = 0;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    return node;
}

shcfrt_switch_case *SHC_CDECL insert_switch_case_bst(shcfrt_switch_case *node,
                                                     int value, int label_no,
                                                     short *inserted)
{
    *inserted = 1;
    if (node == 0) {
        node = alloc_switch_case_node();
        node->value = value;
        node->label_no = (short)label_no;
        // alloc_switch_case_node has cleared both links, and the originals
        // clear them again. Without these stores, VC4.1 emits 109 bytes
        // instead of 123, and 79 of VC6's 112 bytes differ.
        node->right = 0;
        node->left = 0;
    } else if (value == node->value) {
        *inserted = 0;
    } else if (value < node->value) {
        node->left =
            insert_switch_case_bst(node->left, value, label_no, inserted);
    } else {
        node->right =
            insert_switch_case_bst(node->right, value, label_no, inserted);
    }
    return node;
}

int SHC_CDECL add_switch_case(shcfrt_switch_table *tbl, int value, int label_no)
{
    short inserted SHCFRT_NATIVE_INIT(0);

    if (tbl->case_count == SHCFRT_MAX_SWITCH_CASES) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_TOO_MANY_CASES, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    } else {
        tbl->root =
            insert_switch_case_bst(tbl->root, value, label_no, &inserted);
        if (inserted != 0) {
            tbl->case_count++;
        }
    }
    return inserted;
}

shcfrt_switch_table *SHC_CDECL get_cur_switch_table(void)
{
    shcfrt_switch_table *tbl;

    tbl = pop_switch_stack();
    if (tbl != 0) {
        push_switch_stack(tbl);
    }
    return tbl;
}

void SHC_CDECL push_switch_stack(shcfrt_switch_table *tbl)
{
    if (g_switch_stack_sp >= SHCFRT_SWITCH_STACK_SIZE) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_SWITCH_NEST, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    } else {
        g_switch_stack[g_switch_stack_sp++] = tbl;
    }
}

shcfrt_switch_table *SHC_CDECL pop_switch_stack(void)
{
    if (g_switch_stack_sp > 0) {
        return g_switch_stack[--g_switch_stack_sp];
    }
    return 0;
}
