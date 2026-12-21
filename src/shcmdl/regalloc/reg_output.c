// Write the parts of a function's .reg entries, find the symbol a register
// stands for, and print registers for debugging.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

void SHC_CDECL write_reg_header(int func_symx, int has_alloc, int has_opt)
{
    reg_file_header header;

    header.func_symx = (short)func_symx;
    header.no_alloc = (unsigned char)(has_alloc == 0);
    header.no_opt = (unsigned char)(has_opt == 0);
    if (write_cmn_bytes(g_reg_file, &header, sizeof(header)) == -1) {
        fatal_error(SHC_MSG_WRITE_FAILED);
    }
}

void SHC_CDECL write_reg_trailer(int func_symx)
{
    reg_file_trailer trailer;

    trailer.end_marker = 0;
    trailer.func_symx = (short)func_symx;
    if (write_cmn_bytes(g_reg_file, &trailer, sizeof(trailer)) == -1) {
        fatal_error(SHC_MSG_WRITE_FAILED);
    }
}

void SHC_CDECL write_lreg_expression_ranges(lreg *reg)
{
    unsigned short count;
    exp_range *range;

    count = 0;
    for (range = reg->exp_area; range != 0; range = range->next) {
        count++;
    }
    if (write_cmn_bytes(g_reg_file, &count, sizeof(count)) == -1) {
        fatal_error(SHC_MSG_WRITE_FAILED);
    }
    if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
        printf(TRACE_NUM, count);
    }
    // A constant loaded at the function's start is live from expression 1,
    // which is its load.
    if (reg->set == LREG_EXPRESSION &&
        reg->chain.data->contents != CONST_BLOCK_TEMP &&
        reg->chain.data->dom_type == NO_DOM) {
        range = reg->exp_area;
        range->st = 1;
    }
    for (range = reg->exp_area; range != 0; range = range->next) {
        if (write_cmn_bytes(g_reg_file, &range->st, sizeof(range->st)) == -1) {
            fatal_error(SHC_MSG_WRITE_FAILED);
        }
        if (write_cmn_bytes(g_reg_file, &range->en, sizeof(range->en)) == -1) {
            fatal_error(SHC_MSG_WRITE_FAILED);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
            printf(TRACE_RANGE, range->st, range->en);
        }
    }
}

void SHC_CDECL write_lreg_symbols(lreg *reg)
{
    short symbol;
    short count;
    lreg *member;

    symbol = get_lreg_symx(reg);
    // VC6 builds the originals of R04 and later only from this conditional.
    // From the if, the function has 251 bytes for 242. VC4.1 needs the if:
    // from the conditional, it has 257 bytes for 259.
#if SHC_VC6
    count = (short)(symbol >= 0 ? 1 : 0);
#else
    count = 0;
    if (symbol >= 0) {
        count = 1;
    }
#endif
    if (reg->bind != 0) {
        for (member = reg->bind->bakbind; member != 0;
             member = member->bakbind) {
            if (get_lreg_symx(member) > 0) {
                count++;
            }
        }
    }
    if (write_cmn_bytes(g_reg_file, &count, sizeof(count)) == -1) {
        fatal_error(SHC_MSG_WRITE_FAILED);
    }
    if (count != 0) {
        if (symbol > 0) {
            if (write_cmn_bytes(g_reg_file, &symbol, sizeof(symbol)) == -1) {
                fatal_error(SHC_MSG_WRITE_FAILED);
            }
        }
        for (member = reg->bakbind; member != 0; member = member->bakbind) {
            symbol = get_lreg_symx(member);
            if (symbol > 0) {
                if (write_cmn_bytes(g_reg_file, &symbol, sizeof(symbol)) ==
                    -1) {
                    fatal_error(SHC_MSG_WRITE_FAILED);
                }
            }
        }
    }
}

short SHC_CDECL get_lreg_symx(lreg *reg)
{
    short symx;
    il_node *node;

    symx = -1;
    if (reg->set == LREG_WEB || reg->set == LREG_INACTIVE) {
        node = reg->chain.web->node;
        if (node->op == IL_ID) {
            symx = node->symx;
        } else {
            node = node->child;
            if (node == 0) {
                return -1;
            }
            if (node->op == IL_ID) {
                symx = node->symx;
            } else {
                symx = node->child->symx;
            }
        }
    } else if (reg->set == LREG_MEMORY ||
               (reg->set == LREG_EXPRESSION &&
                reg->chain.data->contents != CONST_BLOCK_TEMP)) {
        // VC4.1 and VC6 lay out the originals' branches only with this walk
        // written apart from the one above. Merged, VC4.1 has 102 bytes for
        // 139 and VC6 112 for 118.
        node = reg->chain.data->uses->node;
        if (node->op == IL_ID) {
            symx = node->symx;
        } else {
            node = node->child;
            if (node == 0) {
                return -1;
            }
            if (node->op == IL_ID) {
                symx = node->symx;
            } else {
                symx = node->child->symx;
            }
        }
    }
    return symx;
}

void SHC_CDECL dump_web_chain(dutbl *web, char *title)
{
    printf(TRACE_WEB_CHAIN_PRINT, title);
    while (web != 0) {
        printf(TRACE_CURRENT_BLOCK_IL, (unsigned int)(unsigned long)web,
               (unsigned int)(unsigned long)web->block, (int)web->block->number,
               (unsigned int)(unsigned long)web->node, (int)web->node->pp);
        web = web->next;
    }
}

void SHC_CDECL dump_lreg(int index, lreg *reg, char *title)
{
    const char *set_name;
    il_node *node;
    short symbol;
    char *name;
    int column;
    const_use *use;
    dutbl *def_use;
    life_link *life;
    exp_range *range;
    lreg_cell *clash;
    // VC4.1 builds R26's original only with the exp area's and the clashes'
    // columns counted in a local of their own. Counted in column, 19 of the
    // function's 913 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5026
    int range_column;
#define DUMP_COLUMN range_column
#else
#define DUMP_COLUMN column
#endif

    if (title != 0) {
        printf("\"%s\"\n", title);
    }
    if (reg->set == LREG_WEB) {
        set_name = "WEB CHAIN";
    } else if (reg->set == LREG_INACTIVE) {
        set_name = TRACE_DELETE_WEB;
    } else if (reg->set == LREG_MEMORY) {
        set_name = TRACE_MEMORY_ALLOCATED;
    } else {
        set_name = TRACE_CONST_DATA;
    }
    printf(TRACE_LREG_PREG_SET, (unsigned int)(unsigned long)reg, index,
           (int)reg->pregno, set_name);
    printf("\n");

    if (reg->set == LREG_WEB) {
        node = reg->chain.web->node;
        if (node->op != IL_ID) {
            node = node->child;
        }
        symbol = node->symx;
        if (symbol > 0) {
            name = g_symtab[symbol].name;
        } else {
            name = "";
        }
        printf(TRACE_SYMNO_LEAFNO_NAME, (int)symbol, (int)node->nleaf, name);
        printf("\n");
    }

    printf(TRACE_PRIORI_PROFIT, reg->priori, reg->profit);

    if (reg->set == LREG_WEB || reg->set == LREG_INACTIVE) {
        printf(TRACE_CHAINED_NODES);
        column = 0;
        for (def_use = reg->chain.web; def_use != 0; def_use = def_use->next) {
            column++;
            if (column > 14) {
                column = 1;
                printf(TRACE_LREG_INDENT);
            }
            printf(" %3d", (int)def_use->node->pp);
        }
    } else {
        printf(TRACE_CONTENTS_VALUE,
               reg->chain.data->contents == CONST_AGGREGATE_OR_FUNCTION
                   ? TRACE_ADDRESS_CONST
                   : TRACE_NUMBER_CONST,
               reg->chain.data->value);
        printf("\n");
        printf(TRACE_CHAINED_NODES);
        column = 0;
        for (use = reg->chain.data->uses; use != 0; use = use->next) {
            column++;
            if (column > 14) {
                column = 1;
                printf(TRACE_LREG_INDENT);
            }
            printf(" %3d", (int)use->node->pp);
        }
        printf("\n");
        switch (reg->chain.data->dom_type) {
        case NO_DOM:
            printf(TRACE_DOMINATOR_TYPE_NO_DOM);
            break;
        case EX_DOM:
            printf(TRACE_DOMINATOR_TYPE_EX_DOM);
            break;
        case SELF_DOM:
            printf(TRACE_DOMINATOR_TYPE_SELF_DOM);
            break;
        }
        printf("\n");
        printf(TRACE_DOMINATOR_BLOCK_NO);
        if (reg->chain.data->dom_type == NO_DOM) {
            printf(TRACE_NOT_DOMINATOR);
        } else {
            printf("%d", (int)reg->chain.data->dom_block->number);
        }
    }

    printf("\n");
    column = 0;
    sort_life_areas(reg);
    printf(TRACE_LIFE_AREA);
    for (life = reg->life; life != 0; life = life->next) {
        column++;
        if (column > 7) {
            column = 1;
            printf(TRACE_RANGE_INDENT);
        }
        printf("{%3d,%3d}", (int)life->range->st, (int)life->range->en);
    }
    printf("}\n");

    DUMP_COLUMN = 0;
    printf(TRACE_EXP_AREA);
    for (range = reg->exp_area; range != 0; range = range->next) {
        DUMP_COLUMN++;
        if (DUMP_COLUMN > 7) {
            DUMP_COLUMN = 1;
            printf(TRACE_RANGE_INDENT);
        }
        printf("{%3d,%3d}", range->st, range->en);
    }
    printf("}\n");

    DUMP_COLUMN = 0;
    printf(TRACE_CLASHED_LREGS);
    for (clash = reg->clashed; clash != 0; clash = clash->next) {
        DUMP_COLUMN++;
        if (DUMP_COLUMN > 6) {
            DUMP_COLUMN = 1;
            printf(TRACE_LREG_INDENT);
        }
        printf(" %08x", (unsigned int)(unsigned long)clash->lreg);
    }
    printf("\n");
    printf(TRACE_BIND_AT, (unsigned int)(unsigned long)reg->bind);
#undef DUMP_COLUMN
    printf(TRACE_BAKBIND_AT, (unsigned int)(unsigned long)reg->bakbind);
}

void SHC_CDECL assign_registers_without_allocation(il_node *node)
{
    il_node *child;
    noalloc_leaf *leaf;
    noalloc_leaf *prev SHCMDL_NATIVE_INIT(0);
    noalloc_rec rec;

    for (child = node->child; child != 0; child = child->next) {
        assign_registers_without_allocation(child);
    }
    if (node->op == IL_ID &&
        (node->symx < 0 || g_symtab[node->symx].sclass == SYM_AUTO ||
         g_symtab[node->symx].sclass == SYM_REGISTER)) {
        leaf = g_noalloc_leaf_regs;
        while (leaf != 0) {
            prev = leaf;
            if (leaf->nleaf == (int)node->nleaf) {
                break;
            }
            leaf = leaf->next;
        }
        if (leaf == 0) {
            leaf = regalloc_alloc(sizeof *leaf);
            leaf->nleaf = node->nleaf;
            leaf->lregno = g_lreg_count;
            g_lreg_count++;
            leaf->pregno = g_int_reg_count;
            if (g_int_reg_count == SHCMDL_REG_R4) {
                g_int_reg_count = -1;
            } else {
                g_int_reg_count--;
            }
            rec.lregno = (short)leaf->lregno;
            rec.pregno = (short)leaf->pregno;
            rec.type = (short)(signed char)node->type;
            write_cmn_bytes(g_reg_file, &rec, sizeof(rec));
            if (g_noalloc_leaf_regs == 0) {
                g_noalloc_leaf_regs = leaf;
            } else {
                prev->next = leaf;
            }
        }
        node->lreg = (short)leaf->lregno;
    }
}
