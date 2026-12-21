// Between writes, a register can supply another load of its value.
#include "shcpep_branches.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"

#define IS_CONSTANT(op) ((op) == SHC_OP_MOVI || (op) == SHC_OP_FMOV_IMM)
#define REPEATS_FLOAT_OP(op)                                                   \
    ((op) == SHC_OP_FLDI0 || (op) == SHC_OP_FLDI1 || (op) == SHC_OP_FABS)

#if SHC_RELEASE >= 5104
// VC6 in R04 to R13 tests the opcode first. Using SHCPEP_GOPTIMIZE_BARRIER puts
// the request load ahead of it.
#define GOPTIMIZE_CALL(rec)                                                    \
    (SHCPEP_MOVE_CALL((rec)->op) && g_driver_info->iop_enabled != 0)
#endif

void SHC_CDECL reuse_loaded_constants_and_copies(shcpep_node *node)
{
    shcpep_node *part;
    shcpep_psd *first;
    shcpep_psd *next;
    int i;
    signed char dest;

    for (part = node; part != 0; part = part->next) {
        first = part->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; first++, i++) {
            if (IS_CONSTANT(first->op) &&
                SHC_EA_MODE(first->u2.ea2) == SHC_EA_REG &&
                first->u2.ea2->base != SHC_REG_SP) {
                dest = first->u2.ea2->base;
                next = find_next_psd_record(part, first);
                while (next != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(next)) {
                        break;
                    }
#endif
                    // VC6 in R04 to R13 compares opcodes with XOR. Equality
                    // gives CMP instead.
                    if (IS_CONSTANT(next->op) && (first->op ^ next->op) == 0 &&
                        !is_movi_feeding_stack_add(part, next) &&
                        (next->op != SHC_OP_MOVI || next->u1.ea1->labels != 0 ||
                         find_next_psd_record(part, next) != 0) &&
                        !is_record_volatile(next) &&
                        SHC_EA_MODE(next->u2.ea2) == SHC_EA_REG &&
                        operands_equal(first->u1.ea1, next->u1.ea1)) {
                        if (dest == next->u2.ea2->base) {
                            // Only the replacement by a register copy
                            // below releases the label counts.
                            delete_psd_record(next);
                        } else {
#if SHC_VC6
                            // VC6 in R04 to R13 masks DL with 0x70. Writing the
                            // unsigned opcode directly masks all of EDX.
                            signed char *opcode = (signed char *)&next->op;
                            if (*opcode == SHC_OP_FMOV_IMM) {
                                *opcode = (signed char)SHC_OP_FMOV;
                            } else {
                                *opcode = SHC_OP_MOV;
                            }
#else
                            if (next->op == SHC_OP_FMOV_IMM) {
                                next->op = SHC_OP_FMOV;
                            } else {
                                next->op = SHC_OP_MOV;
                            }
#endif
                            next->flg = SHC_SIZE_LONG;
                            release_label_refs_of_record(next,
                                                         SHCPEP_RELEASE_ANY);
                            free_ea(next->u1.ea1);
                            next->u1.ea1 = copy_ea(first->u2.ea2);
                            if (record_changes_register(next, dest)) {
                                break;
                            }
                        }
                    } else {
                        if (record_changes_register(next, dest)) {
                            break;
                        }
                        if (SHCPEP_MOVE_CALL(next->op) &&
                            call_register_effect(next, dest, 0)) {
                            break;
                        }
#if SHC_RELEASE >= 5104
                        if (GOPTIMIZE_CALL(next)) {
                            break;
                        }
#endif
                    }
                    next = find_next_psd_record(part, next);
                }
            } else if (SHCPEP_IS_MOVE(first->op) &&
                       SHC_EA_MODE(first->u1.ea1) == SHC_EA_REG &&
                       SHC_EA_MODE(first->u2.ea2) == SHC_EA_REG &&
                       (dest = first->u2.ea2->base) != SHC_REG_SP) {
                // A later store can read the copy too. A write to either
                // register ends the interval in which both agree.
                signed char source = first->u1.ea1->base;
                next = find_next_psd_record(part, first);
                while (next != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(next)) {
                        break;
                    }
#endif
                    if (SHCPEP_IS_MOVE(next->op) && !is_record_volatile(next) &&
                        SHC_EA_MODE(next->u1.ea1) == SHC_EA_REG &&
                        source == next->u1.ea1->base) {
                        if (dest == next->u2.ea2->base &&
                            SHC_EA_MODE(next->u2.ea2) == SHC_EA_REG) {
                            delete_psd_record(next);
                        } else {
                            if (source != SHC_REG_R0 ||
                                !SHCPEP_MOV_FIXES_R0(next)) {
                                next->u1.ea1->base = dest;
                            }
                            if (record_changes_register(next, dest)) {
                                break;
                            }
                            if (record_changes_register(next, source)) {
                                break;
                            }
                        }
                    } else {
#if SHC_VC4 && SHC_RELEASE == 5010
                        // R10 keeps the promoted source in EBX and
                        // the destination in EDI across the queries.
                        // Passing source directly can swap them.
                        int src;

                        if (record_changes_register(next, dest) ||
                            record_changes_register(next, src = source)) {
#else
                        if (record_changes_register(next, dest) ||
                            record_changes_register(next, source)) {
#endif
                            break;
                        }
                        if (SHCPEP_MOVE_CALL(next->op) &&
                            (call_register_effect(next, dest, 0) ||
#if SHC_VC4 && SHC_RELEASE == 5010
                             call_register_effect(next, src, 0))) {
#else
                             call_register_effect(next, source, 0))) {
#endif
                            break;
                        }
#if SHC_RELEASE >= 5104
                        if (GOPTIMIZE_CALL(next)) {
                            break;
                        }
#endif
                    }
                    next = find_next_psd_record(part, next);
                }
            } else if (REPEATS_FLOAT_OP(first->op)) {
                // FABS, like FLDI0 and FLDI1, leaves the same value
                // when applied a second time to the same register.
#if SHC_VC4 && SHC_RELEASE == 5026
                // R26 keeps this cursor in ESI. Sharing next with
                // the first two searches puts it in EDI. Each
                // search sets the cursor before reading it.
                shcpep_psd *next;
#endif
                signed char reg = first->u1.ea1->base;
                next = find_next_psd_record(part, first);
                while (next != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(next)) {
                        break;
                    }
#endif
                    // VC6 in R04 to R13 compares opcodes with XOR. Equality
                    // gives CMP instead.
                    if (REPEATS_FLOAT_OP(next->op) &&
                        (first->op ^ next->op) == 0 &&
                        !is_record_volatile(next) &&
                        reg == next->u1.ea1->base) {
                        delete_psd_record(next);
                    } else {
                        if (record_changes_register(next, reg)) {
                            break;
                        }
                        if (SHCPEP_MOVE_CALL(next->op) &&
                            call_register_effect(next, reg, 0)) {
                            break;
                        }
#if SHC_RELEASE >= 5104
                        if (GOPTIMIZE_CALL(next)) {
                            break;
                        }
#endif
                    }
                    next = find_next_psd_record(part, next);
                }
            }
        }
    }
}
