// write_symbol_file and the writers of a .sym record's fields, and two
// readers, read_symbol_name and read_type_size. write_interrupt_options is in
// il_stream.c.
#include "shcmdl_driver.h"

void SHC_CDECL write_symbol_file(void)
{
    short max_sym;
    short symx;
    symbol_rec *sym;

    max_sym = (short)g_cmn_info->symbol_count;
    if (max_sym <= g_initial_symbol_count && g_symbol_table_modified == 0
#if SHC_RELEASE >= 5103
        && g_symbol_flags_modified == 0
#endif
    ) {
        return;
    }
    g_sym_file = stock_fopen(g_cmn_info->sym_path, g_mode_wb);
    if (g_sym_file == 0) {
        fatal_error(SHC_MSG_OPEN_FAILED);
    }
    for (symx = 1; symx <= max_sym; symx++) {
        sym = &g_symtab[symx];
        if (sym->sclass != 0) {
            write_symbol_bytes(g_sym_file, (const char *)&symx, 2);
            write_symbol_class(sym->sclass);
            write_symbol_internal_number(sym->sclass, sym->internal_number);
            write_symbol_name_length(sym->name_len);
            write_symbol_name(sym->name_len, sym->name);
            write_symbol_type((char)sym->type);
            write_symbol_aggregate_size((char)sym->type, sym->size);
            write_symbol_init_flag((char)sym->has_initializer);
            write_symbol_bytes(g_sym_file, (const char *)&sym->function_flags,
                               1);
            write_symbol_bytes(g_sym_file, (const char *)&sym->attr, 1);
#if SHC_RELEASE >= 5101
            write_symbol_bytes(g_sym_file, (const char *)&sym->extra_flags, 1);
#endif
            write_symbol_bytes(g_sym_file, (const char *)&sym->section_id, 2);
            write_symbol_bytes(g_sym_file, (const char *)&sym->reg_hint, 1);
            if ((sym->sclass == SYM_GLOBAL || sym->sclass == SYM_FILE_STATIC) &&
                sym->type == TY_FUNCTION) {
                write_symbol_function_info(sym);
            }
            if ((sym->function_flags & SYM_INTERRUPT) != 0) {
                write_interrupt_options(sym);
            }
            if (sym->sclass == SYM_SCOPE) {
                write_symbol_scope_lists(sym);
            }
            if (sym->sclass == SYM_STRING) {
                write_symbol_bytes(g_sym_file,
                                   (const char *)&sym->string_length, 4);
            }
        }
    }
    if (stock_fclose((shc_file *)g_sym_file) != 0) {
        fatal_error(SHC_MSG_CLOSE_FAILED);
    }
}

void SHC_CDECL write_symbol_class(int sclass)
{
    write_symbol_bytes(g_sym_file, (const char *)&sclass, 1);
}

void SHC_CDECL write_symbol_internal_number(int sclass, int number)
{
    switch ((char)sclass) {
    case SYM_FILE_STATIC:
    case SYM_BLOCK_STATIC:
    case SYM_STRING:
    case SYM_LABEL:
        write_symbol_bytes(g_sym_file, (const char *)&number, 2);
        break;
    }
}

void SHC_CDECL write_symbol_type(int type)
{
    write_symbol_bytes(g_sym_file, (const char *)&type, 1);
}

void SHC_CDECL write_symbol_init_flag(int value)
{
    write_symbol_bytes(g_sym_file, (const char *)&value, 1);
}

void SHC_CDECL write_symbol_function_info(symbol_rec *sym)
{
    func_info *info;
    short label_count;
    short param_symx;
    short label;
    char param_count;
    char address_taken;

    info = &sym->info->function;
    write_symbol_type((char)info->ret_type);
    write_symbol_aggregate_size((char)info->ret_type, info->ret_size);
    write_symbol_bytes(g_sym_file, &info->prototype_count, 1);
    param_count = info->nparams;
    write_symbol_bytes(g_sym_file, &param_count, 1);
    while (param_count-- != 0) {
        param_symx = info->params[(int)param_count];
        address_taken = g_symtab[param_symx].address_taken;
        write_symbol_bytes(g_sym_file, (const char *)&param_symx, 2);
        write_symbol_bytes(g_sym_file, &address_taken, 1);
    }
    label_count = info->nlabels;
    write_symbol_bytes(g_sym_file, (const char *)&label_count, 2);
    while (label_count-- != 0) {
        label = info->labels[label_count];
        write_symbol_bytes(g_sym_file, (const char *)&label, 2);
    }
}

void SHC_CDECL write_symbol_scope_lists(symbol_rec *sym)
{
    scope_info *info;
    short child_count;
    short member_count;
    short symx;
    char address_taken;

    info = &sym->info->scope;
    child_count = info->nchildren;
    write_symbol_bytes(g_sym_file, (const char *)&child_count, 2);
    while (child_count-- != 0) {
        symx = info->children[child_count];
        write_symbol_bytes(g_sym_file, (const char *)&symx, 2);
    }
    member_count = info->nmembers;
    write_symbol_bytes(g_sym_file, (const char *)&member_count, 2);
    while (member_count-- != 0) {
        symx = info->members[member_count];
        address_taken = g_symtab[symx].address_taken;
        write_symbol_bytes(g_sym_file, (const char *)&symx, 2);
        write_symbol_bytes(g_sym_file, &address_taken, 1);
    }
}

void SHC_CDECL write_symbol_bytes(void *fp, const void *buf, unsigned int size)
{
    if (write_cmn_bytes((shc_file *)fp, buf, (int)size) == -1) {
        fatal_error(SHC_MSG_WRITE_FAILED);
    }
}

char *SHC_CDECL read_symbol_name(unsigned char len)
{
    char *name;

    name = 0;
    if (len != 0) {
        name = (char *)stock_calloc(1, (unsigned int)len + 1);
        if (name != 0) {
            read_or_fail(g_sym_file, name, (unsigned int)len);
        } else {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
        }
    }
    return name;
}

int SHC_CDECL read_type_size(unsigned char type)
{
    int size;

    size = 0;
    if ((type & TY_KIND_MASK) >= TY_STRUCT) {
        read_or_fail(g_sym_file, (char *)&size, 4);
    }
    return size;
}

void SHC_CDECL write_symbol_name_length(unsigned char len)
{
    write_symbol_bytes(g_sym_file, (const char *)&len, 1);
}

void SHC_CDECL write_symbol_name(unsigned char len, const char *name)
{

    if (len != 0) {
        write_symbol_bytes(g_sym_file, name, (unsigned int)len);
    }
}

void SHC_CDECL write_symbol_aggregate_size(unsigned char type, int size)
{
    if ((type & TY_KIND_MASK) >= TY_STRUCT) {
        write_symbol_bytes(g_sym_file, (const char *)&size, 4);
    }
}
