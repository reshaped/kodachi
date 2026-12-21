// Enter synthetic aggregate-initializer statics, typedefs, struct/union/enum
// tags, function definitions, and enumerators into the symbol table.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#define DUMMY_NAME_LEN 8

short SHC_CDECL cat_dsym(shcfrt_type *tp, shcfrt_sym **sym_out)
{
    char *name;
    int hash;
    shcfrt_sym *sym;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_DSYM_START);
    }
    g_dummy_sym_seq++;
    name = mk_dnm(g_dummy_sym_seq);
    hash = hash_ident_name(name, DUMMY_NAME_LEN);
    if (g_block_level != 0) {
        sym = insert_sym(hash, SHCFRT_BIND_LOCAL, name, DUMMY_NAME_LEN,
                         SHCFRT_NAME_OBJECT);
        sym->vrflag = VR_INITIALIZED;
        SHCFRT_SECTION_NO(sym) = g_cur_secno;
        if (tp != 0) {
            sym->vttypep = tp;
            tp->tbrefcnt++;
        } else {
            sym->vttypep = 0;
        }
        sym->vrflag2 = 0;
        sym->vrmode = VRMODE_BLOCK_STATIC;
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        sym->vrintrno = (short)g_cmn_info->label_count;
#if SHC_RELEASE >= 5031
        // In R31 and later the .sym writer reports SHCFRT_MSG_UNUSED_VARIABLE
        // for a block's object without VR3_USED. A block's dummy takes the
        // bit, which no expression would give it.
        sym->vrflag3 |= VR3_USED;
#endif
        g_scope_sym_heads[g_block_level]++;
    } else {
        sym = insert_sym(hash, SHCFRT_BIND_GLOBAL, name, DUMMY_NAME_LEN,
                         SHCFRT_NAME_OBJECT);
        sym->vrflag = VR_INITIALIZED;
        SHCFRT_SECTION_NO(sym) = g_cur_secno;
        if (tp != 0) {
            sym->vttypep = tp;
            tp->tbrefcnt++;
        } else {
            sym->vttypep = 0;
        }
        sym->vrflag2 = 0;
        sym->vrmode = VRMODE_BLOCK_STATIC;
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        sym->vrintrno = (short)g_cmn_info->label_count;
    }
    *sym_out = sym;
    set_line(sym, 0);
    sym->vtdoutf &= (signed char)~VT_OUTPUT;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_DSYM_END);
        dump_symbol_entry(sym, "cat_dsym");
    }
    return sym->vrsymtno;
}

shcfrt_sym *SHC_CDECL cat_tpdef(shcfrt_type *tp, shcfrt_decl_name *nb)
{
    shcfrt_sym *sym;
    short dup;
#if SHC_RELEASE >= 5031
    shcfrt_type *copy;
#endif

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_TPDEF_START);
    }
    if (g_block_level != 0) {
        dup = 0;
        sym = (shcfrt_sym *)lookup_sym(nb->name_hash, SHCFRT_FIND_LOCAL,
                                       nb->name_ptr, nb->name_len, 0);
        if (sym != 0 && sym->vtblokl == g_block_level) {
            dup = -1;
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_REDECLARED, 0);
        }
        if (dup == 0) {
            sym = insert_sym(nb->name_hash, SHCFRT_BIND_LOCAL, nb->name_ptr,
                             nb->name_len, SHCFRT_NAME_TYPEDEF);
            if (tp != 0) {
                sym->vttypep = tp;
                tp->tbrefcnt++;
            } else {
                sym->vttypep = 0;
            }
            g_scope_sym_heads[g_block_level]++;
        }
    } else {
        sym = (shcfrt_sym *)lookup_sym(nb->name_hash, SHCFRT_FIND_GLOBAL,
                                       nb->name_ptr, nb->name_len, 0);
        if (sym != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_REDECLARED, 0);
        } else {
            sym = insert_sym(nb->name_hash, SHCFRT_BIND_GLOBAL, nb->name_ptr,
                             nb->name_len, SHCFRT_NAME_TYPEDEF);
            if (tp != 0) {
                sym->vttypep = tp;
                tp->tbrefcnt++;
            } else {
                sym->vttypep = 0;
            }
        }
        if (find_pragma_intr_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_INTERRUPT_TYPE, 0);
        }
        if (find_pragma_inline_sym(nb->name_ptr, nb->name_len) != 0 ||
            find_pragma_inlasm_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_INLINE_TYPE, 0);
        }
        if (find_pragma_abs16_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_ABS16_TYPE, 0);
        }
        if (find_pragma_attr_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_REGSAVE_TYPE, 0);
        }
        if (find_pragma_gbr_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_GBR_BASE_TYPE, 0);
        }
        if (find_pragma_greg_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_GBR_BASE_TYPE, 0);
        }
        if (find_pragma_align8_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);
        }
#if SHC_RELEASE >= 5101
        if (find_pragma_align32_sym(nb->name_ptr, nb->name_len) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);
        }
#endif
    }
    set_line(sym, nb);
    // After SHCFRT_MSG_REDECLARED, sym is the earlier binding. An object's
    // data_1c holds its section, which the copy overwrites.
#if SHC_RELEASE >= 5031
    copy = sym->vttypep;
    if (copy != 0) {
        copy = copy_type_for_alias(copy);
        copy->typedef_sym = sym;
        copy->tbflag &= (signed char)~(TF_TYPEDEF_CONST | TF_TYPEDEF_VOLATILE);
        sym->data_1c.typedef_type = copy;
        copy->tbrefcnt++;
    } else {
        sym->data_1c.typedef_type = 0;
    }
#endif
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_TPDEF_END);
    }
    return sym;
}

shcfrt_sym *SHC_CDECL cat_tag(shcfrt_type *tp, shcfrt_decl_name *nb,
                              short tag_kind)
{
    shcfrt_sym *sym;
    char *name;
    int hash;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_TAG_START);
    }
    if (nb != 0) {
        sym = insert_sym(nb->name_hash,
                         (g_block_level != 0) ? SHCFRT_BIND_LOCAL
                                              : SHCFRT_BIND_GLOBAL,
                         nb->name_ptr, nb->name_len, SHCFRT_NAME_TAG);
        sym->vrflag = 0;
    } else {
        g_dummy_sym_seq++;
        name = mk_dnm(g_dummy_sym_seq);
        hash = hash_ident_name(name, DUMMY_NAME_LEN);
        sym = insert_sym(
            hash, (g_block_level != 0) ? SHCFRT_BIND_LOCAL : SHCFRT_BIND_GLOBAL,
            name, DUMMY_NAME_LEN, SHCFRT_NAME_TAG);
        sym->vrflag = VR_UNNAMED;
    }
    sym->vrintrno = tag_kind;
#if SHC_RELEASE >= 5031
    if (TB_IS_RECORD(tp->tbtype)) {
        resolve_struct_type(tp)->info_0c.tbsymptr = sym;
    } else {
        resolve_enum_type(tp)->info_0c.tbsymptr = sym;
    }
#else
    // Both branches store the same field. The originals test the kind first.
    // With a single store, VC4.1 emits 219 bytes instead of 233.
    if (TB_IS_RECORD(tp->tbtype)) {
        tp->info_0c.tbsymptr = sym;
    } else {
        tp->info_0c.tbsymptr = sym;
    }
#endif
    if (tp != 0) {
        sym->vttypep = tp;
        tp->tbrefcnt++;
    } else {
        sym->vttypep = 0;
    }
    set_line(sym, nb);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_TAG_END);
    }
    return sym;
}

shcfrt_sym *SHC_CDECL cat_func(shcfrt_type *tp, signed char scls,
                               shcfrt_decl_name *nb)
{
    shcfrt_sym *sym;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_FUNC_START);
    }
#if SHC_RELEASE < 5031
    g_func_count++;
    if (g_func_count > SHCFRT_MAX_FUNC_DEFS) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_TOO_MANY_FUNCTIONS, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif
    if (sm_strdef(tp) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INCOMPLETE_TAG, 0);
        tp = alc_bty(SHCFRT_TYPE_BIT_INT);
    }
    sym = (shcfrt_sym *)lookup_sym(nb->name_hash, SHCFRT_FIND_GLOBAL,
                                   nb->name_ptr, nb->name_len, 0);
    if (sym != 0) {
        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
            stock_printf(TRACE_CATALOG_RULE);
            stock_printf(TRACE_CAT_FUNC_FIRST);
            stock_printf(TRACE_CATALOG_RULE);
        }
        if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
            if (sm_protf(sym->vttypep, tp) != 0) {
                emit_diag_with_len_str(
                    nb->file_no, nb->line_no, SHCFRT_MSG_PROTOTYPE_MISMATCH,
                    sym->vtnamsp->name_ptr, sym->vtnamsp->name_len);
                sym->vttypep->info_08.fn.tbpargno = 0;
            }
            rst_fnct(sym, tp, scls);
        } else {
            emit_diag_by_file_id(nb->file_no, nb->line_no,
                                 SHCFRT_MSG_TYPE_MISMATCH, 0);
        }
    } else {
        sym = (shcfrt_sym *)lookup_sym(nb->name_hash, SHCFRT_FIND_GLOBAL,
                                       nb->name_ptr, nb->name_len, 1);
        if (sym != 0) {
            if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                stock_printf(TRACE_CATALOG_RULE);
                stock_printf(TRACE_CAT_FUNC_SECOND);
                stock_printf(TRACE_CATALOG_RULE);
            }
            if (sm_ecnct(sym, scls) != 0) {
                if (sym->vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                    if (sm_protf(sym->vttypep, tp) != 0) {
                        emit_diag_by_file_id(nb->file_no, nb->line_no,
                                             SHCFRT_MSG_HIDDEN_TYPE_MISMATCH,
                                             0);
                        sym->vttypep->info_08.fn.tbpargno = 0;
                    }
                    rst_fnct(sym, tp, scls);
                } else {
                    // An object's type is no function's. For one of basic
                    // type, this store lands in its g_static_btyp_pool entry.
                    // On Windows the entries are short, so it overwrites the
                    // next entry's tbtype.
                    emit_diag_by_file_id(nb->file_no, nb->line_no,
                                         SHCFRT_MSG_HIDDEN_TYPE_MISMATCH, 0);
                    sym->vttypep->info_08.fn.tbpargno = 0;
                    rst_fnct(sym, tp, scls);
                }
            } else {
                sym =
                    insert_sym(nb->name_hash, SHCFRT_BIND_GLOBAL, nb->name_ptr,
                               nb->name_len, SHCFRT_NAME_OBJECT);
                set_fnct(sym, tp, scls, nb);
            }
        } else {
            sym = insert_sym(nb->name_hash, SHCFRT_BIND_GLOBAL, nb->name_ptr,
                             nb->name_len, SHCFRT_NAME_OBJECT);
            set_fnct(sym, tp, scls, nb);
        }
    }
    if (find_pragma_intr_sym(nb->name_ptr, nb->name_len) != 0 &&
        sm_protf(g_intr_func_type, tp) != 0) {
        emit_diag_by_file_id(nb->file_no, nb->line_no,
                             SHCFRT_MSG_BAD_INTERRUPT_TYPE, 0);
    }
    if (find_pragma_gbr_sym(nb->name_ptr, nb->name_len) != 0) {
        emit_diag_by_file_id(nb->file_no, nb->line_no,
                             SHCFRT_MSG_BAD_GBR_BASE_TYPE, 0);
    }
    if (find_pragma_greg_sym(nb->name_ptr, nb->name_len) != 0) {
        emit_diag_by_file_id(nb->file_no, nb->line_no,
                             SHCFRT_MSG_BAD_GBR_BASE_TYPE, 0);
    }
    if (find_pragma_align8_sym(nb->name_ptr, nb->name_len) != 0) {
        emit_diag_by_file_id(nb->file_no, nb->line_no,
                             SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);
    }
#if SHC_RELEASE >= 5101
    if (find_pragma_align32_sym(nb->name_ptr, nb->name_len) != 0) {
        emit_diag_by_file_id(nb->file_no, nb->line_no,
                             SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);
    }
#endif
    if (sym != 0) {
        g_cur_func_sym = sym;
    }
    set_line(sym, nb);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_FUNC_END);
    }
    return sym;
}

shcfrt_enum_sym *SHC_CDECL cat_enum(shcfrt_type *tp, shcfrt_decl_name *name)
{
    shcfrt_sym *previous;
    shcfrt_identifier *entry;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_ENUM_START);
    }
    previous = (shcfrt_sym *)lookup_sym(name->name_hash,
                                        SHCFRT_FIND_LOCAL | SHCFRT_FIND_GLOBAL,
                                        name->name_ptr, name->name_len, 0);
    if (previous != 0 && previous->vtblokl == g_block_level) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_REDECLARED, 0);
    }
    if (find_pragma_intr_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_INTERRUPT_TYPE, 0);
    }
    if ((find_pragma_inline_sym(name->name_ptr, name->name_len) != 0 ||
         find_pragma_inlasm_sym(name->name_ptr, name->name_len) != 0) &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_INLINE_TYPE, 0);
    }
    if (find_pragma_abs16_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ABS16_TYPE, 0);
    }
    if (find_pragma_attr_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_REGSAVE_TYPE, 0);
    }
    if (find_pragma_gbr_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_GBR_BASE_TYPE, 0);
    }
    if (find_pragma_greg_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_GBR_BASE_TYPE, 0);
    }
    if (find_pragma_align8_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);
    }
#if SHC_RELEASE >= 5101
    if (find_pragma_align32_sym(name->name_ptr, name->name_len) != 0 &&
        g_block_level == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ALIGNDATA_TYPE, 0);
    }
#endif
    entry = insert_sym(name->name_hash,
                       (g_block_level != 0) ? SHCFRT_BIND_LOCAL
                                            : SHCFRT_BIND_GLOBAL,
                       name->name_ptr, name->name_len, SHCFRT_NAME_ENUMERATOR);
    if (tp != 0) {
        entry->enumerator.emtypep = tp;
        tp->tbrefcnt++;
    } else {
        entry->enumerator.emtypep = 0;
    }
    set_line(&entry->object, name);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CAT_ENUM_END);
    }
    return &entry->enumerator;
}
