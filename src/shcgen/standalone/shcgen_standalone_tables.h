// SHCGEN's template declarations and Win32 layout checks.
#ifndef SHCGEN_STANDALONE_TABLES_H
#define SHCGEN_STANDALONE_TABLES_H
#include "shcgen_instructions.h"
#include "shcgen_state.h"
#include "shcgen/templates.h"

// In R26 and later a template operand indexes g_operand_desc_table.
// The register operands have consecutive codes.
//
//   4e..52   R0 through R3, SP
//   53..5a   FR0 through FR7
//   5b..5d   FV0, FV4, XMTRX
//   5e..62   template register slots
//   63..66   move register slots
//   67..6a   condition register slots 0 through 3
//
// See shcgen_node.h for the bits of a descriptor.

// For a table that holds a function's address as a void *, which -pedantic
// rejects. Clang rejects it too, where shc_abi.h's SHC_EXTENSION is empty.
#if defined(__GNUC__)
#define SHCGEN_PEDANTIC_EXT __extension__
#else
#define SHCGEN_PEDANTIC_EXT
#endif

// The Windows name table pairs headers with strings. No function reads
// it. R10 omits amv025. R31 and R32 omit ald047, ald048, ast031 and ast032.
typedef struct shcgen_tmpl_name_entry {
    shcgen_tmpl_header *tmpl;
    const char *name;
} shcgen_tmpl_name_entry;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_type_select, 0x10);
SHC_STATIC_ASSERT_SIZEOF(struct shcgen_tmpl_axis, 0x02);
SHC_STATIC_ASSERT_SIZEOF(shcgen_tmpl_matrix, 0x1c);
SHC_STATIC_ASSERT_SIZEOF(shcgen_cpu_variant_row, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_tmpl_cond, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_builtin_entry, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_tmpl_name_entry, 0x08);
#endif

// shcgen_matrices.c's selectors, and its CPU variant tables, whose rows
// pick a selector by the request's CPU and speed. No function reads the two
// _legacy selectors.
extern shcgen_type_select g_select_post_inc;
extern shcgen_type_select g_select_post_dec;
extern shcgen_type_select g_select_minus_cmpl;
extern shcgen_type_select g_select_pre_inc;
extern shcgen_type_select g_select_pre_dec;
extern shcgen_cpu_variant_row g_variant_mul[3];
extern shcgen_type_select g_select_mod;
extern shcgen_cpu_variant_row g_variant_div[3];
extern shcgen_type_select g_select_add;
extern shcgen_type_select g_select_sub;
extern shcgen_type_select g_select_shl_legacy;
extern shcgen_cpu_variant_row g_variant_shl[3];
extern shcgen_cpu_variant_row g_variant_shr[3];
extern shcgen_type_select g_select_bitop;
extern shcgen_pair_select g_select_add_assign;
extern shcgen_pair_select g_select_sub_assign;
extern shcgen_cpu_variant_row g_variant_mul_assign[3];
extern shcgen_pair_select g_select_mod_assign;
extern shcgen_cpu_variant_row g_variant_div_assign[3];
extern shcgen_type_select g_select_shl_assign_legacy;
extern shcgen_cpu_variant_row g_variant_shl_assign[3];
extern shcgen_cpu_variant_row g_variant_shr_assign[3];
extern shcgen_type_select g_select_bitop_assign;

#endif // SHCGEN_STANDALONE_TABLES_H
