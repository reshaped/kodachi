// Only the opcode tells whether a slot owns a pair of operands.
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

// The operand slots of these records hold data or nothing.
// Neither can go to free_ea.
#define INLINE_DATA(op)                                                        \
    ((op) == SHC_OP_CASEJMP ||                                                 \
     ((op) >= SHC_OP_LABEL && (op) <= SHC_OP_FLABEL) || (op) == SHC_OP_CTBL || \
     (op) == SHC_OP_CENT || (op) == SHC_OP_LINE || (op) == SHC_OP_ASM ||       \
     (op) == SHC_OP_PROGRAM)

void SHC_CDECL copy_psd_record(shcpep_psd *src, shcpep_psd *dst)
{
    unsigned char live;
    unsigned char data;

    live = 0;
    data = 0;
    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_copypsd_start, (unsigned long)src,
                     (unsigned long)dst);
        dump_memory_hex(src, g_fmt_copypsd_src, SHCPEP_PSD_TRACE_BYTES);
    }
    if (src->op != SHC_OP_DUMMY) {
        if (dst->op != SHC_OP_DUMMY) {
            live = 1;
            if (INLINE_DATA(dst->op)) {
                data = 1;
            }
        }
        dst->op = src->op;
        dst->flg = src->flg;
        dst->misc = src->misc;
        dst->tmp = src->tmp;
        dst->sp_travel = src->sp_travel;
        dst->expno = src->expno;
        // VC4.1 emits one copy per case. VC6 also changes the dispatch
        // when the six tests share a body.
        if (src->op == SHC_OP_CASEJMP) {
            SHCPEP_COPY_INLINE(dst, src);
        } else if (src->op >= SHC_OP_LABEL && src->op <= SHC_OP_FLABEL) {
            SHCPEP_COPY_INLINE(dst, src);
        } else if (src->op == SHC_OP_CTBL || src->op == SHC_OP_CENT) {
            SHCPEP_COPY_INLINE(dst, src);
        } else if (src->op == SHC_OP_LINE) {
            SHCPEP_COPY_INLINE(dst, src);
        } else if (src->op == SHC_OP_ASM) {
            SHCPEP_COPY_INLINE(dst, src);
        } else if (src->op == SHC_OP_PROGRAM) {
            SHCPEP_COPY_INLINE(dst, src);
        } else {
            SHCPEP_COPY_POSITION(dst, src);
            if (src->u1.ea1 != 0) {
                dst->u1.ea1 = copy_ea(src->u1.ea1);
            } else if (live) {
                if (!data && dst->u1.ea1 != 0) {
                    free_ea(dst->u1.ea1);
                }
                dst->u1.ea1 = 0;
            }
            if (src->u2.ea2 != 0) {
                dst->u2.ea2 = copy_ea(src->u2.ea2);
            } else if (live) {
                if (!data && dst->u2.ea2 != 0) {
                    free_ea(dst->u2.ea2);
                }
                dst->u2.ea2 = 0;
            }
        }
    } else if (dst->op != SHC_OP_DUMMY) {
        clear_psd_record(dst);
    }
    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        dump_memory_hex(dst, g_fmt_copypsd_dst, SHCPEP_PSD_TRACE_BYTES);
        stock_printf(g_fmt_copypsd_end);
    }
}
