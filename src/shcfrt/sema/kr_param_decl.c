// Bind an old-style K&R parameter declaration to its matching entry on the
// function definition's identifier list.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

void SHC_CDECL cat_sarg(shcfrt_proto_arg *prm_list, shcfrt_type *ty,
                        unsigned char sc_flags, shcfrt_decl_name *nm)
{
    short not_found;
    shcfrt_decl_name *listed;
    shcfrt_sym *sym;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_SARG_START);
    }
    if (sm_strdef(ty) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INCOMPLETE_TAG, 0);
        ty = alc_bty(SHCFRT_TYPE_BIT_INT);
    }
    if (sm_voty(ty) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_VOID, 0);
        ty = alc_bty(SHCFRT_TYPE_BIT_INT);
    }
    not_found = -1;
    while (prm_list != 0) {
        listed = prm_list->ptargnp;
        if (compare_sized_strings(listed->name_len, nm->name_len,
                                  listed->name_ptr, nm->name_ptr) == 0) {
            not_found = 0;
            if (prm_list->ptsymep != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_DUPLICATE_PARAMETER, 0);
            } else {
                sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_LOCAL,
                                               nm->name_ptr, nm->name_len, 0);
                if (sym != 0 && sym->vtblokl == PARAM_BLOCK_LEVEL) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_DUPLICATE_PARAMETER, 0);
                } else {
                    sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                     nm->name_ptr, nm->name_len,
                                     SHCFRT_NAME_OBJECT);
#if !defined(_MSC_VER)
                    // Native builds release the identifier list's private
                    // spelling copy and alias the declaration's spelling so
                    // subsequent duplicate checks still match.
                    if ((listed->col_flags & SHCFRT_TOK_HAS_BUCKET) == 0 &&
                        listed->name_ptr != nm->name_ptr) {
                        stock_free(listed->name_ptr);
                        listed->name_ptr = nm->name_ptr;
                    }
#endif
                    sym->vrmode = (sc_flags & SHCFRT_CLASS_BIT_REGISTER)
                                      ? VRMODE_REG_PARAM
                                      : VRMODE_PARAM;
                    if (ty != 0) {
                        sym->vttypep = ty;
                        ty->tbrefcnt++;
                    } else {
                        sym->vttypep = 0;
                    }
                    set_line(sym, nm);
                    sym->vtblokl = PARAM_BLOCK_LEVEL;
                    prm_list->ptsymep = sym;
                    prm_list->pttypep = ty;
                    ty->tbrefcnt++;
                    break;
                }
            }
        }
        prm_list = prm_list->ptnext;
    }
    if (not_found != 0) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_NOT_A_PARAMETER, nm->name_ptr,
                               nm->name_len);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_SARG_END);
    }
}
