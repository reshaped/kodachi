// Construct a built-in struct or union type from its static import descriptor
// and register its tag symbol at file 1, line 1.
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

shcfrt_type *SHC_CDECL impSTR(shcfrt_imp_struct *desc, int tbtype,
                              int param_word)
{
    int bit_off;
    int unit_bits;
    shcfrt_decl_name nb;
    int byte_off;
    shcfrt_imp_member *mems;
    shcfrt_sym *sym;
    shcfrt_type *str_tp;
    shcfrt_type *mem_tp;
    char *interned;
    int hash;
    short i;
    short is_union;

    (void)tbtype;
    (void)param_word;
    unit_bits = 0;
    byte_off = 0;
    bit_off = 0;
    nb.name_len = 0;
    nb.name_ptr = 0;
    nb.name_hash = 0;
    nb.file_no = 1;
    nb.line_no = 1;
    nb.list_no = 1;
    // Built-in member names live in static tables, so mk_member copies them.
    nb.col_flags = SHCFRT_TOK_HAS_BUCKET;
    nb.pad_15 = 0;
    nb.pad_18 = 0;

    is_union = (short)(((desc->flags & TF_KIND) != TF_STRUCT) ? 1 : 0);
    interned = alloc_aligned_copy(desc->tag_len, desc->tag_name);
    hash = hash_ident_name(interned, desc->tag_len);
    sym = insert_sym(hash, SHCFRT_BIND_GLOBAL, interned, desc->tag_len,
                     SHCFRT_NAME_TAG);
    str_tp = alloc_type_node(TB_RECORD_ALIGN1, 0);
    str_tp->tbflag = (signed char)(desc->flags & TF_KIND);
    str_tp->info_0c.tbsymptr = sym;
    desc->flags |= 1;
    mems = desc->mems;
    for (i = 0; i < desc->mem_cnt; i++) {
        mem_tp = impTYP(mems[i].type_desc);
        nb.name_len = mems[i].name_len;
        nb.name_ptr = mems[i].name;
        nb.name_hash = hash_ident_name(nb.name_ptr, nb.name_len);
        mk_member(str_tp, mem_tp, &nb, &bit_off, &byte_off, &unit_bits, -1,
                  is_union);
    }
    // mk_member accumulates a union's size in tbstsize while leaving byte_off
    // at 0, so storing byte_off below overwrites a union's tbstsize with 0.
#if SHC_RELEASE >= 5031
    byte_off += get_alignment_padding(byte_off, effective_type(str_tp));
    resolve_struct_type(str_tp)->info_08.tbstsize = byte_off;
#else
    byte_off += get_alignment_padding(byte_off, (signed char)str_tp->tbtype);
    str_tp->info_08.tbstsize = byte_off;
#endif
    sym->vttypep = str_tp;
    str_tp->tbrefcnt++;
    sym->vtfileno = 1;
    sym->vtlineno = 1;
    sym->vtlistno = 1;
    emit_dbg_sym_record(sym);
    if ((g_debug_flags & SHCFRT_DBG_SYMBOLS) != 0) {
        dump_symbol_entry(sym, "impSTR():");
    }
    return str_tp;
}
