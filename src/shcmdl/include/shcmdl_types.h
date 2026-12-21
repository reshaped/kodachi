// SHCMDL's limits, option and debug bits, exit statuses and message numbers,
// and the request it reads. SHCMDL optimizes a translation unit's IL from its
// .ila file into its .ilb file, with the .sym and .swi files beside them, and
// writes the register allocation to the .reg file. It then writes the request
// back to its .cmn file.
#ifndef SHCMDL_TYPES_H
#define SHCMDL_TYPES_H

#include "shc_cmn_wire.h"

// The CPUs of the request's cpu. An SH2E or SH3E has its base CPU's number,
// and fpu_flags tells it apart.
#define SHCMDL_CPU_SH1 0
#define SHCMDL_CPU_SH2 1
#define SHCMDL_CPU_SH3 2
#define SHCMDL_CPU_SH4 4

// The fpu_flags of an SH3E before R31: both low bits. From R31 on
// SHC_FPU_PRESENT marks every target with an FPU: the SH2E, the SH3E and the
// SH4. Folding a float constant obeys both rounding bits in every release.
// Folding a double obeys them only for the SH4, from R26 on.
#define SHCMDL_FPU_SH3E (SHC_FPU_FLUSH_DENORMALS | SHC_FPU_ROUND_TO_ZERO)

// True when the target passes a float in FR4 to FR11 and a double on the
// stack: the SH3E in every release, the SH2E from R31 on and the SH4 in R10.
// From R26 on the SH4 passes a double in an even pair of those registers.
#if SHC_RELEASE == 5010
#define SHCMDL_SINGLE_FLOAT_BANK(info)                                         \
    ((((info)->cpu == SHCMDL_CPU_SH3 && (info)->fpu_flags == SHCMDL_FPU_SH3E)  \
          ? 1                                                                  \
          : ((info)->cpu == SHCMDL_CPU_SH4 ? 2 : 0)) != 0)
#elif SHC_RELEASE >= 5031
#define SHCMDL_SINGLE_FLOAT_BANK(info)                                         \
    (((info)->cpu == SHCMDL_CPU_SH3 &&                                         \
      ((info)->fpu_flags & SHC_FPU_PRESENT) != 0) ||                           \
     ((info)->cpu == SHCMDL_CPU_SH2 &&                                         \
      ((info)->fpu_flags & SHC_FPU_PRESENT) != 0))
#else
#define SHCMDL_SINGLE_FLOAT_BANK(info)                                         \
    ((info)->cpu == SHCMDL_CPU_SH3 && (info)->fpu_flags == SHCMDL_FPU_SH3E)
#endif

// The bits of the request's aggressive. R10 tests the field for 1. From R26
// on SHCMDL_AGGRESSIVE_SPECIAL_CHANGE turns special_change on, and
// SHCMDL_AGGRESSIVE_RECIPROCAL_DIV lets float_div_by_const_to_mul turn a float
// division into a multiplication.
#define SHCMDL_AGGRESSIVE_SPECIAL_CHANGE 0x01
#define SHCMDL_AGGRESSIVE_RECIPROCAL_DIV 0x02

#if SHC_RELEASE == 5010
#define SHCMDL_SPECIAL_CHANGE_ENABLED(info) ((info)->aggressive == 1)
#else
#define SHCMDL_SPECIAL_CHANGE_ENABLED(info)                                    \
    (((info)->aggressive & SHCMDL_AGGRESSIVE_SPECIAL_CHANGE) != 0)
#endif

// The stage's exit statuses. terminate_optimizer exits with
// SHC_STAGE_EXIT_CODE(g_max_error_level). A function whose optimization is
// abandoned raises that level to 1 at least, through
// SHCMDL_MSG_OPTIMIZATION_ABORTED, even where the message isn't recorded.
#define SHCMDL_EXIT_ERROR SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_ERROR)
#define SHCMDL_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCMDL_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)
#define SHCMDL_EXIT_INTERRUPT SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT)
#define SHCMDL_EXIT_FATAL_SIGNAL                                               \
    SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL_SIGNAL)

// The nodes of the IL node pool, which a function's tree must fit in.
// Running out abandons the function's optimization.
#if SHC_RELEASE == 5010
#define SHCMDL_INITIAL_NODES 0x1000
#else
#define SHCMDL_INITIAL_NODES 0x2000
#endif
// The leaves a function may have. One more abandons its optimization.
#if SHC_RELEASE == 5010
#define SHCMDL_LEAF_LIMIT 0x400
#else
#define SHCMDL_LEAF_LIMIT 0x800
#endif
// The logical registers g_lreg_table holds, from slot 1. Nothing checks a
// function's count against it.
#if SHC_RELEASE == 5010
#define SHCMDL_LREG_LIMIT 0x1000
#else
#define SHCMDL_LREG_LIMIT 0x2000
#endif
// The two tables are indexed from 1.
#define SHCMDL_LEAF_TABLE_SIZE (SHCMDL_LEAF_LIMIT + 1)
#define SHCMDL_LREG_TABLE_SIZE (SHCMDL_LREG_LIMIT + 1)
// The entries of g_node_pool_ptrs. Nothing checks alloc_pool_nodes' count
// against it.
#define SHCMDL_NODE_POOL_MAX_BLOCKS 8192
// The symbols the passes may add to a request that lists inline bodies or
// sets -size or -speed. read_symbol_table sets g_symbol_limit by it, within
// the request's max_symbols.
#define SHCMDL_ADDED_SYMBOL_LIMIT 1000
// The label count at which prepare_function_for_optimization stops
// expanding calls.
#define SHCMDL_LABEL_LIMIT 0x7fff

// The longest value get_env_dir takes, counting a backslash it adds.
// g_env_dir_buf holds that many bytes and a NUL.
#if SHC_RELEASE >= 5101
#define SHCMDL_DIR_LIMIT 0xe3
#elif SHC_RELEASE >= 5031
#define SHCMDL_DIR_LIMIT 0x6f
#else
#define SHCMDL_DIR_LIMIT 0x74
#endif

// The bits of g_debug_flags, the request's extra_mdl. Most print a pass's
// trace on stdout, and a few change what the passes do.
// The driver dumps each function's tree on reading and writing it. Global
// CSE, tail merging and special_change dump theirs only when this is the one
// bit set.
#define SHCMDL_DEBUG_DUMP_TREES 0x00000002U
// optimize_function dumps the leaf table once the function is done.
#define SHCMDL_DEBUG_DUMP_LEAF_TABLE 0x00000004U
// SHCMDL_DEBUG_PRODUCTS skips simplify_mul and simplify_mul_assign, and has
// optimize_array_index dump the address it has tried to narrow.
#define SHCMDL_DEBUG_PRODUCTS 0x00000008U

#define SHCMDL_DEBUG_NARROW 0x00000010U
#define SHCMDL_DEBUG_VALUE_USED 0x00000020U
#define SHCMDL_DEBUG_FOLDING 0x00000040U
#define SHCMDL_DEBUG_REASSOCIATION 0x00000080U
#define SHCMDL_DEBUG_SHIFT_CHAIN 0x00000100U
#define SHCMDL_DEBUG_PATTERN_MATCH 0x00000400U
#define SHCMDL_DEBUG_EXPRESSION_TRACES 0x000007f8U
#define SHCMDL_DEBUG_CFG 0x00000800U
#define SHCMDL_DEBUG_CFG_TRACE 0x00001000U
#define SHCMDL_DEBUG_DAG_TRACE 0x00002000U
#define SHCMDL_DEBUG_DU_TABLES 0x00004000U
#define SHCMDL_DEBUG_CONST_PROP 0x00018000U
#define SHCMDL_DEBUG_DEAD_STORES 0x00020000U
#define SHCMDL_DEBUG_TAIL_CALLS 0x00040000U
#define SHCMDL_DEBUG_SKIP_OPT_EXP 0x00080000U
#define SHCMDL_DEBUG_DATAFLOW 0x00100000U
#define SHCMDL_DEBUG_DUMP_INDUCTION 0x00800000U
#define SHCMDL_DEBUG_REGALLOC 0x02000000U
// Two bits. Either one dumps a block's statics, and both its dataflow sets.
#define SHCMDL_DEBUG_REG_DUMP 0x03000000U
// Give each local a register or a stack slot in turn, without allocating.
#define SHCMDL_DEBUG_SKIP_REGALLOC 0x04000000U
// A tree dump adds each node's links, and the leaf table each leaf's flags,
// lastnd and sets.
#define SHCMDL_DEBUG_DUMP_DETAIL 0x08000000U
// The driver doesn't check g_pool_bytes_in_use after a function.
#define SHCMDL_DEBUG_SKIP_POOL_CHECK 0x10000000U
#define SHCMDL_DEBUG_LOOP_TRANSFORMS 0x20000000U
// Dump the tree and the blocks before flatten_single_trip_loops, and the tree
// after it if a loop went.
#define SHCMDL_DEBUG_LOOP_FLATTENING 0x40000000U

// The messages SHCMDL reports. The ones every stage shares, the 3xxx and 48xx
// codes, are in shc_cmn_wire.h.
#define SHCMDL_MSG_NO_EFFECT 10
#define SHCMDL_MSG_UNINITIALIZED 11
#define SHCMDL_MSG_OPTIMIZATION_ABORTED 100
#define SHCMDL_MSG_FLOAT_DIV_ZERO 1200
#define SHCMDL_MSG_FLOAT_INVALID 1201
#define SHCMDL_MSG_NOT_INLINED 1400
#define SHCMDL_MSG_DIV_ZERO 2501
#define SHCMDL_MSG_BAD_OPERAND_PARENT 4201
#define SHCMDL_MSG_BAD_INSERT_ARGS 4202
#define SHCMDL_MSG_INSERT_POS_RANGE 4203
#define SHCMDL_MSG_BAD_REPLACE_OPERAND 4204
#define SHCMDL_MSG_REPLACE_POS_RANGE 4205
#define SHCMDL_MSG_BAD_REPLACE_FREE 4206
#define SHCMDL_MSG_BAD_REPLACE_NODE 4207
#define SHCMDL_MSG_BAD_INSERT_BEFORE 4208
#define SHCMDL_MSG_BAD_INSERT_PARENT 4209
#define SHCMDL_MSG_BAD_INSERT_AFTER 4210
#define SHCMDL_MSG_BAD_LAST_OPERAND 4211
#define SHCMDL_MSG_BAD_DELETE_OPERAND 4212
#define SHCMDL_MSG_DELETE_POS_RANGE 4213
#define SHCMDL_MSG_UNDEFINED_TEMP 4221
#define SHCMDL_MSG_POOL_LEAK 4241
#define SHCMDL_MSG_POOL_OVERFREED 4242
#define SHCMDL_MSG_UNKNOWN_KIND 4251

// The request, which initialize_optimizer sets from read_cmn_file, and its
// extra_mdl, the debug bits.
extern shc_cmn_info *g_cmn_info;
extern unsigned int g_debug_flags;

// An initializer for the native build alone. It sets a local that a host
// compiler can't see set, or words that the original reads unset. The
// originals have none.
#if SHC_VC4 || SHC_VC6
#define SHCMDL_NATIVE_INIT(value)
#else
#define SHCMDL_NATIVE_INIT(value) = value
#endif

#endif // SHCMDL_TYPES_H
