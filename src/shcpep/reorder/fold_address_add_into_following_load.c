// Replace a computed address by a single SH addressing mode.
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"

// The instruction encodes four bits in units of the access width.
// PSD keeps byte offsets. Each limit is the first offset past the range.
#define DISP_LIMIT_BYTE 16
#define DISP_LIMIT_WORD 32
#define DISP_LIMIT_LONG 64

void SHC_CDECL fold_address_add_into_following_load(shcpep_node *first)
{
    shcpep_node *node;
    shcpep_psd *add;
    shcpep_psd *load;
    shcpep_psd *overwrite;
    int index;
    int mode;
    signed char base;
    signed char addend;
    // Either path sets dead. Under VC4.1, in R10 to R03, removing it makes the
    // function 20 bytes shorter and its stack frame four bytes smaller. VC6 in
    // R04 to R13 then reverses its branch before the address mode test.
    unsigned char dead;
    int width;
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5031 ||                  \
                SHC_RELEASE == 5032)
    // R10, R32 and R01 compare limit to displacement. With limit
    // first, VC4.1 emits CMP EDX,EBX and JGE in place of CMP EBX,EDX
    // and JLE.
    int displacement;
    int limit;
#else
    int limit;
    int displacement;
#endif
    int aligned;

#if !defined(_MSC_VER)
    // The input has just two ADD forms. GCC also considers a mode
    // other than register or immediate on the indexed path.
    // Initializing addend adds a five-byte MOV in R26 and R04.
    addend = SHC_REG_R0;
#endif
    // VC6 in R04 to R13 walks a copy of first. Walking first itself changes
    // 654 of the function's 667 bytes.
    node = first;
    while (node != 0) {
        add = node->recs;
        for (index = 0; index < SHCPEP_NODE_CAPACITY; index++, add++) {
            if (add->op != SHC_OP_ADD || is_record_volatile(add)) {
                continue;
            }
            base = add->u2.ea2->base;
            if (base == SHC_REG_SP) {
                continue;
            }
            mode = SHC_EA_MODE(add->u1.ea1);
            if (mode == SHC_EA_REG) {
                addend = add->u1.ea1->base;
                if (addend != SHC_REG_R0 && base != SHC_REG_R0) {
                    continue;
                }
            }
            load = find_next_psd_record(node, add);
            while (load != 0) {
#if SHC_RELEASE == 5010
                if (SHCPEP_R10_BARRIER(load)) {
                    break;
                }
#endif
                if ((load->op == SHC_OP_MOV ||
                     (load->op == SHC_OP_FMOV && mode == SHC_EA_REG)) &&
                    ((SHC_EA_MODE(load->u1.ea1) == SHC_EA_DISP &&
                      load->u1.ea1->disp == 0) ||
                     SHC_EA_MODE(load->u1.ea1) == SHC_EA_INDIRECT) &&
                    load->u1.ea1->base == base) {
                    // The source of a later overwrite still sees
                    // the address before that instruction writes it.
                    if (load->u2.ea2->base != base) {
                        overwrite =
                            find_register_overwrite(node, load, base, 0, 0);
                        if (overwrite == 0 ||
                            register_referenced_between(node, load, overwrite,
                                                        base)) {
                            break;
                        }
                        dead = 1;
                    } else {
                        dead = 1;
                    }
                    if (dead) {
                        if (mode == SHC_EA_IMMEDIATE) {
                            // VC4.1 in R10 to R03 widens flg into ECX before
                            // the mask. Without the cast it masks AL first, one
                            // byte longer.
                            width = (signed char)load->flg & SHC_SIZE_MASK;
                            if (width != SHC_SIZE_LONG &&
                                load->u2.ea2->base != SHC_REG_R0) {
                                break;
                            }
                            if (width == SHC_SIZE_LONG) {
                                limit = DISP_LIMIT_LONG;
                            } else if (width == SHC_SIZE_WORD) {
                                limit = DISP_LIMIT_WORD;
                            } else if (width == SHC_SIZE_BYTE) {
                                limit = DISP_LIMIT_BYTE;
                            } else {
                                limit = 0;
                            }
                            displacement = add->u1.ea1->disp;
                            aligned = width == SHC_SIZE_BYTE ? 1
                                      : width == SHC_SIZE_WORD
                                          ? (displacement & 1) == 0
                                      : width == SHC_SIZE_LONG
                                          ? (displacement & 3) == 0
                                          : 0;
                            if (aligned && displacement < limit &&
                                displacement > 0) {
                                load->u1.ea1->mode = SHC_EA_DISP;
                                load->u1.ea1->disp = displacement;
                                delete_psd_record(add);
                            }
                        } else {
                            load->u1.ea1->mode = SHC_EA_INDEXED;
                            if (base == SHC_REG_R0) {
                                load->u1.ea1->base = addend;
                                load->u1.ea1->index = SHC_REG_R0;
                            } else {
                                load->u1.ea1->base = base;
                                load->u1.ea1->index = SHC_REG_R0;
                            }
                            delete_psd_record(add);
                        }
                        break;
                    }
                } else {
                    if (record_changes_register(load, base) ||
                        operand_uses_register(load, base, 1) ||
                        operand_uses_register(load, base, 2)) {
                        break;
                    }
                    if (mode == SHC_EA_REG &&
                        record_changes_register(load, addend)) {
                        break;
                    }
                    if (SHCPEP_MOVE_CALL(load->op)) {
                        break;
                    }
                }
                load = find_next_psd_record(node, load);
            }
        }
        node = node->next;
    }
}
