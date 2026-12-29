// Pre-5.0 SHCASM scheduling and relaxation rules.
#ifndef SHCASM_V4_RULES_H
#define SHCASM_V4_RULES_H

#if defined(SHC_SATURN) || defined(SHC_SF3)

#include "shcasm_sched.h"

int shcasm_specreg_enabled(void);
int shcasm_mul_busy_count(void);
int shcasm_mul_free_alignment(int index);
int shcasm_mul_force_pick(int last_index);
int shcasm_sched_can_issue(int index);

#if defined(SHC_SATURN)
int shcasm_volatile_fence(const shcasm_inst_record *rec);
int shcasm_volatile_orders(const shcasm_inst_record *rec);
#define SHCASM_VOLATILE_FENCE(rec) shcasm_volatile_fence(rec)
#define SHCASM_VOLATILE_ORDERS(rec) shcasm_volatile_orders(rec)
#else
#define SHCASM_VOLATILE_FENCE(rec)                                             \
    (((rec)->flags & SHCASM_SCHEDULE_BARRIER) != 0)
#define SHCASM_VOLATILE_ORDERS(rec) 0
#endif

#if defined(SHC_SF3)
int shcasm_side_order_fence(const shcasm_inst_record *rec);
void shcasm_ready_wave_reset(void);
void shcasm_ready_wave_prepare(int last);
void shcasm_ready_wave_promote(int parent);
int shcasm_ready_wave_count(int last);
int shcasm_ready_wave_index(int position);
int shcasm_call_slack(void);
#define SHCASM_SIDE_ORDER_FENCE(rec) shcasm_side_order_fence(rec)
#define SHCASM_READY_WAVE_RESET() shcasm_ready_wave_reset()
#define SHCASM_READY_WAVE_PREPARE(last) shcasm_ready_wave_prepare(last)
#define SHCASM_READY_WAVE_PROMOTE(parent) shcasm_ready_wave_promote(parent)
#define SHCASM_READY_WAVE_COUNT(last) shcasm_ready_wave_count(last)
#define SHCASM_READY_WAVE_INDEX(pos) shcasm_ready_wave_index(pos)
#else
#define SHCASM_SIDE_ORDER_FENCE(rec) 0
#define SHCASM_READY_WAVE_RESET() ((void)0)
#define SHCASM_READY_WAVE_PREPARE(last) ((void)0)
#define SHCASM_READY_WAVE_PROMOTE(parent) ((void)0)
#define SHCASM_READY_WAVE_COUNT(last) ((last) + 1)
#define SHCASM_READY_WAVE_INDEX(pos) (pos)
#endif

#endif // defined(SHC_SATURN) || defined(SHC_SF3)

#endif // SHCASM_V4_RULES_H
