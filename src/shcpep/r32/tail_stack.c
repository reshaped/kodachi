// A single stack slot can live entirely between a push and a pop.
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#include "shcpep_tail.h"

#if SHC_RELEASE >= 5031

// Converting MOV_LOC clears bit 5 along with the mode.
// An ordinary MOV already has INDIRECT, which ORs to PREDEC.
#define STACK_EA_FLAGS 0xc0
#define SLOT_BYTES 4
#define STACK_TOP_OFFSET (-2 * SLOT_BYTES)
// A stack transfer of one of these registers uses FMOV.
#define FLOAT_REGISTER(r)                                                      \
    (((r) >= SHC_REG_FR0 && (r) <= SHC_REG_FR15) || (r) == SHC_REG_FPUL ||     \
     (r) == SHC_REG_FPSCR)

void SHC_CDECL fold_single_slot_push(void)
{
    shcpep_node *block;
    shcpep_node *node;
    shcpep_psd *enter;
    shcpep_psd *store;
    int is_float;
    int i;

    for (block = g_current_node_list; block != 0; block = block->next_block) {
        for (node = block; node != 0; node = node->next) {
            enter = node->recs;
            for (i = 0; i < SHCPEP_NODE_CAPACITY && enter != 0; i++, enter++) {
                if (enter->op != SHC_OP_ENTER) {
                    continue;
                }
                if (g_func_aux_table[g_cur_func_idx].frame_size != SLOT_BYTES) {
                    goto next_block;
                }
                store = find_next_psd_record(node, enter);
                if (store == 0 || (store->misc & SHCPEP_MOV_LOC_STORE) !=
                                      SHCPEP_MOV_LOC_STORE) {
                    continue;
                }
                if (store->op == SHC_OP_MOV_LOC) {
                    if (SHC_EA_MODE(store->u1.ea1) != SHC_EA_REG ||
                        SHC_EA_MODE(store->u2.ea2) != SHC_EA_DISP ||
                        store->u2.ea2->base != SHC_REG_FRAME ||
                        store->u2.ea2->disp != STACK_TOP_OFFSET ||
                        (store->flg & SHC_SIZE_MASK) != SHC_SIZE_LONG ||
                        tail_frame_displacement(store->u2.ea2->disp,
                                                store->sp_travel) != 0) {
                        goto next_block;
                    }
                    is_float = FLOAT_REGISTER(store->u1.ea1->base);
                    if (is_float) {
                        store->op = SHC_OP_FMOV;
                    } else {
                        store->op = SHC_OP_MOV;
                    }
                    store->misc = 0;
                    store->sp_travel = 0;
                    store->tmp = SHCPEP_NO_TMP;
                    store->u2.ea2->base = SHC_REG_SP;
                    store->u2.ea2->mode &= STACK_EA_FLAGS;
                    store->u2.ea2->mode |= SHC_EA_PREDEC;
                    store->u2.ea2->disp = 0;
                    g_func_aux_table[g_cur_func_idx].frame_size = 0;
                    adjust_tail_label_sptravel(node);
                    return;
                }
                if (store->op == SHC_OP_MOV) {
                    if (SHC_EA_MODE(store->u1.ea1) != SHC_EA_REG ||
                        SHC_EA_MODE(store->u2.ea2) != SHC_EA_INDIRECT ||
                        store->u2.ea2->base != SHC_REG_SP ||
                        (store->flg & SHC_SIZE_MASK) != SHC_SIZE_LONG) {
                        goto next_block;
                    }
                    store->u2.ea2->mode |= SHC_EA_PREDEC;
                    g_func_aux_table[g_cur_func_idx].frame_size = 0;
                    adjust_tail_label_sptravel(node);
                    return;
                }
            }
        }
    next_block:
        continue;
    }
}

int SHC_CDECL tail_frame_displacement(int disp, int sp_travel)
{
    shcpep_func_aux *aux;
    int frame;
    int saved;
    unsigned short bit;
    short i;
    short count;
    unsigned short gprs;
    unsigned short fprs;
    short flags;

    aux = &g_func_aux_table[g_cur_func_idx];
    frame = aux->frame_size;
    if (disp >= 0) {
        gprs = aux->gpr_mask;
        fprs = aux->fpr_mask;
        bit = 1;
        count = 0;
        for (i = 0; i < 16; i++) {
            if ((bit & gprs) != 0) {
                count++;
            }
            if ((bit & fprs) != 0) {
                count++;
            }
            bit = (unsigned short)(bit << 1);
        }
        // As in count_frame_saves, testing aux->flags directly makes VC6's
        // function two bytes shorter, in R04 to R13.
        flags = (short)aux->flags;
        if ((flags & SHCPEP_AUX_INTERRUPT) && (flags & SHCPEP_AUX_SP_KIND)) {
            if (gprs & (1 << SHC_REG_SP)) {
                count--;
            }
            if (gprs & (1 << SHC_REG_R0)) {
                count--;
            }
        }
        if (aux->mac_mask & SHCPEP_SAVE_MACH) {
            count++;
        }
        if (aux->mac_mask & SHCPEP_SAVE_MACL) {
            count++;
        }
        if (aux->sys_mask & SHCPEP_SAVE_FPUL) {
            count++;
        }
        if (aux->sys_mask & SHCPEP_SAVE_FPSCR) {
            count++;
        }
        saved = count * SLOT_BYTES;
        if (!(aux->flags & SHCPEP_OMIT_PR_SAVE)) {
            saved += SLOT_BYTES;
        }
    } else {
        saved = 0;
        disp += SLOT_BYTES;
    }
    return frame + saved + sp_travel + disp;
}

void SHC_CDECL adjust_tail_label_sptravel(shcpep_node *head)
{
    shcpep_node *block;
    shcpep_node *node;
    shcpep_psd *rec;
    int i;

    for (block = head; block != 0; block = block->next_block) {
        for (node = block; node != 0; node = node->next) {
            rec = node->recs;
            for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
                if (rec->op >= SHC_OP_LABEL && rec->op <= SHC_OP_DLABEL) {
                    rec->sp_travel += SLOT_BYTES;
                }
            }
        }
    }
}

void SHC_CDECL fold_single_slot_pop(void)
{
    shcpep_node *block;
    shcpep_psd *rec;
    shcpep_psd *add;
    shcpep_psd *load;
    int is_float;

    for (block = g_current_node_list; block != 0; block = block->next_block) {
        // VC4.1 in R32 to R03 stores rec and load in the order written, as the
        // originals do. With rec set in the for, five bytes differ. VC6
        // builds either.
        rec = block->recs;
        load = 0;
        for (; rec != 0; rec = find_next_psd_record(block, rec)) {
            // VC4.1 in R32 to R03 widens flg into EAX before each index mask.
            // Without the casts it masks the byte first, three bytes longer
            // over the two reads.
            if ((rec->op == SHC_OP_MOV_LOC &&
                 SHC_EA_MODE(rec->u1.ea1) == SHC_EA_DISP &&
                 rec->u1.ea1->base == SHC_REG_FRAME &&
                 tail_frame_displacement(rec->u1.ea1->disp, rec->sp_travel) ==
                     0 &&
                 SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
                 (rec->flg & SHC_SIZE_MASK) == SHC_SIZE_LONG) ||
                (rec->op == SHC_OP_MOV &&
                 SHC_EA_MODE(rec->u1.ea1) == SHC_EA_INDIRECT &&
                 SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
                 rec->u1.ea1->base == SHC_REG_SP &&
                 g_aux_access_size_bytes[(signed char)rec->flg &
                                         SHC_SIZE_MASK] == SLOT_BYTES)) {
                load = rec;
            }
            if (load != 0) {
                add = find_next_psd_record(block, rec);
                // load is never null here. Without the originals' test VC4.1's
                // function is two bytes shorter, in R32 to R03. VC6 builds
                // either.
                if (add != 0 && load != 0 && add->op == SHC_OP_ADD &&
                    SHC_EA_MODE(add->u1.ea1) == SHC_EA_IMMEDIATE &&
                    g_aux_access_size_bytes[(signed char)load->flg &
                                            SHC_SIZE_MASK] ==
                        add->u1.ea1->disp &&
                    add->u2.ea2->base == SHC_REG_SP &&
                    add->u1.ea1->labels == 0 && !is_record_volatile(add)) {
                    is_float = FLOAT_REGISTER(load->u2.ea2->base);
                    if (is_float) {
                        load->op = SHC_OP_FMOV;
                    } else {
                        load->op = SHC_OP_MOV;
                    }
                    load->misc = 0;
                    load->sp_travel = 0;
                    load->tmp = SHCPEP_NO_TMP;
                    load->u1.ea1->base = SHC_REG_SP;
                    load->u1.ea1->disp = 0;
                    load->u2.ea2->disp = 0;
                    load->u1.ea1->mode &= STACK_EA_FLAGS;
                    load->u1.ea1->mode |= SHC_EA_POSTINC;
                    delete_psd_record(add);
                    return;
                }
                load = 0;
            }
        }
    }
}

#endif
