// Bit-field maximum width query, reference-counted type descriptor allocation
// and release, and native expression-pointer lifetime tracking.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"

#if !defined(_MSC_VER)
struct shcfrt_expr_pointer {
    shcfrt_type type;
    struct shcfrt_expr_pointer *older;
};
#define NEW_POINTER()                                                          \
    ((shcfrt_type *)stock_calloc(1, sizeof(struct shcfrt_expr_pointer)))
#define NEW_DESCRIPTOR() ((shcfrt_type *)stock_calloc(1, sizeof(shcfrt_type)))
#else
// Windows builds allocate short descriptors for pointers (up to info_08) and
// functions, records, and enums (up to tbdmno), and full descriptors only for
// arrays.
#define NEW_POINTER()                                                          \
    ((shcfrt_type *)stock_malloc(SHC_OFFSETOF(shcfrt_type, info_08)))
#define NEW_DESCRIPTOR()                                                       \
    ((shcfrt_type *)stock_malloc(SHC_OFFSETOF(shcfrt_type, tbdmno)))
#endif

short SHC_CDECL get_bitfield_max_bits(unsigned char tbtype)
{
    short bits;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INTTYPE_START);
    }
    if (!TB_IS_INTEGER(tbtype)) {
        bits = 0;
    } else if ((tbtype & 0x18) == TB_LONG) {
        bits = 32;
    } else if ((tbtype & 0x10) == TB_INT) {
        bits = 32;
    } else if ((tbtype & 0x08) == TB_SHORT) {
        bits = 16;
    } else if ((tbtype & 0x10) == TB_INT) {
        bits = 32;
    } else if ((tbtype & 0x18) == TB_CHAR) {
        bits = 8;
    } else {
        bits = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INTTYPE_END);
    }
    return bits;
}

shcfrt_type *SHC_CDECL alloc_type_node(int type_byte, shcfrt_type *base)
{
    shcfrt_type *tp;
#if SHC_VC6
    const int zero = 0;
#endif

    // VC6, R04 to R13, builds alloc_type_node only with the pointer case
    // reached by a goto from after the record cases. With case TB_POINTER
    // here, 332 of its 757 bytes differ. VC4.1 builds it from either.
    switch (TB_BASE(type_byte)) {
    pointer_type:
        tp = NEW_POINTER();
        if (tp == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        tp->tbflag = TF_DERIVED;
        tp->tbtype = (unsigned char)type_byte;
        tp->link.next_type = base;
        tp->tbrefcnt = 0;
        base->tbrefcnt++;
#if SHC_RELEASE >= 5031
        tp->typedef_sym = 0;
#endif
        break;
    case TB_ARRAY_ALIGN1:
    case TB_ARRAY_ALIGN2:
    case TB_ARRAY_ALIGN4:
        tp = (shcfrt_type *)stock_malloc(sizeof(*tp));
        if (tp == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        tp->tbtype = (unsigned char)type_byte;
        tp->link.next_type = base;
        tp->tbflag = TF_DERIVED;
        tp->info_08.tbeleno = 0;
        tp->info_0c.tbelesz = 0;
        // Both arms clear tbdmno and pad_11. VC6, R04 to R13, makes the
        // original's one four-byte store, mov [esi+0x14],ebx, only from the
        // memcpy. From the memset it takes the field's address with lea
        // first. From the memcpy, VC4.1's alloc_type_node is 12 bytes longer
        // than the original.
#if SHC_VC6
        memcpy((unsigned char *)tp + SHC_OFFSETOF(shcfrt_type, tbdmno), &zero,
               sizeof(zero));
#else
        memset((unsigned char *)tp + SHC_OFFSETOF(shcfrt_type, tbdmno), 0,
               sizeof(*tp) - SHC_OFFSETOF(shcfrt_type, tbdmno));
#endif
        tp->tbrefcnt = 0;
        base->tbrefcnt++;
#if SHC_RELEASE >= 5031
        tp->typedef_sym = 0;
#endif
        break;
    case TB_FUNCTION:
        tp = NEW_DESCRIPTOR();
        if (tp == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        tp->tbtype = (unsigned char)type_byte;
        tp->link.next_type = base;
        tp->tbflag = TF_DERIVED;
        tp->info_08.fn.tbargno = 0;
        tp->info_08.fn.tbpargno = 0;
        tp->info_08.fn.tbfunflg = 0;
        tp->info_08.fn.pad_0b = 0;
        tp->info_0c.proto_args = 0;
        tp->tbrefcnt = 0;
        base->tbrefcnt++;
#if SHC_RELEASE >= 5031
        tp->typedef_sym = 0;
#endif
        break;
    case TB_RECORD_ALIGN1:
    case TB_RECORD_ALIGN2:
    case TB_RECORD_ALIGN4:
        tp = NEW_DESCRIPTOR();
        if (tp == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        tp->tbflag = 0;
        tp->tbtype = (unsigned char)type_byte;
        tp->link.members = 0;
        tp->info_0c.tbsymptr = 0;
        tp->info_08.tbstsize = 0;
        // The definition loses its qualifier bits, and the reference keeps
        // them. Before R31 that difference marks the reference indirect.
        if (base != 0) {
            tp->link.next_type = base;
            tp->tbflag = base->tbflag;
            base->tbtype &= TB_UNQUALIFIED;
            base->tbrefcnt++;
        }
        tp->tbrefcnt = 0;
#if SHC_RELEASE >= 5031
        tp->typedef_sym = 0;
#endif
        break;
    case TB_POINTER:
        goto pointer_type;
    case TB_ENUM:
        tp = NEW_DESCRIPTOR();
        if (tp == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        tp->tbflag = TF_ENUM;
        tp->tbtype = (unsigned char)type_byte;
        tp->link.next_type = 0;
        tp->info_08.enmems = 0;
        tp->info_0c.tbsymptr = 0;
        if (base != 0) {
            tp->info_08.enmems = (shcfrt_enum_member *)base;
            base->tbtype &= TB_UNQUALIFIED;
            base->tbrefcnt++;
        }
        tp->tbrefcnt = 0;
#if SHC_RELEASE >= 5031
        tp->typedef_sym = 0;
#endif
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNKNOWN_TYPE_CODE, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
#if !defined(_MSC_VER) || defined(__clang__)
        tp = 0;
#endif
        break;
    }
    return tp;
}

shcfrt_type *SHC_CDECL replace_type_node(int type_byte, shcfrt_type *old_tp)
{
    shcfrt_type *new_tp;

    old_tp->link.next_type->tbrefcnt--;
    new_tp = alloc_type_node(type_byte, old_tp->link.next_type);
    stock_free(old_tp);
    return new_tp;
}

shcfrt_type *SHC_CDECL copy_type_next(shcfrt_type *src, shcfrt_type *dst)
{
    dst->link.next_type = src->link.next_type;
    return dst;
}

#define IS_RECORD(tp) TB_IS_RECORD((tp)->tbtype)
#define IS_ENUM(tp) (((tp)->tbflag & TF_KIND) == TF_ENUM)
#define IS_SHARED_TYPE(tp)                                                     \
    (((tp)->tbflag & TF_DERIVED) == 0 && !IS_RECORD(tp) && !IS_ENUM(tp))

void SHC_CDECL free_type_node(shcfrt_type *tp)
{
    shcfrt_type *next_tp;
    shcfrt_member *mem;
    shcfrt_member *next_mem;
    shcfrt_enum_member *en;
    shcfrt_enum_member *next_en;
    shcfrt_proto_arg *prm;
    shcfrt_proto_arg *next_prm;

    if (tp == 0) {
        return;
    }
    if (IS_SHARED_TYPE(tp)) {
        return;
    }
    tp->tbrefcnt--;
    if (tp->tbrefcnt != 0) {
        return;
    }
    if (IS_RECORD(tp)) {
        mem = tp->link.members;
        if (INDIRECT_TYPE(tp)) {
            free_type_node(tp->link.next_type);
        } else {
            while (mem != 0) {
                stock_free(mem->stnamep);
                free_type_node(mem->sttypep);
                next_mem = mem->stnextp;
                stock_free(mem);
                mem = next_mem;
            }
        }
        stock_free(tp);
    } else if (IS_ENUM(tp)) {
        en = tp->info_08.enmems;
        if (INDIRECT_TYPE(tp)) {
            free_type_node((shcfrt_type *)en);
        } else {
            while (en != 0) {
                next_en = en->next_point;
                stock_free(en);
                en = next_en;
            }
        }
        stock_free(tp);
    } else if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
        prm = tp->info_0c.proto_args;
        while (prm != 0) {
            free_type_node(prm->pttypep);
            next_prm = prm->ptnext;
            stock_free(prm);
            prm = next_prm;
        }
        next_tp = tp->link.next_type;
        stock_free(tp);
        free_type_node(next_tp);
    } else if ((tp->tbflag & TF_DERIVED) != 0) {
        next_tp = tp->link.next_type;
        stock_free(tp);
        free_type_node(next_tp);
    }
}

#if !defined(_MSC_VER)
static struct shcfrt_expr_pointer *s_expr_pointers;

shcfrt_type *SHC_CDECL alloc_expression_pointer(shcfrt_type *base)
{
    shcfrt_type *type;
    struct shcfrt_expr_pointer *pointer;

    type = alloc_type_node(TB_POINTER, base);
    if (IS_SHARED_TYPE(base)) {
        base->tbrefcnt--;
    }
    type->tbrefcnt++;
    pointer = (struct shcfrt_expr_pointer *)type;
    pointer->older = s_expr_pointers;
    s_expr_pointers = pointer;
    return type;
}

void SHC_CDECL release_expression_pointers(void)
{
    struct shcfrt_expr_pointer *pointer;

    while (s_expr_pointers != 0) {
        pointer = s_expr_pointers;
        s_expr_pointers = pointer->older;
        free_type_node(&pointer->type);
    }
}
#endif
