// Pre-5.0 SHCGEN rules shared by or specific to Saturn and CPS3 builds.
#ifndef SHCGEN_V4_RULES_H
#define SHCGEN_V4_RULES_H

#if defined(SHC_SATURN) || defined(SHC_SF3)

#include "shcgen_node.h"
#include "shcgen_psd.h"
#include "shcgen_state.h"

extern int g_shcgen_r0var_reserved;

int shcgen_tst_r0(void);
int shcgen_mul_l(void);
int shcgen_r0var(void);
int shcgen_r0var_statement(int count, int symx);
short shcgen_r0var_slot_pref(shcgen_node *node, short pref);
int shcgen_reload_last_use(const shcgen_node *node);
int shcgen_evict_order(void);
int shcgen_mem_index_plain(const shcgen_node *left, const shcgen_node *right,
                           int other);
signed char shcgen_chain_scratch_reg(void);
unsigned short shcgen_chain_jump_regs(unsigned short mask);

#define SHCGEN_EVICT_BEFORE_INVALIDATE(bit)                                    \
    ((shcgen_evict_order() & (bit)) != 0)
#define SHCGEN_R0VAR_REPLACES(cur, cand)                                       \
    (shcgen_r0var() == 1 ? (cur) <= (cand) : (cur) < (cand))
#define SHCGEN_R0VAR_HELD(var) ((var) != 0 || g_shcgen_r0var_reserved != 0)
#define SHCGEN_R0VAR_AVOIDS(var) ((var) != 0 || g_shcgen_r0var_reserved == 2)

#if defined(SHC_SATURN)
int shcgen_mem_number(void);
int shcgen_read_r0(const shcgen_node *node);
int shcgen_bit_r0(void);
#else
#define shcgen_mem_number() 0
#define shcgen_read_r0(node) 0
#define shcgen_bit_r0() 0
#endif

#if defined(SHC_SF3)
extern unsigned short g_shcgen_right_first_pending;
extern signed char g_shcgen_right_first_in_operator;
extern int g_shcgen_loop_depth;

int shcgen_right_first_drop(void);
int shcgen_narrow_const(unsigned char type);
void shcgen_chain_switch(int has_default);
int shcgen_chain_keeps_r1(void);
short shcgen_jump_temp_regs(int bit, short mask);
short shcgen_pool_record_size(const shcgen_psd *rec, short size);

#define SHCGEN_RIGHT_FIRST_IN_OPERATOR(on)                                     \
    (g_shcgen_right_first_in_operator = (signed char)(on))
#define SHCGEN_RIGHT_FIRST_DEFER()                                             \
    (g_shcgen_right_first_in_operator != 0 && shcgen_right_first_drop() != 0)
#define SHCGEN_RIGHT_FIRST_PEND(mask)                                          \
    (g_shcgen_right_first_pending |= (unsigned short)(mask))
#define SHCGEN_RIGHT_FIRST_DROP_PENDING()                                      \
    do {                                                                       \
        if (g_shcgen_right_first_pending != 0) {                               \
            invalidate_register_contents(                                      \
                SHCGEN_GPRS_IN_BOTH(g_shcgen_right_first_pending));            \
            g_shcgen_right_first_pending = 0;                                  \
        }                                                                      \
    } while (0)

#define SHCGEN_LOOP_BODY_ENTER() (g_shcgen_loop_depth++)
#define SHCGEN_LOOP_BODY_LEAVE() (g_shcgen_loop_depth--)

#define SHCGEN_EMIT_STATEMENT_JUMP_BIT(label, bit)                             \
    do {                                                                       \
        short jump_reg = choose_general_register(0, 0, 0);                     \
        remove_serial_from_free_ranges(                                        \
            shcgen_jump_temp_regs((bit), (short)SHCGEN_REG_BIT(jump_reg)),     \
            g_stmt_serial);                                                    \
        fill_psd_record(&g_psd_scratch, SHC_OP_JUMP, SHC_SIZE_LONG, 0,         \
                        g_stmt_serial, g_msg_filn, g_msg_line,                 \
                        make_label_operand(label), 0, 0, jump_reg);            \
        emit_psd_record(&g_psd_scratch, 0);                                    \
    } while (0)

int shcgen_cond_pref_mode(void);
int shcgen_assign_no_cond_handover(const shcgen_node *right);
int shcgen_store_index_late(const shcgen_node *assign);
int shcgen_store_rhs_index(const shcgen_node *assign);
void shcgen_narrow_normalize(shcgen_node *node);
int shcgen_or_index_begin(shcgen_node *node);
int shcgen_or_index_hold(const shcgen_psd *record, int pool_size);
void shcgen_or_index_end(int owner);
int shcgen_or_left_keep(const shcgen_node *node);
int shcgen_last_idx_keep(const shcgen_node *node, int chosen,
                         unsigned int excluded);
unsigned short shcgen_store_addr_avoid(const shcgen_node *node);
int shcgen_store_value_first(const shcgen_node *node);
int shcgen_and_test(void);
int shcgen_last_keep(void);
#else
#define shcgen_chain_keeps_r1() 0
#endif

#endif // defined(SHC_SATURN) || defined(SHC_SF3)

#endif // SHCGEN_V4_RULES_H
