// Append a named or unnamed member or bit-field to a struct or union type
// descriptor and advance big-endian MSB-first storage-unit layout.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#if SHC_RELEASE >= 5031
#define MB_RECORD(t) resolve_struct_type(t)
#define MB_KIND(t) effective_type(t)
#define MB_MEMBERS(t) get_struct_members(t)
#else
#define MB_RECORD(t) (t)
#define MB_KIND(t) ((signed char)(t)->tbtype)
#define MB_MEMBERS(t) ((t)->link.members)
#endif

void SHC_CDECL mk_member(shcfrt_type *st_tp, shcfrt_type *mem_tp,
                         shcfrt_decl_name *nm, int *bit_off_p, int *byte_off_p,
                         int *unit_bits_p, int bf_width, short is_union)
{
    shcfrt_member *mem;
    shcfrt_member *cur;
    char *name_buf;
    short alloc_len;
    short dup_flag;
    int mem_sz;
    short mem_align;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_MEMBER_START);
    }

    if (sm_memder(st_tp, mem_tp) != 0) {
        mem_tp = alc_bty(SHCFRT_TYPE_BIT_INT);
    }

    // Unnamed bit-fields advance storage layout without allocating a member
    // descriptor.
    if (nm->name_ptr != 0) {
        mem = (shcfrt_member *)stock_malloc(sizeof(shcfrt_member));
        if (mem == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        if ((nm->col_flags & SHCFRT_TOK_HAS_BUCKET) != 0) {
            alloc_len = (short)((nm->name_len + 3) & ~3);
            name_buf = (char *)stock_malloc((unsigned int)alloc_len);
            if (name_buf == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            copy_dwords(nm->name_ptr, name_buf, alloc_len / 4);
            mem->stnamep = name_buf;
        } else {
            mem->stnamep = nm->name_ptr;
        }
        mem->stnamel = (short)nm->name_len;
        alloc_neg_sym_id();
        mem->stsymtno = (short)g_neg_sym_id;
        mem->stfileno = nm->file_no;
        mem->stlineno = (unsigned short)nm->line_no;
        mem->stlistno = nm->list_no;
        if (mem_tp != 0) {
            mem->sttypep = mem_tp;
            mem_tp->tbrefcnt++;
        } else {
            mem->sttypep = 0;
        }
        mem->stnextp = 0;
        // A name the record holds already reports SHCFRT_MSG_REDECLARED,
        // and the member joins anyway.
        dup_flag = 0;
        for (cur = MB_MEMBERS(st_tp); cur != 0; cur = cur->stnextp) {
            if (cur->stnextp == 0) {
                break;
            }
            if (dup_flag == 0 &&
                compare_sized_strings(mem->stnamel, cur->stnamel, mem->stnamep,
                                      cur->stnamep) == 0) {
                emit_diag_by_file_id(nm->file_no, (short)nm->line_no,
                                     SHCFRT_MSG_REDECLARED, 0);
                dup_flag = 1;
            }
        }
        if (cur != 0) {
            if (cur->stnextp == 0 && dup_flag == 0 &&
                compare_sized_strings(mem->stnamel, cur->stnamel, mem->stnamep,
                                      cur->stnamep) == 0) {
                emit_diag_by_file_id(nm->file_no, (short)nm->line_no,
                                     SHCFRT_MSG_REDECLARED, 0);
            }
            cur->stnextp = mem;
        } else {
            MB_RECORD(st_tp)->link.members = mem;
        }
    } else {
        mem = 0;
    }

    mem_sz = get_size(mem_tp);
    mem_align = (short)get_type_alignment(MB_KIND(mem_tp));
    // The record's code takes the strictest alignment of its members,
    // TB_ALIGN2 or TB_ALIGN4.
    if (get_type_alignment(MB_KIND(st_tp)) < mem_align) {
        switch (mem_align) {
        case 2:
            MB_RECORD(st_tp)->tbtype =
                (unsigned char)((MB_KIND(st_tp) & ~TB_ALIGN4) | TB_ALIGN2);
            break;
        case 4:
            MB_RECORD(st_tp)->tbtype =
                (unsigned char)((MB_KIND(st_tp) & ~TB_ALIGN2) | TB_ALIGN4);
            break;
        }
    }

    // A union's members all start at 0, and its size is its largest
    // member's.
    if (is_union == 1) {
        if (mem != 0) {
            // The original clears all four fields and then stores each
            // again.
            mem->stbitsz = 0;
            mem->stbitoff = 0;
            mem->ststroff = 0;
            mem->stbitflg = 0;
            mem->ststroff = 0;
            mem->stbitoff = 0;
            if (bf_width == -1) {
                mem->stbitflg = 0;
                mem->stbitsz = 0;
            } else {
                mem->stbitflg = 1;
                mem->stbitsz = (signed char)bf_width;
            }
            if (MB_RECORD(st_tp)->info_08.tbstsize < mem_sz) {
                MB_RECORD(st_tp)->info_08.tbstsize = mem_sz;
            }
        }
    } else {
        // An ordinary member closes any bit-field unit that holds bits, and
        // starts at its type's alignment. A bit-field opens a unit of its
        // type's size, aligned for its type, where none is open. It opens
        // another where the open unit's size differs from its type's, or where
        // it doesn't fit the rest of the open unit. A bit-field that fills its
        // unit closes it.
        if (bf_width == -1) {
            if (mem != 0) {
                mem->stbitflg = 0;
                if (*bit_off_p != 0) {
                    *byte_off_p += *unit_bits_p / 8;
                }
                *byte_off_p +=
                    get_alignment_padding(*byte_off_p, MB_KIND(mem_tp));
                mem->ststroff = *byte_off_p;
                mem->stbitsz = 0;
                mem->stbitoff = 0;
            }
            *byte_off_p += mem_sz;
            *unit_bits_p = 0;
            *bit_off_p = 0;
        } else {
            mem_sz *= 8;
            if (*unit_bits_p == 0) {
                *unit_bits_p = mem_sz;
                *byte_off_p +=
                    get_alignment_padding(*byte_off_p, MB_KIND(mem_tp));
            }
            if (*unit_bits_p != mem_sz) {
                *byte_off_p += *unit_bits_p / 8;
                *bit_off_p = 0;
                *unit_bits_p = mem_sz;
                *byte_off_p +=
                    get_alignment_padding(*byte_off_p, MB_KIND(mem_tp));
            } else if (*bit_off_p + bf_width > mem_sz) {
                *byte_off_p += mem_sz / 8;
                *unit_bits_p = mem_sz;
                *bit_off_p = 0;
            }
            if (mem != 0) {
                mem->stbitflg = 1;
                mem->stbitoff = (signed char)*bit_off_p;
                mem->stbitsz = (signed char)bf_width;
                mem->ststroff = *byte_off_p;
            }
            if (*bit_off_p + bf_width == mem_sz) {
                *byte_off_p += mem_sz / 8;
                *unit_bits_p = 0;
                *bit_off_p = 0;
            } else {
                *bit_off_p += bf_width;
            }
        }
        if (*bit_off_p == 0 && *byte_off_p < 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_MEMBER_END);
    }
}
