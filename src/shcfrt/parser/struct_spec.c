// Parse a struct or union specifier and lay out its members.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#if SHC_RELEASE >= 5031
#define SD_MEMBERS(t) get_struct_members(t)
#define SD_SIZE(t) (resolve_struct_type(t)->info_08.tbstsize)
#define SD_KIND(t) effective_type(t)
#else
#define SD_MEMBERS(t) ((t)->link.members)
#define SD_SIZE(t) ((t)->info_08.tbstsize)
#define SD_KIND(t) ((signed char)(t)->tbtype)
#endif

shcfrt_type *SHC_CDECL storunspec(short *out_has_tag)
{
    short tysp_flags;
    short tag_kind;
    short tag_level;
    shcfrt_sym *tag_sym;
    int byte_off;
    shcfrt_decl_name *tag_nm_ptr;
    int bit_off;
    int unit_bits;
    shcfrt_decl_name nm;
    short has_tag;
    shcfrt_type *tp;
    short err;
    short is_union;
    shcfrt_type *mem_base;
#if SHC_RELEASE < 5031
    shcfrt_sym *def_sym;
#endif

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_STORUNSPEC_START);
    }
    tag_nm_ptr = 0;
    tp = 0;
    has_tag = 0;
    tag_sym = 0;
    is_union = (short)((g_cur_tok->type_spec == SHCFRT_SPEC_STRUCT) ? 0 : 1);
    next_parser_tok();

    if (g_cur_tok->kind == 0 && g_cur_tok->delim_kind != SHCFRT_LBRACE) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        skp_tk(0, SHCFRT_DELIM_SEMICOLON);
        g_decl_syntax_err = 1;
    } else {
        err = 0;
        if (g_cur_tok->kind != 0) {
            has_tag = 1;
            *out_has_tag = 1;
            mk_nmblk(&nm);
            tag_nm_ptr = &nm;
            next_parser_tok();
            tp = sr_tag(&tag_kind, &nm, &tag_level);
            // The kind is tested only against this block's tags, so an outer
            // scope's tag followed by neither '{' nor ';' is reused, whatever
            // its kind.
            if (tp == 0) {
                if (g_cur_tok->delim_kind == SHCFRT_LBRACE ||
                    g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                    tp = alloc_type_node(TB_RECORD_ALIGN1, 0);
                    tp->tbflag =
                        (signed char)((is_union != 0) ? TF_UNION : TF_STRUCT);
                    tag_sym = cat_tag(tp, &nm, is_union);
                } else if (((g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_START) !=
                                0 ||
                            (g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_END) !=
                                0) ||
                           g_cur_tok->type_spec != 0 ||
                           g_cur_tok->storage_class != 0) {
                    tp = alloc_type_node(TB_RECORD_ALIGN1, 0);
                    tp->tbflag =
                        (signed char)((is_union != 0) ? TF_UNION : TF_STRUCT);
                    tag_sym = cat_tag(tp, &nm, is_union);
                } else {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                    g_decl_syntax_err = 1;
                }
            } else if (is_union != tag_kind && tag_level == g_block_level) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TAG_KIND_MISMATCH, 0);
                if (((g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_START) == 0 &&
                     (g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_END) == 0) &&
                    g_cur_tok->type_spec == 0 &&
                    g_cur_tok->storage_class == 0) {
                    err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                }
            } else if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
                if (tag_level == g_block_level) {
                    if (SD_MEMBERS(tp) != 0) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_TAG_REDEFINED, 0);
                        err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                    }
                } else {
                    tp = alloc_type_node(TB_RECORD_ALIGN1, 0);
                    tp->tbflag =
                        (signed char)((is_union != 0) ? TF_UNION : TF_STRUCT);
                    tag_sym = cat_tag(tp, &nm, is_union);
                }
            } else if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                if (tag_level != g_block_level) {
                    tp = alloc_type_node(TB_RECORD_ALIGN1, 0);
                    tp->tbflag =
                        (signed char)((is_union != 0) ? TF_UNION : TF_STRUCT);
                    tag_sym = cat_tag(tp, &nm, is_union);
                }
            } else if (((g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_START) ==
                            0 &&
                        (g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_END) == 0) &&
                       g_cur_tok->type_spec == 0 &&
                       g_cur_tok->storage_class == 0) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                g_decl_syntax_err = 1;
            }
            if (g_cur_tok->eof_flag != 0) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = SHCFRT_ERR_FAILED;
            }
        } else {
            tp = alloc_type_node(TB_RECORD_ALIGN1, 0);
            tp->tbflag = (signed char)((is_union != 0) ? TF_UNION : TF_STRUCT);
            tag_sym = cat_tag(tp, 0, is_union);
        }

        if (err == 0 && g_cur_tok->delim_kind == SHCFRT_LBRACE) {
            tag_sym = resolve_struct_type(tp)->info_0c.tbsymptr;
            if (tag_sym != 0) {
                tag_sym->vrflag |= VR_DEFINING;
            }
            unit_bits = 0;
            bit_off = 0;
            byte_off = 0;
            next_parser_tok();
            do {
                if (g_cur_tok->type_spec != 0) {
                    mem_base = tyspecls(&tysp_flags);
                    if (g_cur_tok->eof_flag != 0) {
                        err = SHCFRT_ERR_FAILED;
                    } else {
                        stdrls(tp, mem_base, &bit_off, &byte_off, &unit_bits,
                               is_union);
                        if (g_cur_tok->eof_flag != 0) {
                            err = SHCFRT_ERR_FAILED;
                        }
                    }
                    if (err == 0 && g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        skp_tk(SHCFRT_DELIM_SEMICOLON, SHCFRT_DELIM_RBRACE);
                        if (g_cur_tok->eof_flag != 0) {
                            err = SHCFRT_ERR_FAILED;
                        }
                    } else {
                        next_parser_tok();
                        if (g_cur_tok->eof_flag != 0) {
                            err = SHCFRT_ERR_FAILED;
                        }
                    }
                } else {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    skp_tk(SHCFRT_DELIM_SEMICOLON, SHCFRT_DELIM_RBRACE);
                    if (g_cur_tok->eof_flag != 0) {
                        err = SHCFRT_ERR_FAILED;
                    }
                }
            } while (err == 0 && g_cur_tok->delim_kind != SHCFRT_RBRACE);

            if (tag_sym != 0) {
                tag_sym->vrflag &= (signed char)~VR_DEFINING;
            }
            if (err == 0) {
                // The member loop ends with err 0 only at '}', so this arm
                // never runs.
                if (g_cur_tok->delim_kind != SHCFRT_RBRACE) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(SHCFRT_DELIM_RBRACE, SHCFRT_DELIM_SEMICOLON);
                    g_decl_syntax_err = 1;
                } else {
                    next_parser_tok();
                }
                if (is_union == 0) {
                    if (bit_off != 0) {
                        byte_off += unit_bits / 8;
                    }
                    byte_off += get_alignment_padding(byte_off, SD_KIND(tp));
                    if (byte_off < 0) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
                        fatal_exit(SHC_STAGE_STATUS_FATAL);
                    } else {
                        SD_SIZE(tp) = byte_off;
                    }
                } else {
                    SD_SIZE(tp) +=
                        get_alignment_padding(SD_SIZE(tp), SD_KIND(tp));
                    if (SD_SIZE(tp) < 0) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
                        fatal_exit(SHC_STAGE_STATUS_FATAL);
                    }
                }
            }
            if (err == 0) {
#if SHC_RELEASE >= 5031
                if (get_struct_tag_sym(tp) != 0) {
                    if (tag_nm_ptr != 0) {
                        set_line(get_struct_tag_sym(tp), tag_nm_ptr);
                    }
                    emit_dbg_sym_record(get_struct_tag_sym(tp));
                }
#else
                // R10 to R28 pass the tag's symbol from tp again. With
                // def_sym, VC4.1 emits 1713 bytes instead of 1716.
                def_sym = tp->info_0c.tbsymptr;
                if (def_sym != 0) {
                    if (tag_nm_ptr != 0) {
                        set_line(def_sym, tag_nm_ptr);
                    }
                    emit_dbg_sym_record(tp->info_0c.tbsymptr);
                }
#endif
            }
            if (err == 0 && is_union == 0 && SD_MEMBERS(tp) == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_NO_NAMED_MEMBER, 0);
                SD_SIZE(tp) = 0;
            }
        } else if (has_tag == 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            skp_tk(0, SHCFRT_DELIM_SEMICOLON);
            g_decl_syntax_err = 1;
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_STORUNSPEC_END);
        dump_symbol_entry(tag_sym, "storunspec()");
    }
    return tp;
}
