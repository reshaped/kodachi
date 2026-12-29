// Select the register or memory form of a marked post-update.
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

void SHC_CDECL defer_post_increments(shcpep_node *first)
{
    shcpep_node *node;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // R32 and R01 keep index in ESI and copy in EDI. Declaring copy
    // first puts index in EBX and copy in ESI with VC4.1.
    int index;
    shcpep_psd *copy;
    shcpep_psd *update;
#else
    shcpep_psd *copy;
    shcpep_psd *update;
    int index;
#endif
    int op;

    // VC6 in R04 to R13 walks a copy of first. Walking first itself changes
    // 194 of the function's 205 bytes.
    node = first;
    while (node != 0) {
        copy = node->recs;
        for (index = 0; index < SHCPEP_NODE_CAPACITY; index++, copy++) {
            if (copy == 0) {
                break;
            }
            if (copy->op != SHC_OP_MOV ||
                (copy->misc & SHCPEP_POST_UPDATE) != SHCPEP_POST_UPDATE ||
                SHC_EA_MODE(copy->u2.ea2) != SHC_EA_REG) {
                continue;
            }
            update = find_next_psd_record(node, copy);
            if (update == 0 ||
                (update->misc & SHCPEP_POST_UPDATE) != SHCPEP_POST_UPDATE) {
                continue;
            }
            if ((SHC_EA_MODE(copy->u1.ea1) == SHC_EA_INDIRECT ||
                 (SHC_EA_MODE(copy->u1.ea1) >= SHC_EA_DISP &&
                  SHC_EA_MODE(copy->u1.ea1) <= SHC_EA_GBR_INDEXED)) &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
                !SHCPEP_KEEP_MEMORY_POST_INC() &&
#endif
                defer_memory_post_increment(node, copy, index)) {
                continue;
            }
            // The memory pass can see the successor. Every release reloads
            // its mark after the call. In R04 to R13, VC6 compares the
            // opcode in EAX. Switching on the byte field compares AL instead.
            op = update->op;
            switch (op) {
            case SHC_OP_ADD:
                if ((update->misc & SHCPEP_POST_UPDATE) == SHCPEP_POST_UPDATE) {
                    defer_add_after_copy(node, copy, index);
                }
                break;
            case SHC_OP_MOVI:
                if ((update->misc & SHCPEP_POST_UPDATE) == SHCPEP_POST_UPDATE) {
                    defer_movi_add_after_copy(node, copy, index);
                }
                break;
            }
        }
        node = node->next;
    }
}
