// Unit tests for SHCGEN's target levels, operand links, register masks and
// register cache. They also cover literal labels, the stack, SH-4 rounding
// and the constant folds.
#include "shc_cmn_wire.h"
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_crt.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_frame.h"
#include "shcgen_literals.h"
#include "shcgen_memory.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_tree.h"

#include <assert.h>
#include <limits.h>
#include <signal.h>

static shcgen_cmn_info request;
static volatile sig_atomic_t caught_signal;

static void SHC_CDECL record_signal(int sig)
{
    caught_signal = sig;
}

// A caught signal resets to SIG_DFL before running its handler, matching the
// Microsoft runtime so a fault inside a crash handler terminates.
static void check_signal_reset(void)
{
    caught_signal = 0;
#if !defined(_MSC_VER)
    assert(stock_signal(SHC_SIGBREAK, record_signal) == SIG_DFL);
#endif
    assert(stock_signal(SHC_SIGABRT, record_signal) == SIG_DFL);
    raise(SIGABRT);
    assert(caught_signal != 0);
    assert(stock_signal(SHC_SIGABRT, SIG_DFL) == SIG_DFL);
}

// Test the levels as numbers. The insertion of SH-2E in R31 changed
// the values used for SH-3E and SH-4 as well.
static void check_target(void)
{
    shcgen_psd record;
    memset(&record, 0, sizeof record);
    record.op = SHC_OP_ENTER;
    request.cpu = SHCGEN_CPU_SH2;
    request.fpu_flags = SHCGEN_FPU_PRESENT;
#if SHC_RELEASE < 5031
    assert(SHCGEN_FPU_LEVEL() == 0);
    assert(compute_record_code_size(&record) == 54);
#else
    assert(SHCGEN_FPU_LEVEL() == 1);
    assert(compute_record_code_size(&record) == 90);
#endif
    request.cpu = SHCGEN_CPU_SH3;
    request.fpu_flags = SHCGEN_FPU_SH3E;
#if SHC_RELEASE < 5031
    assert(SHCGEN_FPU_LEVEL() == 1);
#else
    assert(SHCGEN_FPU_LEVEL() == 0);
    request.fpu_flags = SHCGEN_FPU_PRESENT;
    assert(SHCGEN_FPU_LEVEL() == 2);
#endif
    assert(compute_record_code_size(&record) == 90);

    request.cpu = SHCGEN_CPU_SH4;
    request.fpu_flags = 0;
#if SHC_RELEASE < 5031
    assert(SHCGEN_FPU_LEVEL() == 2);
#else
    assert(SHCGEN_FPU_LEVEL() == 3);
#endif
#if SHC_RELEASE == 5010
    assert(!SHCGEN_DOUBLE_IN_REGS(&request));
    assert(!SHCGEN_TRACK_PR(&request));
    assert(compute_record_code_size(&record) == 90);
#else
    assert(SHCGEN_DOUBLE_IN_REGS(&request));
    assert(SHCGEN_TRACK_PR(&request));
    assert(compute_record_code_size(&record) == 54);
    request.fpu_precision = SHCGEN_PRECISION_SINGLE;
    assert(!SHCGEN_TRACK_PR(&request));
    request.fpu_precision = SHCGEN_PRECISION_DEFAULT;
#endif
}

static void check_operand_links(void)
{
    shcgen_node args, operand, end;
    memset(&args, 0, sizeof args);
    memset(&operand, 0, sizeof operand);
    memset(&end, 0, sizeof end);
    args.op = SHCGEN_IL_ARG;
    end.op = SHCGEN_IL_E_ARG;
    assert(last_operand(&args) == 0);
    assert(operand_index(&operand) == -1);
    assert(prepend_operand(&args, &end) == 0);
    assert(prepend_operand(&args, &operand) == 0);
    assert(prepend_operand(&args, &operand) == -1);
    assert(count_operands(&args) == 2);
    assert(operand.parent == &args && operand.next == &end);
    assert(operand_index(&end) == 2);
    assert(find_previous_operand(&operand) == 0);
    assert(find_previous_operand(&end) == &operand);
    assert(nth_operand(&args, 0) == 0);
    assert(nth_operand(&args, 1) == &operand);
    assert(nth_operand(&args, 3) == 0);
    assert(last_operand(&args) == &end);
}

static void check_register_masks(void)
{
    shcgen_ea operand;
    fill_ea(&operand, SHC_EA_INDEXED, SHC_REG_R4, -1, 0, 0, 0);
    assert(ea_register_mask(&operand) == 0x11U);
    operand.type = SHC_EA_REG;
    operand.base = SHC_REG_DR0;
#if SHC_RELEASE == 5010
    assert(ea_register_mask(&operand) == 3U);
#else
    assert(ea_register_mask(&operand) == 0x30000U);
#endif
    operand.base = SHC_REG_FV12;
    assert(ea_register_mask(&operand) == 0xf0000000U);
    operand.type = SHC_EA_IMMEDIATE;
    assert(ea_register_mask(&operand) == 0);
}

// The slot, saved branch and restored branch each own their own labels.
// A restore leaves the snapshot available to a second branch.
static void check_cache(void)
{
    shcgen_reg_content *slot = &g_gpr_contents[1];
    shcgen_label_ref *saved;
    shcgen_reg_range range;
    memset(&range, 0, sizeof range);
    slot->flags = SHCGEN_CACHE_CONSTANT;
    slot->value = 0;
    slot->stamp = 12;
    slot->free_ranges = &range;
    slot->u.labels = alloc_zeroed(sizeof *slot->u.labels);
    fill_label_ref(slot->u.labels, 42, 10);
    g_fpr_contents[2].value = 7;
    save_register_contents();
    saved = g_gpr_contents_stack->entry[1].u.labels;
    assert(saved != slot->u.labels);
    slot->u.labels->lab0 = 99;
    assert(saved->lab0 == 42);
    invalidate_register_contents(0x00040002U);
    assert(slot->flags == 0 && slot->u.labels == 0);
    assert(g_fpr_contents[2].value == 0);
    restore_register_contents();
    assert(slot->free_ranges == &range && slot->stamp == 12);
    assert(slot->u.labels != saved && slot->u.labels->lab1 == 10);
    assert(g_fpr_contents[2].value == 7);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    restore_register_contents();
    drop_saved_register_contents();
    assert(!g_gpr_contents_stack && !g_fpr_contents_stack);
    assert(slot->u.labels->lab0 == 42);

    // A zero constant occupies a slot. Equal stamps evict the higher
    // register and leave the other bank alone.
    g_gpr_contents[3].value = 5;
    g_gpr_contents[3].stamp = 12;
    evict_oldest_register_content(g_gpr_contents);
    assert(g_gpr_contents[3].value == 0);
    assert(slot->flags == SHCGEN_CACHE_CONSTANT);
    assert(g_fpr_contents[2].value == 7);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    slot->free_ranges = 0;
}

// Only GPR cache entries reserve a register in the parent. In particular
// a cache hit must leave the stamp at the original statement.
static void check_cache_writers(void)
{
    shcgen_node parent, child;
    shcgen_node_desc dest, value;
    shcgen_ea immediate;
    shcgen_label_ref label;

    memset(&parent, 0, sizeof parent);
    memset(&child, 0, sizeof child);
    memset(&dest, 0, sizeof dest);
    memset(&value, 0, sizeof value);
    parent.desc = &dest;
    parent.child = &child;
    child.parent = &parent;
    child.desc = &value;
    child.op = SHCGEN_IL_ID;
    child.symx = 7;
    child.type = SHCGEN_TY_INT;
    g_stmt_serial = 21;
    record_variable_in_register(&child, SHC_REG_R2);
    assert(g_gpr_contents[2].value == 7 && g_gpr_contents[2].stamp == 21);
    assert(value.cached_regs == 4 && dest.cached_regs == 4);
    child.symx = 8;
    child.type |= SHCGEN_TY_VOLATILE;
    record_variable_in_register(&child, SHC_REG_R2);
    assert(g_gpr_contents[2].value == 7);

#if SHC_RELEASE != 5010
    // R31 still maps DR2 (34) to bit 2 when releasing a transfer slot.
    // R32 keeps the two banks separate, so R2 stays cached.
    value.transfer_regs[0] = SHC_REG_DR2;
    release_node_registers(&child);
    assert(value.transfer_regs[0] == -1);
    assert(g_gpr_contents[2].value == (SHC_RELEASE < 5032 ? 0 : 7));
#endif

    request.cpu = SHCGEN_CPU_SH4;
    child.type = SHCGEN_TY_FLOAT;
    record_variable_in_register(&child, SHC_REG_FR1);
    assert(g_fpr_contents[1].value == 8);
    assert(value.fcached_regs == 2 && dest.fcached_regs == 0);
    fill_label_ref(&label, 7, 0);
    fill_ea(&immediate, SHC_EA_IMMEDIATE, -1, -1, 0, 12, &label);
    record_constant_in_register(&immediate, SHC_REG_FR2, &child);
    assert(value.fcached_regs == 6 && dest.fcached_regs == 0);
    assert(g_fpr_contents[2].u.labels != &label);
    assert(g_fpr_contents[2].u.labels->lab0 == 7);
    assert(g_fpr_contents[2].value == 12);
    ++g_stmt_serial;
    g_content_hit = 1;
    record_constant_in_register(&immediate, SHC_REG_FR2, &child);
    assert(g_fpr_contents[2].stamp == 21);
    g_content_hit = 0;
    record_constant_in_register(&immediate, SHC_REG_FR2, &child);
    assert(g_fpr_contents[2].stamp == 22);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    g_stmt_serial = 0;
}

static void check_literal_labels(void)
{
    shcgen_literal_entry entry;
    shcgen_label_ref first, second, query[11];
    int i;
    memset(&entry, 0, sizeof entry);
    fill_label_ref(&first, 5, 3);
    fill_label_ref(&second, 5, 0);
    first.next = &second;
    entry.labels = &first;
    entry.value = 16;
    fill_label_ref(&query[0], 3, 5);
    fill_label_ref(&query[1], 5, 0);
    query[0].next = &query[1];
    assert(!label_lists_equal(&first, query));
    assert(pool_literal_matches(&entry, 16, query));
    assert(!pool_literal_matches(&entry, 17, query));
    query[1].lab0 = 7;
    assert(!pool_literal_matches(&entry, 16, query));

    // Native lookup rejects the eleventh pair before using the fixed
    // twenty-slot match buffer.
    for (i = 0; i < 11; ++i) {
        fill_label_ref(&query[i], i + 1, 0);
        if (i > 0) {
            query[i - 1].next = &query[i];
        }
    }
    entry.labels = query;
    assert(!pool_literal_matches(&entry, 16, query));
    query[9].next = 0;
    assert(pool_literal_matches(&entry, 16, query));
}

static void check_stack(void)
{
    shcgen_node node;
    shcgen_node_desc desc;
    shcgen_ea slot, value, stack;
    shcgen_psd record;
    memset(&node, 0, sizeof node);
    memset(&desc, 0, sizeof desc);
    memset(&record, 0, sizeof record);
    node.desc = &desc;
    g_frame_end = desc.frame_top = desc.frame_low = -12;
    g_max_temp_frame = 0;
    allocate_temp_frame_slot(&node, 5, &slot);
    assert(slot.base == SHCGEN_FRAME_BASE && slot.disp == -20);
    assert(desc.frame_low == -20 && g_max_temp_frame == 8);
    desc.frame_top = g_frame_end;
    allocate_temp_frame_slot(&node, 1, &slot);
    assert(desc.frame_top == -16 && desc.frame_low == -20);
    assert(g_max_temp_frame == 8);

    g_sptravel = 0;
    g_max_sptravel = 0;
    fill_ea(&stack, SHC_EA_PREDEC, SHC_REG_SP, -1, 0, 0, 0);
    fill_ea(&value, SHC_EA_REG, SHC_REG_R2, -1, 0, 0, 0);
    fill_psd_record(&record, SHC_OP_MOV, SHC_SIZE_LONG, 0, 1, 1, 1, &value,
                    &stack, 12, 2);
    assert(record.sptravel == 12 && record.tmp == -1);
    update_stack_travel(0, 0, &record);
    assert(g_sptravel == 4 && g_max_sptravel == 4);
    update_stack_travel(1, 8, 0);
    stack.type = SHC_EA_REG;
    value.type = SHC_EA_IMMEDIATE;
    value.disp = 12;
    record.op = SHC_OP_ADD;
    update_stack_travel(0, 0, &record);
    assert(g_sptravel == 0 && g_max_sptravel == 12);
}

static void check_sh4_rounding(void)
{
    int mantissa[3] = {0x00100000, 1, INT_MIN};
    short exponent = SHCGEN_DOUBLE_BIAS;
    unsigned int result[2];

    // Exactly halfway from an odd mantissa. R10 always rounds doubles
    // to even. R26 introduces the SH-4 options for double precision.
    request.cpu = SHCGEN_CPU_SH4;
    request.fpu_flags = SHCGEN_FPU_TRUNCATE;
    round_double_mantissa(&exponent, mantissa);
#if SHC_RELEASE == 5010
    assert(mantissa[1] == 2);
#else
    assert(mantissa[1] == 1);
#endif
    assert(exponent == SHCGEN_DOUBLE_BIAS);

    request.fpu_flags = SHCGEN_FPU_FLUSH;
    mantissa[1] = mantissa[2] = 0;
    assert(pack_round_double(0, 0, mantissa, result) == 0);
#if SHC_RELEASE == 5010
    assert(result[0] == 0x00080000U);
#else
    assert(result[0] == 0);
#endif
    assert(result[1] == 0);
    request.fpu_flags = 0;
}

static void check_remainders(void)
{
    int negative = -7;
    int positive = 7;
    int divisor = 3;
    int zero = 0;
    int result;
    unsigned int dividend = 7, divisor_zero = 0, bits = 42;

    assert(fold_mod_unsigned(&dividend, &divisor_zero, &bits) ==
           SHCGEN_FP_STATUS_INT_DIV_ZERO);
    assert(bits == 42);
    assert(fold_div_unsigned(&dividend, &divisor_zero, &bits) ==
           SHCGEN_FP_STATUS_INT_DIV_ZERO);
    assert(bits == 0);
    assert(fold_int_mod(&negative, &divisor, &result) == 0 && result == -1);
    divisor = -3;
    assert(fold_int_mod(&positive, &divisor, &result) == 0 && result == 1);

    // Division clears its result on error. Remainder leaves it alone.
    result = 42;
    assert(fold_int_mod(&positive, &zero, &result) ==
               SHCGEN_FP_STATUS_INT_DIV_ZERO &&
           result == 42);
    assert(fold_int_div(&positive, &zero, &result) ==
               SHCGEN_FP_STATUS_INT_DIV_ZERO &&
           result == 0);
}

int main(void)
{
    int neg = -1;
    int zero = 0;
    int word_bits = 32;
    int result;
    unsigned int high = 0x80000000U;
    unsigned int pos = 1;
    unsigned int nan_bits = 0xff800100U;
    unsigned int bits;

    g_installed_cmn_info = g_request = g_stage_request = &request;
    check_target();
    check_operand_links();
    check_register_masks();
    check_cache();
    check_cache_writers();
    check_literal_labels();
    check_stack();
    check_sh4_rounding();
    check_remainders();
    check_signal_reset();
    assert(fold_int_le(&neg, &zero, &result) == 0 && result == 1);
    assert(fold_int_le(&zero, &neg, &result) == 0 && result == 0);
    assert(fold_int_le(&zero, &zero, &result) == 0 && result == 1);
    assert(fold_int_lt(&neg, &zero, &result) == 0 && result == 1);
    assert(fold_int_gt(&neg, &zero, &result) == 0 && result == 0);
    assert(fold_ge_signed(&neg, &neg, &result) == 0 && result == 1);
    assert(fold_int_eq(&neg, &neg, &result) == 0 && result == 1);
    assert(fold_int_ne(&neg, &zero, &result) == 0 && result == 1);
    assert(fold_int_not(&zero, &result) == 0 && result == 1);
    assert(fold_lnot_unsigned(&high, &bits) == 0 && bits == 0);
    assert(fold_lt_unsigned(&high, &pos, &result) == 0 && result == 0);
    assert(fold_gt_unsigned(&high, &pos, &result) == 0 && result == 1);
    assert(fold_le_unsigned(&high, &high, &result) == 0 && result == 1);
    assert(fold_ge_unsigned(&pos, &high, &result) == 0 && result == 0);
    assert(fold_eq_unsigned(&high, &pos, &result) == 0 && result == 0);
    assert(fold_ne_unsigned(&high, &pos, &result) == 0 && result == 1);

    assert(fold_shr_signed(&neg, &word_bits, &result) == 0 && result == -1);
    assert(fold_shr_signed(&word_bits, &word_bits, &result) == 0 &&
           result == 0);
    assert(count_leading_bits_equal(INT_MIN, 32, 1) == 1);
    assert(count_leading_bits_equal(-1, 32, 1) == 32);
    assert(count_leading_bits_equal(1, 32, 0) == 31);
    assert(count_leading_bits_equal(0, 12, 0) == 12);
    assert(count_leading_bits_equal(0, 0, 0) == 0);

    assert(fold_lnot_float(&high, &result) == 0 && result == 1);
    assert(fold_neg_float(&high, &bits) == 0 && bits == 0);
    assert(fold_neg_float(&nan_bits, &bits) == 1 && bits == 0x7f800001U);
    return 0;
}
