// Capcom CPS3 / Street Fighter III SHCGEN rules:
// GEN_RIGHT_FIRST_DROP, GEN_NARROW_CONST, GEN_JUMP_TEMP, GEN_POOL_MOVLOC,
// GEN_CHAIN_SCRATCH_R0 (bit 2), GEN_COND_PREF, GEN_STORE_INDEX,
// GEN_STORE_RHS_INDEX, GEN_NARROW_NORMALIZE, GEN_OR_INDEX_EARLY,
// GEN_OR_LEFT_KEEP, GEN_LAST_IDX, GEN_STORE_ADDR_AVOID, GEN_AND_TEST, and
// GEN_LAST_KEEP.
#include "shc_v4_profile.h"
#include "shcgen_addr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_request.h"
#include "shcgen_v4_rules.h"

extern shcgen_tmpl_header g_tmpl_aassgn005;
extern shcgen_tmpl_header g_tmpl_abop005;
extern void SHC_CDECL copy_ea_into(shcgen_ea *dst, const shcgen_ea *src);

unsigned short g_shcgen_right_first_pending;
signed char g_shcgen_right_first_in_operator;
int g_shcgen_loop_depth;

static int s_chain_keeps_r1;

int shcgen_right_first_drop(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_RIGHT_FIRST_DROP", 1);
    }
    return cached;
}

int shcgen_narrow_const(unsigned char type)
{
    unsigned char kind = (unsigned char)(type & SHCGEN_TY_BASE_MASK);
    int dflt = 1;
    int enabled;

    if (shc_v4_profile() == SHC_PROFILE_2I && g_request != 0 &&
        g_request->optimize == 0) {
        dflt = 0;
    }
    enabled = shc_v4_env_int("GEN_NARROW_CONST", dflt) != 0;
    return enabled && (kind == SHCGEN_TY_CHAR || kind == SHCGEN_TY_SHORT);
}

void shcgen_chain_switch(int has_default)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_CHAIN_SCRATCH_R0", 3);
    }
    s_chain_keeps_r1 =
        ((cached & 2) != 0 && g_shcgen_loop_depth > 0 && !has_default);
}

int shcgen_chain_keeps_r1(void)
{
    return s_chain_keeps_r1;
}

short shcgen_jump_temp_regs(int bit, short mask)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_JUMP_TEMP", 2);
    }
    return (cached & bit) != 0 ? 0 : mask;
}

short shcgen_pool_record_size(const shcgen_psd *rec, short size)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_POOL_MOVLOC", 4);
    }
    if (rec->op == SHC_OP_MOV_LOC && cached != 0) {
        return (short)cached;
    }
    return size;
}

int shcgen_cond_pref_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_COND_PREF", 1);
    }
    return cached;
}

int shcgen_assign_no_cond_handover(const shcgen_node *right)
{
    return (shcgen_cond_pref_mode() & 1) != 0 && right->op == SHCGEN_IL_COND;
}

static int r0_takers(const shcgen_node *n)
{
    int k = 0;
    const shcgen_node *c;

    if (n == 0) {
        return 0;
    }
    for (c = n->child; c != 0; c = c->next) {
        k |= r0_takers(c);
    }
    if (n->desc == 0 ||
        (n->desc->selection_flags & SHCGEN_MAY_CLOBBER_R0) == 0) {
        return k;
    }
    switch (n->op) {
    case SHCGEN_IL_DIV:
    case SHCGEN_IL_MOD:
    case SHCGEN_IL_A_DIV:
    case SHCGEN_IL_A_MOD:
        if ((n->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_FLOATING) {
            return k | 1;
        }
        break;
    default:
        break;
    }
    if (k == 0 || n->op == SHCGEN_IL_CALL || n->op == SHCGEN_IL_B_QUALIFY ||
        (n->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING) {
        k |= 2;
    } else {
        switch (n->op) {
        case SHCGEN_IL_B_AND:
        case SHCGEN_IL_B_XOR:
        case SHCGEN_IL_B_OR:
        case SHCGEN_IL_A_AND:
        case SHCGEN_IL_A_XOR:
        case SHCGEN_IL_A_OR:
        case SHCGEN_IL_EQ:
        case SHCGEN_IL_NE:
        case SHCGEN_IL_LT:
        case SHCGEN_IL_LE:
        case SHCGEN_IL_GT:
        case SHCGEN_IL_GE:
            if ((n->child != 0 && n->child->op == SHCGEN_IL_CONST) ||
                (n->child != 0 && n->child->next != 0 &&
                 n->child->next->op == SHCGEN_IL_CONST)) {
                k |= 2;
            }
            break;
        case SHCGEN_IL_MUL:
        case SHCGEN_IL_A_MUL:
        case SHCGEN_IL_SL:
        case SHCGEN_IL_SR:
        case SHCGEN_IL_A_SL:
        case SHCGEN_IL_A_SR:
            k |= 2;
            break;
        default:
            break;
        }
    }
    return k;
}

int shcgen_store_index_late(const shcgen_node *assign)
{
    static int mode = -1;
    const shcgen_node *value;
    int takers;

    if (mode < 0) {
        mode = shc_v4_env_int("GEN_STORE_INDEX", 1);
    }
    value = assign->child != 0 ? assign->child->next : 0;
    takers = value != 0 ? r0_takers(value) : 2;
    if ((mode & 2) != 0) {
        return 1;
    }
    return (mode & 1) != 0 && takers == 1;
}

static int is_leaf_node(const shcgen_node *x)
{
    return x->op == SHCGEN_IL_ID || (x->op == SHCGEN_IL_CAST && x->child != 0 &&
                                     x->child->op == SHCGEN_IL_ID);
}

static int computed_indexed_read(const shcgen_node *n)
{
    const shcgen_node *c;
    const shcgen_node *a;
    const shcgen_node *b;

    if (n == 0) {
        return 0;
    }
    if (n->op == SHCGEN_IL_ASTER && (a = n->child) != 0 &&
        a->op == SHCGEN_IL_ADD && (b = a->child) != 0 && b->next != 0 &&
        b->op != SHCGEN_IL_CONST && b->next->op != SHCGEN_IL_CONST &&
        !(is_leaf_node(b) && is_leaf_node(b->next))) {
        return 1;
    }
    if (n->op == SHCGEN_IL_ASSIGN && n->child != 0) {
        return computed_indexed_read(n->child->next);
    }
    for (c = n->child; c != 0; c = c->next) {
        if (computed_indexed_read(c)) {
            return 1;
        }
    }
    return 0;
}

int shcgen_store_rhs_index(const shcgen_node *assign)
{
    static int mode = -1;

    if (mode < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_2I) ? 1 : 0;
        mode = shc_v4_env_int("GEN_STORE_RHS_INDEX", dflt);
    }
    if (mode == 0 || assign->op != SHCGEN_IL_ASSIGN || assign->child == 0) {
        return 0;
    }
    return computed_indexed_read(assign->child->next);
}

static int nn_plain_gp(const shcgen_ea *e)
{
    return e != 0 && e->type == SHC_EA_REG && e->base > 0 &&
           e->base < SHC_REG_SP && e->index == -1 && e->misc == 0 &&
           e->disp == 0 && e->labels == 0;
}

static int nn_unary_extension(const shcgen_tmpl_header *t)
{
    unsigned int i;
    const shcgen_tmpl_entry *e;

    if (t == 0 || t->flags != 0 || t->flags2 != 0 ||
        t->result != SHCGEN_RESULT_SLOT0 ||
        t->reg_spec[0] != SHCGEN_SPEC_DESCENDING || t->clobbers != 0 ||
        t->fclobbers != 0 || t->left_excluded != 0 || t->right_excluded != 0 ||
        t->push_mode != 0 || t->copy_left != 0 || t->copy_right != 0 ||
        t->pref_left != 0 || t->pref_right != 0 || t->fpref_left != 0 ||
        t->fpref_right != 0) {
        return 0;
    }
    for (i = 1; i < SHCGEN_TEMPLATE_REG_COUNT; i++) {
        if (t->reg_spec[i] != 0) {
            return 0;
        }
    }
    for (i = 0; i < SHCGEN_TEMPLATE_MOVE_COUNT; i++) {
        if (t->move_reg_spec[i] != 0) {
            return 0;
        }
    }
    e = t->entries;
    return e != 0 && e[0].op == SHCGEN_MACRO_EXTEND_CAST && e[0].flags == 0 &&
           e[0].opnd[0] == SHCGEN_OPERAND_LEFT_VALUE && e[0].opnd[1] == 0x5e &&
           e[0].opnd[2] == SHCGEN_EMPTY_OPERAND &&
           e[1].op == SHCGEN_TEMPLATE_END;
}

static int nn_readonly_relational(const shcgen_node *p)
{
    const shcgen_tmpl_header *t;
    const shcgen_tmpl_entry *e;
    int i;
    int compares = 0;

    if (p == 0 || p->desc == 0 || p->op < SHCGEN_IL_LT ||
        p->op > SHCGEN_IL_GE || p->desc->usage != SHCGEN_USE_CONDITION ||
        (p->type & ~SHCGEN_TY_UNSIGNED) != SHCGEN_TY_INT || p->child == 0 ||
        p->child->next == 0 || p->child->next->next != 0 ||
        (p->child->type & ~(SHCGEN_TY_UNSIGNED | SHCGEN_TY_CONST)) !=
            SHCGEN_TY_INT ||
        (p->child->next->type & ~(SHCGEN_TY_UNSIGNED | SHCGEN_TY_CONST)) !=
            SHCGEN_TY_INT ||
        p->desc->dest.type != 0 || p->desc->mem_ea != 0 ||
        p->desc->target_regs != 0 || p->desc->ftarget_regs != 0) {
        return 0;
    }
    t = p->desc->tmpl;
    if (t == 0 || t->result != 0 || (t->flags & ~SHCGEN_TMPL_SETS_CONDITION) ||
        t->flags2 != 0 || t->clobbers != 0 || t->fclobbers != 0 ||
        t->push_mode != 0 || t->entries == 0) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        e = t->entries + i;
        if (e->op == SHCGEN_TEMPLATE_END) {
            return compares == 1;
        }
        if (e->flags != 0) {
            return 0;
        }
        if (e->op == SHCGEN_MACRO_LOAD_REGISTER && !compares) {
            if ((e->opnd[0] != SHCGEN_OPERAND_LEFT_VALUE &&
                 e->opnd[0] != SHCGEN_OPERAND_RIGHT_VALUE) ||
                e->opnd[1] < 0x5e || e->opnd[1] > 0x62 || e->opnd[2] < 0x63 ||
                e->opnd[2] > 0x67) {
                return 0;
            }
        } else if ((e->op == SHCGEN_MACRO_COMPARE ||
                    e->op == SHCGEN_MACRO_COMPARE_ZERO ||
                    e->op == SHCGEN_MACRO_COMPARE_ZERO_REVERSED) &&
                   !compares) {
            compares = 1;
        } else {
            return 0;
        }
    }
    return 0;
}

static const shcgen_ea *nn_owned_home(shcgen_node *n, shcgen_sym_entry *syms,
                                      unsigned int count,
                                      shcgen_lreg_entry *rows,
                                      unsigned int reserved,
                                      const shcgen_sym_entry *fn)
{
    shcgen_node *c;
    shcgen_node *l;
    shcgen_node_desc *d;
    shcgen_node_desc *cd;
    shcgen_node_desc *ld;
    shcgen_lreg_entry *r;
    shcgen_lreg_entry *owner = 0;
    shcgen_sym_entry *s;
    unsigned int i;
    unsigned int si;
    unsigned int home;

    if (n == 0 || n->op != SHCGEN_IL_CAST ||
        (n->type & ~SHCGEN_TY_UNSIGNED) != SHCGEN_TY_INT || n->desc == 0 ||
        n->child == 0 || n->child->next != 0 || syms == 0 || rows == 0 ||
        fn == 0 || fn->attr != 0 ||
        (fn->sym_flags & ~SHCGEN_SYMFLAG_NO_PR_SAVE) != 0 ||
        fn->interrupt != 0) {
        return 0;
    }
    c = n->child;
    l = c->child;
    d = n->desc;
    cd = c->desc;
    if ((c->op != SHCGEN_IL_A_ADD && c->op != SHCGEN_IL_A_SUB) ||
        (c->type != SHCGEN_TY_CHAR &&
         c->type != (SHCGEN_TY_CHAR | SHCGEN_TY_UNSIGNED) &&
         c->type != SHCGEN_TY_SHORT &&
         c->type != (SHCGEN_TY_SHORT | SHCGEN_TY_UNSIGNED)) ||
        l == 0 || l->next == 0 || l->next->next != 0 || l->op != SHCGEN_IL_ID ||
        l->type != c->type || l->symx < 0 || l->lreg <= 0 || cd == 0 ||
        l->desc == 0 || !nn_readonly_relational(n->parent) ||
        !nn_unary_extension(d->tmpl)) {
        return 0;
    }
    ld = l->desc;
    if (d->dest.type != 0 || d->mem_ea != 0 || d->target_regs != 0 ||
        d->ftarget_regs != 0 || d->pref_regs != 0 || d->fpref_regs != 0 ||
        (d->eval_flags & SHCGEN_PUSH_RESULT) != 0 || cd->mem_ea != 0 ||
        ld->mem_ea != 0 || (cd->eval_flags & SHCGEN_PUSH_RESULT) != 0 ||
        (ld->eval_flags & (SHCGEN_PUSH_RESULT | SHCGEN_HAS_SIDE_EFFECTS)) !=
            0 ||
        cd->opnd_class != SHCGEN_OPND_FIXED ||
        ld->opnd_class != SHCGEN_OPND_FIXED || !nn_plain_gp(&cd->value) ||
        !nn_plain_gp(&ld->value) || cd->value.base != ld->value.base) {
        return 0;
    }
    home = (unsigned char)ld->value.base;
    if ((reserved & (1U << home)) != 0) {
        return 0;
    }
    si = (unsigned int)l->symx + SHCGEN_SYMBOL_BIAS;
    if (si >= count) {
        return 0;
    }
    s = syms + si;
    if (s->flags != SHCGEN_SYM_PRESENT || s->sclass != SHCGEN_SCLASS_AUTO ||
        s->type != c->type || s->has_initializer != 0 || s->sym_flags != 0 ||
        s->attr != 0 || s->interrupt != 0 || s->reg != -1) {
        return 0;
    }
    for (r = rows; r->lreg != 0; r++) {
        if (r->lreg == l->lreg) {
            if (owner != 0) {
                return 0;
            }
            owner = r;
        } else if (SHCGEN_EA_MODE(&r->storage) == SHC_EA_REG &&
                   (unsigned int)(unsigned char)r->storage.base == home) {
            return 0;
        }
    }
    if (owner == 0 || owner->flags != 0 || owner->count != 1 ||
        owner->symbols == 0 || owner->symbols[0] != l->symx ||
        owner->type != c->type || (unsigned int)owner->reg != home ||
        !nn_plain_gp(&owner->storage) ||
        (unsigned int)(unsigned char)owner->storage.base != home) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        s = syms + i;
        if ((s->flags & SHCGEN_SYM_PRESENT) == 0) {
            continue;
        }
        if ((SHCGEN_EA_MODE(&s->storage) == SHC_EA_REG &&
             (unsigned int)(unsigned char)s->storage.base == home) ||
            (s->reg >= 0 && (unsigned int)s->reg == home)) {
            return 0;
        }
    }
    return &ld->value;
}

void shcgen_narrow_normalize(shcgen_node *node)
{
    static int mode = -1;
    unsigned int count;
    unsigned int function;
    const shcgen_ea *home;

    if (mode < 0) {
        mode = shc_v4_env_int("GEN_NARROW_NORMALIZE", 1);
    }
    if (mode == 0 || g_request == 0) {
        return;
    }
    count = (unsigned int)g_request->symbol_count + (SHCGEN_SYMBOL_BIAS + 1);
    function = (unsigned short)g_current_function;
    home = nn_owned_home(node, g_symbol_table, count, g_lreg_table,
                         g_request->global_reg_mask,
                         function < count ? g_symbol_table + function : 0);
    if (home == 0) {
        return;
    }
    copy_ea_into(&node->desc->dest, home);
}

static int s_or_scope_active;
static int s_or_holding;
static int s_or_flushing;
static int s_or_count;
static shcgen_psd s_or_pending[4];

static int or_index_enabled(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_OR_INDEX_EARLY", 1) != 0;
    }
    return cached;
}

static int or_reg_operand(const shcgen_ea *operand)
{
    return operand != 0 && operand->type == SHC_EA_REG && operand->base > 0 &&
           operand->base < 16 && operand->labels == 0;
}

static int or_constant_operand(const shcgen_ea *operand)
{
    return operand != 0 && operand->type == SHC_EA_IMMEDIATE &&
           operand->labels == 0;
}

static int or_plain_descriptor(const shcgen_node *node)
{
    const shcgen_node_desc *d = node != 0 ? node->desc : 0;

    return d != 0 && (node->type & SHCGEN_TY_VOLATILE) == 0 &&
           (node->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_FLOATING &&
           (d->eval_flags & ~(SHCGEN_HAS_SIDE_EFFECTS | SHCGEN_HAS_DEREF)) ==
               0 &&
           (d->selection_flags & ~SHCGEN_MAY_CLOBBER_R0) == 0 &&
           d->dest.type == 0 && d->target_regs == 0 && d->ftarget_regs == 0 &&
           d->saved_regs == 0 && d->saved_ea == 0 && d->saved_reg_ea == 0 &&
           d->mem_ea == 0 && d->addr_reg_ea == 0 && d->template_labels == 0;
}

static int or_quiet_value(const shcgen_node *node, int depth)
{
    const shcgen_node_desc *d;

    if (depth > 4 || !or_plain_descriptor(node)) {
        return 0;
    }
    d = node->desc;
    if (d->usage != SHCGEN_USE_VALUE || d->tmpl != 0 ||
        d->selection_flags != 0 ||
        (d->emit_flags != SHCGEN_SKIP_TEMPLATE &&
         d->emit_flags != (SHCGEN_SKIP_TEMPLATE | SHCGEN_FORCE_OPERANDS))) {
        return 0;
    }
    if (node->op == SHCGEN_IL_CONST) {
        return node->child == 0 && or_constant_operand(&d->value);
    }
    if (node->op == SHCGEN_IL_ID) {
        return node->child == 0 && or_reg_operand(&d->value);
    }
    if (node->op == SHCGEN_IL_CAST && node->child != 0 &&
        node->child->next == 0) {
        return or_quiet_value(node->child, depth + 1) &&
               or_reg_operand(&d->value) &&
               d->value.base == node->child->desc->value.base;
    }
    return 0;
}

int shcgen_or_index_begin(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node *address;
    shcgen_node *operand;
    shcgen_node *base;
    shcgen_node *constant;
    shcgen_node *rhs_value;
    shcgen_node *rhs_constant;
    shcgen_node_desc *desc;

    if (!or_index_enabled() || s_or_scope_active || node == 0 ||
        node->op != SHCGEN_IL_ASSIGN) {
        return 0;
    }
    desc = node->desc;
    left = node->child;
    right = left != 0 ? left->next : 0;
    if (left == 0 || right == 0 || right->next != 0 ||
        left->op != SHCGEN_IL_ASTER || right->op != SHCGEN_IL_B_OR) {
        return 0;
    }
    if (g_request == 0 || g_request->cpu != SHCGEN_CPU_SH2 ||
        (node->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_SHORT ||
        !or_plain_descriptor(node)) {
        return 0;
    }
    if (desc == 0 || desc->usage != SHCGEN_USE_DISCARD ||
        (desc->eval_flags & SHCGEN_RIGHT_FIRST) != 0 ||
        (desc->selection_flags & SHCGEN_MAY_CLOBBER_R0) == 0 ||
        !or_plain_descriptor(left) || !or_plain_descriptor(right) ||
        !or_reg_operand(&right->desc->value)) {
        return 0;
    }
    if (desc->tmpl != &g_tmpl_aassgn005 || desc->emit_flags != 0 ||
        right->desc->tmpl != &g_tmpl_abop005 || right->desc->emit_flags != 0 ||
        right->desc->eval_flags != 0 ||
        right->desc->usage != SHCGEN_USE_VALUE ||
        right->desc->template_regs[0] != right->desc->value.base ||
        desc->template_move_regs[0] != 0) {
        return 0;
    }
    if (left->desc->usage != SHCGEN_USE_LOCATION ||
        left->desc->value.type != SHC_EA_DISP || left->desc->value.base <= 0 ||
        left->desc->value.base >= 16 || left->desc->value.disp < 31 ||
        left->desc->value.labels != 0 || left->desc->tmpl != 0 ||
        left->desc->emit_flags !=
            (SHCGEN_SKIP_TEMPLATE | SHCGEN_FORCE_OPERANDS)) {
        return 0;
    }
    address = left->child;
    if (address == 0 || address->op != SHCGEN_IL_ADD || address->child == 0 ||
        !or_plain_descriptor(address) ||
        address->desc->usage != SHCGEN_USE_VALUE || address->desc->tmpl != 0 ||
        address->desc->emit_flags !=
            (SHCGEN_SKIP_TEMPLATE | SHCGEN_FORCE_OPERANDS)) {
        return 0;
    }
    operand = address->child;
    if (operand->op != SHCGEN_IL_CONST) {
        operand = operand->next;
    }
    if (operand == 0 || operand->op != SHCGEN_IL_CONST) {
        return 0;
    }
    constant = operand;
    base = (operand == address->child) ? operand->next : address->child;
    if (base == 0 || address->child->next == 0 ||
        address->child->next->next != 0 || !or_quiet_value(base, 0) ||
        !or_quiet_value(constant, 0) || !or_reg_operand(&base->desc->value) ||
        base->desc->value.base != left->desc->value.base ||
        constant->desc->value.disp != left->desc->value.disp) {
        return 0;
    }
    operand = right->child;
    if (operand == 0) {
        return 0;
    }
    if (operand->op != SHCGEN_IL_CONST) {
        operand = operand->next;
    }
    if (operand == 0 || operand->op != SHCGEN_IL_CONST || operand->val < 0 ||
        operand->val >= 256) {
        return 0;
    }
    rhs_constant = operand;
    rhs_value = right->child;
    if (rhs_value == 0 || rhs_value == rhs_constant ||
        rhs_value->next != rhs_constant || rhs_constant->next != 0 ||
        !or_quiet_value(rhs_value, 0) || !or_quiet_value(rhs_constant, 0) ||
        !or_reg_operand(&rhs_value->desc->value) ||
        rhs_constant->desc->value.disp != rhs_constant->val) {
        return 0;
    }
    s_or_scope_active = 1;
    s_or_holding = 1;
    s_or_count = 0;
    return 1;
}

static void or_index_flush(int rotate)
{
    static const int early[4] = {2, 0, 1, 3};
    int i;

    s_or_flushing = 1;
    for (i = 0; i < s_or_count; i++) {
        emit_psd_record(&s_or_pending[rotate ? early[i] : i], 0);
    }
    s_or_count = 0;
    s_or_flushing = 0;
}

static int or_pure_record(const shcgen_psd *record)
{
    if (record == 0 || record->misc != 0 ||
        record->sptravel != s_or_pending[0].sptravel) {
        return 0;
    }
    if (record->op == SHC_OP_MOVI) {
        return record->flg == SHC_SIZE_LONG &&
               or_constant_operand(record->first.operand) &&
               record->second.operand != 0 &&
               record->second.operand->type == SHC_EA_REG &&
               record->second.operand->base >= 0 &&
               record->second.operand->base < 16 &&
               record->second.operand->labels == 0;
    }
    if (record->op == SHC_OP_OR) {
        return record->flg == SHC_SIZE_LONG &&
               or_reg_operand(record->first.operand) &&
               or_reg_operand(record->second.operand);
    }
    if (record->op == SHC_OP_MOV) {
        return record->flg == SHC_SIZE_WORD &&
               or_reg_operand(record->first.operand) &&
               record->second.operand != 0 &&
               record->second.operand->type == SHC_EA_INDEXED &&
               record->second.operand->base > 0 &&
               record->second.operand->base < 16 &&
               record->second.operand->index == 0 &&
               record->second.operand->labels == 0;
    }
    return 0;
}

int shcgen_or_index_hold(const shcgen_psd *record, int pool_size)
{
    if (!s_or_scope_active || !s_or_holding || s_or_flushing) {
        return 0;
    }
    if (s_or_count == 0) {
        s_or_pending[0] = *record;
    }
    if (pool_size != 0 || s_or_count == 4 || !or_pure_record(record) ||
        record->serial != s_or_pending[0].serial ||
        record->filno != s_or_pending[0].filno ||
        record->linno != s_or_pending[0].linno) {
        s_or_holding = 0;
        or_index_flush(0);
        return 0;
    }
    s_or_pending[s_or_count++] = *record;
    return 1;
}

void shcgen_or_index_end(int owner)
{
    int rotate = 0;

    if (!owner) {
        return;
    }
    if (s_or_holding && s_or_count == 4) {
        const shcgen_psd *c = &s_or_pending[0];
        const shcgen_psd *o = &s_or_pending[1];
        const shcgen_psd *d = &s_or_pending[2];
        const shcgen_psd *s = &s_or_pending[3];

        if (c->op == SHC_OP_MOVI && o->op == SHC_OP_OR &&
            d->op == SHC_OP_MOVI && s->op == SHC_OP_MOV &&
            c->first.operand->disp >= 0 && c->first.operand->disp < 256 &&
            d->first.operand->disp >= 31 && d->second.operand->base == 0 &&
            c->second.operand->base == o->second.operand->base &&
            o->second.operand->base == s->first.operand->base) {
            rotate = 1;
        }
    }
    s_or_holding = 0;
    or_index_flush(rotate);
    s_or_scope_active = 0;
}

static int or_left_keep_setting(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_OR_LEFT_KEEP", 0);
    }
    return cached;
}

int shcgen_or_left_keep(const shcgen_node *node)
{
    int mode = or_left_keep_setting();
    const shcgen_node *rhs;
    const shcgen_node *right;
    const shcgen_node *left;

    if (mode == 0 || node == 0) {
        return 0;
    }
    if (node->op != SHCGEN_IL_EQ && node->op != SHCGEN_IL_NE) {
        return 0;
    }
    rhs = node->child != 0 ? node->child->next : 0;
    if (rhs == 0 || rhs->op != SHCGEN_IL_CONST || rhs->val < -128 ||
        rhs->val > 127) {
        return 0;
    }
    if (node->parent == 0 || node->parent->child != node) {
        return 0;
    }
    right = node->next;
    if (node->parent->op == SHCGEN_IL_AND) {
        if (mode >= 2 && right != 0 &&
            (right->op < SHCGEN_IL_CAST || right->op == SHCGEN_IL_ASTER ||
             right->op == SHCGEN_IL_PRI)) {
            return 1;
        }
        left = node->child;
        while (left != 0 && left->op == SHCGEN_IL_CAST) {
            left = left->child;
        }
        return mode >= 3 && right != 0 && left != 0 &&
               (left->op == SHCGEN_IL_QUALIFY ||
                left->op == SHCGEN_IL_B_QUALIFY) &&
               ((right->op == SHCGEN_IL_NOT && right->child != 0 &&
                 right->child->op == SHCGEN_IL_NOT) ||
                (right->op == SHCGEN_IL_NE && right->child != 0 &&
                 right->child->next != 0 &&
                 right->child->next->op == SHCGEN_IL_CONST &&
                 right->child->next->val == 0));
    }
    if (node->parent->op != SHCGEN_IL_OR) {
        return 0;
    }
    return right != 0 && right->op == SHCGEN_IL_NOT && right->child != 0 &&
           right->child->op == SHCGEN_IL_NOT;
}

int shcgen_last_idx_keep(const shcgen_node *node, int chosen,
                         unsigned int excluded)
{
    static int mode = -1;
    const shcgen_node *v;
    int sc;

    if (mode < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_2I) ? 4 : 0;
        mode = shc_v4_env_int("GEN_LAST_IDX", dflt);
    }
    if (mode == 0 || chosen != SHC_REG_R4 || node == 0 ||
        node->op != SHCGEN_IL_CAST) {
        return 0;
    }
    v = node->child;
    if (v == 0 || v->op != SHCGEN_IL_ID || v->next != 0) {
        return 0;
    }
    if (mode == 1) {
        return 1;
    }
    sc = v->symx > 0 ? g_symbol_table[v->symx + SHCGEN_SYMBOL_BIAS].sclass : 0;
    if (sc != SHCGEN_SCLASS_PARAM && sc != SHCGEN_SCLASS_REG_PARAM) {
        return 0;
    }
    if (mode == 2) {
        return 1;
    }
    if ((excluded & 0x7fe0U) != 0x7fe0U) {
        return 0;
    }
    if (mode == 3) {
        return 1;
    }
    return node->parent != 0 && node->parent->op == SHCGEN_IL_MUL &&
           node->parent->parent != 0 &&
           node->parent->parent->op == SHCGEN_IL_ASSIGN;
}

static int store_addr_avoid_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("GEN_STORE_ADDR_AVOID", 0);
    }
    return cached;
}

unsigned short shcgen_store_addr_avoid(const shcgen_node *node)
{
    int mode = store_addr_avoid_mode();
    const shcgen_node *left;
    const shcgen_node *v;

    if (mode == 0 || node == 0 || node->op != SHCGEN_IL_ASSIGN) {
        return 0;
    }
    left = node->child;
    if (left == 0 || left->op != SHCGEN_IL_ASTER || left->child == 0) {
        return 0;
    }
    if ((mode & 4) != 0 &&
        !(left->child->op == SHCGEN_IL_ADD && left->child->child != 0 &&
          left->child->child->op == SHCGEN_IL_ID &&
          left->child->child->next != 0 &&
          left->child->child->next->op == SHCGEN_IL_CONST)) {
        return 0;
    }
    if ((mode & 16) != 0 &&
        (left->next == 0 || left->next->op != SHCGEN_IL_CAST)) {
        return 0;
    }
    if ((mode & 32) != 0) {
        v = left->next != 0 ? left->next->child : 0;
        if (v == 0 || !(v->op == SHCGEN_IL_CONST ||
                        (v->op == SHCGEN_IL_ID && v->symx < 0))) {
            return 0;
        }
    }
    if (SHCGEN_EA_MODE(&left->desc->value) == 0) {
        return 0;
    }
    return (unsigned short)ea_register_mask(&left->desc->value);
}

int shcgen_store_value_first(const shcgen_node *node)
{
    int mode = store_addr_avoid_mode();
    const shcgen_node *left;
    const shcgen_node *v;

    if ((mode & 64) == 0 || node == 0 || node->op != SHCGEN_IL_ASSIGN) {
        return 0;
    }
    left = node->child;
    if (left == 0 || left->op != SHCGEN_IL_ASTER || left->child == 0) {
        return 0;
    }
    if (!(left->child->op == SHCGEN_IL_ADD && left->child->child != 0 &&
          left->child->child->op == SHCGEN_IL_ID &&
          left->child->child->next != 0 &&
          left->child->child->next->op == SHCGEN_IL_CONST &&
          left->child->child->next->val == 0)) {
        return 0;
    }
    v = left->next;
    if (v != 0 && v->op == SHCGEN_IL_CAST) {
        v = v->child;
    }
    if (v == 0 || !((v->op == SHCGEN_IL_CONST && v->val == 0) ||
                    (v->op == SHCGEN_IL_ID && v->symx < 0))) {
        return 0;
    }
    return 1;
}

int shcgen_and_test(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND) ? 1 : 0;
        cached = shc_v4_env_int("GEN_AND_TEST", dflt) & 1;
    }
    return cached;
}

int shcgen_last_keep(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND) ? 1 : 0;
        cached = shc_v4_env_int("GEN_LAST_KEEP", dflt) & 1;
    }
    return cached;
}
