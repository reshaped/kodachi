// Shared pre-5.0 SHCPEP rules.
#include <string.h>

#include "shc_v4_profile.h"
#include "shcpep_branches.h"
#include "shcpep_records.h"
#include "shcpep_tail.h"
#include "shcpep_v4_rules.h"

#define LABEL_BITMAP_BYTES 8192
#define MAX_BARE_JUMPS 2048

static shcpep_node *s_bare_jumps[MAX_BARE_JUMPS];
static int s_bare_jump_count;
static unsigned char s_gap_other_labels[LABEL_BITMAP_BYTES];
static unsigned char s_gap_any_labels[LABEL_BITMAP_BYTES];
static unsigned char s_xj_labels[LABEL_BITMAP_BYTES];
static unsigned char s_dead_ref_labels[LABEL_BITMAP_BYTES];
static int s_ret_merged;

static int s_xjump_jt_a;
static int s_xjump_jt_b;
static int s_xjump_prev_a;
static int s_xjump_prev_b;
static int s_xjump_has_call;
static int s_xjump_all_mov;
static int s_xjump_has_reg_mov;
static int s_xjump_has_records;

static int label_bit(const unsigned char *set, short labno)
{
    unsigned short u = (unsigned short)labno;
    return labno != 0 && ((set[u >> 3] >> (u & 7)) & 1) != 0;
}

static void label_set(unsigned char *set, short labno)
{
    unsigned short u = (unsigned short)labno;
    set[u >> 3] |= (unsigned char)(1U << (u & 7));
}

void shcpep_function_reset(void)
{
    SHCPEP_SWEND_CLEAR();
    memset(s_xj_labels, 0, sizeof(s_xj_labels));
    memset(s_dead_ref_labels, 0, sizeof(s_dead_ref_labels));
    s_ret_merged = 0;
}

int shcpep_keep_branch_over_jump(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("SWITCH_ARCADE_BRANCH", 1) != 0;
    }
    return cached;
}

static shcpep_psd *block_bare_jump(shcpep_node *block)
{
    shcpep_node *n;
    shcpep_psd *jump = 0;
    int i;

    for (n = block; n != 0; n = n->next) {
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++) {
            unsigned char op = n->recs[i].op;
            if (op == SHC_OP_DUMMY || op == SHC_OP_LINE || op == SHC_OP_SWBGN ||
                op == SHC_OP_SWEND || op == SHC_OP_LABEL ||
                op == SHC_OP_CLABEL || op == SHC_OP_DLABEL) {
                continue;
            }
            if (op != SHC_OP_JUMP || jump != 0) {
                return 0;
            }
            jump = &n->recs[i];
        }
    }
    return jump;
}

void shcpep_load_scan(shcpep_node *list)
{
    shcpep_node *b;
    shcpep_symbol *sym;
    int i;

    s_bare_jump_count = 0;
    memset(s_gap_other_labels, 0, sizeof(s_gap_other_labels));
    memset(s_gap_any_labels, 0, sizeof(s_gap_any_labels));
    for (b = list; b != 0; b = b->next_block) {
        if (b->labno <= 0 || block_bare_jump(b) == 0) {
            continue;
        }
        for (i = 0; i < SHCPEP_NODE_CAPACITY && b->recs[i].op == SHC_OP_DUMMY;
             i++) {
        }
        if (i == SHCPEP_NODE_CAPACITY || b->recs[i].op != SHC_OP_LABEL) {
            continue;
        }
        for (sym = g_label_hash_table[b->labno % SHCPEP_LABEL_BUCKETS];
             sym != 0 && sym->labno != b->labno; sym = sym->hash_next) {
        }
        if (sym != 0 && sym->ref_count == 0 &&
            s_bare_jump_count < MAX_BARE_JUMPS) {
            s_bare_jumps[s_bare_jump_count++] = b;
        }
    }
}

void shcpep_gap_note(short jump_labno, shcpep_node *dead)
{
    int i;

    if (jump_labno == 0 || !block_has_code_records(dead)) {
        return;
    }
    label_set(s_gap_any_labels, jump_labno);
    for (i = 0; i < s_bare_jump_count; i++) {
        if (s_bare_jumps[i] == dead && block_bare_jump(dead) != 0) {
            return;
        }
    }
    label_set(s_gap_other_labels, jump_labno);
}

int shcpep_keep_jump_to_next(const shcpep_flow_block *target)
{
    static int mode = -1;
    unsigned char op;
    short labno;

    if (mode < 0) {
        mode = shc_v4_env_int("SWITCH_ARCADE_JUMP", 3);
    }
    if (target == 0 || target->code == 0) {
        return 0;
    }
    op = target->code->recs[0].op;
    labno = target->code->labno;
    return mode == 2 ||
           ((mode == 1 || mode == 3) &&
            (op == SHC_OP_CLABEL || op == SHC_OP_DLABEL)) ||
           (mode == 3 && (label_bit(s_gap_other_labels, labno) ||
                          !label_bit(s_gap_any_labels, labno)));
}

int shcpep_r0_forget(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("PEP_R0_FORGET", 3);
    }
    return cached;
}

int shcpep_block_is_conditional(const shcpep_flow_block *block)
{
    return block != 0 && block->target != 0 &&
           (block->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0;
}

int shcpep_keep_target_head(const shcpep_flow_block *pred,
                            const shcpep_psd *head)
{
    int mode = shcpep_r0_forget();

    if (mode == 0 || !shcpep_block_is_conditional(pred)) {
        return 0;
    }
    if (mode == 3) {
        return 1;
    }
    return head != 0 && head->op == SHC_OP_MOVI && head->u2.ea2 != 0 &&
           head->u2.ea2->base == SHC_REG_R0;
}

int shcpep_no_thread(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("PEP_NO_THREAD", 20);
    }
    return cached;
}

void shcpep_xj_label_mark(short labno)
{
    label_set(s_xj_labels, labno);
}

int shcpep_no_thread_here(const shcpep_flow_block *blk,
                          const shcpep_flow_block *dest)
{
    int bits = shcpep_no_thread();

    if ((bits & 1) != 0) {
        return 1;
    }
    if ((bits & 16) != 0 && dest != 0 && dest->code != 0 &&
        label_bit(s_xj_labels, dest->code->labno)) {
        return 1;
    }
    if (blk != 0 && blk->code != 0 && SHCPEP_SWEND_KEPT(blk->code->labno)) {
        return 1;
    }
    return 0;
}

int shcpep_ret_r0(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = 15;
#if defined(SHC_SATURN)
        shc_v4_profile_id prof = shc_v4_profile();
        if (prof == SHC_PROFILE_ADX || prof == SHC_PROFILE_FFS) {
            dflt = 0;
        }
#endif
        cached = shc_v4_env_int("PEP_RET_R0", dflt);
    }
    return cached;
}

unsigned char shcpep_return_tmp(unsigned char dflt)
{
    return (shcpep_ret_r0() & 1) != 0 ? 0 : dflt;
}

void shcpep_ret_pair(const shcpep_psd *a, const shcpep_psd *b,
                     signed char *scratch)
{
    if ((shcpep_ret_r0() & 1) != 0 && a->op == SHC_OP_RETURN &&
        b->op == SHC_OP_RETURN) {
        *scratch = 0;
    }
}

int shcpep_dead_ref_kept(short labno)
{
    if ((shcpep_ret_r0() & 8) == 0) {
        return 0;
    }
    label_set(s_dead_ref_labels, labno);
    return 1;
}

int shcpep_exit_kept(const shcpep_flow_block *block)
{
    const shcpep_node *node;
    shcpep_symbol *sym;
    short labno;

    if (block == 0 || (block->flags & SHCPEP_FLOW_EXIT) == 0) {
        return 0;
    }
    node = block->code;
    if (node == 0 || (labno = node->labno) <= SHCPEP_LAST_HELPER) {
        return 0;
    }
    if (!(((shcpep_ret_r0() & 4) != 0 && s_ret_merged) ||
          ((shcpep_ret_r0() & 8) != 0 &&
           label_bit(s_dead_ref_labels, labno)))) {
        return 0;
    }
    for (sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
         sym != 0 && sym->labno != labno; sym = sym->hash_next) {
    }
    return sym != 0 && sym->ref_count > 0;
}

void shcpep_xjump_reset(void)
{
    s_xjump_has_call = 0;
    s_xjump_all_mov = 1;
    s_xjump_has_reg_mov = 0;
    s_xjump_has_records = 0;
}

void shcpep_xjump_jt(int a, int b)
{
    s_xjump_jt_a = a;
    s_xjump_jt_b = b;
}

void shcpep_xjump_tail_add(const shcpep_psd *rec)
{
    if (rec == 0) {
        return;
    }
    s_xjump_has_records = 1;
    if (rec->op == SHC_OP_CALL) {
        s_xjump_has_call = 1;
    }
    if (rec->op != SHC_OP_MOV) {
        s_xjump_all_mov = 0;
    } else if (rec->u1.ea1 != 0 && rec->u2.ea2 != 0 &&
               SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG &&
               SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG) {
        s_xjump_has_reg_mov = 1;
    }
}

void shcpep_xjump_prev(shcpep_node *ba, shcpep_psd *ta, shcpep_node *bb,
                       shcpep_psd *tb)
{
    shcpep_psd *p;

    s_xjump_prev_a = -1;
    s_xjump_prev_b = -1;
    if (ta != 0) {
        p = find_previous_psd_record(ba, ta);
        s_xjump_prev_a = p != 0 ? (int)p->op : 0;
    }
    if (tb != 0) {
        p = find_previous_psd_record(bb, tb);
        s_xjump_prev_b = p != 0 ? (int)p->op : 0;
    }
}

int shcpep_switch_depth(void)
{
    shcpep_node *b;
    shcpep_node *n;
    int i;
    int depth = 0;

    for (b = g_current_node_list; b != 0; b = b->next_block) {
        for (n = b; n != 0; n = n->next) {
            for (i = 0; i < SHCPEP_NODE_CAPACITY; i++) {
                if (n->recs[i].op == SHC_OP_SWBGN) {
                    depth++;
                } else if (n->recs[i].op == SHC_OP_SWEND) {
                    depth--;
                }
            }
        }
    }
    for (n = g_active_block; n != 0; n = n->next) {
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++) {
            if (n->recs[i].op == SHC_OP_SWBGN) {
                depth++;
            } else if (n->recs[i].op == SHC_OP_SWEND) {
                depth--;
            }
        }
    }
    return depth;
}

int shcpep_xjump_reject(unsigned char kind, int mode, int count)
{
    int reject = 0;

#if defined(SHC_SF3)
    if (shcpep_xjump_sf3_reject(
            kind, mode, count, s_xjump_jt_a, s_xjump_jt_b, s_xjump_prev_a,
            s_xjump_prev_b, s_xjump_has_call,
            s_xjump_has_records && s_xjump_all_mov, s_xjump_has_reg_mov)) {
        reject = 1;
    }
#else
    (void)count;
    (void)s_xjump_jt_a;
    (void)s_xjump_jt_b;
    (void)s_xjump_prev_b;
    (void)s_xjump_has_call;
    (void)s_xjump_all_mov;
    (void)s_xjump_has_reg_mov;
    (void)s_xjump_has_records;
#endif
    if (!reject && kind == SHC_OP_RETURN && mode == SHCPEP_TAIL_JUMPS_IN &&
        (shcpep_ret_r0() & 2) != 0 && s_xjump_prev_a >= SHC_OP_LABEL &&
        s_xjump_prev_a <= SHC_OP_DLABEL && shcpep_switch_depth() > 0) {
        reject = 1;
    }
    if (!reject && kind == SHC_OP_RETURN && mode == SHCPEP_TAIL_JUMPS_IN) {
        s_ret_merged = 1;
    }
    return reject;
}

int shcpep_slot_no_stack(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("SLOT_NO_STACK", 1);
    }
    return cached;
}

static int slot_operand_is_frame(const shcpep_ea *ea)
{
    int mode;

    if (ea == 0) {
        return 0;
    }
    mode = SHC_EA_MODE(ea);
    return (mode == SHC_EA_INDIRECT || mode == SHC_EA_DISP) &&
           ((unsigned char)ea->base == SHC_REG_SP ||
            (unsigned char)ea->base == SHC_REG_FRAME);
}

int shcpep_slot_is_frame_access(const shcpep_psd *rec)
{
    if (rec->op == SHC_OP_MOVA_LC) {
        return shcpep_slot_no_stack() != 3;
    }
    if (rec->op == SHC_OP_MOV_LOC) {
        return 1;
    }
    if (!SHCPEP_USES_EA_SLOTS(rec->op)) {
        return 0;
    }
    return slot_operand_is_frame(rec->u1.ea1) ||
           slot_operand_is_frame(rec->u2.ea2);
}

int shcpep_autoinc(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("PEP_AUTOINC", 3);
    }
    return cached;
}
