// The interval ends at the instruction that replaces the value.
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"

char SHC_CDECL register_referenced_between(shcpep_node *node, shcpep_psd *start,
                                           shcpep_psd *end, signed char reg)
{
    shcpep_node *first;
    shcpep_psd *rec;
    char referenced;

    referenced = 0;
    first = find_node_containing_record(node, start);
    rec = find_next_psd_record(first, start);
    // A nonnull end cannot be a DUMMY, LINE, BBGN or BEND. The
    // iterator skips those. If it misses end and finds no use,
    // the loop reads through null at the end of the chain.

    while (rec != end) {
        if (rec->u1.ea1 != 0) {
            referenced = operand_uses_register(rec, reg, 1);
        }
        if (rec->u2.ea2 != 0) {
            referenced |= operand_uses_register(rec, reg, 2);
        }
        if (referenced) {
            return referenced;
        }
        rec = find_next_psd_record(first, rec);
    }
    // VC4.1 and VC6 test the endpoint again after the loop. Leaving
    // out the equality removes a four-byte compare and branch.
    if (rec != 0 && rec == end && rec->u1.ea1 != 0 &&
        SHC_EA_MODE(rec->u1.ea1) != SHC_EA_IMMEDIATE) {
        referenced = operand_uses_register(rec, reg, 1);
    }
    return referenced;
}
