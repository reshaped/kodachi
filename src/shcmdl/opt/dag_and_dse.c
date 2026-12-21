// The loop tree's debug dump, and dead-store elimination's rewrite of one
// node.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dag.h"
#include "shcmdl_driver.h"

// The leading words of 1.0 in each floating type. The words after them are
// 0.
#define FLOAT_ONE 0x3f800000
#define DOUBLE_ONE_HIGH 0x3ff00000
#define LDOUBLE_ONE_EXPONENT 0x3fff0000
#define LDOUBLE_ONE_SIGNIFICAND 0x80000000U

void SHC_CDECL dump_loop_tree(loop_rec *loop, int depth)
{
    int i;

    while (loop != 0) {
        for (i = depth - 1; i >= 0; i--) {
            printf("|   ");
        }
        printf(TRACE_CURRENT, (unsigned int)(unsigned long)loop);
        printf(TRACE_NESTCNT_LPNUMBER, loop->nestcnt, loop->lpnumber);
        printf(TRACE_LOOP_FLAGS, loop->flag);
        for (i = depth - 1; i >= 0; i--) {
            printf("|   ");
        }
        printf(TRACE_CFG_START_EXIT, (unsigned int)(unsigned long)loop->start,
               loop->start->number, (unsigned int)(unsigned long)loop->exit,
               loop->exit->number, (unsigned int)(unsigned long)loop->pre,
               loop->pre->number);
        if (loop->child != 0) {
            dump_loop_tree(loop->child, depth + 1);
        }
        loop = loop->next;
    }
}

il_node *SHC_CDECL eliminate_dead_store(il_node *node)
{
    // VC4.1 needs three spellings in this function. R10's original needs
    // save_type declared first: from expr first, 476 of 1641 bytes differ.
    // R32's and R01's need node->refchn in refs, and R32's and R03's need the
    // types' difference in type_diff: without both, 7 of R01's bytes differ,
    // 27 of R03's and 34 of R32's.
    il_node *anc;
    node_list *link;
    char dead;
    il_node *lhs;
    il_node *rhs;
    il_node *step;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5103)
    unsigned char type_diff;
#endif
#if SHC_VC4 && SHC_RELEASE == 5010
    signed char save_type;
    short filn;
    unsigned short line;
    short listno;
    il_node *expr;
#else
    il_node *expr;
    short filn;
    unsigned short line;
    short listno;
    signed char save_type;
#endif
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
    il_node *refs;
#endif

    dead = 0;
    if (node->duptr != 0) {
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
        refs = node->refchn;
        if (refs == 0 && node->duptr->links == 0) {
            dead = 1;
        } else if (refs == 0 && node->duptr->links != 0 &&
                   (node->flag & IL_VALUE_USED) == 0) {
#else
        if (node->refchn == 0 && node->duptr->links == 0) {
            dead = 1;
        } else if (node->refchn == 0 && node->duptr->links != 0 &&
                   (node->flag & IL_VALUE_USED) == 0) {
#endif
            dead = 1;
            for (link = node->duptr->links; link != 0; link = link->next) {
                anc = link->node->parent;
                while (anc != 0 && anc != node) {
                    if ((anc->op >= IL_CALL && anc->op <= IL_POD) ||
                        (anc->op >= IL_A_ADD && anc->op <= IL_ASSIGN) ||
                        anc->parent == 0) {
                        dead = 0;
                        break;
                    }
                    if ((anc->parent->op == IL_AND ||
                         anc->parent->op == IL_OR ||
                         anc->parent->op == IL_COND) &&
                        operand_index(anc) == 1) {
                        dead = 0;
                        break;
                    }
                    anc = anc->parent;
                }
                if (anc == 0 || dead == 0) {
                    dead = 0;
                    break;
                }
            }
        }
    }

    if ((node->op == IL_ASSIGN ||
         (node->op >= IL_A_ADD && node->op <= IL_A_OR) || node->op == IL_POI ||
         node->op == IL_POD || node->op == IL_PRI || node->op == IL_PRD) &&
    // VC6 builds R04's to R13's originals only with dead read through a
    // volatile pointer. dead then lives at [ESP+0x13] and is reloaded here.
    // From a plain read it stays in BL, and the function has 1392 bytes, not
    // 1413.
#if SHC_VC6
        *(const volatile char *)&dead != 0) {
#else
        dead != 0) {
#endif
        g_tree_changed = 1;
        // VC6 lays a switch's cases out in source order. It builds R04's to
        // R13's originals only with IL_ASSIGN first and the prefix updates
        // last: from the order the others had, it has 1537 bytes, not 1413.
        // VC4.1 takes either.
        switch (node->op) {
        case IL_ASSIGN:
            rhs = node->child->next;
            node->child->next = 0;
            rhs->parent = 0;
            replace_and_free_node(node, rhs);
            node = rhs;
            break;
        case IL_A_ADD:
        case IL_A_SUB:
        case IL_A_MUL:
        case IL_A_DIV:
        case IL_A_MOD:
        case IL_A_SL:
        case IL_A_SR:
        case IL_A_AND:
        case IL_A_XOR:
        case IL_A_OR:
            node->op -= COMPOUND_OP_OFFSET;
            // A dead x op= y runs in y's type where that differs from x's,
            // unless x is a pointer or both are int or long of one
            // signedness. VC4.1 builds R10's to R03's originals only with lhs
            // and the base type in locals: from VC6's spelling, 476 to 492 of
            // 1641 bytes differ, and 34 in R26's code. VC6 builds R04's to
            // R13's only from its own.
#if SHC_VC6
            if (((node->child->next->type ^ node->child->type) &
                 TY_UNQUALIFIED_MASK) != 0 &&
                (node->child->type & TY_BASE_MASK) != TY_POINTER &&
                !((node->child->type & TY_KIND_MASK) == TY_INTEGER &&
                  (node->child->next->type & TY_KIND_MASK) == TY_INTEGER &&
                  (node->child->type & TY_BASE_MASK) != TY_CHAR &&
                  (node->child->next->type & TY_BASE_MASK) != TY_CHAR &&
                  (node->child->type & TY_BASE_MASK) != TY_SHORT &&
                  (node->child->next->type & TY_BASE_MASK) != TY_SHORT &&
                  ((node->child->type ^ node->child->next->type) &
                   TY_UNSIGNED) == 0)) {
#else
            lhs = node->child;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5103)
            type_diff = lhs->next->type ^ lhs->type;
            if ((type_diff & TY_UNQUALIFIED_MASK) != 0 &&
#else
            if (((lhs->next->type ^ lhs->type) & TY_UNQUALIFIED_MASK) != 0 &&
#endif
                (save_type = (signed char)(lhs->type & TY_BASE_MASK)) !=
                    TY_POINTER &&
                !((lhs->type & TY_KIND_MASK) == TY_INTEGER &&
                  (lhs->next->type & TY_KIND_MASK) == TY_INTEGER &&
                  save_type != TY_CHAR &&
                  (lhs->next->type & TY_BASE_MASK) != TY_CHAR &&
                  save_type != TY_SHORT &&
                  (lhs->next->type & TY_BASE_MASK) != TY_SHORT &&
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5103)
                  (type_diff & TY_UNSIGNED) == 0)) {
#else
                  ((lhs->next->type ^ lhs->type) & TY_UNSIGNED) == 0)) {
#endif
#endif
                insert_parent(
                    node, new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                if (((node->type ^ node->child->type) & TY_UNQUALIFIED_MASK) !=
                        0 &&
                    (node->op == IL_DIV || node->op == IL_MOD ||
                     node->op == IL_SR)) {
                    insert_parent(
                        node->child,
                        new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                }
                insert_parent(node->child,
                              new_node(IL_CAST, node->child->next->type &
                                                    TY_UNQUALIFIED_MASK));
                node->type = node->child->type;
                node->parent->filn = node->filn;
                node->parent->line = node->line;
                node->parent->listno = node->listno;
                node = node->parent;
            } else if (((node->type ^ node->child->type) &
                        TY_UNQUALIFIED_MASK) != 0) {
                insert_parent(
                    node, new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                if (node->op == IL_DIV || node->op == IL_MOD ||
                    node->op == IL_SR) {
                    insert_parent(
                        node->child,
                        new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                }
                insert_parent(
                    node->child,
                    new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                insert_parent(
                    node->child->next,
                    new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                node->parent->filn = node->filn;
                node->parent->line = node->line;
                node->parent->listno = node->listno;
                node = node->parent;
            }
            break;
        case IL_POI:
        case IL_POD:
            lhs = node->child;
            node->child = 0;
            lhs->parent = 0;
            save_type = (signed char)(node->type & TY_UNQUALIFIED_MASK);
            replace_and_free_node(node, lhs);
            node = lhs;
            if ((short)(lhs->type & TY_UNQUALIFIED_MASK) != (short)save_type) {
                insert_parent(lhs, new_node(IL_CAST, save_type));
                lhs->parent->filn = lhs->filn;
                lhs->parent->line = lhs->line;
                lhs->parent->listno = lhs->listno;
                node = lhs->parent;
            }
            break;
        case IL_PRI:
        case IL_PRD:
            // A dead ++p or --p of an unqualified pointer becomes p + n or
            // p - n in unsigned long, for n the step in node->val. An
            // unqualified arithmetic type steps by 1 in its own type. Any
            // other update stays.
            if (node->type == TY_POINTER) {
                lhs = node->child;
                node->child = 0;
                lhs->parent = 0;
                filn = node->filn;
                line = node->line;
                listno = node->listno;
                step = new_const_node(TY_ULONG, node->val);
                switch (node->op) {
                case IL_PRI:
                    expr = make_node(IL_ADD, TY_ULONG, lhs, step, 0);
                    break;
                case IL_PRD:
                    expr = make_node(IL_SUB, TY_ULONG, lhs, step, 0);
                    break;
                }
                if (((node->type ^ lhs->type) & TY_UNQUALIFIED_MASK) != 0) {
                    insert_parent(
                        expr->child,
                        new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                }
                replace_and_free_node(node, expr);
                node = expr;
                expr->filn = filn;
                expr->line = line;
                expr->listno = listno;
            } else if (node->type == TY_CHAR || node->type == TY_UCHAR ||
                       node->type == TY_SHORT || node->type == TY_USHORT ||
                       node->type == TY_INT || node->type == TY_UINT ||
                       node->type == TY_LONG || node->type == TY_ULONG ||
                       node->type == TY_FLOAT || node->type == TY_DOUBLE ||
                       node->type == TY_LDOUBLE) {
                lhs = node->child;
                node->child = 0;
                lhs->parent = 0;
                filn = node->filn;
                line = node->line;
                listno = node->listno;
                step = alloc_node();
                step->op = IL_CONST;
                step->type = node->type;
                switch ((signed char)node->type) {
                case TY_CHAR:
                case TY_UCHAR:
                case TY_SHORT:
                case TY_USHORT:
                case TY_INT:
                case TY_UINT:
                case TY_LONG:
                case TY_ULONG:
                    step->val = 1;
                    step->val2 = 0;
                    break;
                case TY_FLOAT:
                    step->val = FLOAT_ONE;
                    step->val2 = 0;
                    break;
                case TY_DOUBLE:
                    step->val = DOUBLE_ONE_HIGH;
                    step->val2 = 0;
                    break;
                case TY_LDOUBLE:
                    step->val = LDOUBLE_ONE_EXPONENT;
                    step->val2 = (int)LDOUBLE_ONE_SIGNIFICAND;
                    break;
                }
                step->val3.word = 0;
                switch (node->op) {
                case IL_PRI:
                    expr = make_node(IL_ADD, (signed char)node->type, lhs, step,
                                     0);
                    break;
                case IL_PRD:
                    expr = make_node(IL_SUB, (signed char)node->type, lhs, step,
                                     0);
                    break;
                }
                if (((node->type ^ lhs->type) & TY_UNQUALIFIED_MASK) != 0) {
                    insert_parent(
                        expr->child,
                        new_node(IL_CAST, node->type & TY_UNQUALIFIED_MASK));
                }
                replace_and_free_node(node, expr);
                node = expr;
                expr->filn = filn;
                expr->line = line;
                expr->listno = listno;
            }
            break;
        }
    }
    return node;
}
