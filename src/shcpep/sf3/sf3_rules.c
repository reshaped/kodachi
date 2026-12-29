// Capcom CPS3 / Street Fighter III SHCPEP rules:
// XJUMP_OFF, XJUMP_2I, PEP_CASE_WORD, PEP_RET_MAC, PEP_SWITCH_END, and
// PEP_RETURN_EXIT.
#include <string.h>

#include "shc_v4_profile.h"
#include "shcpep_branches.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_tail.h"
#include "shcpep_v4_rules.h"

#define LABEL_BITMAP_BYTES 8192

static unsigned char s_swend_noted[LABEL_BITMAP_BYTES];
static unsigned char s_swend_kept[LABEL_BITMAP_BYTES];
static shcpep_symbol *s_swend_pend_sym;
static short s_swend_pend_old;
static short s_swend_pend_next;
static short s_swend_pair_label;

#define SWEND_BIT(t, l)                                                        \
    ((((t)[(unsigned short)(l) >> 3] >> ((unsigned short)(l) & 7)) & 1) != 0)
#define SWEND_SET(t, l)                                                        \
    ((t)[(unsigned short)(l) >> 3] |=                                          \
     (unsigned char)(1U << ((unsigned short)(l) & 7)))

static int xjump_2i_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = 0;
        if (prof == SHC_PROFILE_2I) {
            dflt = 18;
        } else if (prof == SHC_PROFILE_NG || prof == SHC_PROFILE_NG_SOUND) {
            dflt = 2;
        }
        cached = shc_v4_env_int("XJUMP_2I", dflt);
    }
    return cached;
}

static int xjump_2i_reject(unsigned char kind, int mode, int count, int jt_a,
                           int jt_b, int prev_a, int prev_b, int all_mov,
                           int has_reg_mov)
{
    int bits = xjump_2i_bits();
    int sw;

    if (bits == 0) {
        return 0;
    }
    sw = shcpep_switch_depth();
    if ((bits & 1) != 0 && kind == SHC_OP_LABEL &&
        mode == SHCPEP_TAIL_FALLS_IN && jt_a == 2 && jt_b == -1 && sw == 0) {
        return 1;
    }
    if ((bits & 2) != 0 && kind == SHC_OP_LABEL &&
        mode == SHCPEP_TAIL_FALLS_IN && count >= 2 && jt_a == 2 && jt_b == -1 &&
        sw == 0 && all_mov && has_reg_mov) {
        return 1;
    }
    if ((bits & 16) != 0 && kind == SHC_OP_JUMP &&
        mode == SHCPEP_TAIL_JUMPS_IN && sw == 0 && prev_a == SHC_OP_LABEL &&
        prev_b == SHC_OP_LABEL && all_mov && has_reg_mov) {
        return 1;
    }
    return 0;
}

static int switch_end_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = 0;
        if (prof == SHC_PROFILE_2I) {
            dflt = 1;
        } else if (prof == SHC_PROFILE_NG || prof == SHC_PROFILE_NG_SOUND) {
            dflt = 3;
        }
        cached = shc_v4_env_int("PEP_SWITCH_END", dflt);
    }
    return cached;
}

void shcpep_swend_clear(void)
{
    memset(s_swend_noted, 0, sizeof(s_swend_noted));
    memset(s_swend_kept, 0, sizeof(s_swend_kept));
    s_swend_pend_sym = 0;
    s_swend_pair_label = 0;
}

int shcpep_swend_kept(short labno)
{
    return switch_end_bits() != 0 && labno != 0 &&
           SWEND_BIT(s_swend_kept, labno);
}

static int swend_last_bodies(void)
{
    shcpep_node *b;
    shcpep_node *n;
    int i;
    int depth = 0;
    int last = 0;
    unsigned char runs[64];
    unsigned char prev = SHC_OP_DUMMY;

    for (b = g_current_node_list;; b = b->next_block) {
        for (n = b != 0 ? b : g_active_block; n != 0; n = n->next) {
            for (i = 0; i < SHCPEP_NODE_CAPACITY; i++) {
                unsigned char op = n->recs[i].op;
                if (op == SHC_OP_DUMMY || op == SHC_OP_LINE) {
                    continue;
                }
                if (op == SHC_OP_SWBGN) {
                    if (depth < 64) {
                        runs[depth] = 0;
                    }
                    depth++;
                } else if (op == SHC_OP_SWEND) {
                    if (depth > 0) {
                        depth--;
                    }
                    last = depth < 64 ? runs[depth] : 0;
                } else if (op == SHC_OP_CLABEL && prev != SHC_OP_CLABEL &&
                           depth > 0 && depth <= 64 && runs[depth - 1] < 100) {
                    runs[depth - 1]++;
                }
                prev = op;
            }
        }
        if (b == 0) {
            break;
        }
    }
    return last;
}

void shcpep_swend_record(int op, short labno)
{
    int bits = switch_end_bits();

    if (bits == 0) {
        return;
    }
    if ((bits & 2) != 0 && s_swend_pair_label != 0 && op != SHC_OP_LABEL &&
        op != SHC_OP_CLABEL && op != SHC_OP_DLABEL && op != SHC_OP_FLABEL &&
        op != SHC_OP_LINE && op != SHC_OP_DUMMY) {
        if (op == SHC_OP_SWEND) {
            SWEND_SET(s_swend_kept, s_swend_pair_label);
        }
        s_swend_pair_label = 0;
    }
    if (s_swend_pend_sym != 0 && op != SHC_OP_LABEL && op != SHC_OP_CLABEL &&
        op != SHC_OP_DLABEL && op != SHC_OP_FLABEL && op != SHC_OP_LINE &&
        op != SHC_OP_DUMMY) {
        if (op == SHC_OP_JUMP && labno == s_swend_pend_next) {
            SWEND_SET(s_swend_kept, s_swend_pend_sym->labno);
            s_swend_pend_sym->alias_labno = s_swend_pend_old;
        }
        s_swend_pend_sym = 0;
    }
}

void shcpep_swend_label(shcpep_node *prev_block, short labno)
{
    int bits = switch_end_bits();
    shcpep_node *n;
    int i;
    int sw = 0;
    int only_marker = 1;

    if (bits == 0 || prev_block == 0 || labno == 0) {
        return;
    }
    if ((bits & 2) != 0) {
        for (n = prev_block; n != 0; n = n->next) {
            for (i = 0; i < SHCPEP_NODE_CAPACITY; i++) {
                unsigned char op = n->recs[i].op;
                if (op == SHC_OP_SWEND) {
                    sw = 1;
                } else if (op != SHC_OP_DUMMY && op != SHC_OP_LINE &&
                           op != SHC_OP_LABEL) {
                    only_marker = 0;
                }
            }
        }
        s_swend_pair_label = (sw && only_marker) ? labno : 0;
        sw = 0;
    }
    if ((bits & 1) == 0) {
        return;
    }
    for (n = prev_block; n != 0; n = n->next) {
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++) {
            unsigned char op = n->recs[i].op;
            if (op == SHC_OP_SWEND) {
                sw = 1;
            } else if (op != SHC_OP_DUMMY && op != SHC_OP_LINE) {
                return;
            }
        }
    }
    if (sw && shcpep_switch_depth() > 0 && swend_last_bodies() >= 2) {
        SWEND_SET(s_swend_noted, labno);
    }
}

void shcpep_swend_walk(shcpep_symbol *sym, short labno)
{
    if (switch_end_bits() == 0 || sym == 0 || sym->labno == 0 ||
        !SWEND_BIT(s_swend_noted, sym->labno)) {
        return;
    }
    s_swend_pend_sym = sym;
    s_swend_pend_old = sym->alias_labno;
    s_swend_pend_next = labno;
}

static int return_exit_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = 0;
        if (prof == SHC_PROFILE_3S) {
            dflt = 2;
        } else if (prof == SHC_PROFILE_NG || prof == SHC_PROFILE_NG_SOUND) {
            dflt = 1;
        }
        cached = shc_v4_env_int("PEP_RETURN_EXIT", dflt);
    }
    return cached;
}

int shcpep_terminal_literal_exit(shcpep_node *block, shcpep_psd *rec)
{
    if (!return_exit_mode()) {
        return 0;
    }
    if (block == 0 || rec == 0 || block->target_labno != 0 ||
        (block->flags & SHCPEP_BLOCK_END_WITHOUT_TARGET) != 0) {
        return 0;
    }
    if (rec->op != SHC_OP_MOVI || rec->u1.ea1 == 0 || rec->u2.ea2 == 0) {
        return 0;
    }
    if (SHC_EA_MODE(rec->u1.ea1) != SHC_EA_IMMEDIATE ||
        rec->u1.ea1->labels != 0) {
        return 0;
    }
    if (SHC_EA_MODE(rec->u2.ea2) != SHC_EA_REG || rec->u2.ea2->base < 0 ||
        rec->u2.ea2->base > SHC_REG_SP) {
        return 0;
    }
    if (find_next_psd_record(block, rec) != 0) {
        return 0;
    }
    return block->next_block != 0;
}

int shcpep_xjump_sf3_reject(unsigned char kind, int mode, int count, int jt_a,
                            int jt_b, int prev_a, int prev_b, int has_call,
                            int all_mov, int has_reg_mov)
{
    int dflt = (shcpep_ret_r0() & 1) != 0 ? 0 : 2;
    int v = shc_v4_env_int("XJUMP_OFF", dflt);
    int reject = 0;

    if (v != 0) {
        int kinds = v & 0x0e;
        int modes = v & 0x30;
        reject = (v == 1) ||
                 ((kinds == 0 || (kind == SHC_OP_RETURN && (kinds & 2) != 0) ||
                   (kind == SHC_OP_JUMP && (kinds & 4) != 0) ||
                   (kind == SHC_OP_LABEL && (kinds & 8) != 0)) &&
                  (modes == 0 ||
                   (mode == SHCPEP_TAIL_FALLS_IN && (modes & 16) != 0) ||
                   (mode == SHCPEP_TAIL_JUMPS_IN && (modes & 32) != 0)));
    }
    if (reject && (v & 0x40) != 0 && has_call) {
        reject = 0;
    }
    if (!reject && xjump_2i_reject(kind, mode, count, jt_a, jt_b, prev_a,
                                   prev_b, all_mov, has_reg_mov)) {
        reject = 1;
    }
    return reject;
}

int shcpep_case_word(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("PEP_CASE_WORD", 1);
    }
    return cached;
}

int shcpep_ret_mac(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("PEP_RET_MAC", 1);
    }
    return cached;
}
