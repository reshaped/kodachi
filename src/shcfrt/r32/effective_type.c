// Typedef alias type-node duplication and indirect struct/union alignment
// propagation across enclosing array descriptors, active from R31 on.
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#if SHC_RELEASE >= 5031

shcfrt_type *SHC_CDECL copy_type_for_alias(shcfrt_type *tp)
{
    shcfrt_type *copy;
    signed char kind;

    kind = effective_type(tp);
    if (TB_IS_RECORD(kind)) {
        copy = alloc_type_node(kind, resolve_struct_type(tp));
        copy->tbflag |= TF_INDIRECT;
        copy->typedef_sym = tp->typedef_sym;
    } else if ((tp->tbflag & TF_KIND) == TF_ENUM) {
        copy = alloc_type_node(kind, resolve_enum_type(tp));
        copy->tbflag |= TF_INDIRECT;
        copy->typedef_sym = tp->typedef_sym;
    } else if (TB_IS_ARRAY(kind)) {
        copy = alloc_type_node(kind, tp->link.next_type);
        copy->typedef_sym = tp->typedef_sym;
        copy->info_08.tbeleno = tp->info_08.tbeleno;
        copy->info_0c.tbelesz = tp->info_0c.tbelesz;
        copy->tbdmno = tp->tbdmno;
    } else if (TB_BASE(kind) == TB_FUNCTION) {
        copy = alloc_type_node(kind, tp->link.next_type);
        copy->typedef_sym = tp->typedef_sym;
        copy->info_08.fn.tbargno = tp->info_08.fn.tbargno;
        copy->info_08.fn.tbpargno = tp->info_08.fn.tbpargno;
        copy->info_08.fn.tbfunflg = tp->info_08.fn.tbfunflg;
        copy->info_08.fn.pad_0b = tp->info_08.fn.pad_0b;
        copy->info_0c.proto_args = tp->info_0c.proto_args;
    } else if (TB_BASE(kind) == TB_POINTER) {
        copy = alloc_type_node(kind, tp->link.next_type);
        copy->typedef_sym = tp->typedef_sym;
    } else {
        // Windows builds allocate only the 12-byte basic-type prefix before
        // info_08; native builds allocate sizeof(shcfrt_type) so cpy_ty never
        // reads past the heap block.
        copy = (shcfrt_type *)stock_malloc(sizeof(shcfrt_static_btyp));
        if (copy == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        copy->tbflag = tp->tbflag;
        copy->tbtype = (unsigned char)kind;
        copy->tbrefcnt = 0;
        copy->typedef_sym = tp->typedef_sym;
        copy->link.next_type = 0;
    }
    return copy;
}

signed char SHC_CDECL effective_type(shcfrt_type *tp)
{
    signed char kind;
    shcfrt_type *cur;

    if (TB_IS_RECORD(tp->tbtype)) {
        kind = (signed char)resolve_struct_type(tp)->tbtype;
        kind |= (signed char)(tp->tbtype & TB_QUAL_MASK);
        return kind;
    }
    if (TB_IS_ARRAY(tp->tbtype)) {
        kind = (signed char)tp->tbtype;
        cur = tp;
        while (cur != 0 && TB_IS_ARRAY(cur->tbtype)) {
            cur = cur->link.next_type;
        }
        if (cur != 0 && TB_IS_RECORD(cur->tbtype)) {
            kind &= TB_QUAL_MASK;
            // VC4.1 builds the originals of R32, R01 and R03 only with a
            // return in each case. With a break, one case loses its own
            // POP ESI, MOV AL,BL, POP EBX and RET and falls into the shared
            // return: 203 bytes for 208. VC6 builds the originals of R04 and
            // later only from the breaks: with the returns it has 192 bytes
            // for 201.
            switch (get_type_alignment(
                (signed char)resolve_struct_type(cur)->tbtype)) {
            case 1:
                kind |= (signed char)TB_ARRAY_ALIGN1;
#if SHC_VC6
                break;
#else
                return kind;
#endif
            case 2:
                kind |= (signed char)TB_ARRAY_ALIGN2;
#if SHC_VC6
                break;
#else
                return kind;
#endif
            case 4:
                kind |= (signed char)TB_ARRAY_ALIGN4;
#if SHC_VC6
                break;
#else
                return kind;
#endif
            default:
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_RECORD_ALIGN, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                return kind;
            }
        }
        return kind;
    }
    return (signed char)tp->tbtype;
}

#endif // SHC_RELEASE >= 5031
