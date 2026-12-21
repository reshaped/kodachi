// An extension whose result goes straight to a byte or word store.
#include "shcpep_branches.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#if SHC_VC4 && SHC_RELEASE == 5010
#define MOV_FIXES_R0(p)                                                        \
    (((p)->flg & SHC_SIZE_MASK) == SHC_SIZE_LONG                               \
         ? SHCPEP_MOV_LONG_R0(SHC_EA_MODE(source = (p)->u1.ea1),               \
                              SHC_EA_MODE((p)->u2.ea2), SHC_EA_MODE(source),   \
                              SHC_EA_MODE((p)->u2.ea2))                        \
         : SHCPEP_MOV_SHORT_R0(p, SHC_EA_MODE((p)->u1.ea1),                    \
                               SHC_EA_MODE((p)->u1.ea1)))
#else
#define MOV_FIXES_R0 SHCPEP_MOV_FIXES_R0
#endif

#if SHC_VC4
// A local node gives VC4.1 a 24-byte frame in R26. The original
// uses the argument itself and reserves 28 bytes.
void SHC_CDECL delete_extensions_before_narrow_stores(shcpep_node *node)
#else
void SHC_CDECL delete_extensions_before_narrow_stores(shcpep_node *first)
#endif
{
#if !SHC_VC4
    shcpep_node *node;
#endif
    shcpep_psd *extension;
#if SHC_VC4 && SHC_RELEASE == 5028
    // With use first, VC4.1 in R28 compares the saved pointer to
    // ESI. R28 compares ESI to that pointer.
    shcpep_psd *overwrite;
    shcpep_psd *use;
    shcpep_psd *store;
#else
    shcpep_psd *use;
    shcpep_psd *store;
    shcpep_psd *overwrite;
#endif
    int index;
    int conflict;
    int result;
    int used;
    int clobbered;
    int check_write;
    unsigned char width;
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5010 || SHC_RELEASE == 5028 || SHC_RELEASE == 5103)
    // R10, R28 and R03 compare the saved byte with AL. Declaring src
    // first reverses both VC4.1 comparisons.
    signed char dst;
    signed char src;
#else
    signed char src;
    signed char dst;
#endif
    char effect;
#if SHC_VC4
#if SHC_RELEASE == 5010
    // VC4.1 in R10 fetches the source again outside the MOV.L arm.
    // Without source it shares the load across both widths.
    shcpep_ea *source;
#endif
    // Under VC4.1, repeated field reads exchange EDI and ESI in R26. In R10 and
    // R28 to R03 they put the opcode in DL instead of CL.
    unsigned char op;
#define FIRST_OP(p) (op = (p)->op)
#define USE_OP(p) op
#else
#define FIRST_OP(p) ((p)->op)
#define USE_OP(p) ((p)->op)
    node = first;
#endif

    check_write = 0;
    while (node != 0) {
        extension = node->recs;
        for (index = 0; extension != 0 && index < SHCPEP_NODE_CAPACITY;
             index++, extension++) {
            if (extension->op != SHC_OP_EXTS && extension->op != SHC_OP_EXTU) {
                continue;
            }
            width = extension->flg & SHC_SIZE_MASK;
            src = extension->u1.ea1->base;
            dst = extension->u2.ea2->base;
            store = find_next_psd_record(node, extension);
            while (store != 0) {
#if SHC_RELEASE == 5010
                // R10 reuses both bytes in the MOV test. With
                // SHCPEP_R10_BARRIER alone, VC4.1 compares the
                // size in CL and the opcode in AL, reversing them.
                unsigned char size = store->flg & SHC_SIZE_MASK;
                unsigned char opcode;

                if (size == SHC_SIZE_MASK) {
                    break;
                }
                opcode = store->op;
                if (SHCPEP_R10_BARRIER_OP(opcode)) {
                    break;
                }
                if (opcode == SHC_OP_MOV && width == size &&
#else
                if (store->op == SHC_OP_MOV &&
                    (store->flg & SHC_SIZE_MASK) == width &&
#endif
                    (store->u2.ea2->mode & SHC_EA_VOLATILE) == 0 &&
                    !is_record_volatile(store) &&
                    SHC_EA_MODE(store->u2.ea2) != SHC_EA_PREDEC &&
                    SHC_EA_MODE(store->u2.ea2) != SHC_EA_POSTINC &&
                    (SHC_EA_MODE(store->u2.ea2) == SHC_EA_INDIRECT ||
                     (SHC_EA_MODE(store->u2.ea2) >= SHC_EA_DISP &&
                      SHC_EA_MODE(store->u2.ea2) <= SHC_EA_GBR_INDEXED)) &&
                    operands_equal(extension->u2.ea2, store->u1.ea1)) {
                    if (dst != src && dst == SHC_REG_R0 &&
                        (SHC_EA_MODE(store->u2.ea2) == SHC_EA_DISP ||
                         SHC_EA_MODE(store->u2.ea2) == SHC_EA_GBR_REL)) {
                        break;
                    }
                    use = find_next_psd_record(node, store);
                    if (use != 0 && dst != src) {
                        // VC4.1 builds R10 to R03 only with the two registers
                        // passed through int locals. With dst and src used
                        // directly, the function is 12 bytes shorter in R10.
                        // It is two bytes longer in R32 and R01. In R26, R28
                        // and R03, 148 of its 1238 bytes differ. VC6 builds
                        // either.
                        used = dst;
                        clobbered = src;
                        if (!no_use_after_register_clobbered(node, use, used,
                                                             clobbered)) {
                            break;
                        }
                    }
                    overwrite = 0;
                    conflict = 0;
                    while (use != 0 && conflict == 0) {
#if SHC_RELEASE == 5010
                        // R10 retests the store that passed above.
                        // A barrier after it can pass unnoticed.
                        if (SHCPEP_R10_BARRIER(store)) {
                            conflict = 1;
                            break;
                        }
#endif
                        if (dst == SHC_REG_R0 &&
                            (((FIRST_OP(use) == SHC_OP_CMP_EQ ||
                               USE_OP(use) == SHC_OP_TST) &&
                              SHC_EA_MODE(use->u1.ea1) == SHC_EA_IMMEDIATE) ||
                             (USE_OP(use) == SHC_OP_MOV && MOV_FIXES_R0(use)) ||
                             (SHCPEP_USES_EA_SLOTS(USE_OP(use)) &&
                              ((use->u1.ea1 != 0 && SHC_EA_MODE(use->u1.ea1) ==
                                                        SHC_EA_GBR_INDEXED) ||
                               (use->u2.ea2 != 0 &&
                                SHC_EA_MODE(use->u2.ea2) ==
                                    SHC_EA_GBR_INDEXED))))) {
                            conflict = 1;
                            continue;
                        }
                        if (use->u1.ea1 != 0 &&
                            operand_uses_register(use, dst, 1) &&
                            width != (use->flg & SHC_SIZE_MASK)) {
                            conflict = 1;
                        }
                        if (use->u2.ea2 != 0 &&
                            operand_uses_register(use, dst, 2) &&
                            width != (use->flg & SHC_SIZE_MASK)) {
                            conflict = 1;
                        }
                        // VC6 in R04 to R13 loads the signed byte into EDI
                        // again for the second call.
                        if (record_changes_register(use, result = dst)) {
                            overwrite =
                                psd_overwrites_register(use, result = dst);
                            // The destination counted as a use above.
                            // An overwrite of operand two may be wider
                            // if operand one does not read the result.
                            if (overwrite != 0 && conflict == 1 &&
                                g_op_dest_operand[overwrite->op] == 2 &&
                                overwrite->u1.ea1 != 0 &&
                                !operand_uses_register(overwrite, result, 1)) {
                                conflict = 0;
                            }
                            break;
                        }
                        if (!IS_CALL_OP(use->op)) {
                            use = find_next_psd_record(node, use);
                            continue;
                        }
#if SHC_RELEASE >= 5104
                        if (g_driver_info->iop_enabled) {
                            break;
                        }
#endif
                        if (psd_overwrites_register(use, result) == 0) {
                            conflict = 1;
                            break;
                        }
                        if ((extension->misc & SHCPEP_REMAP_MARK) &&
                            (store->misc & SHCPEP_REMAP_MARK)) {
                            // The setting survives the next extension,
                            // even an unmarked one.
                            check_write = 1;
                        }
                        effect = call_register_effect(use, result, check_write);
                        if (effect == 1) {
                            overwrite = use;
                            break;
                        }
                        if (effect != 0) {
                            conflict = 1;
                            break;
                        }
                        use = find_next_psd_record(node, use);
                    }
                    if (conflict != 1 && overwrite != 0) {
                        use = find_next_psd_record(node, store);
                        while (use != 0 && use != overwrite) {
                            if (rename_register_until_redefined(use, dst,
                                                                src)) {
                                break;
                            }
                            use = find_next_psd_record(node, use);
                        }
                        if (use != 0) {
                            rename_register_until_redefined(use, dst, src);
                        }
                        store->u1.ea1 = copy_ea(extension->u1.ea1);
                        delete_psd_record(extension);
                    }
                    break;
                }
                if ((store->u1.ea1 != 0 &&
                     operand_uses_register(store, dst, 1)) ||
                    (store->u2.ea2 != 0 &&
                     operand_uses_register(store, dst, 2)) ||
                    record_changes_register(store, dst) ||
                    record_changes_register(store, src) ||
                    IS_CALL_OP(store->op)) {
                    // VC4.1 ends the loop by clearing EDI in R26.
                    // A break drops the XOR and its preceding jump.
                    store = 0;
                } else {
                    store = find_next_psd_record(node, store);
                }
            }
        }
        node = node->next;
    }
}
