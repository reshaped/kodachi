// Collect what the .iop file says of the code: the four lists of sites, and
// each function's registers and sites, in its aux record's iop.
#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"

int g_iop_literal_addr;
int g_iop_load_addr;
unsigned int g_iop_gp_mask;
unsigned int g_iop_fp_mask;

// collect_iop_instruction's kind for a MOV, which loads a branch's target.
#define NOT_A_BRANCH 9

// Append item to list, or make it the first.
#define LINK_IOP_ITEM(list, item)                                              \
    do {                                                                       \
        if (!(list)->head) {                                                   \
            (list)->head = (item);                                             \
        } else {                                                               \
            (list)->tail->next = (item);                                       \
        }                                                                      \
        (list)->tail = (item);                                                 \
        (item)->next = 0;                                                      \
        (list)->count++;                                                       \
    } while (0)

void SHC_CDECL collect_iop_instruction(shcasm_inst_record *rec)
{
    int special;
    char kind;

#if !defined(_MSC_VER)
    // Only the opcodes of the switch below are marked, so the original never
    // reads kind unset.
    kind = NOT_A_BRANCH;
#endif
    special = 0;
    if (rec->iop_flags[0] & SHCASM_IOP_SAVE_RESTORE) {
        if (rec->u1.op1->mode_flags == SHC_EA_REG ||
            (rec->u1.op1->mode_flags == SHC_EA_SYSTEM &&
             rec->u1.op1->reg != 0)) {
            if (rec->u1.op1->reg == SHC_REG_PR) {
                special = 1;
            }
            append_iop_register_push(g_iop_function_id, g_location_counter,
                                     special);
        } else {
            if (rec->u2.op2->reg == SHC_REG_PR) {
                special = 1;
            }
            append_iop_register_pop(g_iop_function_id, g_location_counter,
                                    special);
        }
    }
    if (rec->u1.op1 != 0 && rec->u2.op2 != 0) {
        collect_iop_registers(g_iop_function_id, rec->u1.op1->reg,
                              rec->u1.op1->index_reg, rec->u2.op2->reg,
                              rec->u2.op2->index_reg);
    } else if (rec->u1.op1 != 0) {
        collect_iop_registers(g_iop_function_id, rec->u1.op1->reg,
                              rec->u1.op1->index_reg, -1, -1);
    } else {
        collect_iop_registers(g_iop_function_id, -1, -1, -1, -1);
    }
    collect_iop_opcode(rec);
    if (rec->iop_flags[0] & SHCASM_IOP_INDIRECT_BRANCH) {
        switch ((unsigned char)rec->opcode) {
        case SHC_OP_MOV:
            kind = NOT_A_BRANCH;
            g_iop_load_addr = g_location_counter;
            break;
        case SHC_OP_JMP:
            kind = SHCASM_IOP_KIND_JMP;
            break;
        case SHC_OP_JSR:
            kind = SHCASM_IOP_KIND_JSR;
            break;
        case SHC_OP_BSRF:
            kind = SHCASM_IOP_KIND_BSRF;
            break;
        case SHC_OP_BRAF:
            kind = SHCASM_IOP_KIND_BRAF;
            break;
        }
        if (kind != NOT_A_BRANCH) {
#if SHC_RELEASE >= 5104
            if (g_iop_current_branch == 0) {
                g_iop_current_branch = g_iop_indirect_branches.head;
            } else {
                g_iop_current_branch = g_iop_current_branch->next;
            }
            g_iop_current_branch->offset = g_location_counter;
            if (g_iop_current_branch->literal_addr == -1 &&
                g_iop_current_branch->load_addr == -1) {
                g_iop_literal_no = -1;
            } else {
                g_iop_current_branch->load_addr = g_iop_load_addr;
            }
#else
            if (g_iop_literal_addr == -1) {
                g_iop_load_addr = -1;
                g_iop_literal_no = -1;
            }
            append_iop_indirect_branch(
                &g_iop_indirect_branches,
                g_section_numbers[g_current_section_kind], g_location_counter,
                kind, g_iop_literal_addr, g_iop_load_addr);
            g_iop_literal_addr = 0;
#endif
        }
    }
    if (rec->iop_flags[0] & SHCASM_IOP_POOL_REF) {
        append_iop_pool_ref(
            &g_iop_pool_refs, g_section_numbers[g_current_section_kind],
            CURRENT_LOCATION, rec->iop_flags[0] & SHCASM_IOP_FRAME_POOL_REF);
    }
    if (rec->iop_flags[0] & SHCASM_IOP_BANK_MOVE) {
        append_iop_bank_move(g_iop_function_id, g_location_counter);
    }
    if (rec->iop_flags[0] & SHCASM_IOP_LITERAL_SITE) {
        append_iop_literal_use(g_iop_function_id, g_location_counter,
                               rec->iop_flags[0] &
                                   SHCASM_IOP_POSITIVE_FRAME_LIT);
    }
    if (g_request->cpu == SHCASM_CPU_SH4 &&
        g_request->fpu_precision != SHCASM_PRECISION_SINGLE &&
        g_request->fpu_precision != SHCASM_PRECISION_DOUBLE &&
        (rec->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG &&
        (unsigned char)rec->opcode >= SHC_OP_FADD &&
        (unsigned char)rec->opcode <= SHC_OP_FTRC &&
        (unsigned char)rec->opcode != SHC_OP_FTST_NAN &&
        (unsigned char)rec->opcode != SHC_OP_FMAC &&
        (unsigned char)rec->opcode != SHC_OP_FIPR &&
        (unsigned char)rec->opcode != SHC_OP_FTRV) {
        append_iop_fp_instruction(g_iop_function_id, g_location_counter);
    }
}

void SHC_CDECL append_iop_pool_entry(iop_pool_entry_list *list, short section,
                                     int offset, char is_literal, char is_long,
                                     short reference_count)
{
    iop_pool_entry *entry;

    entry = (iop_pool_entry *)pool_alloc(sizeof(*entry));
    entry->section = section;
    entry->offset = offset;
    entry->is_literal = (unsigned char)is_literal;
    entry->is_long = (unsigned char)is_long;
#if SHC_RELEASE >= 5104
    if (is_literal == 0) {
        entry->reference_count = 0;
    } else
#endif
    {
        entry->reference_count = reference_count;
    }
    LINK_IOP_ITEM(list, entry);
}

void SHC_CDECL collect_iop_opcode(shcasm_inst_record *rec)
{
    short opcode;
    int offset;
#if SHC_RELEASE >= 5104
    char table_label = 0;
#endif

    opcode = (unsigned char)rec->opcode;
    if (opcode == SHC_OP_BT || opcode == SHC_OP_BF || opcode == SHC_OP_BT_S ||
        opcode == SHC_OP_BF_S || opcode == SHC_OP_BSR || opcode == SHC_OP_BRA ||
        opcode == SHC_OP_RTS || opcode == SHC_OP_RTE ||
        opcode == SHC_OP_TRAPA || opcode == SHC_OP_LABEL ||
        opcode == SHC_OP_CLABEL || opcode == SHC_OP_DLABEL ||
        opcode == SHC_OP_FLABEL) {
        if (opcode == SHC_OP_LABEL || opcode == SHC_OP_CLABEL ||
            opcode == SHC_OP_DLABEL || opcode == SHC_OP_FLABEL) {
            offset = find_symbol_by_id(rec->u1.label_id)->addr.value;
#if SHC_RELEASE >= 5104
            if (rec->iop_flags[0] & SHCASM_IOP_ADDED_LABEL) {
                table_label = 1;
            }
#endif
        } else {
            offset = CURRENT_LOCATION;
        }
#if SHC_RELEASE >= 5104
        append_iop_flow_site(&g_iop_flow_sites,
                             g_section_numbers[g_current_section_kind], offset,
                             opcode, table_label);
#else
        append_iop_flow_site(&g_iop_flow_sites,
                             g_section_numbers[g_current_section_kind], offset,
                             opcode);
#endif
    }
}

#if SHC_RELEASE >= 5104
void SHC_CDECL append_iop_flow_site(iop_flow_site_list *list, short section,
                                    int offset, int opcode, int table_label)
#else
void SHC_CDECL append_iop_flow_site(iop_flow_site_list *list, short section,
                                    int offset, int opcode)
#endif
{
    iop_flow_site *site;

    site = (iop_flow_site *)pool_alloc(sizeof(*site));
    site->section = section;
    site->offset = offset;
#if SHC_RELEASE >= 5104
    site->opcode = (short)opcode;
    site->table_label = (char)table_label;
#else
    site->opcode = (unsigned char)opcode;
#endif
    LINK_IOP_ITEM(list, site);
}

#if SHC_RELEASE >= 5104
void SHC_CDECL append_iop_indirect_branch(iop_indirect_branch_list *list,
                                          short section, int kind,
                                          int literal_addr, int load_addr)
#else
void SHC_CDECL append_iop_indirect_branch(iop_indirect_branch_list *list,
                                          short section, int offset, int kind,
                                          int literal_addr, int load_addr)
#endif
{
    iop_indirect_branch *branch;

    branch = (iop_indirect_branch *)pool_alloc(sizeof(*branch));
    branch->section = section;
#if SHC_RELEASE >= 5104
    branch->offset = -1;
#else
    branch->offset = offset;
#endif
    branch->kind = (unsigned char)kind;
    branch->literal_addr = literal_addr;
    branch->load_addr = load_addr;
    branch->literal_no = g_iop_literal_no;
    LINK_IOP_ITEM(list, branch);
}

void SHC_CDECL resolve_iop_literal(int literal_no, int address)
{
    iop_indirect_branch *branch;

    for (branch = g_iop_indirect_branches.head; branch; branch = branch->next) {
        if (branch->literal_no == literal_no) {
            branch->literal_addr = address;
        }
    }
}

void SHC_CDECL append_iop_pool_ref(iop_pool_ref_list *list, short section,
                                   int offset, int reads_frame)
{
    iop_pool_ref *reference;

    reference = (iop_pool_ref *)pool_alloc(sizeof(*reference));
    reference->section = section;
    reference->offset = offset;
    reference->reads_frame = (unsigned char)reads_frame;
    LINK_IOP_ITEM(list, reference);
}

void SHC_CDECL collect_iop_registers(int function_id, int r1, int i1, int r2,
                                     int i2)
{
    unsigned int gp;
    unsigned int fp;
    shcasm_aux_rec *aux;

    // The original reads i2 after r1 as well, so i1 goes unread.
    (void)i1;
    fp = gp = 0;
    if ((signed char)r1 != -1) {
        compute_iop_register_mask((signed char)r1);
        gp = g_iop_gp_mask;
        fp = g_iop_fp_mask;
        g_iop_gp_mask = g_iop_fp_mask = 0;
        compute_iop_register_mask((signed char)i2);
        gp |= g_iop_gp_mask;
        fp |= g_iop_fp_mask;
        if ((signed char)r2 != -1) {
            // These replace r1's bits where the code seems meant to add to
            // them.
            compute_iop_register_mask((signed char)r2);
            gp = g_iop_gp_mask;
            fp = g_iop_fp_mask;
            compute_iop_register_mask((signed char)i2);
            gp |= g_iop_gp_mask;
            fp |= g_iop_fp_mask;
        }
    }
    aux = &g_aux_record_table[find_symbol_by_id((short)function_id)->aux_index];
    aux->iop.gp_mask |= gp;
    aux->iop.fp_mask |= fp;
}

void SHC_CDECL compute_iop_register_mask(signed char reg)
{
    g_iop_gp_mask = 0;
    g_iop_fp_mask = 0;
    if (reg >= SHC_REG_R0 && reg <= SHC_REG_FR15) {
        g_iop_gp_mask = 1U << reg;
    } else if (reg >= SHC_REG_XF0 && reg <= SHCASM_REG_XF15) {
        reg = (signed char)(reg - SHC_REG_XF0);
        g_iop_fp_mask = 1U << reg;
    } else {
        switch (reg) {
        case SHC_REG_MACL:
            g_iop_fp_mask = SHCASM_IOP_MASK_MACL;
            break;
        case SHC_REG_MACH:
            g_iop_fp_mask = SHCASM_IOP_MASK_MACH;
            break;
        case SHC_REG_PR:
            g_iop_fp_mask = SHCASM_IOP_MASK_PR;
            break;
        case SHC_REG_FPUL:
            g_iop_fp_mask = SHCASM_IOP_MASK_FPUL;
            break;
        case SHC_REG_FPSCR:
            g_iop_fp_mask = SHCASM_IOP_MASK_FPSCR;
            break;
        }
    }
}

// Append a new item, at offset, to the list that field of the function's iop
// points at. The first one makes the list, and sets has_field.
#define APPEND_FUNCTION_SITE(field, has_field)                                 \
    aux =                                                                      \
        &g_aux_record_table[find_symbol_by_id((short)function_id)->aux_index]; \
    list = aux->iop.field;                                                     \
    if (!list) {                                                               \
        list = pool_alloc(sizeof(*list));                                      \
        aux->iop.field = list;                                                 \
        aux->iop.has_field = 1;                                                \
        item = pool_alloc(sizeof(*item));                                      \
        list->head = item;                                                     \
        list->count = 1;                                                       \
    } else {                                                                   \
        item = pool_alloc(sizeof(*item));                                      \
        list->tail->next = item;                                               \
        list->count++;                                                         \
    }                                                                          \
    list->tail = item;                                                         \
    item->next = 0;                                                            \
    item->offset = offset

void SHC_CDECL append_iop_register_push(int function_id, int offset,
                                        int special)
{
    iop_register_uses *list;
    shcasm_aux_rec *aux;
    iop_register_use *item;

    APPEND_FUNCTION_SITE(pushes, has_pushes);
    item->is_pr = special;
}

void SHC_CDECL append_iop_register_pop(int function_id, int offset, int special)
{
    shcasm_aux_rec *aux;
    iop_register_uses *list;
    iop_register_use *item;

    APPEND_FUNCTION_SITE(pops, has_pops);
    item->is_pr = special;
}

void SHC_CDECL append_iop_literal_use(int function_id, int offset, int flag)
{
    shcasm_aux_rec *aux;
    iop_literal_uses *list;
    iop_literal_use *item;

    // VC4.1 builds R03's original only with this test as a switch.
    switch ((char)flag) {
    case 0:
        return;
    }
    aux = &g_aux_record_table[find_symbol_by_id((short)function_id)->aux_index];
    list = aux->iop.literals;
    if (!list) {
        list = (iop_literal_uses *)pool_alloc(sizeof(*list));
        aux->iop.literals = list;
        aux->iop.has_literals = 1;
        item = (iop_literal_use *)pool_alloc(sizeof(*item));
        list->head = item;
        list->count = 1;
    } else {
        for (item = list->head; item; item = item->next) {
            if (item->offset == offset) {
                return;
            }
        }
        item = (iop_literal_use *)pool_alloc(sizeof(*item));
        list->tail->next = item;
        list->count++;
    }
    list->tail = item;
    item->next = 0;
    item->offset = offset;
    item->flag = 1;
}

void SHC_CDECL append_iop_bank_move(int function_id, int offset)
{
    iop_locations *list;
    shcasm_aux_rec *aux;
    iop_location *item;

    APPEND_FUNCTION_SITE(bank_moves, has_bank_moves);
}

void SHC_CDECL append_iop_fp_instruction(int function_id, int offset)
{
    shcasm_aux_rec *aux;
    iop_locations *list;
    iop_location *item;

    APPEND_FUNCTION_SITE(fp, has_fp);
}
