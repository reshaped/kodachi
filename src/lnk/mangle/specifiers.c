// combine_types, which joins a declaration's type specifiers, as unsigned and
// int.
#include "lnk_mangle.h"

// How combine_types joins a specifier to the one before it: it refuses the
// pair, drops the second, puts the second in the first's place, appends it, or
// rewrites the first as r, the code for long double.
#define JOIN_REFUSE 0
#define JOIN_DROP 1
#define JOIN_REPLACE 2
#define JOIN_APPEND 3
#define JOIN_LONG_DOUBLE 4

// Entry [a - 1][b - 1] is the JOIN_ action for a specifier of kind b after one
// of kind a, from KIND_CHAR to KIND_VOLATILE. An entry left out is
// JOIN_REFUSE, as are R10's row and column for KIND_BOOL.
const short g_type_actions[12 + LNK_BOOL_RULE][12 + LNK_BOOL_RULE] = {
#include "lnk/type_actions.inc"
};

lnk_mangle_node *SHC_CDECL combine_types(lnk_mangle_node *left,
                                         lnk_mangle_node *right, int *error)
{
    lnk_mangle_node *head = left;
    lnk_mangle_node *addition = right;
    lnk_mangle_node *prev, *result;

    while (left->next) {
        left = left->next;
    }
    while (right->next) {
        right = right->next;
    }
    switch (g_type_actions[left->kind - 1][right->kind - 1]) {
    case JOIN_REFUSE:
        result = head;
        *error = 1;
        break;
    case JOIN_DROP:
        *error = 0;
        result = head;
        break;
    case JOIN_REPLACE:
        prev = left->prev;
        if (prev) {
            prev->next = addition;
            addition->prev = prev;
            result = head;
        } else {
            result = addition;
        }
        *error = 0;
        break;
    case JOIN_APPEND:
        left->next = addition;
        addition->prev = left;
        result = head;
        *error = 0;
        break;
    case JOIN_LONG_DOUBLE:
        left->text = "r";
        result = head;
        *error = 0;
        break;
        // g_type_actions holds only JOIN_ actions, so no default runs. The
        // originals' switch has no default, and its exit would return result
        // unset. R26's code holds an unreachable return of its third
        // argument, error, which VC5.0 builds without a default. A default
        // that returns error makes VC4.1 drop result's stack slot and hold
        // head in ECX.
#if !defined(_MSC_VER)
    default:
        *error = 0;
        return head;
#endif
    }
    return result;
}
