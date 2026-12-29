// The life of a node's descriptor: made, with its usage and its register slots
// empty, emptied again for another choice, and freed.
#include "shcgen_codegen.h"

// What each builtin's name begins with. From R28 on, the originals keep its
// bytes with g_builtin_names and g_builtin_ids, as a static array does: R28's
// function's own, and the later releases' file's.
#if SHC_RELEASE >= 5031
static const char s_builtin_prefix[] = "_builtin_";
#endif
#if SHC_RELEASE >= 5028
#define BUILTIN_PREFIX s_builtin_prefix
#else
#define BUILTIN_PREFIX "_builtin_"
#endif

#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_crt.h"
#include "shcgen_expr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_statement.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// ID n's entry in g_symbol_table. VC6 builds R04 to R13 only with the index
// computed at each use: from symbol_index, R04 has 2512 bytes for 2564. VC4.1
// builds R10 to R03 only from symbol_index: without it, no count of names above
// the function gives R10's, R32's or R03's registers.
#if SHC_VC6
#define ID_SYMBOL(n) SHCGEN_NODE_SYMBOL(n)
#else
#define ID_SYMBOL(n) g_symbol_table[symbol_index]
#endif

void SHC_CDECL init_node_descriptors(shcgen_node *node)
{
    shcgen_lreg_entry *entry;
    shcgen_node *parent;
    shcgen_node *child;
    shcgen_node *arg1;
    shcgen_node *arg2;
    shcgen_node_desc *pdesc;
    int position;
    unsigned int i;
#if !SHC_VC6
    int symbol_index;
#endif
    short parent_has_effect;
    short marks_enclosing_call;
    short has_parent_desc;
    unsigned char parent_op;
    short lreg_no;
    signed char parent_usage;
    signed char usage;
    unsigned char type_kind;
    char *symbol_name;
    signed char builtin_id;
    signed char op;

    parent_has_effect = 0;
    marks_enclosing_call = 0;
    if (node->op == SHCGEN_IL_ID) {
        if (node->symx < 0) {
            lreg_no = (short)SHCGEN_ABS_INDEX((int)node->lreg);
            entry = g_lreg_table;
            while (entry->lreg != 0 && entry->lreg != lreg_no) {
                entry++;
            }
            node->type = entry->type;
        } else {
#if !SHC_VC6
            symbol_index =
                SHCGEN_ABS_INDEX((int)node->symx + SHCGEN_SYMBOL_BIAS);
#endif
            node->type = ID_SYMBOL(node).type;
            // A structure or array takes its size in bytes from its symbol.
            if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_STRUCT ||
                (node->type & SHCGEN_TY_BASE_MASK) ==
                    (SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_2) ||
                (node->type & SHCGEN_TY_BASE_MASK) ==
                    (SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_4) ||
                (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_ARRAY ||
                (node->type & SHCGEN_TY_BASE_MASK) ==
                    (SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_2) ||
                (node->type & SHCGEN_TY_BASE_MASK) ==
                    (SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_4)) {
                node->val = ID_SYMBOL(node).info.size;
            }
        }
    }

    // Each register slot starts at -1, none, since 0 is R0.
    node->desc = alloc_zeroed((int)sizeof *node->desc);
    for (i = 0; i < SHCGEN_TEMPLATE_REG_COUNT; i++) {
        node->desc->template_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_TEMPLATE_MOVE_COUNT; i++) {
        node->desc->template_move_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_TRANSFER_REG_COUNT; i++) {
        node->desc->transfer_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_TRANSFER_MOVE_COUNT; i++) {
        node->desc->transfer_move_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_FORCED_PUSH_COUNT; i++) {
        node->desc->forced_push_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_COND_REG_COUNT; i++) {
        node->desc->cond_regs[i] = -1;
    }
    node->desc->addr_reg = -1;
    node->desc->saved_move_reg = -1;

    parent = node->parent;
    parent_op = parent->op;
    position = operand_index(node);
    usage = SHCGEN_USE_DISCARD;
    pdesc = parent->desc;
    if (pdesc != 0) {
        has_parent_desc = 1;
        parent_usage = pdesc->usage;
    } else {
        has_parent_desc = 0;
        parent_usage = SHCGEN_USE_DISCARD;
    }

    switch (parent_op) {
    case SHCGEN_IL_BLOCK:
    case SHCGEN_IL_GLABEL:
    case SHCGEN_IL_CLABEL:
    case SHCGEN_IL_DLABEL:
        break;
    case SHCGEN_IL_SWITCH:
        if (position == 1) {
            usage = SHCGEN_USE_VALUE;
            // pdesc is node's own descriptor here, and where an ID skips its
            // template below. VC4.1 gives R10's and R32's functions their
            // registers only so.
            pdesc = node->desc;
            fill_ea(&pdesc->dest, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
            pdesc = node->desc;
            pdesc->pref_regs = SHCGEN_R0_MASK;
            g_used_gpr_mask |= SHCGEN_R0_MASK;
            pdesc = node->desc;
            pdesc->emit_flags |= SHCGEN_NO_DEFER_POST;
            g_r0_used = 1;
        }
        break;
    case SHCGEN_IL_IF:
        if (position == 1) {
            usage = SHCGEN_USE_CONDITION;
        }
        break;
    case SHCGEN_IL_FOR:
        if (position == SHCGEN_FOR_TEST_POSITION) {
            usage = SHCGEN_USE_CONDITION;
        }
        break;
    case SHCGEN_IL_WHILE:
    case SHCGEN_IL_DO:
        if (position == 2) {
            usage = SHCGEN_USE_CONDITION;
        }
        break;
    case SHCGEN_IL_RETURN:
        usage = SHCGEN_USE_VALUE;
        if (SHCGEN_LOAD_STORE_DOUBLE(node->type)) {
            fill_ea(&node->desc->dest, SHC_EA_REG, SHC_REG_DR0, -1, 0, 0, 0);
            g_used_fpr_mask |= SHCGEN_DR_PAIR_BITS(SHC_REG_DR0);
            node->desc->fpref_regs |= SHCGEN_DR_PAIR_BITS(SHC_REG_DR0);
        } else if (SHCGEN_LOAD_STORE_FLOAT(node->type)) {
            fill_ea(&node->desc->dest, SHC_EA_REG, SHC_REG_FR0, -1, 0, 0, 0);
            g_used_fpr_mask |= SHCGEN_FR0_MASK;
            node->desc->fpref_regs |= SHCGEN_FR0_MASK;
        } else if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
                   (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT ||
                   (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||
                   (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||
                   (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FUNCTION) {
            fill_ea(&node->desc->dest, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
            g_used_gpr_mask |= SHCGEN_R0_MASK;
            node->desc->pref_regs |= SHCGEN_R0_MASK;
            g_r0_used = 1;
        } else {
            fill_ea(&node->desc->dest, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0, 0,
                    0);
            node->desc->emit_flags |= SHCGEN_INDIRECT_RESULT;
        }
        break;
    case SHCGEN_IL_PRI:
    case SHCGEN_IL_PRD:
    case SHCGEN_IL_POI:
    case SHCGEN_IL_POD:
        parent_has_effect = 1;
        usage = SHCGEN_USE_LOCATION;
        break;
    case SHCGEN_IL_CAST:
    case SHCGEN_IL_PLUS:
        if (has_parent_desc && pdesc->usage == SHCGEN_USE_CONDITION) {
            usage = SHCGEN_USE_VALUE;
        } else {
            usage = parent_usage;
        }
        break;
    case SHCGEN_IL_MINUS:
    case SHCGEN_IL_ASTER:
    case SHCGEN_IL_CMPL:
    case SHCGEN_IL_ARG:
        usage = SHCGEN_USE_VALUE;
        break;
    case SHCGEN_IL_AMPER:
    case SHCGEN_IL_QUALIFY:
    case SHCGEN_IL_B_QUALIFY:
        usage = SHCGEN_USE_LOCATION;
        break;
    case SHCGEN_IL_NOT:
        usage = parent_usage;
        break;
    case SHCGEN_IL_CALL:
    case SHCGEN_IL_A_ADD:
    case SHCGEN_IL_A_SUB:
    case SHCGEN_IL_A_MUL:
    case SHCGEN_IL_A_DIV:
    case SHCGEN_IL_A_MOD:
    case SHCGEN_IL_A_SL:
    case SHCGEN_IL_A_SR:
    case SHCGEN_IL_A_AND:
    case SHCGEN_IL_A_XOR:
    case SHCGEN_IL_A_OR:
    case SHCGEN_IL_ASSIGN:
        parent_has_effect = 1;
        usage = (signed char)((position == 1) ? SHCGEN_USE_LOCATION
                                              : SHCGEN_USE_VALUE);
        break;
    case SHCGEN_IL_ADD:
    case SHCGEN_IL_SUB:
    case SHCGEN_IL_MUL:
    case SHCGEN_IL_DIV:
    case SHCGEN_IL_MOD:
    case SHCGEN_IL_SL:
    case SHCGEN_IL_SR:
    case SHCGEN_IL_B_AND:
    case SHCGEN_IL_B_XOR:
    case SHCGEN_IL_B_OR:
    case SHCGEN_IL_EQ:
    case SHCGEN_IL_NE:
    case SHCGEN_IL_LT:
    case SHCGEN_IL_LE:
    case SHCGEN_IL_GT:
    case SHCGEN_IL_GE:
        usage = SHCGEN_USE_VALUE;
        break;
    case SHCGEN_IL_AND:
    case SHCGEN_IL_OR:
        // The first operand of && or || is a condition: it decides whether
        // the second runs. The second is one only while the result is used.
        if (parent_usage != SHCGEN_USE_DISCARD || position != 2) {
            usage = SHCGEN_USE_CONDITION;
        }
        break;
    case SHCGEN_IL_COMMA:
        if (position == 2) {
            usage = parent_usage;
        }
        break;
    case SHCGEN_IL_COND:
        usage = (position == 1) ? SHCGEN_USE_CONDITION : parent_usage;
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_PREPARE_HANDLER);
        break;
    }

    node->desc->usage = usage;
    // For a discarded x++ or x--, the old value needn't survive the update. The
    // test reads usage back from the descriptor, as the originals do. With the
    // local usage tested instead, 1361 of R04's 2564 bytes differ. R03's
    // function then has 2648 bytes, not 2652.
    if (node->desc->usage == SHCGEN_USE_DISCARD) {
        if (node->op == SHCGEN_IL_POI) {
            node->op = SHCGEN_IL_PRI;
        } else if (node->op == SHCGEN_IL_POD) {
            node->op = SHCGEN_IL_PRD;
        }
    }
    if (((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
         (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) &&
        SHCGEN_ALIGN_IS_4(node->type)) {
        node->desc->eval_flags |= SHCGEN_WIDE_COPY;
    }
    if ((node->type & SHCGEN_TY_VOLATILE) != 0) {
#if SHC_RELEASE >= 5103
        node->desc->mode_flags |= SHCGEN_FIELD_WAS_VOLATILE;
#endif
        node->desc->eval_flags |= SHCGEN_HAS_SIDE_EFFECTS;
    }
    for (child = node->child; child != 0; child = child->next) {
        init_node_descriptors(child);
        node->desc->need_regs |= child->desc->need_regs;
    }
    if (has_parent_desc &&
        ((node->desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 ||
         parent_has_effect)) {
        parent->desc->eval_flags |= SHCGEN_HAS_SIDE_EFFECTS;
    }
    if (node->op == SHCGEN_IL_CALL) {
        child = node->child;
        if (child != 0 && child->op == SHCGEN_IL_ID && child->symx > 0) {
            symbol_name = g_symbol_table[SHCGEN_ABS_INDEX((int)child->symx +
                                                          SHCGEN_SYMBOL_BIAS)]
                              .name;
            if (symbol_name != 0) {
#if SHC_RELEASE == 5028
                static const char s_builtin_prefix[] = "_builtin_";
#endif
                if (strncmp(symbol_name, BUILTIN_PREFIX,
                            SHCGEN_BUILTIN_PREFIX_LENGTH) == 0) {
                    // VC4.1 builds R28 to R03 only with a pointer through the
                    // names: from the index, no count of names above the
                    // function gives R32's registers. VC6 builds R04 to R13
                    // only with the index: from the pointer, 10 of R04's 2564
                    // bytes differ.
#if SHC_VC4 && SHC_RELEASE >= 5028
                    const char **builtin;

                    for (i = 0, builtin = g_builtin_names;
                         builtin < g_builtin_names + SHCGEN_BUILTIN_COUNT;
                         builtin++, i++) {
                        if (strcmp(symbol_name + SHCGEN_BUILTIN_PREFIX_LENGTH,
                                   *builtin) == 0) {
                            node->desc->builtin = g_builtin_ids[i];
                            break;
                        }
                    }
#else
                    for (i = 0; i < SHCGEN_BUILTIN_COUNT; i++) {
                        if (strcmp(symbol_name + SHCGEN_BUILTIN_PREFIX_LENGTH,
                                   g_builtin_names[i]) == 0) {
                            node->desc->builtin = g_builtin_ids[i];
                            break;
                        }
                    }
#endif
                }
                builtin_id = node->desc->builtin;
                // Only strcpy gets here: g_builtin_ids gives strcmp 0, an
                // ordinary call.
                if (builtin_id == SHCGEN_BUILTIN_STRCPY ||
                    builtin_id == SHCGEN_BUILTIN_STRCMP) {
                    arg1 = SHCGEN_SECOND_CHILD(node)
                               ? SHCGEN_SECOND_CHILD(node)->child
                               : 0;
                    arg2 = SHCGEN_SECOND_CHILD(node) &&
                                   SHCGEN_SECOND_CHILD(node)->child
                               ? SHCGEN_SECOND_CHILD(node)->child->next
                               : 0;
                    // builtin_id holds an argument's type in each test, and is
                    // loaded again after them.
                    if (SHCGEN_ALIGNED_STRING_ARG(arg1, builtin_id,
                                                  builtin_id) &&
                        SHCGEN_ALIGNED_STRING_ARG(arg2, builtin_id,
                                                  builtin_id)) {
                        SHCGEN_SECOND_CHILD(node)->desc->eval_flags |=
                            SHCGEN_WIDE_COPY;
                    }
                }
            }
        }
        builtin_id = node->desc->builtin;
        // An ordinary call, a MAC builtin and trapa_svc need the argument
        // registers. A MAC builtin doesn't mark its ancestors as holding a
        // call.
        if (builtin_id == 0 ||
            (builtin_id >= SHCGEN_BUILTIN_MACW &&
             builtin_id <= SHCGEN_BUILTIN_MACLL) ||
            builtin_id == SHCGEN_BUILTIN_TRAPA_SVC) {
            node->desc->need_regs |= SHCGEN_ARG_GPR_MASK;
        }
        // builtin_id holds the builtin already. VC4.1 and VC6 build the
        // originals only with it loaded again. Without the load, R26's function
        // has 2576 bytes, not 2580. R04's function has 2560, not 2564.
        builtin_id = node->desc->builtin;
        if (builtin_id == 0 || builtin_id == SHCGEN_BUILTIN_TRAPA_SVC) {
            marks_enclosing_call = 1;
        }
        if (builtin_id == 0) {
            node->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
        }
    }
    // A call marks its ancestors, but not itself, as SHCGEN_HAS_NESTED_CALL.
    // Each also holds SHCGEN_MAY_CLOBBER_R0, which a division, for one, can
    // hold alone.
    if (has_parent_desc &&
        ((node->desc->selection_flags & SHCGEN_HAS_NESTED_CALL) != 0 ||
         marks_enclosing_call)) {
        parent->desc->selection_flags |= SHCGEN_HAS_NESTED_CALL;
    }
    mark_node_clobbering_r0(node);
    if (g_request->optimize != 0 && g_no_reg_ranges == 0 &&
        node->op == SHCGEN_IL_ASTER &&
        ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
         (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||
         (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT)) {
        count_indexed_address_operands(node);
    }
    if (node->op == SHCGEN_IL_ID) {
        pdesc = node->desc;
        SHCGEN_EMIT_FLAGS(pdesc) |= SHCGEN_SKIP_TEMPLATE;
        lreg_no = (short)SHCGEN_ABS_INDEX((int)node->lreg);
        if (!SHCGEN_LOAD_STORE_FLOAT(node->type) &&
            !SHCGEN_LOAD_STORE_DOUBLE(node->type)) {
            if (node->lreg == (short)SHCGEN_LREG_LAST_REGISTER) {
                SHCGEN_SIGNED_REG_MASK(node->desc->need_regs) |=
                    SHCGEN_REG_BIT(SHC_REG_SP);
            } else if (lreg_no != 0) {
                entry = g_lreg_table;
                while (entry->lreg != 0 && entry->lreg != (short)lreg_no) {
                    entry++;
                }
                if (entry->reg > 0) {
                    node->desc->need_regs |=
                        (unsigned short)SHCGEN_REG_BIT(entry->reg);
                }
            } else {
#if !SHC_VC6
                symbol_index =
                    SHCGEN_ABS_INDEX((int)node->symx + SHCGEN_SYMBOL_BIAS);
#endif
                if ((ID_SYMBOL(node).storage.type & SHC_EA_MODE_MASK) ==
                    SHC_EA_REG) {
                    node->desc->need_regs |= (unsigned short)SHCGEN_REG_BIT(
                        ID_SYMBOL(node).storage.base);
                }
            }
        }
    }
    // An operator's type passes down once its operands are done. The right
    // operand of a MUL, DIV or MOD keeps its own const and volatile bits. A
    // target loses its own. From R03 on, its SHCGEN_FIELD_WAS_VOLATILE, set
    // above, still records that it was volatile.
    if (node->op == SHCGEN_IL_MUL || node->op == SHCGEN_IL_DIV ||
        node->op == SHCGEN_IL_MOD) {
        SHCGEN_SECOND_CHILD(node)->type =
            (unsigned char)((SHCGEN_SECOND_CHILD(node)->type &
                             (SHCGEN_TY_CONST | SHCGEN_TY_VOLATILE)) |
                            node->type);
    }
    op = (signed char)node->op;
    if ((op >= SHCGEN_IL_A_ADD && op <= SHCGEN_IL_A_OR) ||
        (op >= SHCGEN_IL_PRI && op <= SHCGEN_IL_POD)) {
        node->child->type = node->type;
    }
    if (node->op == SHCGEN_IL_ASSIGN) {
        type_kind = (unsigned char)(node->child->type & SHCGEN_TY_KIND_MASK);
        if (type_kind != SHCGEN_TY_STRUCT && type_kind != SHCGEN_TY_ARRAY) {
            node->child->type = node->type;
        }
    }
    if (has_parent_desc &&
        (node->desc->selection_flags & SHCGEN_MAY_CLOBBER_R0) != 0) {
        parent->desc->selection_flags |= SHCGEN_MAY_CLOBBER_R0;
    }
#if SHC_RELEASE != 5010
    // With an FPU, a float + or += of a float MUL can become an FMAC. The left
    // operand is tried first. If it is a MUL of another type, the right isn't
    // tried.
    if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
        (node->op == SHCGEN_IL_ADD || node->op == SHCGEN_IL_A_ADD)) {
        child = node->child;
        if (child->op != SHCGEN_IL_MUL) {
            child = (child != 0) ? child->next : 0;
            if (child->op != SHCGEN_IL_MUL) {
                return;
            }
        }
        if ((child->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
            SHCGEN_FPU_LEVEL() != 0) {
            *(signed char *)&node->desc->selection_flags |=
                (signed char)SHCGEN_FMAC_PAIR;
            *(signed char *)&child->desc->selection_flags |=
                (signed char)SHCGEN_FMAC_PAIR;
        }
    }
#endif
}

// The bits of the register in a template, transfer or condition slot, which
// R10 never gives a DR.
#if SHC_RELEASE == 5010
#define SLOT_BITS(reg) ((short)SHCGEN_REG_BIT(reg))
#else
#define SLOT_BITS(reg) SHCGEN_BANK_BITS(reg)
#endif

void SHC_CDECL release_node_registers(shcgen_node *node)
{
    unsigned int i;
    short freed_mask;
    signed char reg;
    shcgen_node *prev;

    freed_mask = 0;
    for (i = 0; i < SHCGEN_TEMPLATE_REG_COUNT; i++) {
        reg = node->desc->template_regs[i];
        if (reg != -1) {
            freed_mask |= SLOT_BITS(reg);
        }
        node->desc->template_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_TEMPLATE_MOVE_COUNT; i++) {
        reg = node->desc->template_move_regs[i];
        if (reg != -1) {
            freed_mask |= SHCGEN_REG_BIT(reg);
        }
        node->desc->template_move_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_TRANSFER_REG_COUNT; i++) {
        reg = node->desc->transfer_regs[i];
        // From R32 on, a DR here frees both its FRs' bits, which the short
        // freed_mask drops. Before R32 its bit is 1 << (reg mod 32), so DRn
        // forgets Rn's cached value.
        if (reg != -1) {
#if SHC_RELEASE >= 5032
            freed_mask |= SLOT_BITS(reg);
#else
            freed_mask |= SHCGEN_REG_BIT(reg);
#endif
        }
        node->desc->transfer_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_TRANSFER_MOVE_COUNT; i++) {
        reg = node->desc->transfer_move_regs[i];
        if (reg != -1) {
            freed_mask |= SHCGEN_REG_BIT(reg);
        }
        node->desc->transfer_move_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_FORCED_PUSH_COUNT; i++) {
        reg = node->desc->forced_push_regs[i];
        if (reg != -1) {
            freed_mask |= SHCGEN_REG_BIT(reg);
        }
        node->desc->forced_push_regs[i] = -1;
    }
    for (i = 0; i < SHCGEN_COND_REG_COUNT; i++) {
        reg = node->desc->cond_regs[i];
        if (reg != -1) {
            freed_mask |= SLOT_BITS(reg);
        }
        node->desc->cond_regs[i] = -1;
    }
    reg = node->desc->addr_reg;
    if (reg != -1) {
        freed_mask |= SHCGEN_REG_BIT(reg);
    }
    node->desc->addr_reg = -1;
    reg = node->desc->saved_move_reg;
    if (reg != -1) {
        freed_mask |= SHCGEN_REG_BIT(reg);
    }
    node->desc->saved_move_reg = -1;
    if (operand_index(node) == 1) {
        node->desc->busy_regs = node->parent->desc->busy_regs;
    } else {
        prev = nth_operand(node->parent, operand_index(node) - 1);
        node->desc->busy_regs = prev->desc->busy_regs;
    }
    if ((node->desc->value.type & SHC_EA_MODE_MASK) != 0) {
        node->desc->busy_regs |=
            (unsigned short)ea_register_mask(&node->desc->value);
    }
    node->desc->temp_regs = 0;
    for (prev = node->child; prev != 0; prev = prev->next) {
        node->desc->temp_regs |= prev->desc->temp_regs;
    }
#if defined(SHC_SF3)
    if (!shcgen_last_keep()) {
        g_last_chosen_reg = -1;
    }
#else
    g_last_chosen_reg = -1;
#endif
    g_avoid_reg_mask = 0;
    // freed_mask is a short, so freeing R15 sign-extends it: the cache then
    // forgets FR0..FR3 as well.
    invalidate_register_contents((unsigned int)(int)freed_mask);
}

void SHC_CDECL free_node_descriptor_tree(shcgen_node *node)
{
    shcgen_node_desc *desc;
    unsigned char kind;
    shcgen_node *child;

    if (node->desc->saved_ea != 0) {
        free_ea(node->desc->saved_ea);
    }
    if (node->desc->saved_reg_ea != 0) {
        free_ea(node->desc->saved_reg_ea);
    }
    if (node->desc->mem_ea != 0) {
        free_ea(node->desc->mem_ea);
    }
    if (node->desc->addr_reg_ea != 0) {
        free_ea(node->desc->addr_reg_ea);
    }
    if (node->desc->pic_function_ea != 0) {
        free_ea(node->desc->pic_function_ea);
    }
    desc = node->desc;
    kind = (unsigned char)(desc->value.type & SHC_EA_MODE_MASK);
    if (kind == SHCGEN_EA_DIRECT_MEMORY ||
        (kind == SHC_EA_IMMEDIATE && desc->value.labels != 0)) {
        free_label_ref_list(desc->value.labels);
    }
    // desc holds node->desc already, but the originals load it again. Without
    // the load, VC4.1's function has 228 bytes, not 235. In VC6's, 223 of its
    // 231 bytes differ.
    desc = node->desc;
    kind = (unsigned char)(desc->dest.type & SHC_EA_MODE_MASK);
    if (kind == SHCGEN_EA_DIRECT_MEMORY ||
        (kind == SHC_EA_IMMEDIATE && desc->dest.labels != 0)) {
        free_label_ref_list(desc->dest.labels);
    }
    if (node->desc->template_labels != 0) {
        free_label_ref_list(node->desc->template_labels);
    }
    pool_free(node->desc, sizeof *node->desc);
    for (child = node->child; child != 0; child = child->next) {
        free_node_descriptor_tree(child);
    }
}
