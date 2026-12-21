// The debug dumps of IL trees, the leaf table, the loop tree and the block
// chain, which print to stdout.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

// The width of the leaf table's name column.
#define LEAF_NAME_WIDTH 13

void SHC_CDECL dump_tree(il_node *node, short depth, char *title)
{
    printf(TRACE_TREE_DUMP);
    printf(TRACE_TREE_TITLE, title);
    stock_fflush(&g_stdout_file);
    dump_tree_rec(node, depth);
    stock_fflush(&g_stdout_file);
}

void SHC_CDECL dump_tree_rec(il_node *node, int depth)
{
    il_node *ch;

    if (node == 0) {
        return;
    }
    dump_tree_node(node, (short)depth);
    for (ch = node->child; ch != 0; ch = ch->next) {
        if (ch->next != 0) {
            g_tree_dump_more[depth + 1] = 1;
        } else {
            g_tree_dump_more[depth + 1] = 0;
        }
        dump_tree_rec(ch, depth + 1);
    }
}

void SHC_CDECL dump_qualify_fields(il_node *node)
{
    printf(" ofst:%d", node->val2);
    if (node->op == IL_B_QUALIFY) {
        printf(TRACE_BOFF_BSIZ, (int)(signed char)node->boff,
               (int)(signed char)node->bsiz);
    }
}

void SHC_CDECL dump_constant_value(il_node *node)
{
    unsigned char ty;

    ty = node->type;
    if ((ty & TY_KIND_MASK) == TY_INTEGER) {
        if ((ty & TY_UNSIGNED) != 0) {
            printf(" val[%u]", (unsigned int)node->val);
        } else {
            printf(" val[%d]", node->val);
        }
    } else if ((ty & TY_KIND_MASK) == TY_FLOATING) {
        switch (ty & TY_SIZE_MASK) {
        case TY_SIZE_FLOAT:
            dump_value_bytes((unsigned char *)&node->val, 4);
            break;
        case TY_SIZE_DOUBLE:
            dump_value_bytes((unsigned char *)&node->val, 8);
            break;
        case TY_SIZE_LDOUBLE:
            dump_value_bytes((unsigned char *)&node->val, 12);
            break;
        }
    } else if ((ty & TY_KIND_MASK) == TY_POINTER) {
        printf(TRACE_END_OFFSET, node->val2, node->val);
    }
}

void SHC_CDECL dump_value_bytes(unsigned char *bytes, int count)
{
    int i;

    printf(" val[");
    for (i = 0; i < count; i++) {
        printf("%02x", (unsigned int)bytes[i]);
    }
    printf("]");
}

void SHC_CDECL dump_leaf_table(void)
{
    int i;
    int symno;
    // VC6 builds R04 to R13's original only with len an unsigned int and the
    // ternary: the function is 529 bytes, not 523, otherwise. VC4.1 builds R10
    // to R03 either way.
    unsigned int len;
    char name[16];

    printf(TRACE_LEAF_TABLE);
    printf(TRACE_LEAF_RULE);
    printf(TRACE_LEAF_HEADER);
    for (i = 1; i <= (int)g_leaf_count; i++) {
        printf(TRACE_LEAF_RULE);
        symno = g_leaf_table[i].symno;
        if (symno > 0) {
            len = g_symtab[symno].name_len > LEAF_NAME_WIDTH
                      ? LEAF_NAME_WIDTH
                      : g_symtab[symno].name_len;
            strncpy(name, g_symtab[symno].name, len);
            name[len] = '\0';
        } else {
            strcpy(name, "TEMP");
            sprintf(name + 4, "%d", -symno);
        }
        printf(TRACE_LEAF_ROW, i, name, symno, (int)g_leaf_table[i].flag,
               (unsigned long)g_leaf_table[i].definitions,
               (unsigned long)g_leaf_table[i].uses);
        if ((g_debug_flags & SHCMDL_DEBUG_DUMP_DETAIL) != 0) {
            printf("flag = 0");
            if ((g_leaf_table[i].flag & LF_NODEF) != 0) {
                printf(" | LF_NODEF");
            }
            if ((g_leaf_table[i].flag & LF_INDVAR) != 0) {
                printf(" | LF_INDVAR");
            }
            if ((g_leaf_table[i].flag & LF_EXPVOL) != 0) {
                printf(" | LF_EXPVOL");
            }
            if ((g_leaf_table[i].flag & LF_IMPVOL) != 0) {
                printf(" | LF_IMPVOL");
            }
            if ((g_leaf_table[i].flag & LF_CNDASS) != 0) {
                printf(" | LF_CNDASS");
            }
            if ((g_leaf_table[i].flag & LF_STATIC) != 0) {
                printf(" | LF_STATIC");
            }
            printf(";\n");
            printf("lastnd :");
            if (g_leaf_table[i].lastnd != 0) {
                printf("\n");
                dump_tree_rec(g_leaf_table[i].lastnd, 0);
            } else {
                printf(" NULL\n");
            }
            if (g_leaf_table[i].definitions != 0) {
                dump_bitset(g_leaf_table[i].definitions->words, REACH_DEF_WORDS,
                            "<< GEN >>");
            }
            if (g_leaf_table[i].uses != 0) {
                dump_bitset(g_leaf_table[i].uses->words, LIVE_USE_WORDS,
                            "<< USE >>");
            }
        }
    }
    printf(TRACE_LEAF_RULE);
}

void SHC_CDECL dump_loop_tree_titled(loop_rec *loop, const char *title)
{
    printf(TRACE_LOOP_TABLE_DUMP, title);
    dump_loop_tree(loop, 0);
    printf(TRACE_TREE_EDGE);
}

void SHC_CDECL dump_block_table(bblock *head, const char *title)
{
    bblock *blk;
    unsigned short *usepreg_halves;
    int idx;
    node_list *st;

    printf(TRACE_BASIC_BLOCK_TABLE, title);
    printf(TRACE_BLOCK_RULE);
    blk = head;
    while (blk != 0) {
        printf(TRACE_CURRENT_NUMBER_ADDRESS, (int)blk->number,
               (unsigned int)(unsigned long)blk);
        printf(TRACE_STARTPP_ENDPP, (unsigned int)blk->startpp,
               (unsigned int)blk->endpp);
        printf(TRACE_LOOP_TABLE_PTR, (unsigned int)(unsigned long)blk->lptbl);
        printf("\n");
        // The startexpp and endexpp labels print usepreg's two 16-bit halves:
        // no bblock field holds expression numbers. The printf after them
        // prints usepreg whole, on the same line.
        usepreg_halves = (unsigned short *)&blk->usepreg;
        printf(TRACE_STARTEXPP_ENDEXPP, (unsigned int)usepreg_halves[0],
               (unsigned int)usepreg_halves[1]);
        printf(TRACE_USEPREG, blk->usepreg);
        printf(TRACE_USEFREG, blk->usefreg);
        printf("| suclist=");
        if (blk->suclst == 0) {
            printf("NULL\n");
        } else {
            dump_block_numbers(blk->suclst);
        }
        printf("| prelist=");
        if (blk->prelst == 0) {
            printf("NULL\n");
        } else {
            dump_block_numbers(blk->prelst);
        }
        printf("| bn_next=");
        if (blk->bn_next == 0) {
            printf("NULL\n");
        } else {
            printf("%5d:\n", (int)blk->bn_next->number);
        }
        printf("| b_trelst=");
        if (blk->ilnode == 0) {
            printf("NULL\n");
        } else {
            dump_tree_node(blk->ilnode->node, 1);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) == SHCMDL_DEBUG_REG_DUMP) {
            printf(TRACE_D_IN, blk->reach_in->words[0], blk->reach_in->words[1],
                   blk->reach_in->words[2], blk->reach_in->words[3],
                   blk->reach_in->words[4], blk->reach_in->words[5],
                   blk->reach_in->words[6], blk->reach_in->words[7]);
            printf(TRACE_L_IN, blk->live_in->words[0], blk->live_in->words[1],
                   blk->live_in->words[2], blk->live_in->words[3],
                   blk->live_in->words[4], blk->live_in->words[5],
                   blk->live_in->words[6], blk->live_in->words[7]);
            printf(TRACE_BLOCK_WORDS, blk->live_in->words[8],
                   blk->live_in->words[9], blk->live_in->words[10],
                   blk->live_in->words[11], blk->live_in->words[12],
                   blk->live_in->words[13], blk->live_in->words[14],
                   blk->live_in->words[15]);
            printf(TRACE_OUT, blk->live_out->words[0], blk->live_out->words[1],
                   blk->live_out->words[2], blk->live_out->words[3],
                   blk->live_out->words[4], blk->live_out->words[5],
                   blk->live_out->words[6], blk->live_out->words[7]);
            printf(TRACE_BLOCK_WORDS, blk->live_out->words[8],
                   blk->live_out->words[9], blk->live_out->words[10],
                   blk->live_out->words[11], blk->live_out->words[12],
                   blk->live_out->words[13], blk->live_out->words[14],
                   blk->live_out->words[15]);
        }
        if ((g_debug_flags & SHCMDL_DEBUG_REG_DUMP) != 0) {
            for (st = blk->statics, idx = 1; st != 0; st = st->next, idx++) {
                printf(TRACE_LOCAL_STATIC_DATAS, idx);
                dump_tree_node(st->node, 2);
            }
        }
        blk = blk->bn_next;
        printf(TRACE_BLOCK_RULE);
    }
}

void SHC_CDECL dump_block_numbers(block_list *list)
{
    int count;

    count = 0;
    while (list != 0) {
        count++;
        printf("%5d:", (int)list->block->number);
        list = list->next;
        if (count > 10 && list != 0) {
            count = 0;
            printf(TRACE_BLOCK_INDENT);
        }
    }
    printf("\n");
}

void SHC_CDECL dump_tree_node(il_node *node, short depth)
{
    short i;
    char op;
    short symx;
    char *name;

    for (i = 0; i < depth; i++) {
        if (g_tree_dump_more[i] != 1) {
            printf("   ");
        } else {
            printf("|  ");
        }
    }
    op = node->op;
    printf("+%s", g_op_names[(int)op]);
    if (op >= IL_CAST && op != IL_CALL && op != IL_ARG && op != IL_NULL &&
        op != IL_E_ARG) {
        dump_type(node->type);
    }
    if (g_dump_line_info != 0) {
        printf(TRACE_FILN_LINE_LISTNO, (int)node->filn,
               (unsigned int)node->line, (int)node->listno);
    }
    symx = node->symx;
    if (symx != 0) {
        if (op == IL_SWITCH || op == IL_CLABEL || op == IL_DLABEL) {
            printf(" symx:%d", (int)symx);
        } else {
            if (symx > 0 && g_symtab[symx].name != 0) {
                name = g_symtab[symx].name;
            } else {
                name = "";
            }
            printf(TRACE_NODE_SYMX, (int)symx, name);
        }
    }
    if (node->lreg != 0) {
        printf(" lreg:%d", (int)node->lreg);
    }
    if (op == IL_ID) {
        if (node->symx > 0) {
            printf(TRACE_NODE_MS_LEAF, (int)g_symtab[node->symx].ms_leaf);
        }
        printf(" nleaf:%d", (int)node->nleaf);
    }
    if (op == IL_QUALIFY || op == IL_B_QUALIFY) {
        dump_qualify_fields(node);
    }
    if (op == IL_CONST) {
        dump_constant_value(node);
    }
    if (op == IL_ASM) {
        printf(" asmno:%d", node->val);
        printf(TRACE_NODE_ASMSIZE, node->val2);
    }
    if (op == IL_CALL && (node->call_flags & IL_CALL_TAIL_CANDIDATE) != 0) {
        printf(" tail :");
    }
    if (op == IL_PRI || op == IL_PRD || op == IL_POI || op == IL_POD) {
        printf(" size=%d", node->val);
    }
    if (node->filn != 0) {
        printf(" nfiln=%d", (int)node->filn);
    }
    if (node->line != 0) {
        printf(" nline=%u", (unsigned int)node->line);
    }
    if ((op == IL_BLOCK || op == IL_E_BLOCK) &&
        (node->val & IL_BLOCK_OMITS_MARKERS) != 0) {
        printf(" blkflg=ON");
    }
    if (node->pp != 0) {
        printf(" pp=%d", (unsigned int)node->pp);
    }
    if (node->expp != 0) {
        printf(" expp=%d", (unsigned int)node->expp);
    }
    if (node->refcnt != 0) {
        printf(TRACE_NODE_REFCNT, (unsigned int)node->refcnt);
    }
    if (node->flag != 0) {
        printf(TRACE_NODE_FLAG, (int)node->flag);
        if ((node->flag & IL_LAST_USE) != 0) {
            printf("(LASTUSE)");
        }
    }
    if (node->flag2 != 0) {
        printf(TRACE_NODE_FLAG2, (int)(short)node->flag2);
    }
    if (node->fr0set != 0) {
        printf(" FR0set");
    }
    if (node->ivno != 0) {
        printf(" ivno=%d", (int)node->ivno);
    }
    if (node->invno != 0) {
        printf(" invno=%d", (int)node->invno);
    }
    if ((g_debug_flags & SHCMDL_DEBUG_DUMP_DETAIL) != 0) {
        printf(TRACE_C_S_F_N, (unsigned int)(unsigned long)node,
               (unsigned int)(unsigned long)node->child,
               (unsigned int)(unsigned long)node->parent,
               (unsigned int)(unsigned long)node->next);
        if (node->cmnexp != 0) {
            printf(TRACE_NODE_CMNEXP,
                   (unsigned int)(unsigned long)node->cmnexp);
        }
        if (node->refchn != 0) {
            printf(TRACE_NODE_REFCHN,
                   (unsigned int)(unsigned long)node->refchn);
        }
    }
    printf("\n");
    stock_fflush(&g_stdout_file);
}
