// The IL files' reader and writer, the IL node pools, and fatal_error and
// report_error. write_interrupt_options, a .sym writer, is here too.
#include "shcmdl_driver.h"

// A structure or array carries its byte size after its type in an IL file.
// kind is the type under TY_ALIGNED_KIND_MASK.
#define HAS_AGGREGATE_SIZE(kind)                                               \
    ((kind) == TY_STRUCT || (kind) == TY_STRUCT_ALIGN4 ||                      \
     (kind) == TY_ARRAY || (kind) == TY_ARRAY_ALIGN4)

il_node *SHC_CDECL read_il_node(void)
{
    il_node *node;
    short base_symbol;

    if (g_alloc_node_fn == 0) {
        fatal_error(SHCMDL_MSG_UNKNOWN_KIND);
    }
    node = g_alloc_node_fn();
    if (node == 0) {
        return node;
    }
    read_ila_bytes(1, &node->op);
    switch (node->op) {
    default:
        read_node_type(node);
        break;
    case IL_FUNC:
    case IL_BLOCK:
    case IL_SWITCH:
    case IL_GOTO:
    case IL_GLABEL:
    case IL_CLABEL:
    case IL_DLABEL:
        read_ila_bytes(2, (char *)&node->symx);
        break;
    case IL_ID:
        read_ila_bytes(2, (char *)&node->symx);
        node->type = (unsigned char)g_symtab[node->symx].type;
#if SHC_RELEASE >= 5101
        // From R01 on an IL_ID also takes its symbol's size.
        node->val = g_symtab[node->symx].size;
#endif
        break;
    case IL_CALL:
        read_node_type(node);
        read_ila_bytes(1, (char *)&node->call_param_count);
        // SHCMDL passes the front end's call flags, bits 0 and 1 of this
        // byte, through to SHCGEN unread. In memory the byte sits in
        // call_flags' high byte, where IL_CALL_TAIL_CANDIDATE is.
        read_ila_bytes(1, (char *)&node->call_flags);
        node->call_flags <<= IL_CALL_FLAGS_SHIFT;
        break;
    case IL_QUALIFY:
        read_node_type(node);
        read_ila_bytes(4, (char *)&node->val2);
        break;
    case IL_B_QUALIFY:
        read_node_type(node);
        read_ila_bytes(4, (char *)&node->val2);
        read_ila_bytes(1, (char *)&node->boff);
        read_ila_bytes(1, (char *)&node->bsiz);
        break;
    case IL_CONST:
        read_node_type(node);
        if ((node->type & TY_UNQUALIFIED_MASK) == TY_POINTER) {
            read_ila_bytes(2, (char *)&base_symbol);
            node->val2 = base_symbol;
        }
        read_ila_bytes((unsigned int)const_value_size(
                           (char)(node->type & TY_UNQUALIFIED_MASK)),
                       (char *)&node->val);
        break;
    case IL_PRI:
    case IL_PRD:
    case IL_POI:
    case IL_POD:
        read_node_type(node);
        read_ila_bytes(4, (char *)&node->val);
        break;
    case IL_ASM:
        read_ila_bytes(4, (char *)&node->val);
        read_ila_bytes(4, (char *)&node->val2);
        break;
    case IL_FILE:
    case IL_E_FILE:
    case IL_E_BLOCK:
    case IL_EMPTY:
    case IL_IF:
    case IL_FOR:
    case IL_WHILE:
    case IL_DO:
    case IL_BREAK:
    case IL_CONTINUE:
    case IL_NULL:
    case IL_ARG:
    case IL_E_ARG:
        break;
    }
    read_ila_bytes(2, (char *)&node->filn);
    read_ila_bytes(2, (char *)&node->line);
    read_ila_bytes(2, (char *)&node->listno);
    return node;
}

int SHC_CDECL const_value_size(int type_class)
{
    switch (type_class) {
    case TY_DOUBLE:
        return 8;
    case TY_LDOUBLE:
        return 12;
    // This case adds nothing to default but the comparison the original makes
    // for it. Without it VC4.1's function is 32 bytes, not 38, in R10 to R03,
    // and 21 of VC6's 32 bytes differ in R04 to R13.
    case TY_POINTER:
        return 4;
    default:
        return 4;
    }
}

void SHC_CDECL read_node_type(il_node *node)
{
    unsigned char kind;

    read_ila_bytes(1, (char *)&node->type);
    kind = (unsigned char)(node->type & TY_ALIGNED_KIND_MASK);
    if (HAS_AGGREGATE_SIZE(kind)) {
        read_ila_bytes(4, (char *)&node->val);
    }
}

void SHC_CDECL write_node_type(il_node *node)
{
    unsigned char kind;

    write_ilb_bytes(1, &node->type);
    kind = (unsigned char)(node->type & TY_ALIGNED_KIND_MASK);
    if (HAS_AGGREGATE_SIZE(kind)) {
        write_ilb_bytes(4, &node->val);
    }
}

void SHC_CDECL read_ila_bytes(unsigned int size, char *buf)
{
    int count;

    count = read_cmn_bytes((shc_file *)g_tree_in_file, buf, size);
    // The originals fail only when nothing is read. The native build fails
    // on a short read too, with SHC_MSG_READ_FAILED.
#if defined(_MSC_VER)
    if (count == 0 || count == -1) {
#else
    if (count != (int)size) {
#endif
        fatal_error(SHC_MSG_READ_FAILED);
    }
}

void SHC_CDECL write_ilb_bytes(unsigned int size, const void *buf)
{
    if (write_cmn_bytes(g_tree_out_file, buf, (int)size) == -1) {
        fatal_error(SHC_MSG_WRITE_FAILED);
    }
}

void SHC_CDECL allocate_il_node_block(int count)
{
    int i;
    il_node *p;
    il_node *nodes;

#if SHC_RELEASE == 5010
    nodes = (il_node *)pool_alloc(count * (int)sizeof(il_node));
    if (nodes == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
#else
    while ((nodes = (il_node *)pool_alloc(count * (int)sizeof(il_node))) == 0) {
        if (count > 10) {
            count = (int)(count * g_node_alloc_decay);
        } else {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
            break;
        }
    }
#endif
    // VC6 builds R04 to R13's original only with the cursor p and the count
    // i: the function is 128 bytes, not 133, otherwise. VC4.1 builds R10 to
    // R03 either way.
    p = nodes;
    g_inline_node_free_list = nodes;
    for (i = count - 1; i > 0; i--) {
        p->next = p + 1;
        p++;
    }
    p->next = 0;
}

void SHC_CDECL write_il_node(il_node *node)
{
    int write_lreg;
    int write_block_flags;
    int write_fr0;
    short base_symbol;

    write_lreg = 0;
    write_block_flags = 0;
    write_fr0 = 0;
    write_ilb_bytes(1, &node->op);
    // VC6 lays the arms out in this order in R04 to R13. With IL_ASM, the
    // operators without fields and IL_E_BLOCK ahead of IL_CALL, and IL_ID and
    // IL_CONST after default, more than 460 of its 630 bytes differ. VC4.1
    // builds R10 to R03 either way.
    switch (node->op) {
    case IL_E_BLOCK:
        write_block_flags = 1;
        break;
    case IL_BLOCK:
        write_block_flags = 1;
        // fall through
    case IL_FUNC:
    case IL_SWITCH:
    case IL_GOTO:
    case IL_GLABEL:
    case IL_CLABEL:
    case IL_DLABEL:
        write_ilb_bytes(2, &node->symx);
        break;
    case IL_ID:
        write_lreg = 1;
        write_fr0 = 1;
        write_ilb_bytes(2, &node->symx);
        break;
    case IL_CALL:
        write_node_type(node);
        write_ilb_bytes(1, &node->call_param_count);
        // The byte written holds the front end's two bits, and
        // IL_CALL_TAIL_CANDIDATE as bit 2. The node keeps the shifted value.
        node->call_flags >>= IL_CALL_FLAGS_SHIFT;
        write_ilb_bytes(1, &node->call_flags);
        break;
    case IL_QUALIFY:
        write_node_type(node);
        write_ilb_bytes(4, &node->val2);
        break;
    case IL_B_QUALIFY:
        write_node_type(node);
        write_ilb_bytes(4, &node->val2);
        write_ilb_bytes(1, &node->boff);
        write_ilb_bytes(1, &node->bsiz);
        break;
    case IL_CONST:
        write_node_type(node);
        if ((node->type & TY_UNQUALIFIED_MASK) == TY_POINTER) {
            base_symbol = (short)node->val2;
            write_ilb_bytes(2, &base_symbol);
        }
        write_ilb_bytes((unsigned int)const_value_size(
                            (char)(node->type & TY_UNQUALIFIED_MASK)),
                        &node->val);
        break;
    case IL_PRI:
    case IL_PRD:
    case IL_POI:
    case IL_POD:
        write_node_type(node);
        write_ilb_bytes(4, &node->val);
        break;
    case IL_ASM:
        write_ilb_bytes(4, &node->val);
        write_ilb_bytes(4, &node->val2);
        break;
    case IL_A_ADD:
    case IL_A_SUB:
    case IL_A_MUL:
    case IL_A_DIV:
    case IL_ASSIGN:
    case IL_COMMA:
        write_fr0 = 1;
        // fall through
    default:
        write_node_type(node);
        break;
    case IL_FILE:
    case IL_E_FILE:
    case IL_EMPTY:
    case IL_IF:
    case IL_FOR:
    case IL_WHILE:
    case IL_DO:
    case IL_BREAK:
    case IL_CONTINUE:
    case IL_NULL:
    case IL_ARG:
    case IL_E_ARG:
        break;
    }
    write_ilb_bytes(2, &node->filn);
    write_ilb_bytes(2, &node->line);
    write_ilb_bytes(2, &node->listno);
    if (write_lreg != 0) {
        write_ilb_bytes(2, &node->lreg);
    }
    if (write_block_flags != 0) {
        write_ilb_bytes(1, &node->val);
    }
    if (write_fr0 != 0) {
        write_ilb_bytes(1, &node->fr0set);
    }
}

il_node *SHC_CDECL read_il_operands(il_node *node)
{
    short count;
    il_node *prev;
    il_node *child;

    prev = 0;
    count = g_il_op_operand_count[(int)node->op];
    while (count-- != 0) {
        child = read_il_tree(node);
        if (child == 0) {
            node = 0;
            break;
        }
        if (prev != 0) {
            prev->next = child;
        } else {
            node->child = child;
        }
        prev = child;
        child->parent = node;
        if ((node->op == IL_BLOCK && child->op == IL_E_BLOCK) ||
            (node->op == IL_ARG && child->op == IL_E_ARG)) {
            break;
        }
    }
    return node;
}

void SHC_CDECL write_interrupt_options(symbol_rec *sym)
{
    write_symbol_bytes(g_sym_file, &sym->interrupt_options, 1);
    if ((sym->interrupt_options & INTERRUPT_SP) != 0) {
        if ((sym->interrupt_options & INTERRUPT_SP_SYMBOL) != 0) {
            write_symbol_bytes(g_sym_file, &sym->interrupt_stack, 2);
        } else {
            write_symbol_bytes(g_sym_file, &sym->interrupt_stack, 4);
        }
    }
    if ((sym->interrupt_options & INTERRUPT_TN) != 0) {
        write_symbol_bytes(g_sym_file, &sym->trap_number, 4);
    }
}

il_node *SHC_CDECL read_il_tree(il_node *parent)
{
    il_node *node;

    (void)parent;
    node = read_il_node();
    if (node != 0) {
        node = read_il_operands(node);
    }
    return node;
}

void SHC_CDECL write_il_tree(il_node *node)
{
    while (node != 0) {
        write_il_node(node);
        write_il_tree(node->child);
        node = node->next;
    }
}

void SHC_CDECL init_il_node_pool(int count)
{
    g_il_node_pool =
        (il_node *)alloc_pool_nodes((int)sizeof(*g_il_node_pool), count);
    if (g_il_node_pool == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    g_il_node_pool_count = count;
    reset_il_node_pool();
}

void SHC_CDECL reset_il_node_pool(void)
{
    g_node_free_list = g_il_node_pool;
    link_pool_nodes();
}

int SHC_CDECL fatal_error(int errcode)
{
    report_error(errcode);
    return stock_exit(SHC_STAGE_EXIT_CODE(g_max_error_level));
}

void SHC_CDECL report_error(int errcode)
{
    report_message(errcode, 0, 0);
}
