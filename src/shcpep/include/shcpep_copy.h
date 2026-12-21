// Construct PSD records and copy them between slots.
#ifndef SHCPEP_COPY_H
#define SHCPEP_COPY_H

#include "shcpep_types.h"

// Return a new operand with misc zero. Attach labels without copying.
// A null list is valid. Allocation can flush leading blocks.
shcpep_ea *SHC_CDECL new_ea_operand(int mode, int base,
                                    int index, int disp,
                                    shcpep_label_ref *labels);

// Narrow each integer to its field and install ea1 and ea2 as given.
// The record takes both operands without freeing the old ones.
// From R03 on, extra_04 keeps its previous value.
void SHC_CDECL fill_psd_record(shcpep_psd *rec, int op, int flg, int misc,
                               int tmp, int sp_travel, int expno, short filno,
                               unsigned short linno, shcpep_ea *ea1,
                               shcpep_ea *ea2);

// Copy src into a distinct record dst. From R03 on, leave extra_04
// in dst unchanged. A DUMMY source clears a live dst with
// clear_psd_record. For inline data, copy four bytes per operand
// slot. Otherwise give dst its own copies of the operands and their
// label lists. Allocation can flush leading blocks.
//
// Replacing an operand leaves the old one allocated. For each
// missing operand of a live instruction, clear that slot in a live
// dst and free any operand there. In a DUMMY destination the slot
// must already be null. Symbol reference counts stay unchanged.
void SHC_CDECL copy_psd_record(shcpep_psd *src, shcpep_psd *dst);

// SHCPEP_TRACE_SCAN dumps the first 24 bytes of a record. On x86 that
// covers both operand slots through R01. From R03 on, u2 falls outside.
#define SHCPEP_PSD_TRACE_BYTES 24
extern char g_fmt_copypsd_start[];
extern char g_fmt_copypsd_src[];
extern char g_fmt_copypsd_dst[];
extern char g_fmt_copypsd_end[];

#endif
