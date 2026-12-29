// Pre-5.0 SHCPEP peephole, flow-graph, cross-jump and delay-slot rules.
#ifndef SHCPEP_V4_RULES_H
#define SHCPEP_V4_RULES_H

#if defined(SHC_SATURN) || defined(SHC_SF3)

#include "shcpep_flow.h"
#include "shcpep_state.h"

void shcpep_function_reset(void);
void shcpep_load_scan(shcpep_node *list);
void shcpep_gap_note(short jump_labno, shcpep_node *dead);

int shcpep_keep_branch_over_jump(void);
int shcpep_keep_jump_to_next(const shcpep_flow_block *target);

int shcpep_r0_forget(void);
int shcpep_block_is_conditional(const shcpep_flow_block *block);
int shcpep_keep_target_head(const shcpep_flow_block *pred,
                            const shcpep_psd *head);

int shcpep_no_thread(void);
void shcpep_xj_label_mark(short labno);
int shcpep_no_thread_here(const shcpep_flow_block *blk,
                          const shcpep_flow_block *dest);

int shcpep_ret_r0(void);
unsigned char shcpep_return_tmp(unsigned char dflt);
void shcpep_ret_pair(const shcpep_psd *a, const shcpep_psd *b,
                     signed char *scratch);
int shcpep_dead_ref_kept(short labno);
int shcpep_exit_kept(const shcpep_flow_block *block);

void shcpep_xjump_reset(void);
void shcpep_xjump_jt(int a, int b);
void shcpep_xjump_tail_add(const shcpep_psd *rec);
void shcpep_xjump_prev(shcpep_node *ba, shcpep_psd *ta, shcpep_node *bb,
                       shcpep_psd *tb);
int shcpep_xjump_reject(unsigned char kind, int mode, int count);
int shcpep_switch_depth(void);

int shcpep_slot_no_stack(void);
int shcpep_slot_is_frame_access(const shcpep_psd *rec);
int shcpep_autoinc(void);

#if defined(SHC_SATURN)
int shcpep_keep_memory_post_inc(void);
#define SHCPEP_KEEP_MEMORY_POST_INC() shcpep_keep_memory_post_inc()
#else
#define SHCPEP_KEEP_MEMORY_POST_INC() 0
#endif

#if defined(SHC_SF3)
int shcpep_case_word(void);
int shcpep_ret_mac(void);
void shcpep_swend_clear(void);
int shcpep_swend_kept(short labno);
void shcpep_swend_record(int op, short labno);
void shcpep_swend_label(shcpep_node *prev_block, short labno);
void shcpep_swend_walk(shcpep_symbol *sym, short labno);
int shcpep_xjump_sf3_reject(unsigned char kind, int mode, int count, int jt_a,
                            int jt_b, int prev_a, int prev_b, int has_call,
                            int all_mov, int has_reg_mov);
int shcpep_terminal_literal_exit(shcpep_node *block, shcpep_psd *rec);
#define SHCPEP_SWEND_CLEAR() shcpep_swend_clear()
#define SHCPEP_SWEND_KEPT(lab) shcpep_swend_kept(lab)
#define SHCPEP_SWEND_RECORD(op, lab) shcpep_swend_record(op, lab)
#define SHCPEP_SWEND_LABEL(prev, lab) shcpep_swend_label(prev, lab)
#define SHCPEP_SWEND_WALK(sym, lab) shcpep_swend_walk(sym, lab)
#else
#define SHCPEP_SWEND_CLEAR() ((void)0)
#define SHCPEP_SWEND_KEPT(lab) 0
#define SHCPEP_SWEND_RECORD(op, lab) ((void)0)
#define SHCPEP_SWEND_LABEL(prev, lab) ((void)0)
#define SHCPEP_SWEND_WALK(sym, lab) ((void)0)
#endif

#endif // defined(SHC_SATURN) || defined(SHC_SF3)

#endif // SHCPEP_V4_RULES_H
