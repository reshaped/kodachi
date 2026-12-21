// Enter a function declaration at file or block scope and reconcile it with
// any visible or block-promoted prior declaration of the same identifier.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

shcfrt_sym *SHC_CDECL cat_prot(shcfrt_type *tp, signed char scls,
                               shcfrt_decl_name *nm)
{
    shcfrt_sym *sym;
    shcfrt_sym *sym_cur;
    shcfrt_sym *ext_sym;
    shcfrt_sym *new_sym;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_PROT_START);
    }

    if (g_block_level != 0) {
        if (scls != 0 && (scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
            emit_diag_by_file_id(nm->file_no, nm->line_no,
                                 SHCFRT_MSG_BAD_FUNCTION_DECL, 0);
            scls = SHCFRT_CLASS_BIT_EXTERN;
        }
        sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_LOCAL,
                                       nm->name_ptr, nm->name_len, 0);
        sym_cur = sym;
        if (sym != 0 && sym->vrmode == VRMODE_EXTERN) {
            if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                if (sm_protd(tp, sym->vttypep) != 0) {
                    emit_diag_with_len_str(
                        nm->file_no, nm->line_no, SHCFRT_MSG_PROTOTYPE_MISMATCH,
                        sym->vtnamsp->name_ptr, sym->vtnamsp->name_len);
                }
            } else {
                emit_diag_by_file_id(nm->file_no, nm->line_no,
                                     SHCFRT_MSG_TYPE_MISMATCH, 0);
            }
        } else if (sym != 0 && sym->vtblokl == g_block_level) {
            emit_diag_by_file_id(nm->file_no, nm->line_no,
                                 SHCFRT_MSG_REDECLARED, 0);
        } else {
            sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                           nm->name_ptr, nm->name_len, 0);
            if (sym != 0 && sym->vrmode == VRMODE_EXTERN) {
                if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                    if (sm_protd(tp, sym->vttypep) != 0) {
                        emit_diag_with_len_str(nm->file_no, nm->line_no,
                                               SHCFRT_MSG_PROTOTYPE_MISMATCH,
                                               sym->vtnamsp->name_ptr,
                                               sym->vtnamsp->name_len);
                    } else if (sym_cur != 0) {
                        // An outer block local hides the file-scope symbol, so
                        // bind a local alias sharing the global symbol ID.
                        new_sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                             nm->name_ptr, nm->name_len,
                                             SHCFRT_NAME_UNDEFINED_FUNCTION);
                        g_cmn_info->symbol_count--;
                        new_sym->vrsymtno = sym->vrsymtno;
                        set_prtl(new_sym, tp, scls, nm);
                        sym = new_sym;
                    }
                } else {
                    emit_diag_by_file_id(nm->file_no, nm->line_no,
                                         SHCFRT_MSG_TYPE_MISMATCH, 0);
                }
            } else if (sym != 0) {
                if ((sym_cur != 0 && sym->vrmode == VRMODE_FILE_STATIC) ||
                    sym->vtnamec == SHCFRT_NAME_ENUMERATOR ||
                    sym->vtnamec == SHCFRT_NAME_TYPEDEF) {
                    // When the visible file-scope symbol is a typedef, an
                    // enumerator, or a file-scope static shadowed by an outer
                    // local, connect to an existing external symbol (mode 2)
                    // or create a hidden global to supply the symbol ID.
                    ext_sym = (shcfrt_sym *)lookup_sym(
                        nm->name_hash, SHCFRT_FIND_GLOBAL, nm->name_ptr,
                        nm->name_len, 2);
                    if (ext_sym != 0) {
                        if (ext_sym->vtnamec ==
                            SHCFRT_NAME_UNDEFINED_FUNCTION) {
                            if (sm_protd(tp, ext_sym->vttypep) != 0) {
                                emit_diag_by_file_id(
                                    nm->file_no, nm->line_no,
                                    SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                            }
                        } else {
                            emit_diag_by_file_id(
                                nm->file_no, nm->line_no,
                                SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                        }
                        sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                         nm->name_ptr, nm->name_len,
                                         SHCFRT_NAME_UNDEFINED_FUNCTION);
                        g_cmn_info->symbol_count--;
                        sym->vrsymtno = ext_sym->vrsymtno;
                        set_prtl(sym, tp, scls, nm);
                    } else {
                        sym = insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL,
                                         nm->name_ptr, nm->name_len,
                                         SHCFRT_NAME_UNDEFINED_FUNCTION);
                        set_prtg(sym, tp, scls, nm);
                        sym->vrflag2 |= VR2_HIDDEN;
                        g_cmn_info->symbol_count--;
                        sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                         nm->name_ptr, nm->name_len,
                                         SHCFRT_NAME_UNDEFINED_FUNCTION);
                        set_prtl(sym, tp, scls, nm);
                    }
                } else if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION) {
                    // Merge prototype information onto a defined or static
                    // function that lacked a prototype.
                    if (sm_protf(tp, sym->vttypep) != 0) {
                        emit_diag_with_len_str(nm->file_no, nm->line_no,
                                               SHCFRT_MSG_PROTOTYPE_MISMATCH,
                                               sym->vtnamsp->name_ptr,
                                               sym->vtnamsp->name_len);
                    } else {
                        if ((sym->vttypep->info_08.fn.tbfunflg &
                             FN_PROTOTYPE) == 0 &&
                            (tp->info_08.fn.tbfunflg & FN_PROTOTYPE) != 0) {
                            sym->vttypep->info_08.fn.tbfunflg |=
                                (signed char)(tp->info_08.fn.tbfunflg &
                                              FN_PROTOTYPE);
                            if (sym->vttypep->info_0c.proto_args == 0) {
                                sym->vttypep->info_0c.proto_args =
                                    cpy_prtls(tp->info_0c.proto_args);
                                sym->vttypep->info_08.fn.tbargno =
                                    tp->info_08.fn.tbargno;
                            }
                            sym->vttypep->info_08.fn.tbpargno =
                                tp->info_08.fn.tbpargno;
                        }
                        if (sym_cur != 0) {
                            new_sym = insert_sym(
                                nm->name_hash, SHCFRT_BIND_LOCAL, nm->name_ptr,
                                nm->name_len, SHCFRT_NAME_UNDEFINED_FUNCTION);
                            g_cmn_info->symbol_count--;
                            new_sym->vrsymtno = sym->vrsymtno;
                            set_prtl(new_sym, sym->vttypep, scls, nm);
                            sym = new_sym;
                        }
                    }
                } else {
                    emit_diag_by_file_id(nm->file_no, nm->line_no,
                                         SHCFRT_MSG_TYPE_MISMATCH, 0);
                }
            } else {
                ext_sym =
                    (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                             nm->name_ptr, nm->name_len, 1);
                if (ext_sym != 0) {
                    if (ext_sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                        if (sm_protd(tp, ext_sym->vttypep) != 0) {
                            emit_diag_by_file_id(
                                nm->file_no, nm->line_no,
                                SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                        }
                    } else {
                        emit_diag_by_file_id(nm->file_no, nm->line_no,
                                             SHCFRT_MSG_HIDDEN_TYPE_MISMATCH,
                                             0);
                    }
                    sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                     nm->name_ptr, nm->name_len,
                                     SHCFRT_NAME_UNDEFINED_FUNCTION);
                    g_cmn_info->symbol_count--;
                    sym->vrsymtno = ext_sym->vrsymtno;
                    set_prtl(sym, tp, scls, nm);
                } else {
                    sym = insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL,
                                     nm->name_ptr, nm->name_len,
                                     SHCFRT_NAME_UNDEFINED_FUNCTION);
                    set_prtg(sym, tp, scls, nm);
                    sym->vrflag2 |= VR2_HIDDEN;
                    g_cmn_info->symbol_count--;
                    sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                     nm->name_ptr, nm->name_len,
                                     SHCFRT_NAME_UNDEFINED_FUNCTION);
                    set_prtl(sym, tp, scls, nm);
                }
            }
        }
    } else {
        sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                       nm->name_ptr, nm->name_len, 0);
        if (sym != 0) {
            if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                if (sm_protd(tp, sym->vttypep) != 0) {
                    emit_diag_with_len_str(
                        nm->file_no, nm->line_no, SHCFRT_MSG_PROTOTYPE_MISMATCH,
                        sym->vtnamsp->name_ptr, sym->vtnamsp->name_len);
                }
            } else if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION) {
                // A typedef of function type passes this test too, and takes
                // the declaration's prototype without a report.
                if (sm_protf(tp, sym->vttypep) != 0) {
                    emit_diag_with_len_str(
                        nm->file_no, nm->line_no, SHCFRT_MSG_PROTOTYPE_MISMATCH,
                        sym->vtnamsp->name_ptr, sym->vtnamsp->name_len);
                } else {
                    if ((sym->vttypep->info_08.fn.tbfunflg & FN_PROTOTYPE) ==
                            0 &&
                        (tp->info_08.fn.tbfunflg & FN_PROTOTYPE) != 0) {
                        sym->vttypep->info_08.fn.tbfunflg |=
                            (signed char)(tp->info_08.fn.tbfunflg &
                                          FN_PROTOTYPE);
                        if (sym->vttypep->info_0c.proto_args == 0) {
                            sym->vttypep->info_0c.proto_args =
                                cpy_prtls(tp->info_0c.proto_args);
                            sym->vttypep->info_08.fn.tbargno =
                                tp->info_08.fn.tbargno;
                        }
                        sym->vttypep->info_08.fn.tbpargno =
                            tp->info_08.fn.tbpargno;
                    }
                }
            } else {
                emit_diag_by_file_id(nm->file_no, nm->line_no,
                                     SHCFRT_MSG_TYPE_MISMATCH, 0);
            }
        } else {
            sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                           nm->name_ptr, nm->name_len, 1);
            if (sym != 0) {
                if (sm_ecnct(sym, scls) != 0) {
                    if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                        if (sm_protd(tp, sym->vttypep) != 0) {
                            emit_diag_by_file_id(
                                nm->file_no, nm->line_no,
                                SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                            rst_prtg(sym, tp, scls, nm);
                        } else {
                            sym->vrflag2 &= ~VR2_HIDDEN;
                        }
                    } else {
                        emit_diag_by_file_id(nm->file_no, nm->line_no,
                                             SHCFRT_MSG_HIDDEN_TYPE_MISMATCH,
                                             0);
                        rst_prtg(sym, tp, scls, nm);
                    }
                } else {
                    sym = insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL,
                                     nm->name_ptr, nm->name_len,
                                     SHCFRT_NAME_UNDEFINED_FUNCTION);
                    set_prtg(sym, tp, scls, nm);
                }
            } else {
                sym =
                    insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL, nm->name_ptr,
                               nm->name_len, SHCFRT_NAME_UNDEFINED_FUNCTION);
                set_prtg(sym, tp, scls, nm);
            }
        }
    }

    set_line(sym, nm);

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_PROT_END);
    }
    return sym;
}
