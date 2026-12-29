// Pre-5.0 SHCMDL rules shared by or specific to Saturn and CPS3 builds.
#ifndef SHCMDL_V4_RULES_H
#define SHCMDL_V4_RULES_H

#if defined(SHC_SATURN) || defined(SHC_SF3)

#include "shcmdl_driver.h"

extern int g_shcmdl_iv_literal_kept;

int shcmdl_mul_clause(il_node *op, int pos, unsigned int value, int skip_a);
int shcmdl_argconst_fit(int group, il_node *parent, int pos, int value,
                        const_use *occ);
int shcmdl_gcse_bits(void);
void shcmdl_gcse_reinsert(il_node *rest);
void shcmdl_gcse_split(il_node *head);
int shcmdl_iv_rules(void);
void shcmdl_iv_literal_kept_set(il_node *expr);
int shcmdl_iv_licm_pass(int pass, int bit);
int shcmdl_iv_reuse_temp(il_node *assign);
int shcmdl_iv_skip_use(il_node *expr);
int shcmdl_iv_test_replace(void);
int shcmdl_iv_test_use(int use_class, int counter_class);
int shcmdl_loop_speed(int speed, int bit);
int shcmdl_mask_and_bits(void);
int shcmdl_mask_to_cast(il_node *node, il_node *mask, int bit);
int shcmdl_temp_expr_skip(il_node *node);

#if defined(SHC_SATURN)
int shcmdl_no_imm(void);
int shcmdl_register_weight(void);
int shcmdl_mask_word(void);
int shcmdl_or_tests(void);
int shcmdl_test_multiple(void);
#else
#define shcmdl_no_imm() 0
#define shcmdl_register_weight() 1
#define shcmdl_mask_word() 0
#define shcmdl_or_tests() 0
#define shcmdl_test_multiple() 0
#endif

#if defined(SHC_SF3)
extern int g_shcmdl_gcse_unrolled;

int shcmdl_sf3_argconst_fit(int group, il_node *parent, int pos, int value,
                            const_use *occ);
int shcmdl_cast_operand_rank(il_node *operand);
int shcmdl_cast_address_leaf(il_node *node);
void shcmdl_castmul_begin(void);
void shcmdl_castmul_visit(il_node *node);
int shcmdl_castmul_ok(il_node *node);
int shcmdl_gcse_block_ok(il_node *node, bblock *block);
il_node *shcmdl_mask_drop_cast(il_node *node);
il_node *shcmdl_mul_one_fold(il_node *node);
il_node *shcmdl_arg_as_variable(il_node *arg);
int shcmdl_iv_autoinc_rules(void);
void shcmdl_iv_start0(void);
int shcmdl_iv_addr_stop(il_node *node, il_node *inv);
void shcmdl_iv_addr_order(il_node *temp);
void shcmdl_iv_web_note(void *entry, short symx, int tempcls);
void shcmdl_iv_web_reorder(void);
int shcmdl_saved_prio(void);
int shcmdl_const_entry(void);
int shcmdl_param_home(void);
#endif

#endif // defined(SHC_SATURN) || defined(SHC_SF3)

#endif // SHCMDL_V4_RULES_H
