// The work files' open and close, and read_symbol_table and the readers of a
// .sym record's fields. read_symbol_name and read_type_size are in
// sym_writer.c.
#include "shcmdl_driver.h"

void SHC_CDECL open_work_files(void)
{
    g_sym_file = stock_fopen(g_cmn_info->sym_path, g_mode_rb);
    if (g_sym_file == 0) {
        fatal_error(SHC_MSG_OPEN_FAILED);
    }
    g_tree_in_file = stock_fopen(g_cmn_info->ila_path, g_mode_rb);
    if (g_tree_in_file == 0) {
        fatal_error(SHC_MSG_OPEN_FAILED);
    }
    g_tree_out_file = stock_fopen(g_cmn_info->ilb_path, g_mode_wb);
    if (g_tree_out_file == 0) {
        fatal_error(SHC_MSG_OPEN_FAILED);
    }
    g_reg_file = stock_fopen(g_cmn_info->reg_path, g_mode_wb);
    if (g_reg_file == 0) {
        fatal_error(SHC_MSG_OPEN_FAILED);
    }
    g_switch_file = stock_fopen(g_cmn_info->swi_path, g_mode_rbp);
    if (g_switch_file == 0) {
        fatal_error(SHC_MSG_OPEN_FAILED);
    }
}

void SHC_CDECL close_work_files(void)
{
    if (stock_fclose((shc_file *)g_sym_file) != 0) {
        fatal_error(SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose((shc_file *)g_tree_in_file) != 0) {
        fatal_error(SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose(g_tree_out_file) != 0) {
        fatal_error(SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose(g_reg_file) != 0) {
        fatal_error(SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose((shc_file *)g_switch_file) != 0) {
        fatal_error(SHC_MSG_CLOSE_FAILED);
    }
}

void SHC_CDECL read_symbol_table(void)
{
    short symx;
    char sclass;
    short internal_number;
    unsigned char name_len;
    char *name;
    char type;
    int agg_size;
    char has_initializer;
    char function_flags;
    char attr;
#if SHC_RELEASE >= 5101
    char extra_flags;
#endif
    short section_id;
    char reg_hint;
    int string_length;

    g_cmn_info->initial_symbol_count = g_cmn_info->symbol_count;
    g_initial_symbol_count = g_cmn_info->initial_symbol_count;
    if (g_inline_flags.bits.records != 0 || g_cmn_info->size_flag != 0 ||
        g_cmn_info->speed != 0) {
        if ((g_cmn_info->max_symbols - g_initial_symbol_count - 1) >=
            SHCMDL_ADDED_SYMBOL_LIMIT) {
            g_symbol_limit =
                (short)(g_initial_symbol_count + SHCMDL_ADDED_SYMBOL_LIMIT);
        } else {
            g_symbol_limit = (short)(g_cmn_info->max_symbols - 1);
        }
    } else {
        g_symbol_limit = (short)g_initial_symbol_count;
    }
    g_symtab = (symbol_rec *)stock_calloc((unsigned int)(g_symbol_limit + 1),
                                          sizeof(symbol_rec));
    if (g_symtab == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    while (read_count_or_fail(g_sym_file, (char *)&symx, 2) != 0) {
        sclass = read_symbol_class();
        internal_number = read_symbol_internal_number(sclass);
        name_len = (unsigned char)read_symbol_name_length();
        name = read_symbol_name(name_len);
        type = read_symbol_type();
        agg_size = read_type_size(type);
        has_initializer = read_symbol_init_flag();
        read_or_fail(g_sym_file, &function_flags, 1);
        read_or_fail(g_sym_file, &attr, 1);
#if SHC_RELEASE >= 5101
        read_or_fail(g_sym_file, &extra_flags, 1);
#endif
        read_or_fail(g_sym_file, (char *)&section_id, 2);
        read_or_fail(g_sym_file, &reg_hint, 1);
        // The interrupt options follow the function record. Reading them
        // first would take the return type for the option bits.
        if ((sclass == SYM_GLOBAL || sclass == SYM_FILE_STATIC) &&
            type == TY_FUNCTION) {
            read_function_info(&g_symtab[symx]);
        }
        if ((function_flags & SYM_INTERRUPT) != 0) {
            read_interrupt_options(&g_symtab[symx]);
        }
        if (sclass == SYM_SCOPE) {
            read_scope_info(&g_symtab[symx]);
        }
        string_length = 0;
        if (sclass == SYM_STRING) {
            read_or_fail(g_sym_file, (char *)&string_length, 4);
        }
        g_symtab[symx].sclass = sclass;
        g_symtab[symx].internal_number = internal_number;
        g_symtab[symx].name_len = name_len;
        g_symtab[symx].name = name;
        g_symtab[symx].type = type;
        g_symtab[symx].size = agg_size;
        g_symtab[symx].has_initializer = has_initializer;
        g_symtab[symx].function_flags = function_flags;
        g_symtab[symx].attr = attr;
#if SHC_RELEASE >= 5101
        g_symtab[symx].extra_flags = extra_flags;
#endif
        g_symtab[symx].section_id = section_id;
        g_symtab[symx].string_length = string_length;
        g_symtab[symx].inline_body = 0;
        g_symtab[symx].new_info = 0;
        g_symtab[symx].inline_flags = 0;
        g_symtab[symx].inline_symbols = 0;
        g_symtab[symx].inline_labels = 0;
        g_symtab[symx].inline_load_failed = 0;
        g_symtab[symx].reg_hint = reg_hint;
    }
}

void SHC_CDECL read_interrupt_options(symbol_rec *sym)
{
    char flags;
    short sp_symbol;
    int sp_value;
    int trap_number;

    read_or_fail(g_sym_file, &flags, 1);
    sym->interrupt_options = flags;
    if ((flags & INTERRUPT_SP) != 0) {
        if ((flags & INTERRUPT_SP_SYMBOL) != 0) {
            read_or_fail(g_sym_file, (char *)&sp_symbol, 2);
            // A symbol fills the first two bytes of interrupt_stack and
            // leaves the other two as they were.
            memcpy(&sym->interrupt_stack, &sp_symbol, sizeof(sp_symbol));
        } else {
            read_or_fail(g_sym_file, (char *)&sp_value, 4);
            sym->interrupt_stack = sp_value;
        }
    }
    if ((flags & INTERRUPT_TN) != 0) {
        read_or_fail(g_sym_file, (char *)&trap_number, 4);
        sym->trap_number = trap_number;
    }
}

char SHC_CDECL read_symbol_class(void)
{
    char sclass;

    read_or_fail(g_sym_file, &sclass, 1);
    return sclass;
}

short SHC_CDECL read_symbol_internal_number(int sclass)
{
    short number;

    switch ((char)sclass) {
    case SYM_FILE_STATIC:
    case SYM_BLOCK_STATIC:
    case SYM_STRING:
    case SYM_LABEL:
        read_or_fail(g_sym_file, (char *)&number, 2);
        break;
    default:
        number = 0;
        break;
    }
    return number;
}

char SHC_CDECL read_symbol_name_length(void)
{
    char len;

    read_or_fail(g_sym_file, &len, 1);
    return len;
}

char SHC_CDECL read_symbol_type(void)
{
    char type;

    read_or_fail(g_sym_file, &type, 1);
    return type;
}

char SHC_CDECL read_symbol_init_flag(void)
{
    char val;

    read_or_fail(g_sym_file, &val, 1);
    return val;
}

void SHC_CDECL read_scope_info(symbol_rec *sym)
{
    short child_count;
    short member_count;
    short symx;
    char address_taken;

    sym->info = (symbol_info *)stock_calloc(1, sizeof(symbol_info));
    if (sym->info == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    read_or_fail(g_sym_file, (char *)&child_count, 2);
    sym->info->scope.nchildren = child_count;
    sym->info->scope.children = 0;
    if (child_count != 0) {
        sym->info->scope.children = (short *)stock_calloc(
            1, (unsigned int)(sym->info->scope.nchildren * 2));
        if (sym->info->scope.children == 0) {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
        }
    }
    while (child_count-- != 0) {
        read_or_fail(g_sym_file, (char *)&symx, 2);
        sym->info->scope.children[child_count] = symx;
    }
    read_or_fail(g_sym_file, (char *)&member_count, 2);
    sym->info->scope.nmembers = member_count;
    sym->info->scope.members = 0;
    if (member_count != 0) {
        sym->info->scope.members = (short *)stock_calloc(
            1, (unsigned int)(sym->info->scope.nmembers * 2));
        if (sym->info->scope.members == 0) {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
        }
    }
    while (member_count-- != 0) {
        read_or_fail(g_sym_file, (char *)&symx, 2);
        read_or_fail(g_sym_file, &address_taken, 1);
        g_symtab[symx].address_taken = address_taken;
        sym->info->scope.members[member_count] = symx;
    }
}

void SHC_CDECL read_or_fail(void *fp, void *buf, unsigned int size)
{
    // The originals fail only on an error, here and in read_count_or_fail.
    // The native build fails on a short read too.
#if defined(_MSC_VER)
    if (read_cmn_bytes((shc_file *)fp, buf, size) == -1) {
#else
    if (read_cmn_bytes((shc_file *)fp, buf, size) != (int)size) {
#endif
        fatal_error(SHC_MSG_READ_FAILED);
    }
}

unsigned int SHC_CDECL read_count_or_fail(void *fp, char *buf,
                                          unsigned int size)
{
    int count;

    count = read_cmn_bytes((shc_file *)fp, buf, size);
#if defined(_MSC_VER)
    if (count == -1) {
#else
    if (count != 0 && count != (int)size) {
#endif
        fatal_error(SHC_MSG_READ_FAILED);
    }
    return (unsigned int)count;
}

void SHC_CDECL read_function_info(symbol_rec *sym)
{
    char ret_type;
    int ret_size;
    unsigned char prototype_count;
    char nparams;
    short param_sym;
    unsigned char address_taken;
    short label_count;
    short label;

    sym->info = (symbol_info *)stock_calloc(1, sizeof(symbol_info));
    if (sym->info == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    ret_type = read_symbol_type();
    ret_size = read_type_size(ret_type);
    read_or_fail(g_sym_file, &prototype_count, 1);
    read_or_fail(g_sym_file, &nparams, 1);
    sym->info->function.ret_type = (unsigned char)ret_type;
    sym->info->function.ret_size = ret_size;
    sym->info->function.prototype_count = prototype_count;
    sym->info->function.nparams = nparams;
    sym->info->function.params = 0;
    if (nparams != 0) {
        sym->info->function.params = (short *)stock_calloc(
            1, (unsigned int)(sym->info->function.nparams * 2));
        if (sym->info->function.params == 0) {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
        }
    }
    while (nparams-- != 0) {
        read_or_fail(g_sym_file, &param_sym, 2);
        read_or_fail(g_sym_file, &address_taken, 1);
        g_symtab[param_sym].address_taken = address_taken;
        sym->info->function.params[(int)nparams] = param_sym;
    }
    read_or_fail(g_sym_file, &label_count, 2);
    sym->info->function.nlabels = label_count;
    sym->info->function.labels = 0;
    if (label_count != 0) {
        sym->info->function.labels = (short *)stock_calloc(
            1, (unsigned int)(sym->info->function.nlabels * 2));
        if (sym->info->function.labels == 0) {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
        }
    }
    while (label_count-- != 0) {
        read_or_fail(g_sym_file, &label, 2);
        sym->info->function.labels[label_count] = label;
    }
}
