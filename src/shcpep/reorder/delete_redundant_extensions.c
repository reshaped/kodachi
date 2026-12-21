// A second extension of an already extended byte or word.
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"

#if SHC_VC4
// VC4.1 in R26 loads the first operand's mode into CL before
// branching on the MOV size. A local node delays that load.
void SHC_CDECL delete_redundant_extensions(shcpep_node *node)
#else
void SHC_CDECL delete_redundant_extensions(shcpep_node *first)
#endif
{
#if !SHC_VC4
    shcpep_node *node;
#endif
    shcpep_psd *source;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // In R32 and R01 VC4.1 compares EDI with the saved pointer.
    // With use before overwrite the operands trade places.
    shcpep_psd *extension;
    shcpep_psd *overwrite;
    shcpep_psd *use;
#elif SHC_VC4 && SHC_RELEASE >= 5028
    // R28 to R03 hold the extension in ESI. With use first, VC4.1 assigns it
    // EDI as in R10 and R26.
    shcpep_psd *extension;
    shcpep_psd *use;
    shcpep_psd *overwrite;
#else
    shcpep_psd *use;
    shcpep_psd *extension;
    shcpep_psd *overwrite;
#endif
    int index;
    int conflict;
#if SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5103)
    // R26 and R03 compare the saved byte with AL and then CL. Declaring
    // src first reverses both VC4.1 comparisons.
    signed char dst;
    signed char src;
#else
    signed char src;
    signed char dst;
#endif

#if !SHC_VC4
    node = first;
#endif
    conflict = 0;
    while (node != 0) {
        source = node->recs;
        for (index = 0; source != 0 && index < SHCPEP_NODE_CAPACITY;
             index++, source++) {
            if (((source->op == SHC_OP_MOV &&
                  (SHC_EA_MODE(source->u1.ea1) == SHC_EA_INDIRECT ||
                   (SHC_EA_MODE(source->u1.ea1) >= SHC_EA_DISP &&
                    SHC_EA_MODE(source->u1.ea1) <= SHC_EA_GBR_INDEXED)) &&
                  ((source->flg & SHC_SIZE_MASK) == SHC_SIZE_BYTE ||
                   (source->flg & SHC_SIZE_MASK) == SHC_SIZE_WORD)) ||
                 source->op == SHC_OP_EXTU || source->op == SHC_OP_EXTS) &&
                (source->u1.ea1->mode & SHC_EA_VOLATILE) == 0 &&
                !is_record_volatile(source) &&
                SHC_EA_MODE(source->u1.ea1) != SHC_EA_PREDEC &&
                SHC_EA_MODE(source->u1.ea1) != SHC_EA_POSTINC) {
                src = source->u2.ea2->base;
                extension = find_next_psd_record(node, source);
                while (extension != 0) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(extension)) {
                        break;
                    }
#endif
                    if ((extension->op == SHC_OP_EXTS &&
                         (source->op == SHC_OP_MOV ||
                          source->op == SHC_OP_EXTS)) ||
                        (extension->op == SHC_OP_EXTU &&
                         source->op == SHC_OP_EXTU)) {
                        unsigned char width = source->flg & SHC_SIZE_MASK;
                        unsigned char other_width =
                            extension->flg & SHC_SIZE_MASK;
                        if ((width == SHC_SIZE_BYTE ||
                             width == SHC_SIZE_WORD) &&
                            width == other_width &&
                            operands_equal(source->u2.ea2, extension->u1.ea1)) {
                            dst = extension->u2.ea2->base;
                            if (dst == src) {
                                use = 0;
                            } else {
                                use = find_next_psd_record(node, extension);
                            }
                            if (use != 0 && !no_use_after_register_clobbered(
                                                node, use, dst, src)) {
                                break;
                            }
                            overwrite =
                                find_register_overwrite(node, use, dst, 0, 0);
                            if (dst != src && overwrite == 0) {
                                break;
                            }
                            while (use != 0) {
#if SHC_RELEASE == 5010
                                // R10 repeats the test of the extension,
                                // which already passed. A barrier at
                                // the use itself cannot stop this loop.
                                if (SHCPEP_R10_BARRIER(extension)) {
                                    conflict = 1;
                                    break;
                                }
#endif
                                if (dst == SHC_REG_R0) {
                                    if ((use->op == SHC_OP_CMP_EQ ||
                                         use->op == SHC_OP_TST) &&
                                        SHC_EA_MODE(use->u1.ea1) ==
                                            SHC_EA_IMMEDIATE) {
                                        conflict = 1;
                                        break;
                                    }
                                    if (use->op == SHC_OP_MOV) {
                                        if (SHCPEP_MOV_FIXES_R0(use)) {
                                            conflict = 1;
                                            break;
                                        }
                                    }
                                    if ((use->u1.ea1 != 0 &&
                                         SHC_EA_MODE(use->u1.ea1) ==
                                             SHC_EA_GBR_INDEXED) ||
                                        (use->u2.ea2 != 0 &&
                                         SHC_EA_MODE(use->u2.ea2) ==
                                             SHC_EA_GBR_INDEXED)) {
                                        conflict = 1;
                                        break;
                                    }
                                }
                                if (rename_register_until_redefined(use, dst,
                                                                    src)) {
                                    use = 0;
                                } else if (overwrite == use) {
                                    break;
                                } else {
                                    use = find_next_psd_record(node, use);
                                }
                            }
                            if (conflict == 1) {
                                conflict = 0;
                            } else {
                                delete_psd_record(extension);
                            }
                            break;
                        }
                        if (!record_changes_register(extension, src)) {
                            extension = find_next_psd_record(node, extension);
                            continue;
                        }
                        extension = 0;
                        continue;
                    }
                    if (record_changes_register(extension, src) ||
                        IS_CALL_OP(extension->op)) {
                        extension = 0;
                        continue;
                    }
                    extension = find_next_psd_record(node, extension);
                }
            }
        }
        node = node->next;
    }
}
