// Format diagnostic stdout dumps of symbols, enumerators, types, record
// members, prototype parameters, and statement labels under
// SHCFRT_DBG_DECLS.
#include "shcfrt/trace.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

// Windows builds preserve the original "%  Member..." format string (which the
// Microsoft CRT prints verbatim after treating the spaces as flags on unknown
// specifier 'M'); native builds omit the undefined '%' prefix.
#if SHC_VC4 || SHC_VC6
#define MEMBER_DUMP_FORMAT TRACE_MEMBER_DUMP_WIN
#else
#define MEMBER_DUMP_FORMAT TRACE_MEMBER_DUMP_NATIVE
#endif

// Sentinel recursion depth passed from dump_enum_symbol to dump_type_block so
// an enumerator's parent enum omits its enumerator list and tag.
#define ENUMERATOR_LEVEL 0x78

void SHC_CDECL dump_symbol_entry(shcfrt_sym *sym, const char *tag)
{
    stock_printf(TRACE_SYMBOL_TABLE_DUMP, tag);
    if (sym == 0) {
        stock_printf(TRACE_SYMBOL_NULL);
        return;
    }
    stock_printf(TRACE_VTNAMSP,
                 format_sym_name_preview(sym->vtnamsp->name_ptr,
                                         sym->vtnamsp->name_len));
    stock_printf(TRACE_SYMBOL_RULE);
    stock_printf(TRACE_ADDRESS, sym);
    stock_printf(TRACE_VTIDCODE, sym->vtidcode);
    stock_printf(TRACE_VTIDFLG, sym->vtidflg);
    stock_printf(TRACE_VTBLOKL, sym->vtblokl);
    stock_printf(TRACE_VTNAMEC, sym->vtnamec);
    stock_printf(TRACE_VRMODE, sym->vrmode);
    stock_printf(TRACE_VRFLAG, sym->vrflag);
    stock_printf(TRACE_VRFLAG2, sym->vrflag2);
    stock_printf(TRACE_VRSYMTNO, sym->vrsymtno);
    stock_printf(TRACE_VRINTRNO, sym->vrintrno);
    stock_printf(TRACE_VTFILENO, sym->vtfileno);
    stock_printf(TRACE_VTLINENO, sym->vtlineno);
    stock_printf(TRACE_VTLISTNO, sym->vtlistno);
    stock_printf(TRACE_VTDOUTF, sym->vtdoutf);
    stock_printf(TRACE_SYMBOL_RULE);
    if (sym->vttypep != 0 && tag[0] != '0') {
        dump_type_block(sym->vttypep, 1);
    }
}

void SHC_CDECL dump_enum_symbol(shcfrt_enum_sym *sym, const char *tag)
{
    stock_printf(TRACE_ENUM_SYMBOL_TABLE_DUMP, tag);
    if (sym == 0) {
        stock_printf(TRACE_SYMBOL_NULL);
        return;
    }
    stock_printf(TRACE_ENNAMSP,
                 format_sym_name_preview(sym->ennamsp->name_ptr,
                                         sym->ennamsp->name_len));
    stock_printf(TRACE_ENUM_RULE);
    stock_printf(TRACE_ENUM_ADDRESS, sym);
    stock_printf(TRACE_ENUM_EMIDCODE, sym->emidcode);
    stock_printf(TRACE_ENUM_EMIDFLG, sym->emidflg);
    stock_printf(TRACE_ENUM_EMBLOKL, sym->emblokl);
    stock_printf(TRACE_ENUM_EMNAMEC, sym->emnamec);
    stock_printf(TRACE_ENUM_EMMENBRC, sym->emmenbrc);
    stock_printf(TRACE_ENUM_EMSYMTNO, sym->emsymtno);
    stock_printf(TRACE_ENUM_VTFILENO, sym->vtfileno);
    stock_printf(TRACE_ENUM_VTLINENO, sym->vtlineno);
    stock_printf(TRACE_ENUM_VTLISTNO, sym->vtlistno);
    stock_printf(TRACE_ENUM_VTDOUTF, sym->vtdoutf);
    stock_printf(TRACE_ENUM_RULE);
    if (sym->emtypep != 0) {
        dump_type_block(sym->emtypep, ENUMERATOR_LEVEL);
    }
}

void SHC_CDECL dump_type_block(shcfrt_type *tp, int level)
{
    shcfrt_type *resolved;

    stock_printf(TRACE_TYPE_BLOCK_DUMP_LEVEL, level);
    if (tp == 0) {
        stock_printf(TRACE_TYPE_BLOCK_NULL);
        return;
    }
    stock_printf(TRACE_TYPE_RULE);
    stock_printf(TRACE_TYPE_ADDRESS, tp);
    stock_printf(TRACE_TYPE_TBFLAG, tp->tbflag);
    stock_printf(TRACE_TYPE_TBREFCNT, tp->tbrefcnt);
    stock_printf(TRACE_TYPE_TBTYPE, tp->tbtype);
    if (TB_IS_ARRAY(tp->tbtype)) {
        stock_printf(TRACE_ARRAY);
        stock_printf(TRACE_TBELENO, tp->info_08.tbeleno);
        stock_printf(TRACE_TBELESZ, tp->info_0c.tbelesz);
        stock_printf(TRACE_TBDMNO, tp->tbdmno);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->link.next_type != 0) {
            dump_type_block(tp->link.next_type, level + 1);
        }
    } else if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
        stock_printf(TRACE_FUNCTION);
        stock_printf(TRACE_TBARGNO, tp->info_08.fn.tbargno);
        stock_printf(TRACE_TBPARGNO, tp->info_08.fn.tbpargno);
        stock_printf(TRACE_TBFUNFLG, tp->info_08.fn.tbfunflg);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->link.next_type != 0) {
            dump_type_block(tp->link.next_type, level + 1);
        }
        if (tp->info_0c.proto_args != 0) {
            dump_proto_arg_block(tp->info_0c.proto_args, 1);
        }
    } else if (TB_BASE(tp->tbtype) == TB_POINTER) {
        stock_printf(TRACE_PTR);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->link.next_type != 0) {
            dump_type_block(tp->link.next_type, level + 1);
        }
    } else if (TB_IS_RECORD(tp->tbtype)) {
        resolved = resolve_struct_type(tp);
        stock_printf(TRACE_STRUCT_UNION);
        stock_printf(TRACE_TBSTSIZE, resolved->info_08.tbstsize);
        stock_printf(TRACE_TBSYMPTR, resolved->info_0c.tbsymptr);
        stock_printf(TRACE_TYPE_RULE);
        if (resolved->link.members != 0) {
            dump_member_block(resolved->link.members, 1);
        }
        if (resolved->info_0c.tbsymptr != 0) {
            dump_symbol_entry(resolved->info_0c.tbsymptr, "0_shw_typ");
        }
    } else if ((tp->tbflag & TF_KIND) == TF_ENUM) {
        tp = resolve_enum_type(tp);
        stock_printf(TRACE_ENUM);
        stock_printf(TRACE_TBEMSYMEP, tp->info_0c.tbsymptr);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->info_08.enmems != 0 && level != ENUMERATOR_LEVEL) {
            dump_enum_member_block(tp->info_08.enmems, 1);
        }
        if (tp->info_0c.tbsymptr != 0 && level != ENUMERATOR_LEVEL) {
            dump_symbol_entry(tp->info_0c.tbsymptr, "0_shw_typ");
        }
    } else {
        stock_printf(TRACE_BASIC_TYPE);
        stock_printf(TRACE_TYPE_RULE);
    }
}

void SHC_CDECL dump_member_block(shcfrt_member *mp, int level)
{
    stock_printf(MEMBER_DUMP_FORMAT, level);
    if (mp == 0) {
        stock_printf(TRACE_MEMBER_BLOCK_NULL);
        return;
    }
    stock_printf(TRACE_MEMBER_RULE);
    // Passes stnamel rather than mp to the ADDRESS line.
    stock_printf(TRACE_MEMBER_ADDRESS, mp->stnamel);
    stock_printf(TRACE_MEMBER_STNAMEL, mp->stnamel);
    stock_printf(TRACE_MEMBER_STBITFLG, mp->stbitflg);
    stock_printf(TRACE_MEMBER_STBITOFF, mp->stbitoff);
    stock_printf(TRACE_MEMBER_STBITSZ, mp->stbitsz);
    stock_printf(TRACE_MEMBER_STSTROFF, mp->ststroff);
    stock_printf(TRACE_MEMBER_STSYMTNO, mp->stsymtno);
    stock_printf(TRACE_MEMBER_STFILENO, mp->stfileno);
    stock_printf(TRACE_MEMBER_STLINENO, mp->stlineno);
    stock_printf(TRACE_MEMBER_STLISTNO, mp->stlistno);
    stock_printf(TRACE_MEMBER_RULE);
    stock_printf(TRACE_MEMBER_NAME,
                 format_sym_name_preview(mp->stnamep, mp->stnamel));
    stock_printf(TRACE_MEMBER_RULE);
    if (mp->sttypep != 0) {
        dump_nested_type_block(mp->sttypep, 1);
    }
    if (mp->stnextp != 0) {
        dump_member_block(mp->stnextp, level + 1);
    }
}

void SHC_CDECL dump_nested_type_block(shcfrt_type *tp, int level)
{
    stock_printf(TRACE_TYPE_BLOCK_DUMP_LEVEL, level);
    if (tp == 0) {
        stock_printf(TRACE_TYPE_BLOCK_NULL);
        return;
    }
    stock_printf(TRACE_TYPE_RULE);
    stock_printf(TRACE_TYPE_ADDRESS, tp);
    stock_printf(TRACE_TYPE_TBFLAG, tp->tbflag);
    stock_printf(TRACE_TYPE_TBREFCNT, tp->tbrefcnt);
    stock_printf(TRACE_TYPE_TBTYPE, tp->tbtype);
    if (TB_IS_ARRAY(tp->tbtype)) {
        stock_printf(TRACE_ARRAY);
        stock_printf(TRACE_TBELENO, tp->info_08.tbeleno);
        stock_printf(TRACE_TBELESZ, tp->info_0c.tbelesz);
        stock_printf(TRACE_TBDMNO, tp->tbdmno);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->link.next_type != 0) {
            dump_nested_type_block(tp->link.next_type, level + 1);
        }
    } else if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
        stock_printf(TRACE_FUNCTION);
        stock_printf(TRACE_TBARGNO, tp->info_08.fn.tbargno);
        stock_printf(TRACE_TBPARGNO, tp->info_08.fn.tbpargno);
        stock_printf(TRACE_TBFUNFLG, tp->info_08.fn.tbfunflg);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->link.next_type != 0) {
            dump_nested_type_block(tp->link.next_type, level + 1);
        }
        if (tp->info_0c.proto_args != 0) {
            dump_proto_arg_block(tp->info_0c.proto_args, 1);
        }
    } else if (TB_BASE(tp->tbtype) == TB_POINTER) {
        stock_printf(TRACE_PTR);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->link.next_type != 0) {
            dump_nested_type_block(tp->link.next_type, level + 1);
        }
    } else if (TB_IS_RECORD(tp->tbtype)) {
        tp = resolve_struct_type(tp);
        stock_printf(TRACE_STRUCT_UNION);
        stock_printf(TRACE_TBSTSIZE, tp->info_08.tbstsize);
        stock_printf(TRACE_TYPE_RULE);
        stock_printf(TRACE_IGNORING_NESTED_MEMBERS);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->info_0c.tbsymptr != 0) {
            dump_symbol_entry(tp->info_0c.tbsymptr, "0_shw_typ");
        }
    } else if ((tp->tbflag & TF_KIND) == TF_ENUM) {
#if SHC_RELEASE >= 5031
        tp = resolve_enum_type(tp);
#endif
        stock_printf(TRACE_MEMBER_ENUM);
        stock_printf(TRACE_TYPE_RULE);
        stock_printf(TRACE_IGNORING_NESTED_MEMBERS);
        stock_printf(TRACE_TYPE_RULE);
        if (tp->info_0c.tbsymptr != 0) {
            dump_symbol_entry(tp->info_0c.tbsymptr, "0_shw_typ");
        }
    } else {
        stock_printf(TRACE_BASIC_TYPE);
        stock_printf(TRACE_TYPE_RULE);
    }
}

void SHC_CDECL dump_proto_arg_block(shcfrt_proto_arg *pp, int level)
{
    stock_printf(TRACE_PROTO_ARG_BLOCK_DUMP, level);
    if (pp == 0) {
        stock_printf(TRACE_PROTO_ARGUMENT_BLOCK_NULL);
        return;
    }
    stock_printf(TRACE_PARAM_RULE);
    stock_printf(TRACE_PARAM_ADDRESS, pp);
    stock_printf(TRACE_PARAM_PTARGNP, pp->ptargnp);
    stock_printf(TRACE_PARAM_PTSYMEP, pp->ptsymep);
    stock_printf(TRACE_PARAM_PTARG, pp->ptarg);
    stock_printf(TRACE_PARAM_PTSTRGC, pp->ptstrgc);
    stock_printf(TRACE_PARAM_RULE);
    if (pp->ptsymep != 0) {
        dump_symbol_entry(pp->ptsymep, "0_shw_prt");
    }
    if (pp->pttypep != 0) {
        dump_type_block(pp->pttypep, 1);
    }
    if (pp->ptnext != 0) {
        dump_proto_arg_block(pp->ptnext, level + 1);
    }
}

void SHC_CDECL dump_label_symbol(shcfrt_label_sym *lp, const char *tag)
{
    stock_printf(TRACE_LABEL_SYMBOL_TABLE_DUMP, tag);
    if (lp == 0) {
        stock_printf(TRACE_SYMBOL_NULL);
        return;
    }
    stock_printf(TRACE_LTNAMSP, format_sym_name_preview(lp->ltnamsp->name_ptr,
                                                        lp->ltnamsp->name_len));
    stock_printf(TRACE_LABEL_RULE);
    stock_printf(TRACE_LABEL_ADDRESS, lp);
    stock_printf(TRACE_LABEL_LTIDCODE, lp->ltidcode);
    stock_printf(TRACE_LABEL_LTIDFLG, lp->ltidflg);
    stock_printf(TRACE_LABEL_LTDEFFLG, lp->ltdefflg);
    stock_printf(TRACE_LABEL_LTREFFLG, lp->ltrefflg);
    stock_printf(TRACE_LABEL_LTSYMTNO, lp->ltsymtno);
    stock_printf(TRACE_LABEL_LTINTRNO, lp->ltintrno);
    stock_printf(TRACE_LABEL_LTFILENO, lp->ltfileno);
    stock_printf(TRACE_LABEL_LTLINENO, lp->ltlineno);
    stock_printf(TRACE_LABEL_LTLISTNO, lp->ltlistno);
    stock_printf(TRACE_LABEL_RULE);
}

void SHC_CDECL dump_enum_member_block(shcfrt_enum_member *ep, int level)
{
    stock_printf(MEMBER_DUMP_FORMAT, level);
    if (ep == 0) {
        stock_printf(TRACE_MEMBER_BLOCK_NULL);
        return;
    }
    stock_printf(TRACE_MEMBER_LINK_RULE);
    stock_printf(TRACE_MEMBER_LINK_ADDRESS, ep);
    stock_printf(TRACE_MEMBER_SYB_POINT, ep->syb_point);
    stock_printf(TRACE_MEMBER_NEXT_POINT, ep->next_point);
    stock_printf(TRACE_MEMBER_LINK_RULE);
    if (ep->syb_point != 0) {
        dump_enum_symbol(ep->syb_point, "shw_enmem");
    }
    if (ep->next_point != 0) {
        dump_enum_member_block(ep->next_point, level + 1);
    }
}
