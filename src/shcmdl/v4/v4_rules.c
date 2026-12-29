// Shared pre-5.0 SHCMDL rules:
// MDL_MUL_CONST (bit 2), MDL_GCSE (bits 2 & 8), MDL_IV, MDL_IV_BASE,
// MDL_IV_TEMP, MDL_TEST_REPLACE, MDL_LOOP_INV, MDL_MASK_AND (bits 1 & 2),
// and MDL_TEMP_EXPR.
#include "shc_v4_profile.h"
#include "shcmdl_v4_rules.h"

int g_shcmdl_iv_literal_kept;

int shcmdl_mul_clause(il_node *op, int pos, unsigned int value, int skip_a)
{
    signed char terms[32];
    il_node *operand;
    unsigned char kind;
    int n;
    int i;

    if ((op->type & TY_KIND_MASK) == TY_FLOATING ||
        (nth_operand(pos, op)->type & TY_KIND_MASK) == TY_FLOATING) {
        return 'F';
    }
    if (!skip_a &&
        ((((int)value > -0x8001 && (int)value < 0x8000 &&
           (op->child->next->type & TY_UNSIGNED) == 0 && pos == 2) ||
          ((int)value > -1 && (int)value < 0x10000 &&
           (op->child->next->type & TY_UNSIGNED) != 0 && pos == 2)) &&
         (operand = op->child,
          operand->op == IL_CAST &&
              (operand->type & TY_KIND_MASK) == TY_INTEGER) &&
         (kind = (unsigned char)(operand->type & TY_BASE_MASK),
          kind != TY_CHAR && kind != TY_SHORT) &&
         (kind = (unsigned char)(operand->child->type & TY_BASE_MASK),
          kind == TY_CHAR || kind == TY_SHORT))) {
        return 'A';
    }
    kind = (unsigned char)(op->type & TY_BASE_MASK);
    if (kind == TY_CHAR || kind == TY_SHORT) {
        return 'B';
    }
    if (g_cmn_info->cpu == SHCMDL_CPU_SH1 && g_cmn_info->speed != 0 &&
        (value == 50U || value == 100U)) {
        return 'C';
    }
    n = count_shift_add_terms(terms, (int)value, (op->type & TY_UNSIGNED) == 0);
    if (n == 1) {
        return 'D';
    }
    if (n != 2) {
        return 'N';
    }
    if (terms[0] == 0) {
        for (i = 0; i < 32; i++) {
            if (terms[i] == -1) {
                return 'N';
            }
        }
    }
    return 'E';
}

int shcmdl_argconst_fit(int group, il_node *parent, int pos, int value,
                        const_use *occ)
{
    if ((shcmdl_no_imm() & group) != 0) {
        return 0;
    }
#if defined(SHC_SF3)
    return shcmdl_sf3_argconst_fit(group, parent, pos, value, occ);
#else
    (void)occ;
    if (parent->op == IL_MUL || parent->op == IL_A_MUL) {
        static int s_mul_bits = -1;
        int stock = is_immediate_operand(parent, pos, value);
        if (stock == 0) {
            return 0;
        }
        if (s_mul_bits < 0) {
            s_mul_bits = shc_v4_env_int("MDL_MUL_CONST", 2);
        }
        if ((s_mul_bits & 2) != 0 &&
            shcmdl_mul_clause(parent, pos, (unsigned int)value, 0) == 'A') {
            return shcmdl_mul_clause(parent, pos, (unsigned int)value, 1) !=
                   'N';
        }
        return stock;
    }
    return is_immediate_operand(parent, pos, value);
#endif
}

int shcmdl_gcse_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = 10;
#if defined(SHC_SF3)
        shc_v4_profile_id prof = shc_v4_profile();
        if (prof == SHC_PROFILE_3S || prof == SHC_PROFILE_2I ||
            prof == SHC_PROFILE_NG || prof == SHC_PROFILE_NG_SOUND) {
            dflt = 26;
        }
#endif
        cached = shc_v4_env_int("MDL_GCSE", dflt);
    }
    return cached;
}

void shcmdl_gcse_reinsert(il_node *rest)
{
    il_node *member;
    il_node *next;

    if ((shcmdl_gcse_bits() & 2) == 0) {
        cse_reinsert_class(rest);
        return;
    }
    for (member = rest; member != 0; member = next) {
        next = member->cse_next;
        member->cse_next = 0;
        member->cse_head = 0;
        member->refcnt = 0;
    }
}

void shcmdl_gcse_split(il_node *head)
{
    il_node *member;
    il_node *next;

    if ((shcmdl_gcse_bits() & 8) == 0) {
        cse_reinsert_class(head);
        return;
    }
    for (member = head; member != 0; member = next) {
        next = member->cse_next;
        member->cse_next = 0;
        member->cse_head = 0;
        member->refcnt = 0;
    }
}

int shcmdl_iv_rules(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_IV", 9);
    }
    return cached;
}

void shcmdl_iv_literal_kept_set(il_node *expr)
{
    il_node *p = expr->parent;
    int iv = p->op == IL_ASSIGN && (p->flag & IL_IV_MARKED) != 0 &&
             p->child->op == IL_ID && p->child->symx < 0 &&
             p->child->next == expr;

    g_shcmdl_iv_literal_kept = iv && (shcmdl_iv_rules() & 16) != 0;
}

int shcmdl_iv_licm_pass(int pass, int bit)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_IV_BASE", 1);
    }
    return (cached & bit) != 0 ? 1 : pass;
}

static int iv_temp_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_IV_TEMP", 101);
    }
    return cached;
}

int shcmdl_iv_reuse_temp(il_node *assign)
{
    int k = iv_temp_bits();
    il_node *expr = assign->child->next;
    il_node *ref = assign->refchn;
    il_node *other;
    int ptr = ((expr->type & TY_KIND_MASK) == TY_ARRAY) ||
              ((expr->type & TY_BASE_MASK) == TY_POINTER);
    int away = 0;
    int cls;
    int step;
    int on;
    int asg = 0;

    if (ref != 0) {
        other = ref->refchn != 0 ? ref->refchn : assign;
        away = expression_root(other) != expression_root(ref);
    }
    cls = !ptr ? 1 : (ref == 0 ? 8 : (away ? 4 : 2));
    step = induction_step(g_iv_update_stmt);
    if (ptr && ref != 0 && !away) {
        il_node *root = expression_root(assign);
        asg = expression_root(ref) == root && IS_ASSIGNMENT(root->op);
    }
    if (asg) {
        on = (k & 66) != 0;
    } else if (step != -1) {
        on = (k & cls) != 0;
    } else if (cls == 1) {
        on = (k & 1) != 0 && (k & 32) != 0;
    } else {
        on = (k & cls) != 0 && (k & 128) != 0;
    }
    return on ? 0 : 1;
}

int shcmdl_iv_skip_use(il_node *expr)
{
    il_node *a;
    il_node *b;
    il_node *p;

    if ((iv_temp_bits() & 16) == 0 || expr->op != IL_MUL) {
        return 0;
    }
    p = expr->parent;
    if (p->op != IL_ASSIGN || p->child->op != IL_ID || p->child->symx >= 0) {
        return 0;
    }
    a = expr->child;
    b = a->next;
    return (a->op == IL_CONST && a->val == 1) ||
           (b != 0 && b->op == IL_CONST && b->val == 1);
}

static int test_replace_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
#if defined(SHC_SATURN)
        int dflt = 5;
#else
        int dflt = 0;
#endif
        cached = shc_v4_env_int("MDL_TEST_REPLACE", dflt);
    }
    return cached;
}

int shcmdl_iv_test_replace(void)
{
    return test_replace_bits() & 1;
}

int shcmdl_iv_test_use(int use_class, int counter_class)
{
    int k = test_replace_bits();
    int v = 1;

    if ((k & 1) == 0) {
        return 1;
    }
    if ((k & 4) != 0 && use_class != IV_POINTER_CLASS &&
        !(shcmdl_test_multiple() != 0 && use_class == counter_class)) {
        v = 0;
    }
    if ((k & 8) != 0 && (counter_class < 4 || counter_class > 7 ||
                         g_loop_test == 0 || g_loop_test->child->op != IL_ID)) {
        v = 0;
    }
    return v;
}

int shcmdl_loop_speed(int speed, int bit)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_LOOP_INV", 27);
    }
    return speed != 0 && (cached & bit) == 0;
}

int shcmdl_mask_and_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
#if defined(SHC_SATURN)
        int dflt = 3;
#else
        int dflt = 15;
#endif
        cached = shc_v4_env_int("MDL_MASK_AND", dflt);
    }
    return cached;
}

int shcmdl_mask_to_cast(il_node *node, il_node *mask, int bit)
{
    if (is_const_value(mask, 0xffU, (char)node->type) == 0) {
        return !((shcmdl_mask_word() & bit) != 0 &&
                 is_const_value(mask, 0xffffU, (char)node->type) != 0);
    }
    return (shcmdl_mask_and_bits() & bit) == 0;
}

static int assigns_temp(const il_node *n)
{
    const il_node *c;

    if (n->op == IL_ASSIGN && n->child != 0 && n->child->op == IL_ID &&
        n->child->symx < 0) {
        return 1;
    }
    for (c = n->child; c != 0; c = c->next) {
        if (assigns_temp(c)) {
            return 1;
        }
    }
    return 0;
}

int shcmdl_temp_expr_skip(il_node *node)
{
    static int cached = -1;
    const il_node *member;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_TEMP_EXPR", 1);
    }
    if ((cached & 1) == 0) {
        return 1;
    }
    if (node->cse_head != node || node->cse_next == 0) {
        return 1;
    }
    for (member = node->cse_next; member != 0; member = member->cse_next) {
        if (assigns_temp(member)) {
            return 1;
        }
    }
    return 0;
}
