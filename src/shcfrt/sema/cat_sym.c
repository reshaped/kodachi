// Enter an object declaration at file or block scope, check redeclarations,
// and apply section, register, and alignment `#pragma` attributes.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

// In R10, #pragma aligndata8 marks only an array of float, at any depth of
// arrays. Any other object reports SHCFRT_MSG_BAD_ALIGNDATA_TYPE, unless
// SHCFRT_DBG_ALL_ALIGN8 is set. R26 and later mark any object.
#if SHC_RELEASE == 5010
#define APPLY_ALIGN8(sym)                                                      \
    do {                                                                       \
        shcfrt_type *elem = (sym)->vttypep;                                    \
        if (elem != 0 && TB_IS_ARRAY(elem->tbtype)) {                          \
            elem = elem->link.next_type;                                       \
            while (elem != 0 && TB_IS_ARRAY(elem->tbtype)) {                   \
                elem = elem->link.next_type;                                   \
            }                                                                  \
            if (elem != 0 && TB_BASE(elem->tbtype) == TB_FLOAT) {              \
                (sym)->vrflag2 |= VR2_ALIGN8;                                  \
            } else if ((g_debug_flags & SHCFRT_DBG_ALL_ALIGN8) == 0) {         \
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,   \
                                     SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);        \
            }                                                                  \
        } else if ((g_debug_flags & SHCFRT_DBG_ALL_ALIGN8) == 0) {             \
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,       \
                                 SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);            \
        }                                                                      \
    } while (0)
#else
#define APPLY_ALIGN8(sym) ((sym)->vrflag2 |= VR2_ALIGN8)
#endif

#if SHC_RELEASE >= 5101
#define APPLY_ALIGN32(sym, name)                                               \
    if (find_pragma_align32_sym((name)->name_ptr, (name)->name_len) != 0 ||    \
        (g_debug_flags & SHCFRT_DBG_ALL_ALIGN32) != 0) {                       \
        (sym)->vrflag3 |= VR3_ALIGN32;                                         \
    }
#else
#define APPLY_ALIGN32(sym, name) ((void)0)
#endif

#define APPLY_ALIGNMENT(sym, name)                                             \
    do {                                                                       \
        if (find_pragma_align8_sym((name)->name_ptr, (name)->name_len) != 0 || \
            (g_debug_flags & SHCFRT_DBG_ALL_ALIGN8) != 0) {                    \
            APPLY_ALIGN8(sym);                                                 \
        }                                                                      \
        APPLY_ALIGN32(sym, name);                                              \
    } while (0)

shcfrt_sym *SHC_CDECL cat_sym(shcfrt_type *tp, signed char scls,
                              shcfrt_decl_name *nm)
{
    shcfrt_sym *sym;
    shcfrt_sym *sym_cur;
    shcfrt_sym *ext_sym;
    shcfrt_pragma_gbr *gbr;
    shcfrt_global_register *pg;
    signed char saved_flag;
    short dup_flag;
    shcfrt_token *tok;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_SYM_START);
    }

    if (sm_strdef(tp) != 0) {
        // VC4.1 builds cat_sym in R10 to R32 only with this copy of
        // g_cur_tok. Without it, R10's cat_sym is 3,151 bytes, not 3,169, and
        // about 300 bytes of R26's to R32's differ.
        tok = g_cur_tok;
        emit_diag_by_file_id(tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INCOMPLETE_TAG, 0);
        tp = alc_bty(SHCFRT_TYPE_BIT_INT);
    }
    if (sm_voty(tp) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_VOID, 0);
        tp = alc_bty(SHCFRT_TYPE_BIT_INT);
    }

    if (g_block_level != 0) {
        if ((scls & SHCFRT_CLASS_BIT_EXTERN) != 0) {
            sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_LOCAL,
                                           nm->name_ptr, nm->name_len, 0);
            sym_cur = sym;
            if (sym != 0 && sym->vrmode == VRMODE_EXTERN) {
                if (sm_ldcl(sym, tp, scls) != 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_TYPE_MISMATCH, 0);
                }
            } else if (sym != 0 && sym->vtblokl == g_block_level) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_REDECLARED, 0);
            } else {
                sym =
                    (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                             nm->name_ptr, nm->name_len, 0);
                if (sym != 0) {
                    if (sym_cur == 0 &&
                        sym->vtnamec != SHCFRT_NAME_ENUMERATOR &&
                        sym->vtnamec != SHCFRT_NAME_TYPEDEF) {
                        if (sm_gdcl(sym, tp, scls) != 0) {
                            emit_diag_by_file_id(g_cur_tok->file_no,
                                                 g_cur_tok->line_no,
                                                 SHCFRT_MSG_TYPE_MISMATCH, 0);
                        }
                    } else if (sym->vrmode == VRMODE_FILE_STATIC ||
                               sym->vtnamec == SHCFRT_NAME_ENUMERATOR ||
                               sym->vtnamec == SHCFRT_NAME_TYPEDEF) {
                        ext_sym = (shcfrt_sym *)lookup_sym(
                            nm->name_hash, SHCFRT_FIND_GLOBAL, nm->name_ptr,
                            nm->name_len, 2);
                        if (ext_sym != 0) {
                            // sm_gdcl clears VR2_HIDDEN on compatible globals,
                            // so preserve the hidden flag across block-scope
                            // extern checks.
                            saved_flag =
                                (signed char)(ext_sym->vrflag2 & VR2_HIDDEN);
                            if (sm_gdcl(ext_sym, tp, scls) != 0) {
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                            }
                            ext_sym->vrflag2 |= saved_flag;
                            sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                             nm->name_ptr, nm->name_len,
                                             SHCFRT_NAME_OBJECT);
                            g_cmn_info->symbol_count--;
                            sym->vrflag2 |= VR2_NO_RECORD;
                            sym->vrsymtno = ext_sym->vrsymtno;
                            set_varl(sym, tp, nm);
                        } else {
                            sym = insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL,
                                             nm->name_ptr, nm->name_len,
                                             SHCFRT_NAME_OBJECT);
                            set_vart(sym, tp, scls, nm);
                            sym->vrflag2 |= VR2_HIDDEN;
                            g_cmn_info->symbol_count--;
                            gbr =
                                find_pragma_gbr_sym(nm->name_ptr, nm->name_len);
                            if (gbr != 0) {
                                if (gbr->mode == 0) {
                                    sym->vrflag2 |= VR2_GBR_BASE;
                                } else if (gbr->mode == 1) {
                                    sym->vrflag2 |= VR2_GBR_BASE1;
                                }
                            }
                            if (find_pragma_abs16_sym(nm->name_ptr,
                                                      nm->name_len) != 0) {
                                sym->vrflag2 |= VR2_ABS16;
                            }
                            pg = find_pragma_greg_sym(nm->name_ptr,
                                                      nm->name_len);
                            if (pg != 0) {
                                if (validate_global_reg_var(sym, pg) != 0) {
                                    sym->vrflag2 |= VR2_GLOBAL_REG;
                                } else {
                                    emit_diag_by_file_id(
                                        g_cur_tok->file_no, g_cur_tok->line_no,
                                        SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                                }
                            }
                            APPLY_ALIGNMENT(sym, nm);
                            sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                             nm->name_ptr, nm->name_len,
                                             SHCFRT_NAME_OBJECT);
                            sym->vrflag2 |= VR2_NO_RECORD;
                            set_varl(sym, tp, nm);
                        }
                    } else {
                        if (sm_gdcl(sym, tp, scls) != 0) {
                            emit_diag_by_file_id(g_cur_tok->file_no,
                                                 g_cur_tok->line_no,
                                                 SHCFRT_MSG_TYPE_MISMATCH, 0);
                        } else {
                            ext_sym = insert_sym(
                                nm->name_hash, SHCFRT_BIND_LOCAL, nm->name_ptr,
                                nm->name_len, SHCFRT_NAME_OBJECT);
                            g_cmn_info->symbol_count--;
                            ext_sym->vrflag2 |= VR2_NO_RECORD;
                            ext_sym->vrsymtno = sym->vrsymtno;
                            set_varl(ext_sym, tp, nm);
                            sym = ext_sym;
                        }
                    }
                } else {
                    ext_sym = (shcfrt_sym *)lookup_sym(
                        nm->name_hash, SHCFRT_FIND_GLOBAL, nm->name_ptr,
                        nm->name_len, 1);
                    if (ext_sym != 0) {
                        if (sm_gdcl(ext_sym, tp, scls) != 0) {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                        }
                        ext_sym->vrflag2 |= VR2_HIDDEN;
                        sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                         nm->name_ptr, nm->name_len,
                                         SHCFRT_NAME_OBJECT);
                        g_cmn_info->symbol_count--;
                        sym->vrflag2 |= VR2_NO_RECORD;
                        sym->vrsymtno = ext_sym->vrsymtno;
                        set_varl(sym, tp, nm);
                    } else {
                        sym = insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL,
                                         nm->name_ptr, nm->name_len,
                                         SHCFRT_NAME_OBJECT);
                        set_vart(sym, tp, scls, nm);
                        sym->vrflag2 |= VR2_HIDDEN;
                        gbr = find_pragma_gbr_sym(nm->name_ptr, nm->name_len);
                        if (gbr != 0) {
                            if (gbr->mode == 0) {
                                sym->vrflag2 |= VR2_GBR_BASE;
                            } else if (gbr->mode == 1) {
                                sym->vrflag2 |= VR2_GBR_BASE1;
                            }
                        }
                        if (find_pragma_abs16_sym(nm->name_ptr, nm->name_len) !=
                            0) {
                            sym->vrflag2 |= VR2_ABS16;
                        }
                        pg = find_pragma_greg_sym(nm->name_ptr, nm->name_len);
                        if (pg != 0) {
                            if (validate_global_reg_var(sym, pg) != 0) {
                                sym->vrflag2 |= VR2_GLOBAL_REG;
                            } else {
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                            }
                        }
                        APPLY_ALIGNMENT(sym, nm);
                        g_cmn_info->symbol_count--;
                        sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL,
                                         nm->name_ptr, nm->name_len,
                                         SHCFRT_NAME_OBJECT);
                        sym->vrflag2 |= VR2_NO_RECORD;
                        set_varl(sym, tp, nm);
                    }
                }
            }
        } else {
            dup_flag = 0;
            sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_LOCAL,
                                           nm->name_ptr, nm->name_len, 0);
            if (sym != 0 && sym->vtblokl == g_block_level) {
                dup_flag = -1;
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_REDECLARED, 0);
            }
            if (dup_flag == 0) {
                sym = insert_sym(nm->name_hash, SHCFRT_BIND_LOCAL, nm->name_ptr,
                                 nm->name_len, SHCFRT_NAME_OBJECT);
                set_vart(sym, tp, scls, nm);
                if ((scls & SHCFRT_CLASS_BIT_STATIC) != 0) {
                    gbr = find_pragma_gbr_sym(nm->name_ptr, nm->name_len);
                    if (gbr != 0) {
                        if (gbr->mode == 0) {
                            sym->vrflag2 |= VR2_GBR_BASE;
                        } else if (gbr->mode == 1) {
                            sym->vrflag2 |= VR2_GBR_BASE1;
                        }
                    } else if ((g_debug_flags & SHCFRT_DBG_ALL_GBR_BASE) != 0) {
                        sym->vrflag2 |= VR2_GBR_BASE;
                    } else if ((g_debug_flags & SHCFRT_DBG_ALL_GBR_BASE1) !=
                               0) {
                        sym->vrflag2 |= VR2_GBR_BASE1;
                    }
                    if (find_pragma_abs16_sym(nm->name_ptr, nm->name_len) !=
                        0) {
                        sym->vrflag2 |= VR2_ABS16;
                    }
                    APPLY_ALIGNMENT(sym, nm);
                }
                g_scope_sym_heads[g_block_level]++;
            }
        }
    } else {
        sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                       nm->name_ptr, nm->name_len, 0);
        if (sym != 0) {
            if (sym->vtnamec == SHCFRT_NAME_ENUMERATOR ||
                sym->vtnamec == SHCFRT_NAME_TYPEDEF) {
                // VC4.1 builds R10's cat_sym only with line_no read through
                // this copy. Without it, cat_sym is 3,151 bytes, not
                // 3,169.
                tok = g_cur_tok;
                emit_diag_by_file_id(g_cur_tok->file_no, tok->line_no,
                                     SHCFRT_MSG_REDECLARED, 0);
            } else if (sm_gdcl(sym, tp, scls) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TYPE_MISMATCH, 0);
            }
        } else {
            sym = (shcfrt_sym *)lookup_sym(nm->name_hash, SHCFRT_FIND_GLOBAL,
                                           nm->name_ptr, nm->name_len, 1);
            if (sym != 0) {
                if (sm_ecnct(sym, scls) != 0) {
                    if (sm_gdcl(sym, tp, scls) != 0) {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                    }
                    rst_vart(sym, tp, scls);
                } else {
                    sym = insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL,
                                     nm->name_ptr, nm->name_len,
                                     SHCFRT_NAME_OBJECT);
                    set_vart(sym, tp, scls, nm);
                    gbr = find_pragma_gbr_sym(nm->name_ptr, nm->name_len);
                    if (gbr != 0) {
                        if (gbr->mode == 0) {
                            sym->vrflag2 |= VR2_GBR_BASE;
                        } else if (gbr->mode == 1) {
                            sym->vrflag2 |= VR2_GBR_BASE1;
                        }
                    } else if ((g_debug_flags & SHCFRT_DBG_ALL_GBR_BASE) != 0 &&
                               (scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
                        sym->vrflag2 |= VR2_GBR_BASE;
                    } else if ((g_debug_flags & SHCFRT_DBG_ALL_GBR_BASE1) !=
                                   0 &&
                               (scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
                        sym->vrflag2 |= VR2_GBR_BASE1;
                    }
                    if (find_pragma_abs16_sym(nm->name_ptr, nm->name_len) !=
                        0) {
                        sym->vrflag2 |= VR2_ABS16;
                    }
                    if (find_pragma_greg_sym(nm->name_ptr, nm->name_len) != 0) {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                    }
                    APPLY_ALIGNMENT(sym, nm);
                }
            } else {
                sym =
                    insert_sym(nm->name_hash, SHCFRT_BIND_GLOBAL, nm->name_ptr,
                               nm->name_len, SHCFRT_NAME_OBJECT);
                set_vart(sym, tp, scls, nm);
                gbr = find_pragma_gbr_sym(nm->name_ptr, nm->name_len);
                if (gbr != 0) {
                    if (gbr->mode == 0) {
                        sym->vrflag2 |= VR2_GBR_BASE;
                    } else if (gbr->mode == 1) {
                        sym->vrflag2 |= VR2_GBR_BASE1;
                    }
                } else if ((g_debug_flags & SHCFRT_DBG_ALL_GBR_BASE) != 0 &&
                           (scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
                    sym->vrflag2 |= VR2_GBR_BASE;
                } else if ((g_debug_flags & SHCFRT_DBG_ALL_GBR_BASE1) != 0 &&
                           (scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
                    sym->vrflag2 |= VR2_GBR_BASE1;
                }
                if (find_pragma_abs16_sym(nm->name_ptr, nm->name_len) != 0) {
                    sym->vrflag2 |= VR2_ABS16;
                }
                pg = find_pragma_greg_sym(nm->name_ptr, nm->name_len);
                if (pg != 0) {
                    if (validate_global_reg_var(sym, pg) != 0) {
                        sym->vrflag2 |= VR2_GLOBAL_REG;
                    } else {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                    }
                }
                APPLY_ALIGNMENT(sym, nm);
            }
        }
        // Non-extern file-scope object declarations reject function pragmas
        // targeting the same identifier.
        if ((scls & SHCFRT_CLASS_BIT_EXTERN) == 0) {
            if (find_pragma_intr_sym(nm->name_ptr, nm->name_len) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_INTERRUPT_TYPE, 0);
            }
            if (find_pragma_inline_sym(nm->name_ptr, nm->name_len) != 0 ||
                find_pragma_inlasm_sym(nm->name_ptr, nm->name_len) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_INLINE_TYPE, 0);
            }
            if (find_pragma_attr_sym(nm->name_ptr, nm->name_len) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_REGSAVE_TYPE, 0);
            }
        }
    }

    set_line(sym, nm);

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_SYM_END);
    }
    return sym;
}
