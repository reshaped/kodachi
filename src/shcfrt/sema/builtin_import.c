// Wire built-in function type descriptors to their static prototypes and
// import all 49 built-in `_builtin_*` symbols and types at startup.
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

void SHC_CDECL impSYM(void)
{
    shcfrt_decl_name nb;
    short i;
    char *interned;
    int hash;
    shcfrt_sym *sym;
    shcfrt_type *tp;
    signed char scls;

    nb.name_len = 0;
    nb.name_ptr = 0;
    nb.name_hash = 0;
    nb.file_no = 1;
    nb.line_no = 1;
    nb.list_no = 1;
    nb.col_flags = SHCFRT_TOK_HAS_BUCKET;
    nb.pad_15 = 0;
    nb.pad_18 = 0;
    init_builtin_proto_table();
    for (i = 0; i < SHCFRT_BUILTIN_SYM_COUNT; i++) {
        interned = alloc_aligned_copy(g_builtin_sym_tbl[i].name_len,
                                      g_builtin_sym_tbl[i].name);
        hash = hash_ident_name(interned, g_builtin_sym_tbl[i].name_len);
        sym = insert_sym(hash, SHCFRT_BIND_GLOBAL, interned,
                         g_builtin_sym_tbl[i].name_len,
                         g_builtin_sym_tbl[i].kind);
        if ((g_builtin_sym_tbl[i].flags & SHCFRT_IMP_BUILTIN_ASM) != 0) {
            g_builtin_asm_sym_no = sym->vrsymtno;
        }
        if ((g_builtin_sym_tbl[i].flags & SHCFRT_IMP_TRAPA_SVC) != 0) {
            g_trapa_svc_sym_no = sym->vrsymtno;
        }
        tp = impTYP(g_builtin_sym_tbl[i].type_desc);
        scls = g_builtin_sym_tbl[i].storage_cls;
        switch (g_builtin_sym_tbl[i].kind) {
        case SHCFRT_NAME_OBJECT:
            set_vart(sym, tp, scls, &nb);
            sym->vtfileno = 1;
            sym->vtlineno = 1;
            sym->vtlistno = 1;
            emit_dbg_sym_record(sym);
            break;
        case SHCFRT_NAME_UNDEFINED_FUNCTION:
            set_prtg(sym, tp, scls, &nb);
            sym->vtfileno = 1;
            sym->vtlineno = 1;
            sym->vtlistno = 1;
            sym->vtdoutf &= (signed char)~VT_OUTPUT;
            g_min_dbg_sym_no = sym->vrsymtno;
            break;
        default:
            report_cmn_message(g_cmn_info->src_file, 0,
                               SHCFRT_MSG_BAD_BUILTIN_TABLE, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
        if ((g_debug_flags & SHCFRT_DBG_SYMBOLS) != 0) {
            dump_symbol_entry(sym, "impSYM():");
        }
    }
}

shcfrt_type *SHC_CDECL impTYP(shcfrt_imp_type *desc)
{
    shcfrt_type *res;
    shcfrt_type *sub_tp;
    unsigned char tbtype;
    short param_word;

    res = 0;
    tbtype = desc->tbtype;
    param_word = desc->param_word;
    if (desc->is_derived == 0) {
        res = alc_bty(param_word);
    } else {
        switch (TB_BASE(tbtype)) {
        case TB_POINTER:
            res = mk_point(0, param_word);
            sub_tp = impTYP((shcfrt_imp_type *)desc->sub_desc);
            res->link.next_type = sub_tp;
            sub_tp->tbrefcnt++;
            break;
        case TB_ARRAY_ALIGN1:
            sub_tp = impTYP((shcfrt_imp_type *)desc->sub_desc);
            res = mk_aryty(sub_tp, desc->param_word);
            res->link.next_type = sub_tp;
            sub_tp->tbrefcnt++;
            break;
        case TB_FUNCTION:
            res = impFUN((shcfrt_imp_func *)desc->sub_desc, (signed char)tbtype,
                         param_word);
            break;
        case TB_RECORD_ALIGN1:
            res = impSTR((shcfrt_imp_struct *)desc->sub_desc,
                         (signed char)tbtype, param_word);
            break;
        default:
            report_cmn_message(g_cmn_info->src_file, 0,
                               SHCFRT_MSG_BAD_BUILTIN_TABLE, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    }
    return res;
}

shcfrt_type *SHC_CDECL impFUN(shcfrt_imp_func *desc, int tbtype, int param_word)
{
    shcfrt_proto_arg *args;
    shcfrt_proto_arg *cur;
    shcfrt_decl_name *nb;
    shcfrt_type *arg_tp;
    shcfrt_type *ret_tp;
    shcfrt_type *fn_tp;
    short i;
    short varargs;

    (void)tbtype;
    (void)param_word;
    args = 0;
    for (i = 0; i < desc->arg_cnt; i++) {
        nb = (shcfrt_decl_name *)stock_malloc(sizeof(shcfrt_decl_name));
        if (nb == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        nb->name_len = 0;
        nb->name_ptr = 0;
        nb->name_hash = 0;
        nb->file_no = 1;
        nb->line_no = 1;
        nb->list_no = 1;
        nb->col_flags = 0;
        arg_tp = impTYP(desc->arg_descs[i]);
        args = mk_prtls(args, arg_tp, nb, 0);
    }
    ret_tp = impTYP(desc->ret_desc);
    varargs = (short)(((desc->flags & FN_VARIADIC) != 0) ? 1 : 0);
    fn_tp = mk_prtty(ret_tp, args, varargs);
    for (cur = args; cur != 0; cur = cur->ptnext) {
        if (cur->ptargnp != 0) {
            fre_name(cur->ptargnp, 1);
            cur->ptargnp = 0;
        }
    }
    return fn_tp;
}

void SHC_CDECL init_builtin_proto_table(void)
{
    short i;
    short fn_idx;

    fn_idx = 0;
    for (i = 0; i < SHCFRT_BUILTIN_TYPE_COUNT; i++) {
        switch (TB_BASE(g_builtin_type_tbl[i].tbtype)) {
        case TB_FUNCTION:
            if (fn_idx < SHCFRT_BUILTIN_FUNC_COUNT) {
                g_builtin_type_tbl[i].sub_desc = &g_builtin_func_tbl[fn_idx++];
            } else {
                report_cmn_message(g_cmn_info->src_file, 0,
                                   SHCFRT_MSG_BAD_BUILTIN_TABLE, 0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            }
            break;
        default:
            break;
        }
    }
}
