// Templates have a fixed header and a sequence of operations. A selector
// chooses by type and CPU before the operands' classes index a matrix.
#ifndef SHCGEN_TEMPLATES_H
#define SHCGEN_TEMPLATES_H

#include "shcgen_codegen.h"
typedef struct shcgen_tmpl_choice shcgen_tmpl_choice;
typedef struct shcgen_pair_select shcgen_pair_select;
typedef struct shcgen_tmpl_matrix shcgen_tmpl_matrix;

// A choice's target_kind: index names a template, a matrix or a CPU
// condition list. index is UNAVAILABLE for types no template takes.
#define SHCGEN_CHOICE_DIRECT 1
#define SHCGEN_CHOICE_MATRIX 2
#define SHCGEN_CHOICE_CONDITION 3
#define SHCGEN_CHOICE_UNAVAILABLE 0xff

struct shcgen_tmpl_choice {
    unsigned char index;
    unsigned char target_kind;
};

// A pair selector, SHCGEN_SELECT_PAIR: choice by the left operand's type
// class, then the right's. A cast pairs its operand's class with its own.
struct shcgen_pair_select {
    void *const *targets;
    shcgen_tmpl_choice choice[SHCGEN_CLASS_COUNT * SHCGEN_CLASS_COUNT];
};

// A matrix row or column for one SHCGEN_OPND_ class of operand. It is a fixed
// index, or -1 with the rule pair where scan_matrix_rules starts its scan.
struct shcgen_tmpl_axis {
    signed char index;      // The row or column, or -1 to scan.
    signed char first_rule; // The scan's first (test, index) pair.
};

struct shcgen_tmpl_matrix {
    shcgen_tmpl_header **cells; // Row by row.
    int row_bytes;              // Row stride in Win32 bytes, four per cell.
    unsigned char *rules;       // (test, index) byte pairs, for both axes.
    // By an operand's SHCGEN_OPND_ class, left gives the row and right the
    // column. A missing operand takes OTHER, whose index must be fixed.
    struct shcgen_tmpl_axis left[SHCGEN_OPND_CLASS_COUNT];
    struct shcgen_tmpl_axis right[SHCGEN_OPND_CLASS_COUNT];
};

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_tmpl_choice, 0x02);
SHC_STATIC_ASSERT_SIZEOF(shcgen_pair_select, 0x38);
#endif
// A type selector, SHCGEN_SELECT_TYPE: choice by the node's type class.
// NOT and the comparisons go by their first child's class instead. Their
// int result hides the type they test.
typedef struct shcgen_type_select {
    void *const *targets;
    shcgen_tmpl_choice choice[SHCGEN_CLASS_COUNT];
    unsigned char pad_0e[2];
} shcgen_type_select;
// A row's flags: the tests the request must pass for the row's table. A bit not
// named here fails its row. A row whose flags are 0 passes every request and
// ends the table. From R03 on, the second rows of g_variant_div and
// g_variant_div_assign have flags 0. Their third rows are then never chosen.
#define SHCGEN_VARIANT_NOT_SH1 0x01 // Any CPU but the SH-1.
#define SHCGEN_VARIANT_SPEED 0x02   // Optimizing for speed.
#define SHCGEN_VARIANT_SH1 0x04     // The SH-1, cpu 0.
#define SHCGEN_VARIANT_SH3_UP 0x08  // The SH-3 or later, cpu 2 up.

// A row of a CPU variant table, such as g_variant_div. target is the template
// table for the requests that pass flags.
typedef struct shcgen_cpu_variant_row {
    signed char flags;
    signed char layout; // SHCGEN_SELECT_TYPE or SHCGEN_SELECT_PAIR.
    unsigned char pad[2];
    void
        *target; // A shcgen_type_select, or a shcgen_pair_select for a pair.
} shcgen_cpu_variant_row;
// The predicates of a CPU condition list. MUL16 holds for a MUL that
// mul_fits_16bit_multiply accepts. FPU holds for a CPU with an FPU, and SH4
// for the SH-4. The first row whose predicate holds is chosen, so a list ends
// with a DEFAULT row. R10 has no SH4 predicate.
#define SHCGEN_WHEN_MUL16 1
#define SHCGEN_WHEN_FPU 2
#define SHCGEN_WHEN_SH4 3
#define SHCGEN_WHEN_DEFAULT (-1)

typedef struct shcgen_tmpl_cond {
    signed char predicate;
    signed char target_kind; // DIRECT: a template, else a matrix.
    unsigned char pad[2];
    void *target;
} shcgen_tmpl_cond;
#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_pair_select, targets) == 0x00,
                  select_targets);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_pair_select, choice) == 0x04,
                  select_choice);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_choice, index) == 0x00,
                  choice_index);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_choice, target_kind) == 0x01,
                  choice_target_kind);

SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_matrix, cells) == 0x00,
                  matrix_cells);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_matrix, row_bytes) == 0x04,
                  matrix_row_bytes);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_matrix, rules) == 0x08,
                  matrix_rules);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_matrix, left) == 0x0c, matrix_left);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_matrix, right) == 0x14,
                  matrix_right);
SHC_STATIC_ASSERT(SHC_OFFSETOF(struct shcgen_tmpl_axis, index) == 0x00,
                  axis_index);
SHC_STATIC_ASSERT(SHC_OFFSETOF(struct shcgen_tmpl_axis, first_rule) == 0x01,
                  axis_first_rule);

SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_entry, op) == 0x00, entry_op);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_entry, flags) == 0x02, entry_flags);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_tmpl_entry, opnd) == 0x04, entry_opnd);
#endif

#endif // SHCGEN_TEMPLATES_H
