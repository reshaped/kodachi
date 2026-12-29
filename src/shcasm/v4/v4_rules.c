// Shared pre-5.0 SHCASM pipeline scheduler rules: ASM_SPECREG and ASM_MULWAIT.
#include "shc_v4_profile.h"
#include "shcasm_v4_rules.h"

#define MULWAIT_DEFAULT 5

int shcasm_specreg_enabled(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("ASM_SPECREG", 1);
    }
    return cached;
}

static int mulwait_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("ASM_MULWAIT", MULWAIT_DEFAULT);
    }
    return cached;
}

int shcasm_mul_busy_count(void)
{
    return (mulwait_bits() & 1) ? 1 : 2;
}

static int waits_for_multiplier(const shcasm_pipeline_entry *entry)
{
    int op = entry->rec.opcode & 0xff;

    if (g_pipeline_mac_busy == 0) {
        return 0;
    }
    if (op == SHC_OP_MUL || op == SHC_OP_MULS || op == SHC_OP_MULU ||
        op == SHC_OP_MAC) {
        return 1;
    }
    if (op == SHC_OP_LDS && entry->rec.u2.op2 != 0 &&
        (entry->rec.u2.op2->reg == SHC_REG_MACH ||
         entry->rec.u2.op2->reg == SHC_REG_MACL)) {
        return 1;
    }
    return op == SHC_OP_STS && entry->rec.u1.op1 != 0 &&
           (entry->rec.u1.op1->reg == SHC_REG_MACH ||
            entry->rec.u1.op1->reg == SHC_REG_MACL);
}

int shcasm_mul_free_alignment(int index)
{
    const shcasm_pipeline_entry *entry = &g_pipeline_window[index];
    char saved_offset;
    int ok;

    if ((mulwait_bits() & 4) == 0 || g_pipeline_mac_busy == 0 ||
        waits_for_multiplier(entry)) {
        return 0;
    }
    if (can_schedule_pipeline_entry_now(index)) {
        return 0;
    }
    saved_offset = g_pipeline_code_offset;
    g_pipeline_code_offset = (char)(saved_offset + 2);
    ok = can_schedule_pipeline_entry_now(index);
    g_pipeline_code_offset = saved_offset;
    return ok;
}

int shcasm_mul_force_pick(int last_index)
{
    int position;

    if ((mulwait_bits() & 2) == 0) {
        return 0;
    }
    for (position = 0; position < SHCASM_READY_WAVE_COUNT(last_index);
         position++) {
        int i = SHCASM_READY_WAVE_INDEX(position);
        const shcasm_pipeline_entry *entry = &g_pipeline_window[i];

        if (entry->pred_count == 0 &&
            entry->next_sched == SHCASM_PIPELINE_UNSCHEDULED &&
            (entry->rec.opcode & 0xff) != SHC_OP_DUMMY &&
            !waits_for_multiplier(entry)) {
            commit_scheduled_pipeline_entry(i);
            return 1;
        }
    }
    return 0;
}

int shcasm_sched_can_issue(int index)
{
    if (shcasm_mul_free_alignment(index)) {
        return 1;
    }
    return can_schedule_pipeline_entry_now(index);
}
