// DB2, the debug locations SHCGEN writes and SHCASM reads: where each of a
// function's parameters, locals and logical registers is (db2_writer.c).
#ifndef SHCGEN_DB2_H
#define SHCGEN_DB2_H

#include "shcgen_state.h"

// A record's bytes, the first of which counts the rest, so that each form's
// count is the place of its last byte. A location is its kind,
// SHCGEN_DB2_REGISTER or SHCGEN_DB2_FRAME, then the register in one byte or
// the frame offset in four. A local's record ends there. A parameter's goes on
// with its marker and its flags. With SHCGEN_DB2_INCOMING in the flags, a
// register or a frame offset follows, where the parameter arrives. A logical
// register's record has its number in two bytes, then its location.
#define SHCGEN_DB2_LENGTH 0
#define SHCGEN_DB2_KIND 1   // SHCGEN_DB2_LOCAL or SHCGEN_DB2_PARAMETER.
#define SHCGEN_DB2_SYMBOL 2 // The symbol as SYM numbers it, in two bytes.
#define SHCGEN_DB2_LOCATION 4
#define SHCGEN_DB2_PLACE 5
#define SHCGEN_DB2_AFTER_REGISTER 6
#define SHCGEN_DB2_AFTER_FRAME 9
#define SHCGEN_DB2_LREG 1
#define SHCGEN_DB2_LREG_LOCATION 3
#define SHCGEN_DB2_LREG_PLACE 4

#define SHCGEN_DB2_LOCAL 0x00
#define SHCGEN_DB2_PARAMETER 0x0e

#define SHCGEN_DB2_REGISTER 1
#define SHCGEN_DB2_FRAME 6
#define SHCGEN_DB2_OFFSET_BYTES 4

// A parameter's flags: whether its record says where it arrives, and whether
// that is a register.
#define SHCGEN_DB2_INCOMING 0x80
#define SHCGEN_DB2_INCOMING_REG 0x40

// The longest record of each kind, its length byte included.
#define SHCGEN_DB2_LOCAL_BYTES (SHCGEN_DB2_PLACE + SHCGEN_DB2_OFFSET_BYTES)
#define SHCGEN_DB2_PARAM_BYTES                                                 \
    (SHCGEN_DB2_AFTER_REGISTER + 2 + SHCGEN_DB2_OFFSET_BYTES)
#define SHCGEN_DB2_LREG_BYTES (SHCGEN_DB2_LREG_PLACE + SHCGEN_DB2_OFFSET_BYTES)

// The record each writer is building.
extern unsigned char g_db2_local_record[];
extern unsigned char g_db2_lreg_record[];
extern unsigned char g_db2_param_record[];

// Write func's DB2 records: g_assigned_symbol_count, the parameters and
// locals given a home, in two bytes, then a record for each parameter and
// write_db2_scope_locals's for the locals.
//
// A parameter's location is its home, and its record says where it arrives only
// where the prologue moves it. Its marker is 1 where func's sym_flags have
// SHCGEN_SYMFLAG_NONFIXED, prototype_count isn't 0, and the parameter's place
// in the list, from 1, is prototype_count or more, read as a signed byte. Any
// other marker is 0.
//
// A failed write reports SHCGEN_MSG_WRITE_FAILED, which ends the run.
void SHC_CDECL write_db2_function_locations(shcgen_node *func);

// Write a DB2 record for the register or the frame offset of each register or
// auto local of scope sym_index, then do the same, depth first, for each child
// scope. Without optimization, or with g_no_reg_ranges set, every such local
// gets one. Otherwise the logical register table describes the integer, float
// and pointer locals, and from R26 an SH-4's doubles, and those get none. An
// SH-4's long double auto gets none either, though no table describes it and
// g_assigned_symbol_count counts it. A failed write reports
// SHCGEN_MSG_WRITE_FAILED, which ends the run.
void SHC_CDECL write_db2_scope_locals(short sym_index);

// Write the function's logical register table: g_lreg_entry_count in two bytes,
// then a record for each g_lreg_table entry before the one whose lreg is 0.
// Without optimization, or with g_no_reg_ranges set, the table is a count of 0
// alone. SHCASM reads it after the function's parameter and local records, and
// finds each record by its lreg, whatever their order.
//
// A negative reg is a frame slot, whose offset is storage.disp. An lreg
// remapped to R0, reg 0, is written as a frame slot too. Its storage still
// describes the register it had, with disp 0, so DB2 gives it frame offset 0,
// where no slot was allocated.
//
// A failed write reports SHCGEN_MSG_WRITE_FAILED, which ends the run.
void SHC_CDECL write_db2_lreg_table(void);

#endif // SHCGEN_DB2_H
