// The special change's match of a function body, and its rewrite.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"
#include "shcmdl_opt.h"

void SHC_CDECL special_change_body(il_node *body)
{
    il_node *loop;
#if SHC_RELEASE == 5010
    short right_sym;
    il_node *step;
    il_node *test;
    short left_sym;
    int count;
    il_node *child;
    short index_sym;
    il_node *result;
    short position;
    il_node *stmt;
    il_node *loop_body;
    il_node *next_stmt;
    il_node *init;
#else
#if SHC_RELEASE >= 5103
    short position;
#else
    il_node *result;
#endif
    il_node *init;
    il_node *loop_body;
    il_node *step;
    il_node *test;
    il_node *stmt;
#if SHC_RELEASE >= 5103
    il_node *result;
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
    short position;
#else
    il_node *next_stmt;
#endif
    short left_sym;
    short right_sym;
    short index_sym;
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE >= 5103
    il_node *next_stmt;
#else
    short position;
#endif
    il_node *child;
    int count;
#endif

    left_sym = 0;
    right_sym = 0;
    if (body->op != IL_BLOCK) {
        return;
    }
    loop = body->child;
    if (loop->op != IL_FOR) {
        return;
    }
    result = loop->next;
    if (result == 0 || result->op != IL_RETURN) {
        return;
    }
    if (result->next == 0 || result->next->op != IL_E_BLOCK ||
        result->next->next != 0) {
        return;
    }
    result = result->child;
    if (result->op != IL_CONST || (result->type & TY_BASE_MASK) != TY_INT ||
        result->val != 0) {
        return;
    }
    init = loop->child;
    if (init->op != IL_ASSIGN || (init->type & TY_BASE_MASK) != TY_INT) {
        return;
    }
    if (init->child->op != IL_ID) {
        return;
    }
    if (g_symtab[init->child->symx].sclass != SYM_REGISTER) {
        return;
    }
    if (init->child->next->op != IL_CONST || init->child->next->val != 0) {
        return;
    }
    index_sym = init->child->symx;
    g_spec_index_sym = index_sym;
    loop_body = loop->child->next;
    if (loop_body->op != IL_BLOCK) {
        return;
    }
    step = loop_body->next;
    if (step->op != IL_POI || (step->type & TY_BASE_MASK) != TY_INT) {
        return;
    }
    if (step->child->op != IL_ID || index_sym != step->child->symx) {
        return;
    }
    test = step->next;
    if (test->op != IL_LT || (test->type & TY_BASE_MASK) != TY_INT) {
        return;
    }
    if (test->child->op != IL_ID || index_sym != test->child->symx) {
        return;
    }
    if (test->child->next->op != IL_ID ||
        g_symtab[test->child->next->symx].sclass != SYM_EXTERN) {
        return;
    }
    child = last_operand(loop_body);
    count = operand_index(child);
    // The two loads and three tests are followed by IL_E_BLOCK.
    if (count != 6) {
        return;
    }
    for (stmt = loop_body->child, position = 1; stmt != 0; stmt = stmt->next) {
        switch (position) {
        case 1:
            if (stmt->op != IL_ASSIGN ||
                (stmt->type & TY_BASE_MASK) != TY_INT ||
                (child = stmt->child)->op != IL_ID ||
                g_symtab[child->symx].sclass != SYM_REGISTER ||
                match_spec_load(stmt->child->next, 1) == 0) {
                return;
            }
            left_sym = stmt->child->symx;
            break;
        case 2:
            if (stmt->op != IL_ASSIGN ||
                (stmt->type & TY_BASE_MASK) != TY_INT ||
                (child = stmt->child)->op != IL_ID ||
                g_symtab[child->symx].sclass != SYM_REGISTER ||
                match_spec_load(stmt->child->next, 2) == 0) {
                return;
            }
            right_sym = stmt->child->symx;
            break;
        case 3:
            if (stmt->op != IL_IF || stmt->child->op != IL_EQ ||
                stmt->child->next->op != IL_ASSIGN ||
                stmt->child->next->next->op != IL_EMPTY) {
                return;
            }
            if (match_spec_reset(stmt, left_sym) == 0) {
                return;
            }
            break;
        case 4:
            if (stmt->op != IL_IF || stmt->child->op != IL_EQ ||
                stmt->child->next->op != IL_ASSIGN ||
                stmt->child->next->next->op != IL_EMPTY) {
                return;
            }
            if (match_spec_reset(stmt, right_sym) == 0) {
                return;
            }
            break;
        case 5:
            if (stmt->op != IL_IF || stmt->child->op != IL_NE ||
                stmt->child->next->op != IL_BLOCK ||
                stmt->child->next->next->op != IL_EMPTY) {
                return;
            }
            if (match_spec_compare(stmt, left_sym, right_sym) == 0) {
                return;
            }
            break;
        case 6:
            if (stmt->op != IL_E_BLOCK) {
                return;
            }
            break;
        default:
            return;
        }
        position++;
    }

    result = build_spec_change_tree(loop_body, left_sym, right_sym);
    for (stmt = loop_body->child, position = 1; stmt != 0; stmt = next_stmt) {
        next_stmt = stmt->next;
        switch (position) {
        case 3:
            replace_and_free_node(stmt, result);
            break;
        case 4:
            // VC6 builds R04's to R13's originals only with this empty
            // statement, which keeps positions 4 and 5 apart: without it the
            // function has 988 bytes, not 984. VC4.1 takes either.
            ;
        case 5:
            free_tree(stmt->child);
            delete_operand(loop_body, 4);
            break;
        }
        position++;
    }
    if (g_debug_flags == SHCMDL_DEBUG_DUMP_TREES) {
        dump_tree(g_func_node, 0, TRACE_AFTER_SPEC_CHG_TREE);
    }
}
