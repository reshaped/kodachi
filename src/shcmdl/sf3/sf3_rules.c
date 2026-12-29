// Capcom CPS3 / Street Fighter III SHCMDL rules:
// MDL_ARG_CONST, MDL_MUL_CONST (bits 1/4/8/16), MDL_IMM_REG, MDL_MOD_CONST,
// MDL_EQ_CONST, MDL_CAST_CSE, MDL_CAST_MUL, MDL_GCSE (bits 4 & 16),
// MDL_MASK_AND (bits 4 & 8), MDL_MUL_ONE, MDL_ARG_CAST, MDL_IV_AUTOINC,
// MDL_IV_START0, MDL_IV_ADDR, MDL_IV_WEB_ORDER, MDL_SAVED_PRIO,
// MDL_CONST_ENTRY, and MDL_PARAM_HOME.
#include <stdlib.h>

#include "shc_v4_profile.h"
#include "shcmdl_v4_rules.h"

int g_shcmdl_gcse_unrolled;

static int mul_const_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_2I) ? 31 : 3;
        cached = shc_v4_env_int("MDL_MUL_CONST", dflt);
    }
    return cached;
}

static int mul_fit(int group, il_node *parent, int pos, int value,
                   const_use *occ)
{
    int stock = is_immediate_operand(parent, pos, value);
    int r = stock;
    int bits;
    int c;

    if (stock == 0) {
        return 0;
    }
    bits = mul_const_bits();
    c = shcmdl_mul_clause(parent, pos, (unsigned int)value, 0);
    if ((bits & 2) != 0 && c == 'A') {
        c = shcmdl_mul_clause(parent, pos, (unsigned int)value, 1);
        r = (c != 'N');
    }
    if ((bits & 1) != 0 && group == 2 && c == 'B') {
        r = 0;
    }
    if ((bits & 4) != 0 && group == 1 && c == 'B' && parent->op == IL_A_MUL &&
        occ != 0 && occ->block->lptbl == 0 &&
        count_enclosing_loops(occ->node) == 0) {
        r = 0;
    }
    if ((bits & 16) != 0 && group == 1 && c == 'B' && parent->op == IL_MUL) {
        r = 0;
    }
    if ((bits & 8) != 0 && group == 4 && c == 'B' && parent->op == IL_A_MUL &&
        nth_operand(pos, parent) != 0 &&
        count_enclosing_loops(nth_operand(pos, parent)) == 0) {
        r = 0;
    }
    return r;
}

static int imm_reg_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_2I || prof == SHC_PROFILE_NG ||
                    prof == SHC_PROFILE_NG_SOUND)
                       ? 191
                       : 63;
        cached = shc_v4_env_int("MDL_IMM_REG", dflt);
    }
    return cached;
}

static int arithmetic_only(const il_node *n)
{
    const il_node *c;

    if (n == 0) {
        return 0;
    }
    switch (n->op) {
    case IL_CONST:
    case IL_ID:
        return 1;
    case IL_CAST:
        return arithmetic_only(n->child);
    case IL_ADD:
    case IL_SUB:
    case IL_MUL:
        for (c = n->child; c != 0; c = c->next) {
            if (!arithmetic_only(c)) {
                return 0;
            }
        }
        return 1;
    default:
        return 0;
    }
}

static int immreg_fit(int group, il_node *parent, int pos, int value)
{
    int r = is_immediate_operand(parent, pos, value);
    int bits;

    if (r == 0 || (group != 1 && group != 2)) {
        return r;
    }
    bits = imm_reg_bits();
    if (parent->op == IL_A_ADD || parent->op == IL_A_SUB) {
        if ((bits & 8) == 0) {
            return r;
        }
    } else if (parent->op == IL_B_AND) {
        if ((bits & 2) == 0) {
            return r;
        }
    } else if (parent->op == IL_B_XOR) {
        if ((bits & 16) == 0) {
            return r;
        }
    } else if (value == 0) {
        if ((bits & 1) == 0) {
            return r;
        }
    } else {
        const il_node *v = (pos == 1) ? parent->child->next : parent->child;
        if ((bits & 4) == 0) {
            return r;
        }
        while (v != 0 && v->op == IL_CAST) {
            v = v->child;
        }
        if (v == 0) {
            return r;
        }
        if (v->op != IL_ID) {
            if ((bits & 128) == 0 || !arithmetic_only(v)) {
                return r;
            }
        } else if (v->symx > 0 && g_symtab[v->symx].sclass >= SYM_GLOBAL &&
                   g_symtab[v->symx].sclass <= SYM_BLOCK_STATIC) {
            return r;
        }
    }
    return 0;
}

static int relzero_fit(il_node *parent, int pos, int value)
{
    il_node *zero;
    il_node *other;
    int r = is_immediate_operand(parent, pos, value);

    if (r == 0 || value != 0 || (imm_reg_bits() & 32) == 0) {
        return r;
    }
    zero = nth_operand(pos, parent);
    other = nth_operand(pos == 1 ? 2 : 1, parent);
    if (zero == 0 || (zero->type & TY_KIND_MASK) != TY_INTEGER ||
        (zero->type & TY_UNSIGNED) == 0 || other == 0 || other->op != IL_CAST) {
        return r;
    }
    return 0;
}

static int mod_const_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_2I || prof == SHC_PROFILE_NG ||
                    prof == SHC_PROFILE_NG_SOUND)
                       ? 3
                       : 0;
        cached = shc_v4_env_hex_or_int("MDL_MOD_CONST", dflt);
    }
    return cached;
}

static int eq_const_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_3S || prof == SHC_PROFILE_2I ||
                    prof == SHC_PROFILE_NG || prof == SHC_PROFILE_NG_SOUND)
                       ? 3
                       : 0;
        cached = shc_v4_env_hex_or_int("MDL_EQ_CONST", dflt);
    }
    return cached;
}

static int arg_const_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_hex_or_int("MDL_ARG_CONST", 3);
    }
    return cached;
}

int shcmdl_sf3_argconst_fit(int group, il_node *parent, int pos, int value,
                            const_use *occ)
{
    int bits;

    if (parent->op == IL_MUL || parent->op == IL_A_MUL) {
        return mul_fit(group, parent, pos, value, occ);
    }
    if (parent->op == IL_ADD || parent->op == IL_SUB ||
        parent->op == IL_B_AND || parent->op == IL_A_ADD ||
        parent->op == IL_A_SUB || parent->op == IL_B_XOR) {
        return immreg_fit(group, parent, pos, value);
    }
    if ((parent->op == IL_MOD || parent->op == IL_A_MOD) &&
        (mod_const_bits() & group) != 0 && pos == 2) {
        return 0;
    }
    if (parent->op == IL_LT || parent->op == IL_LE || parent->op == IL_GT ||
        parent->op == IL_GE) {
        return relzero_fit(parent, pos, value);
    }
    if ((parent->op == IL_EQ || parent->op == IL_NE) &&
        (eq_const_bits() & group) != 0) {
        return 0;
    }
    bits = arg_const_bits();
    if ((bits & group) == 0 || parent->op != IL_ARG) {
        return is_immediate_operand(parent, pos, value);
    }
    if ((bits & 8) != 0 && occ != 0 && occ->block->lptbl != 0) {
        return is_immediate_operand(parent, pos, value);
    }
    return 0;
}

static int cast_cse_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_CAST_CSE", 7);
    }
    return cached;
}

int shcmdl_cast_operand_rank(il_node *operand)
{
    int k = cast_cse_bits();

    if ((k & 1) != 0 && (operand->type & TY_KIND_MASK) == TY_ARRAY &&
        ((k & 4) == 0 ||
         (operand->parent->type & TY_KIND_MASK) == TY_INTEGER)) {
        return WORD_RANK;
    }
    return node_type_rank(operand);
}

int shcmdl_cast_address_leaf(il_node *node)
{
    int k = cast_cse_bits();
    il_node *p = node->parent;

    return (k & 2) != 0 && node->op == IL_ID && p != 0 && p->op == IL_CAST &&
           (node->type & TY_KIND_MASK) == TY_ARRAY &&
           ((k & 4) == 0 || (p->type & TY_KIND_MASK) == TY_INTEGER);
}

static int castmul_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_CAST_MUL", 1);
    }
    return cached;
}

static int narrow_cast(const il_node *n)
{
    return n != 0 && n->op == IL_CAST &&
           (n->type & TY_KIND_MASK) == TY_INTEGER && n->child != 0 &&
           n->child->op == IL_ID &&
           ((n->child->type & TY_BASE_MASK) == TY_SHORT ||
            (n->child->type & TY_BASE_MASK) == TY_CHAR);
}

static int const_one(const il_node *n)
{
    return n != 0 && n->op == IL_CONST && n->val == 1;
}

static int scaled_by_non_one(const il_node *n)
{
    const il_node *p = n->parent;

    return p != 0 && (p->op == IL_MUL || p->op == IL_A_MUL) &&
           !const_one(n->next);
}

typedef struct shcmdl_seen_head {
    il_node *head;
    int head_scaled;
    int others_scaled;
} shcmdl_seen_head;

static shcmdl_seen_head *s_seen_heads;
static int s_seen_count;
static int s_seen_cap;

void shcmdl_castmul_begin(void)
{
    s_seen_count = 0;
}

void shcmdl_castmul_visit(il_node *node)
{
    il_node *member;

    if (!narrow_cast(node) || node->cse_head != node) {
        return;
    }
    if (s_seen_count == s_seen_cap) {
        s_seen_cap = s_seen_cap != 0 ? s_seen_cap * 2 : 64;
        s_seen_heads =
            realloc(s_seen_heads, (size_t)s_seen_cap * sizeof(*s_seen_heads));
        if (s_seen_heads == 0) {
            exit(SHCMDL_EXIT_FATAL);
        }
    }
    s_seen_heads[s_seen_count].head = node;
    s_seen_heads[s_seen_count].head_scaled = scaled_by_non_one(node);
    s_seen_heads[s_seen_count].others_scaled = 0;
    for (member = node->cse_next; member != 0; member = member->cse_next) {
        if (narrow_cast(member) && scaled_by_non_one(member)) {
            s_seen_heads[s_seen_count].others_scaled++;
        }
    }
    s_seen_count++;
}

int shcmdl_castmul_ok(il_node *node)
{
    il_node *operand;
    il_node *head;
    int i;
    int bit;

    if (node->op != IL_MUL || (operand = node->child) == 0 ||
        !const_one(operand->next)) {
        return 1;
    }
    if (!narrow_cast(operand)) {
        bit = 8;
    } else {
        head = operand->cse_head;
        bit = 4;
        for (i = 0; i < s_seen_count; i++) {
            if (s_seen_heads[i].head == head) {
                bit = s_seen_heads[i].head_scaled
                          ? 1
                          : (s_seen_heads[i].others_scaled ? 2 : 4);
                break;
            }
        }
    }
    return (castmul_bits() & bit) == 0;
}

static int same_tree(const il_node *a, const il_node *b)
{
    const il_node *x;
    const il_node *y;

    if (a->op != b->op || a->type != b->type || a->symx != b->symx ||
        a->val != b->val || a->val2 != b->val2) {
        return 0;
    }
    for (x = a->child, y = b->child; x != 0 && y != 0;
         x = x->next, y = y->next) {
        if (!same_tree(x, y)) {
            return 0;
        }
    }
    return x == 0 && y == 0;
}

static int tree_computes(const il_node *tree, const il_node *expr)
{
    const il_node *c;

    if (same_tree(tree, expr)) {
        return 1;
    }
    for (c = tree->child; c != 0; c = c->next) {
        if (tree_computes(c, expr)) {
            return 1;
        }
        if (tree->op == IL_AND || tree->op == IL_OR) {
            break;
        }
    }
    return 0;
}

int shcmdl_gcse_block_ok(il_node *node, bblock *block)
{
    il_node *member;
    node_list *item;
    int bits = shcmdl_gcse_bits();

    if ((bits & 16) != 0 && g_shcmdl_gcse_unrolled != 0 &&
        node->op == IL_CAST && node->child != 0 && node->child->op == IL_ID &&
        node->child->symx > 0) {
        for (member = node; member != 0; member = member->cse_next) {
            if (member->cse_block == 0 || member->cse_block->lptbl == 0) {
                break;
            }
        }
        if (member == 0) {
            return 0;
        }
    }
    if (node->op == IL_ID || (bits & 4) == 0) {
        return 1;
    }
    for (member = node; member != 0; member = member->cse_next) {
        if (member->cse_block == block) {
            return 1;
        }
    }
    for (item = block->ilnode; item != 0; item = item->next) {
        if (tree_computes(item->node, node)) {
            return 0;
        }
    }
    return 1;
}

static int int_byte_width(unsigned char t)
{
    switch (t & TY_BASE_MASK) {
    case TY_CHAR:
        return 1;
    case TY_SHORT:
        return 2;
    case TY_INT:
    case TY_LONG:
        return 4;
    default:
        return 0;
    }
}

il_node *shcmdl_mask_drop_cast(il_node *node)
{
    il_node *cast;
    il_node *mask;
    il_node *inner;
    int from;
    int bits = shcmdl_mask_and_bits();

    if ((bits & 4) == 0 || node->op != IL_B_AND) {
        return node;
    }
    cast = node->child;
    mask = cast->next;
    if (mask->op == IL_CAST && mask->child->op == IL_CONST) {
        mask = mask->child;
    }
    if (cast->op != IL_CAST || mask->op != IL_CONST) {
        return node;
    }
    if ((node->type & TY_KIND_MASK) != TY_INTEGER ||
        (cast->type & TY_KIND_MASK) != TY_INTEGER ||
        (cast->child->type & TY_KIND_MASK) != TY_INTEGER) {
        return node;
    }
    from = int_byte_width(cast->child->type);
    if (from == 0 || from >= 4 || int_byte_width(cast->type) != 4 ||
        ((unsigned int)mask->val >> (8 * from)) != 0) {
        return node;
    }
    for (inner = cast->child; inner->op == IL_CAST; inner = inner->child) {
    }
    if (inner->op == IL_ID || inner->op == IL_ASTER ||
        inner->op == IL_QUALIFY) {
        return node;
    }
    if ((bits & 8) != 0 &&
        (inner->op == IL_ASSIGN ||
         (g_op_class[(int)inner->op] & OP_DEFINES_LEAF) != 0)) {
        return node;
    }
    replace_node(cast, cast->child);
    cast->child = 0;
    free_node(cast);
    return node;
}

il_node *shcmdl_mul_one_fold(il_node *node)
{
    static int cached = -1;
    il_node *x;
    il_node *result;
    char parent_op;
    int bit;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_MUL_ONE", 33);
    }
    if (cached == 0 || node->op != IL_MUL || node->parent == 0) {
        return node;
    }
    parent_op = node->parent->op;
    if (parent_op == IL_MUL ||
        (parent_op == IL_SL && node->parent->child->next->op == IL_CONST)) {
        return node;
    }
    x = node->child;
    if (x == 0 || !const_one(x->next)) {
        return node;
    }
    if (x->op == IL_ID) {
        bit = 8;
    } else if (x->op == IL_CAST && x->child != 0 && x->child->op == IL_ID) {
        bit = 2;
    } else if (x->op == IL_CAST && x->child != 0 &&
               (x->child->op == IL_ASTER || x->child->op == IL_QUALIFY)) {
        bit = 1;
    } else if (x->op == IL_CAST) {
        bit = 16;
    } else {
        bit = 4;
    }
    if (bit == 2 && (cached & 2) == 0 && (cached & 32) != 0) {
        static il_node *s_cur_func;
        static struct {
            short symx;
            char nofold;
        } s_seen[512];
        static int s_seen_sym_count;
        il_node *par = node->parent;
        il_node *gp = par->parent;
        short symx = x->child->symx;
        int i;

        if (s_cur_func != g_func_node) {
            s_cur_func = g_func_node;
            s_seen_sym_count = 0;
        }
        for (i = 0; i < s_seen_sym_count && s_seen[i].symx != symx; i++) {
        }
        if (i == s_seen_sym_count && s_seen_sym_count < 512) {
            s_seen[i].symx = symx;
            s_seen[i].nofold =
                (char)(gp != 0 && gp->op == IL_ASTER && gp->parent != 0 &&
                       gp->parent->op == IL_IF);
            s_seen_sym_count++;
        }
        if (i < s_seen_sym_count && s_seen[i].nofold == 0 && gp != 0 &&
            gp->op == IL_ASTER) {
            bit = 32;
        }
    }
    if ((cached & bit) == 0) {
        return node;
    }
    result = copy_tree(COPY_SUBTREE, x);
    replace_and_free_node(node, result);
    return result;
}

il_node *shcmdl_arg_as_variable(il_node *arg)
{
    static int cached = -1;
    il_node *q;
    il_node *a;
    il_node *v;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_ARG_CAST", 2);
    }
    if ((cached & 2) != 0 && arg->op == IL_AMPER && (q = arg->child) != 0 &&
        q->op == IL_QUALIFY && q->val2 == 0 && (a = q->child) != 0 &&
        a->op == IL_ASTER && (v = a->child) != 0 && v->op == IL_ID &&
        ((cached & 4) == 0 || v->symx > 0)) {
        return v;
    }
    return arg;
}

int shcmdl_iv_autoinc_rules(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_2I || prof == SHC_PROFILE_NG ||
                    prof == SHC_PROFILE_NG_SOUND)
                       ? 1
                       : 0;
        cached = shc_v4_env_int("MDL_IV_AUTOINC", dflt);
    }
    return cached;
}

static int iv_start0_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_2I || prof == SHC_PROFILE_NG ||
                    prof == SHC_PROFILE_NG_SOUND)
                       ? 6
                       : 0;
        cached = shc_v4_env_int("MDL_IV_START0", dflt);
    }
    return cached;
}

static int count_assigns(const il_node *n, short symx)
{
    const il_node *c;
    int k = 0;

    if (n == 0) {
        return 0;
    }
    if ((n->op == IL_ASSIGN || n->op == IL_A_ADD || n->op == IL_A_SUB) &&
        n->child != 0 && n->child->op == IL_ID && n->child->symx == symx) {
        k = 1;
    }
    for (c = n->child; c != 0; c = c->next) {
        k += count_assigns(c, symx);
    }
    return k;
}

static void iv_start0_fold_walk(il_node *n, int mode)
{
    il_node *c;
    il_node *next;
    il_node *rhs;
    il_node *a;
    il_node *b;
    il_node *keep;

    for (c = n->child; c != 0; c = next) {
        next = c->next;
        iv_start0_fold_walk(c, mode);
    }
    if (n->op != IL_ASSIGN || (n->flag & IL_IV_MARKED) == 0 || n->child == 0 ||
        n->child->op != IL_ID || n->child->symx >= 0) {
        return;
    }
    rhs = n->child->next;
    if (rhs == 0 || rhs->op != IL_ADD ||
        (rhs->type & TY_BASE_MASK) != TY_POINTER || rhs->child == 0 ||
        rhs->child->next == 0) {
        return;
    }
    a = rhs->child;
    b = a->next;
    keep = 0;
    if (a->op == IL_CONST && a->val == 0 && b->op == IL_ID) {
        keep = b;
    } else if (b->op == IL_CONST && b->val == 0 && a->op == IL_ID) {
        keep = a;
    }
    if (keep != 0 && (mode & 2) != 0 && keep->symx > 0 &&
        (g_symtab[keep->symx].sclass == SYM_PARAM ||
         g_symtab[keep->symx].sclass == SYM_REG_PARAM)) {
        keep = 0;
    }
    if (keep != 0 && (mode & 4) != 0 &&
        count_assigns(g_func_node, keep->symx) > 1) {
        keep = 0;
    }
    if (keep != 0) {
        rhs->child = 0;
        keep->next = 0;
        replace_node(rhs, keep);
    }
}

void shcmdl_iv_start0(void)
{
    int mode = iv_start0_mode();

    if (mode != 0 && g_func_node != 0) {
        iv_start0_fold_walk(g_func_node, mode);
    }
}

static int iv_addr_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_2I) ? 1 : 0;
        cached = shc_v4_env_int("MDL_IV_ADDR", dflt);
    }
    return cached;
}

static int cast_of_array_address(const il_node *n)
{
    return n != 0 && n->op == IL_CAST && n->child != 0 &&
           n->child->op == IL_ID && (n->child->type & TY_KIND_MASK) == TY_ARRAY;
}

int shcmdl_iv_addr_stop(il_node *node, il_node *inv)
{
    return iv_addr_mode() != 0 && (node->type & TY_KIND_MASK) == TY_INTEGER &&
           cast_of_array_address(inv);
}

void shcmdl_iv_addr_order(il_node *temp)
{
    il_node *up = temp->parent;
    il_node *sum;
    il_node *a;
    il_node *b;

    if (iv_addr_mode() == 0) {
        return;
    }
    if (up != 0 && up->op == IL_CAST) {
        sum = up->parent;
    } else {
        sum = up;
        up = temp;
    }
    if (sum != 0 && sum->op == IL_ADD && (a = sum->child) == up &&
        (b = a->next) != 0 && cast_of_array_address(b)) {
        a->next = b->next;
        b->next = a;
        sum->child = b;
    }
}

#define IV_WEB_TMAX 512

static short s_web_symx[IV_WEB_TMAX];
static int s_web_group[IV_WEB_TMAX];
static int s_web_tempcls[IV_WEB_TMAX];
static int s_web_call[IV_WEB_TMAX];
static int s_web_count;
static int s_web_fn = -1;
static int s_web_gcount;
static void *s_web_entry;

static int iv_web_order_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_3S || prof == SHC_PROFILE_2I) ? 1 : 0;
        cached = shc_v4_env_int("MDL_IV_WEB_ORDER", dflt);
    }
    return cached;
}

void shcmdl_iv_web_note(void *entry, short symx, int tempcls)
{
    if ((iv_web_order_mode() & 1) == 0) {
        return;
    }
    if (s_web_fn != g_func_node->symx) {
        s_web_fn = g_func_node->symx;
        s_web_count = 0;
        s_web_entry = 0;
    }
    if (entry != s_web_entry) {
        s_web_entry = entry;
        s_web_gcount++;
    }
    if (s_web_count < IV_WEB_TMAX) {
        s_web_symx[s_web_count] = symx;
        s_web_group[s_web_count] = s_web_gcount;
        s_web_tempcls[s_web_count] = tempcls;
        s_web_call[s_web_count] =
            (g_cur_loop->flag & LOOP_LICM_MEMORY_EFFECT) != 0;
        s_web_count++;
    }
}

static int noted_web_index(const lreg *lr)
{
    const dutbl *d;
    int i;

    if (lr->set != LREG_WEB) {
        return -1;
    }
    for (d = lr->chain.web; d != 0; d = d->next) {
        const il_node *n = d->node;
        if (n != 0 && n->op != IL_ID && n->child != 0 &&
            n->child->op == IL_ID) {
            n = n->child;
        }
        if (n == 0 || n->op != IL_ID) {
            continue;
        }
        for (i = 0; i < s_web_count; i++) {
            if (s_web_symx[i] == n->symx) {
                return i;
            }
        }
        return -1;
    }
    return -1;
}

void shcmdl_iv_web_reorder(void)
{
    static lreg *s_all[16384];
    static lreg *s_out[16384];
    static int s_ti[16384];
    static int s_used[16384];
    int na = 0;
    int no = 0;
    int i;
    int j;
    int k;
    int ntemp;
    int first;
    lreg *lr;

    if ((iv_web_order_mode() & 1) == 0 || s_web_fn != g_func_node->symx ||
        s_web_count == 0) {
        return;
    }
    for (lr = g_lreg_list; lr != 0 && na < 16384; lr = lr->next) {
        s_all[na] = lr;
        s_ti[na] = noted_web_index(lr);
        s_used[na] = 0;
        na++;
    }
    for (i = 0; i < na; i++) {
        if (s_used[i] != 0) {
            continue;
        }
        s_out[no++] = s_all[i];
        s_used[i] = 1;
        if (s_ti[i] < 0 || s_web_tempcls[s_ti[i]] == 0 ||
            s_web_call[s_ti[i]] == 0) {
            continue;
        }
        for (k = 0, ntemp = 0; k < s_web_count; k++) {
            if (s_web_group[k] == s_web_group[s_ti[i]] &&
                s_web_tempcls[k] != 0) {
                ntemp++;
            }
        }
        for (k = 0, first = 1; k < i; k++) {
            if (s_ti[k] >= 0 && s_web_group[s_ti[k]] == s_web_group[s_ti[i]] &&
                s_web_tempcls[s_ti[k]] != 0) {
                first = 0;
            }
        }
        if (ntemp < 2 || !first) {
            continue;
        }
        for (;;) {
            int best = -1;
            for (j = i + 1; j < na; j++) {
                if (s_used[j] == 0 && s_ti[j] >= 0 &&
                    s_web_group[s_ti[j]] == s_web_group[s_ti[i]] &&
                    s_web_tempcls[s_ti[j]] == 0 &&
                    (best < 0 || s_ti[j] < s_ti[best])) {
                    best = j;
                }
            }
            if (best < 0) {
                break;
            }
            s_out[no++] = s_all[best];
            s_used[best] = 1;
        }
    }
    for (i = 0; i + 1 < no; i++) {
        s_out[i]->next = s_out[i + 1];
    }
    if (no > 0) {
        s_out[no - 1]->next = 0;
        g_lreg_list = s_out[0];
        g_candidate_list_tail = s_out[no - 1];
    }
}

int shcmdl_saved_prio(void)
{
    static int cached = -99;

    if (cached == -99) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND)
                       ? 2
                       : MIN_SAVED_GPR_PRIORITY;
        int v = shc_v4_env_int("MDL_SAVED_PRIO", dflt);
        cached = v > 0 ? v : MIN_SAVED_GPR_PRIORITY;
    }
    return cached;
}

int shcmdl_const_entry(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND) ? 1 : 0;
        cached = shc_v4_env_int("MDL_CONST_ENTRY", dflt) & 1;
    }
    return cached;
}

int shcmdl_param_home(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND) ? 1 : 0;
        cached = shc_v4_env_int("MDL_PARAM_HOME", dflt) & 1;
    }
    return cached;
}
