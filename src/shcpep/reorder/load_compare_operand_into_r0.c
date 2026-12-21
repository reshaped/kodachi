// Immediate CMP/EQ and TST encode only R0 as the register operand.
#include "shcpep_alloc.h"
#include "shcpep_copy.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"

#define PSEUDO_JUMP(op)                                                        \
    ((op) == SHC_OP_JUMP || (op) == SHC_OP_JUMPT || (op) == SHC_OP_JUMPF)

void SHC_CDECL load_compare_operand_into_r0(shcpep_node *node)
{
    shcpep_psd *load;
    shcpep_psd *extension;
    shcpep_psd *scan;
    shcpep_psd *test;
#if SHC_VC4
    // VC4.1 in R10 to R03 needs a separate pointer for the jump. Sharing scan
    // moves the load from ESI to EDI. VC6 in R04 to R13 keeps the test in EAX
    // only with scan reused.
    shcpep_psd *jump;
#endif
    shcpep_psd *saved;
    signed char mode;
    signed char reg;
#if SHC_VC4
    shcpep_ea **source;
    shcpep_ea **target;
#endif
    short width;
    signed char dest;
#if SHC_VC4
    // VC4.1 in R10 to R03 saves this copy on the stack and keeps the addresses
    // of its operand slots across both calls.
    shcpep_psd *volatile copy;
#else
    shcpep_psd *copy;
#endif

    for (load = node->recs; load != 0;
         load = find_next_psd_record(node, load)) {
        extension = 0;
        if (load->op != SHC_OP_MOV) {
            continue;
        }
        mode = (signed char)SHC_EA_MODE(load->u1.ea1);
        if (mode == SHC_EA_PREDEC || mode == SHC_EA_POSTINC ||
            (mode != SHC_EA_INDIRECT &&
             (mode < SHC_EA_DISP || mode > SHC_EA_GBR_INDEXED)) ||
            record_changes_operand(load->u1.ea1, load) ||
            SHC_EA_MODE(load->u2.ea2) != SHC_EA_REG ||
            (load->u1.ea1->mode & SHC_EA_VOLATILE) ||
            is_record_volatile(load)) {
            continue;
        }
        reg = load->u2.ea2->base;
        // VC4.1 in R10 to R03 compares the two sizes as words. VC6 in R04 to
        // R13 extends each with MOVSX. Without the casts VC4.1 widens both to
        // 32 bits, and VC6 zero-extends them.
        width = (signed char)(load->flg & SHC_SIZE_MASK);
        scan = find_next_psd_record(node, load);
        if (scan == 0) {
            continue;
        }
        if (scan->op == SHC_OP_EXTU &&
            (signed char)(scan->flg & SHC_SIZE_MASK) == width &&
            scan->u1.ea1->base == reg &&
            (reg == SHC_REG_R0 || scan->u2.ea2->base == reg)) {
            extension = scan;
            reg = extension->u2.ea2->base;
            scan = find_next_psd_record(node, extension);
        }
        if (scan == 0 || scan->op != SHC_OP_MOV ||
#if SHC_VC4
            SHC_EA_MODE(*(source = &scan->u1.ea1)) != SHC_EA_REG ||
            SHC_EA_MODE(*(target = &scan->u2.ea2)) != SHC_EA_REG ||
            (*source)->base != reg) {
            continue;
        }
        copy = scan;
        dest = (*target)->base;
#else
            SHC_EA_MODE(scan->u1.ea1) != SHC_EA_REG ||
            SHC_EA_MODE(scan->u2.ea2) != SHC_EA_REG ||
            scan->u1.ea1->base != reg) {
            continue;
        }
        copy = scan;
        dest = scan->u2.ea2->base;
#endif
        scan = find_next_psd_record(node, scan);
        if (scan == 0 ||
            (scan->op != SHC_OP_CMP_EQ && scan->op != SHC_OP_TST) ||
            SHC_EA_MODE(scan->u1.ea1) != SHC_EA_IMMEDIATE ||
            SHC_EA_MODE(scan->u2.ea2) != SHC_EA_REG ||
            scan->u2.ea2->base != dest || scan->u2.ea2->base != SHC_REG_R0) {
            continue;
        }
        test = scan;
#if SHC_VC4
        jump = find_next_psd_record(node, test);
        if (!PSEUDO_JUMP(jump->op)) {
            continue;
        }
#else
        scan = find_next_psd_record(node, test);
#if SHC_RELEASE >= 5113 || !defined(_MSC_VER)
        // A comparison at the end of the chain leaves no jump.
        // Earlier originals read its opcode through a null pointer.
        if (scan == 0) {
            continue;
        }
#endif
        if (!PSEUDO_JUMP(scan->op)) {
            continue;
        }
#endif

        // The reversed copy after the test leaves T intact.
#if SHC_VC4
        if ((signed char)jump->tmp == (*source)->base) {
            delete_psd_record(copy);
        } else {
            (*target)->base = (*source)->base;
            (*source)->base = SHC_REG_R0;
#else
        if (copy->u1.ea1->base == (signed char)scan->tmp) {
            delete_psd_record(copy);
        } else {
            copy->u2.ea2->base = copy->u1.ea1->base;
            copy->u1.ea1->base = SHC_REG_R0;
#endif
            saved = alloc_zeroed_flushing_blocks(sizeof(*saved));
            copy_psd_record(copy, saved);
            copy_psd_record(test, copy);
            copy_psd_record(saved, test);
        }
        if (extension == 0) {
            load->u2.ea2->base = SHC_REG_R0;
        } else {
            extension->u2.ea2->base = SHC_REG_R0;
        }
    }
}
