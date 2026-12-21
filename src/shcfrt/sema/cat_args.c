// Bind a function definition's formal parameters as local symbols in its
// outermost parameter block scope (block level 1).
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

shcfrt_type *SHC_CDECL cat_args(shcfrt_type *fn_tp)
{
    // VC4.1 builds cat_args in R10 to R32 only with cur declared. Without it,
    // sym and prm take other registers.
    shcfrt_token *cur;
    shcfrt_decl_name *nm;
    shcfrt_sym *sym;
    shcfrt_proto_arg *prm;
    shcfrt_proto_arg *prev_prm;
    shcfrt_proto_arg *next_prm;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_ARGS_START);
    }

    sym = 0;
    prev_prm = 0;
    prm = fn_tp->info_0c.proto_args;
    while (prm != 0) {
        // chg_prot frees prm while leaving its saved name record for fre_name
        // at the end of the iteration.
        next_prm = prm->ptnext;
        nm = prm->ptargnp;
        if (prm->ptargnp == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_UNNAMED_PARAMETER, 0);
            if (prev_prm != 0) {
                prev_prm->ptnext = chg_prot(fn_tp, prm);
            } else {
                fn_tp->info_0c.proto_args = chg_prot(fn_tp, prm);
            }
            prm = 0;
        } else {
            if (prm->pttypep == 0) {
                prm->pttypep = alc_bty(SHCFRT_TYPE_BIT_INT);
            } else if (sm_strdef(prm->pttypep) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_INCOMPLETE_TAG, 0);
                prm->pttypep = alc_bty(SHCFRT_TYPE_BIT_INT);
            }
            if (prm->ptsymep == 0 && TB_BASE(prm->pttypep->tbtype) != TB_VOID) {
                if (prm->ptargnp->name_len == 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_UNNAMED_PARAMETER, 0);
                    if (prev_prm != 0) {
                        prev_prm->ptnext = chg_prot(fn_tp, prm);
                        prm = 0;
                    } else {
                        fn_tp->info_0c.proto_args = chg_prot(fn_tp, prm);
                        prm = 0;
                    }
                } else {
                    sym = (shcfrt_sym *)lookup_sym(
                        prm->ptargnp->name_hash, SHCFRT_FIND_LOCAL,
                        prm->ptargnp->name_ptr, prm->ptargnp->name_len, 0);
                    if (sym != 0) {
                        if (sym->vtblokl == PARAM_BLOCK_LEVEL) {
                            cur = g_cur_tok;
                            emit_diag_by_file_id(
                                cur->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_DUPLICATE_PARAMETER, 0);
                            if (prev_prm != 0) {
                                prev_prm->ptnext = chg_prot(fn_tp, prm);
                                prm = 0;
                            } else {
                                fn_tp->info_0c.proto_args =
                                    chg_prot(fn_tp, prm);
                                prm = 0;
                            }
                        } else {
                            sym = insert_sym(
                                prm->ptargnp->name_hash, SHCFRT_BIND_LOCAL,
                                prm->ptargnp->name_ptr, prm->ptargnp->name_len,
                                SHCFRT_NAME_OBJECT);
                            sym->vrmode = prm->ptstrgc;
                            if (prm->pttypep != 0) {
                                sym->vttypep = prm->pttypep;
                                sym->vttypep->tbrefcnt++;
                            } else {
                                sym->vttypep = 0;
                            }
                            set_line(sym, prm->ptargnp);
                            sym->vtblokl = PARAM_BLOCK_LEVEL;
                            prm->ptsymep = sym;
                        }
                    } else {
                        sym = insert_sym(
                            prm->ptargnp->name_hash, SHCFRT_BIND_LOCAL,
                            prm->ptargnp->name_ptr, prm->ptargnp->name_len,
                            SHCFRT_NAME_OBJECT);
                        sym->vrmode = prm->ptstrgc;
                        if (prm->pttypep != 0) {
                            sym->vttypep = prm->pttypep;
                            sym->vttypep->tbrefcnt++;
                        } else {
                            sym->vttypep = 0;
                        }
                        set_line(sym, prm->ptargnp);
                        sym->vtblokl = PARAM_BLOCK_LEVEL;
                        prm->ptsymep = sym;
                    }
                }
            }
            if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                dump_symbol_entry(sym, "cat_args()");
            }
            fre_name(nm, 1);
            if (prm != 0) {
                prm->ptargnp = 0;
            }
        }
        if (prm != 0) {
            prev_prm = prm;
        }
        prm = next_prm;
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_ARGS_END);
    }
    return fn_tp;
}
