// SHCPEP's run and the passes it makes over one function at a time.
#ifndef SHCPEP_DRIVER_H
#define SHCPEP_DRIVER_H

#include "shcpep_types.h"

// With SHCPEP_FIXED_INPUT_NAMES set, "sym.f" and "psd.f" take the
// place of the request's .asa and .sua paths.
extern char g_str_sym_f[];
extern char g_str_psd_f[];

// Each section's sizes[0] keeps the next code offset across flushes.
// This separate total stays zero. SHCPEP copies it into the request
// on normal exit.
extern int g_total_code_bytes;

// Cleared at the start of each function. No code reads it.
extern short g_node_state_9c08;

#define SHCPEP_LINE_VOLATILE 5
// A LINE whose state is SHCPEP_LINE_VOLATILE sets this flag. Any other
// LINE clears it. It survives the end of a block and the return from
// the pass.
extern unsigned char g_in_volatile_region;

// Optimize the program named by the request at argv[1]. Before R01,
// print the progress banner first. Read symbols from .asa and code
// from .sua. Reset each section's program byte count, write .sub, .ofb,
// .asb and .lit, then save the request with the final label count and
// g_total_code_bytes. Success exits with code 1. An open or close
// failure on these streams reports 3300 or 3301 and ends the run.
void SHC_CDECL shcpep_main(int argc, char **argv);

// Start with the current .sua record in a program section. Load blocks
// through the function's end or EOF. Normally each block gets a pass as
// it loads and another after the branch and label rewrites. Joining
// fallthrough blocks can expose a new pair of instructions.
//
// SHCPEP_SKIP_BLOCK_PASSES skips both passes and the intervening
// rewrites. SHCPEP_SKIP_FLOW_GRAPH skips flow graph optimization.
// Fill delay slots and emit the remaining blocks even with both bits
// set. Emission frees the nodes and leaves g_current_node_list stale
// until the next call clears it.
void SHC_CDECL optimize_current_node_list(void);

// Apply the local instruction rewrites to the block starting at node.
// A test in one node can pair with an instruction in an earlier node
// of the block. A volatile region suppresses only the AND fold in the
// final scan. CPUs other than SH1 can also replace a decrement and a
// zero test before a conditional branch with DT.
void SHC_CDECL run_node_optimization_passes(shcpep_node *node);

// Walk g_current_node_list. At a function end, clear a block's label
// number if its first record defines an unreferenced label. Ordinary
// and named labels qualify. Case and default labels also need
// SHCPEP_SYM_REF_COUNTED. Each labeled block needs a nonempty hash
// bucket.
//
// Join an unlabeled block to its predecessor if the predecessor falls
// through. The predecessor takes the combined counts and flags and the
// successor's target. The old head stays in the node chain. The sum of
// psd_count need not cover both blocks. The loader counts only the node
// ending in a transfer and leaves zero when a label ends the block.
void SHC_CDECL merge_fallthrough_blocks_and_drop_unused_labels(void);

// Free head and its next chain, leaving next_block alone. Release each
// node's operands through its first terminating instruction. A null
// head frees nothing.
void SHC_CDECL free_node_list(shcpep_node *head);

#endif // SHCPEP_DRIVER_H
