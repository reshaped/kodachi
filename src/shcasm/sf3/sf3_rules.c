// Capcom CPS3 / Street Fighter III SHCASM rules:
// ASM_CALL_SLACK, ASM_READY_WAVES, and ASM_SIDE_ORDER.
#include "shc_v4_profile.h"
#include "shcasm_v4_rules.h"

static short s_wave[SHCASM_PIPELINE_WINDOW_SIZE];
static short s_next_wave[SHCASM_PIPELINE_WINDOW_SIZE];
static int s_wave_count;
static int s_next_count;
static int s_wave_initialized;

int shcasm_call_slack(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_2I) ? 6 : 0;
        cached = shc_v4_env_int("ASM_CALL_SLACK", dflt);
    }
    return cached;
}

static int side_order_bits(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND) ? 3 : 0;
        cached = shc_v4_env_int("ASM_SIDE_ORDER", dflt);
    }
    return cached;
}

static int memory_kind(const shcasm_ea_operand *ea)
{
    int mode = ea != 0 ? SHCASM_EA_MODE(ea) : 0;
    return (mode >= SHC_EA_INDIRECT && mode <= SHC_EA_POSTINC) ||
           (mode >= SHC_EA_DISP && mode <= 0x0d && mode != SHC_EA_PC_REL);
}

static int stepped_non_sp(const shcasm_ea_operand *ea)
{
    int mode;

    if (ea == 0) {
        return 0;
    }
    mode = SHCASM_EA_MODE(ea);
    return (mode == SHC_EA_PREDEC || mode == SHC_EA_POSTINC) &&
           (ea->reg & 0xff) != SHC_REG_SP;
}

int shcasm_side_order_fence(const shcasm_inst_record *rec)
{
    int bits = side_order_bits();
    int op;
    int written;
    int read;
    const shcasm_ea_operand *dst;

    if (bits == 0) {
        return 0;
    }
    op = rec->opcode & 0xff;
    written = g_pipeline_op_written_operand[op];
    read = g_pipeline_op_read_operands[op];
    dst = written == 1 ? rec->u1.op1 : (written == 2 ? rec->u2.op2 : 0);
    if ((bits & 1) != 0) {
        if (stepped_non_sp(dst)) {
            return 1;
        }
        if ((read == 1 || read == 2) && stepped_non_sp(rec->u1.op1)) {
            return 1;
        }
        if (read == 2 && stepped_non_sp(rec->u2.op2)) {
            return 1;
        }
    }
    if ((bits & 2) != 0 && memory_kind(dst) &&
        (dst->reg & 0xff) != SHC_REG_SP) {
        return 1;
    }
    return 0;
}

static int ready_waves_enabled(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_NG_SOUND) ? 1 : 0;
        cached = shc_v4_env_int("ASM_READY_WAVES", dflt) != 0;
    }
    return cached;
}

void shcasm_ready_wave_reset(void)
{
    s_wave_count = 0;
    s_next_count = 0;
    s_wave_initialized = 0;
}

void shcasm_ready_wave_prepare(int last)
{
    int i;

    if (!ready_waves_enabled()) {
        return;
    }
    if (!s_wave_initialized) {
        for (i = 0; i <= last; i++) {
            const shcasm_pipeline_entry *entry = &g_pipeline_window[i];
            if (entry->pred_count == 0 &&
                entry->next_sched == SHCASM_PIPELINE_UNSCHEDULED &&
                (entry->rec.opcode & 0xff) != SHC_OP_DUMMY) {
                s_wave[s_wave_count++] = (short)i;
            }
        }
        s_wave_initialized = 1;
        return;
    }
    if (g_pipeline_first_scheduled != SHCASM_PIPELINE_UNSCHEDULED ||
        g_pipeline_last_scheduled != SHCASM_PIPELINE_UNSCHEDULED) {
        return;
    }
    for (i = 0; i < s_wave_count; i++) {
        if ((g_pipeline_window[s_wave[i]].rec.opcode & 0xff) != SHC_OP_DUMMY) {
            return;
        }
    }
    s_wave_count = s_next_count;
    for (i = 0; i < s_next_count; i++) {
        s_wave[i] = s_next_wave[i];
    }
    s_next_count = 0;
}

void shcasm_ready_wave_promote(int parent)
{
    unsigned int released = 0;
    short edge;
    int i;

    if (!ready_waves_enabled()) {
        return;
    }
    for (edge = g_pipeline_window[parent].first_edge; edge != -1;
         edge = g_pipeline_edges[edge].next) {
        int child = g_pipeline_edges[edge].target;
        const shcasm_pipeline_entry *entry = &g_pipeline_window[child];
        if (entry->pred_count == 0 &&
            entry->next_sched == SHCASM_PIPELINE_UNSCHEDULED &&
            (entry->rec.opcode & 0xff) != SHC_OP_DUMMY) {
            released |= 1U << child;
        }
    }
    for (i = 0; i < SHCASM_PIPELINE_WINDOW_SIZE; i++) {
        if ((released & (1U << i)) != 0) {
            s_next_wave[s_next_count++] = (short)i;
        }
    }
}

int shcasm_ready_wave_count(int last)
{
    return ready_waves_enabled() ? s_wave_count : last + 1;
}

int shcasm_ready_wave_index(int position)
{
    return ready_waves_enabled() ? s_wave[position] : position;
}
