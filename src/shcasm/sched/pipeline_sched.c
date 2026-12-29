// The single-issue scheduler, which shcasm_sched.h describes.
#include "shcasm_crt.h"
#include "shcasm_emit.h"
#include "shcasm_encode.h"
#include "shcasm_listing.h"
#include "shcasm_sched.h"
#include "shcasm_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcasm_v4_rules.h"
#endif

#define ENTRY_OPCODE(index) (g_pipeline_window[index].rec.opcode & 0xff)
#define ENTRY_OP1(index) (g_pipeline_window[index].rec.u1.op1)
#define ENTRY_OP2(index) (g_pipeline_window[index].rec.u2.op2)

#define IS_LABEL(opcode) ((opcode) >= SHC_OP_LABEL && (opcode) <= SHC_OP_FLABEL)

// A block ends after a branch, a call, a return or TRAPA. It is asked for in
// two halves because two of the original's tests ask for ASM between them.
#define IS_BRANCH(opcode)                                                      \
    ((opcode) == SHC_OP_BRA || (opcode) == SHC_OP_BT ||                        \
     (opcode) == SHC_OP_BF || (opcode) == SHC_OP_JMP ||                        \
     (opcode) == SHC_OP_BSR || (opcode) == SHC_OP_BT_S ||                      \
     (opcode) == SHC_OP_BF_S || (opcode) == SHC_OP_BSRF ||                     \
     (opcode) == SHC_OP_BRAF)
#define IS_CALL_OR_RETURN(opcode)                                              \
    ((opcode) == SHC_OP_JSR || (opcode) == SHC_OP_RTS ||                       \
     (opcode) == SHC_OP_RTE || (opcode) == SHC_OP_TRAPA)
#define ENDS_BLOCK(opcode) (IS_BRANCH(opcode) || IS_CALL_OR_RETURN(opcode))

// The graph tracks R0 to FR15 and then SR to FPSCR in R10, or to DBR in later
// releases.
#if SHC_RELEASE == 5010
#define LAST_FPU_OPCODE SHC_OP_FSRRA
#define TRACKED_REGISTERS 40
#else
#define LAST_FPU_OPCODE SHC_OP_FLDS
#define TRACKED_REGISTERS 42
#endif
#define IS_FPU(opcode) ((opcode) >= SHC_OP_FMOV && (opcode) <= LAST_FPU_OPCODE)

// A mask's two words hold 32 bits each. SR and the registers after it drop by
// SPECIAL_REGISTER_GAP to follow FR15. SR's bit stands for T too.
#define WORD_BITS 32
#define ALL_REGISTERS 0xffffffffU
#define SPECIAL_REGISTER_GAP (SHC_REG_SR - WORD_BITS)
#define REGISTER_BIT(reg) g_register_bit_masks[(reg) % WORD_BITS]
#define SPECIAL_BIT(reg) g_register_bit_masks[(reg) - SHC_REG_SR]

// The instructions that follow a multiply, an FDIV or an FSQRT before its
// unit is free.
#define MAC_BUSY_INSTRUCTIONS 2
#define FDIV_BUSY_INSTRUCTIONS 4
#define FSQRT_BUSY_INSTRUCTIONS 4

// Only R10 keeps issue groups. An SH-4 entry takes the group of its
// instruction's format. The original's test names the CPU's class: 1 for an
// SH-3 with both FPU flags, and 2 for an SH-4.
#if SHC_RELEASE == 5010
signed char g_pipeline_last_issue_group;

#define CLEAR_ISSUE_GROUP(entry) (entry).issue_group = -1
#define CLEAR_FIELD_32(entry) (entry).field_32 = 0
#define SET_ISSUE_GROUP(entry, instruction, format)                            \
    {                                                                          \
        if (((g_request->cpu == SHCASM_CPU_SH3 &&                              \
              g_request->fpu_flags == SHCASM_FPU_MASK)                         \
                 ? 1                                                           \
                 : (g_request->cpu == SHCASM_CPU_SH4 ? 2 : 0)) == 2) {         \
            (format) = select_instruction_format(&(instruction));              \
            if ((format) != SHCASM_NO_FORMAT) {                                \
                (entry).issue_group =                                          \
                    g_instruction_format_table[format].issue_group;            \
            } else {                                                           \
                (entry).issue_group = -1;                                      \
            }                                                                  \
        }                                                                      \
    }
#define SET_LAST_ISSUE_GROUP(group) g_pipeline_last_issue_group = (group)
#else
#define CLEAR_ISSUE_GROUP(entry)
#define CLEAR_FIELD_32(entry)
#define SET_ISSUE_GROUP(entry, instruction, format)
#define SET_LAST_ISSUE_GROUP(group)
#endif

#define CLEAR_ENTRY(index)                                                     \
    g_pipeline_window[index].rec.opcode = 0;                                   \
    g_pipeline_window[index].def_mask[0] = 0;                                  \
    g_pipeline_window[index].def_mask[1] = 0;                                  \
    g_pipeline_window[index].use_mask[0] = 0;                                  \
    g_pipeline_window[index].use_mask[1] = 0;                                  \
    g_pipeline_window[index].flags = 0;                                        \
    g_pipeline_window[index].first_edge = -1;                                  \
    g_pipeline_window[index].next_sched = SHCASM_PIPELINE_UNSCHEDULED;         \
    g_pipeline_window[index].pred_count = 0;                                   \
    CLEAR_ISSUE_GROUP(g_pipeline_window[index]);                               \
    CLEAR_FIELD_32(g_pipeline_window[index])

#define SET_ENTRY_FLAG(index, flag)                                            \
    g_pipeline_window[index].flags =                                           \
        (short)(g_pipeline_window[index].flags | (flag))

shcasm_inst_record *
    SHC_CDECL read_next_scheduled_pipeline_record(shcasm_inst_record *out)
{
    int window_last;
    int unread;
    short drained;
    shcasm_inst_record *issued_rec;

    // Nothing reads unread or window_last. R26's and R28's frames have room for
    // both, and their code sets window_last.
    (void)unread;
    // R26 and R28 return null through issued_rec at both early exits.
    // Returning 0 directly at both shortens R26's and R28's code by 2 bytes.
    issued_rec = 0;
    window_last = g_pipeline_window_last_index;
    (void)window_last;
    if (g_pipeline_window_last_index == -1) {
        g_pipeline_end_of_stream = 1;
        g_pipeline_reload_pending = 1;
        return issued_rec;
    }
    if (g_pipeline_end_of_stream == 1) {
        return issued_rec;
    } else if (g_pipeline_reload_pending == 1) {
        pipeline();
        window_last = g_pipeline_window_last_index;
    }
    g_pipeline_end_of_stream = g_pipeline_reload_pending = 0;
    drained = (short)g_pipeline_first_scheduled;
    SHCASM_COPY_RECORD(out, &g_pipeline_window[drained].rec);
    issued_rec = out;
    release_pipeline_entry_successors(drained);
    g_pipeline_first_scheduled = g_pipeline_window[drained].next_sched;
    if (g_pipeline_first_scheduled == SHCASM_PIPELINE_LIST_END) {
        g_pipeline_last_scheduled = g_pipeline_first_scheduled =
            SHCASM_PIPELINE_UNSCHEDULED;
    }
    clear_pipeline_entry_and_dependencies(drained);
    schedule_pipeline_window();
    refill_pipeline_when_drained();
    g_pipeline_drained_count++;
    return issued_rec;
}

void SHC_CDECL pipeline(void)
{
    int unused_1;
    shcasm_inst_record *last_record;
    short lookahead;
    short tail_op;

    (void)unused_1; // R26's and R28's frames have room for it.
    // R26 and R28 store the two 0s first. Without the stores they are 12
    // bytes shorter.
    tail_op = 0;
    lookahead = 0;
    last_record = load_pipeline_window();
    if (last_record == 0) {
        g_pipeline_input_exhausted = 1;
        return;
    }
    if (g_pipeline_window_ended_at_c_jmp == 0 &&
        (g_pipeline_lookahead_record.opcode & 0xff) == 0) {
        g_pipeline_input_exhausted = 1;
    } else {
        tail_op = (short)(last_record->opcode & 0xff);
        lookahead = (short)(g_pipeline_lookahead_record.opcode & 0xff);
        if (ENDS_BLOCK(tail_op) || g_pipeline_window_ended_at_c_jmp == 1 ||
            IS_LABEL(lookahead)) {
            g_pipeline_window_ends_block = 1;
            g_pipeline_window_ended_at_c_jmp = 0;
        }
    }
    mark_pipeline_tail_barrier();
    build_pipeline_dependency_graph();
    schedule_pipeline_window();
    refill_pipeline_when_drained();
    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        stock_printf(g_str_pipe_after);
        dump_pipeline_table();
    }
    return; // R26's and R28's originals have the jump that this makes.
}

shcasm_inst_record *SHC_CDECL load_pipeline_window(void)
{
    shcasm_inst_record next_rec;
    shcasm_inst_record *last_loaded;
    shcasm_inst_record *got;
    short loaded_count;
    short opcode;
#if SHC_RELEASE == 5010
    int format;
#endif

    // The originals store all four 0s, though only loaded_count's is read
    // before another store. Without opcode's, R26 and R28 are 6 bytes shorter.
    // Without got's and last_loaded's, every release differs.
    opcode = 0;
    loaded_count = 0;
    got = 0;
    last_loaded = 0;
    SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
    reset_pipeline_state();
    if (g_pipeline_lookahead_valid == 1) {
        SHCASM_COPY_RECORD(&next_rec, &g_pipeline_lookahead_record);
        got = &next_rec;
        SHCASM_COPY_RECORD(&g_pipeline_lookahead_record, &g_zero_record);
        g_pipeline_lookahead_valid = 0;
    } else {
        got = read_next_backend_record(&next_rec, 1);
    }
    while (got != 0 && IS_LABEL(next_rec.opcode & 0xff) &&
           loaded_count < SHCASM_PIPELINE_WINDOW_SIZE) {
        SHCASM_COPY_RECORD(&g_pipeline_window[loaded_count].rec, &next_rec);
        CLEAR_ISSUE_GROUP(g_pipeline_window[loaded_count]);
        SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
        last_loaded = &g_pipeline_window[loaded_count].rec;
        loaded_count = (short)(loaded_count + 1);
        got = read_next_backend_record(&next_rec, 1);
    }
    for (opcode = (short)(next_rec.opcode & 0xff);
         got != 0 && !ENDS_BLOCK(opcode) && opcode != SHC_OP_CASEJMP &&
         opcode != SHC_OP_ASM && !IS_LABEL(opcode) &&
         loaded_count < SHCASM_PIPELINE_WINDOW_SIZE;
         got = read_next_backend_record(&next_rec, 1),
        opcode = (short)(next_rec.opcode & 0xff)) {
        SHCASM_COPY_RECORD(&g_pipeline_window[loaded_count].rec, &next_rec);
        SET_ISSUE_GROUP(g_pipeline_window[loaded_count], next_rec, format);
        SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
        last_loaded = &g_pipeline_window[loaded_count].rec;
        loaded_count = (short)(loaded_count + 1);
    }
    if (got != 0 &&
        (IS_BRANCH(opcode) || opcode == SHC_OP_ASM ||
         IS_CALL_OR_RETURN(opcode)) &&
        loaded_count < SHCASM_PIPELINE_WINDOW_SIZE) {
        SHCASM_COPY_RECORD(&g_pipeline_window[loaded_count].rec, &next_rec);
        SET_ISSUE_GROUP(g_pipeline_window[loaded_count], next_rec, format);
        SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
        last_loaded = &g_pipeline_window[loaded_count].rec;
        loaded_count = (short)(loaded_count + 1);
        if (read_next_backend_record(&g_pipeline_lookahead_record, 1) != 0) {
            g_pipeline_lookahead_valid = 1;
        } else {
            SHCASM_COPY_RECORD(&g_pipeline_lookahead_record, &g_zero_record);
        }
    } else if (loaded_count < SHCASM_PIPELINE_WINDOW_SIZE &&
               opcode == SHC_OP_CASEJMP) {
        SHCASM_COPY_RECORD(&g_pipeline_window[loaded_count].rec, &next_rec);
        SHCASM_COPY_RECORD(&next_rec, &g_zero_record);
        last_loaded = &g_pipeline_window[loaded_count].rec;
        loaded_count = (short)(loaded_count + 1);
        g_pipeline_window_ended_at_c_jmp = 1;
    } else if (got != 0) {
        SHCASM_COPY_RECORD(&g_pipeline_lookahead_record, &next_rec);
        g_pipeline_lookahead_valid = 1;
    }
    if (loaded_count != 0) {
        g_pipeline_window_last_index = loaded_count - 1;
        compute_pipeline_operand_masks();
        compute_pipeline_opcode_masks_and_flags();
    }
    return loaded_count != 0 ? last_loaded : 0;
}

#define STEPS_REGISTER(ea)                                                     \
    (SHCASM_EA_MODE(ea) == SHC_EA_PREDEC ||                                    \
     SHCASM_EA_MODE(ea) == SHC_EA_POSTINC)

void SHC_CDECL compute_pipeline_operand_masks(void)
{
    unsigned int reads[2];
    unsigned int write_regs[2];
    short index;
    int unused_7;
    int last;
    short memory_read;
    int unused;
    short opcode;
    shcasm_inst_record *inst_rec;

    // R26's and R28's frames have room for these two.
    (void)unused;
    (void)unused_7;
    last = g_pipeline_window_last_index;
    for (index = 0; index <= last; index++) {
        memory_read = 0;
        reads[0] = reads[1] = write_regs[0] = write_regs[1] = 0;
        inst_rec = &g_pipeline_window[index].rec;
        opcode = (short)(inst_rec->opcode & 0xff);
        switch (g_pipeline_op_read_operands[opcode]) {
        case 2:
            accumulate_operand_register_mask(reads, inst_rec->u2.op2);
            if (SHCASM_IN_MEMORY(inst_rec->u2.op2)) {
                memory_read = 1;
                if (STEPS_REGISTER(inst_rec->u2.op2)) {
                    write_regs[0] |= reads[0];
                    write_regs[1] |= reads[1];
                }
            }
            // fall through
        case 1:
            accumulate_operand_register_mask(reads, inst_rec->u1.op1);
            if (SHCASM_IN_MEMORY(inst_rec->u1.op1) && opcode != SHC_OP_MOVA) {
                memory_read = 1;
                if (STEPS_REGISTER(inst_rec->u1.op1)) {
                    write_regs[0] |= reads[0];
                    write_regs[1] |= reads[1];
                }
                if (SHCASM_EA_MODE(inst_rec->u1.op1) == SHC_EA_PC_REL) {
                    memory_read = 0;
                }
            }
            break;
        }
        if (opcode == SHC_OP_FMAC) {
            reads[0] |= g_register_bit_masks[SHC_REG_FR0];
        }
        g_pipeline_window[index].use_mask[0] |= reads[0];
        g_pipeline_window[index].use_mask[1] |= reads[1];
        g_pipeline_window[index].def_mask[0] |= write_regs[0];
        g_pipeline_window[index].def_mask[1] |= write_regs[1];
        if (memory_read != 0) {
            SET_ENTRY_FLAG(index, SHCASM_PIPELINE_MEMORY_READ);
        }
    }
}

// An instruction that no other may cross. R10 adds the SH-4 opcodes that
// have no masks of their own, and LDS to FPSCR.
#if SHC_RELEASE == 5010
#define IS_UNMASKED_FPU(opcode)                                                \
    ((opcode) == SHC_OP_FCNVDS || (opcode) == SHC_OP_FCNVSD ||                 \
     (opcode) == SHC_OP_FIPR || (opcode) == SHC_OP_FTRV ||                     \
     (opcode) == SHC_OP_FRCHG || (opcode) == SHC_OP_FSCHG ||                   \
     (opcode) == SHC_OP_FSCA || (opcode) == SHC_OP_FSRRA)
#define LOADS_FPSCR(rec, opcode)                                               \
    ((opcode) == SHC_OP_LDS && ((rec)->u2.op2->reg & 0xff) == SHC_REG_FPSCR)
#else
#define IS_UNMASKED_FPU(opcode) 0
#define LOADS_FPSCR(rec, opcode) 0
#endif
#if defined(SHC_SATURN) || defined(SHC_SF3)
#define BARRIER_FLAGS(rec)                                                     \
    (SHCASM_VOLATILE_FENCE(rec) || SHCASM_SIDE_ORDER_FENCE(rec))
#else
#define BARRIER_FLAGS(rec) ((rec)->flags & SHCASM_SCHEDULE_BARRIER)
#endif
#define IS_BARRIER(rec, opcode)                                                \
    ((opcode) == SHC_OP_SLEEP || (opcode) == SHC_OP_TAS ||                     \
     (opcode) == SHC_OP_PREF || (opcode) == SHC_OP_CASEJMP ||                  \
     (opcode) == SHC_OP_ASM || IS_UNMASKED_FPU(opcode) ||                      \
     BARRIER_FLAGS(rec) || LOADS_FPSCR(rec, opcode) ||                         \
     ((opcode) == SHC_OP_LDC && (((rec)->u2.op2->reg & 0xff) == SHC_REG_SR ||  \
                                 ((rec)->u2.op2->reg & 0xff) == SHC_REG_VBR)))

void SHC_CDECL compute_pipeline_opcode_masks_and_flags(void)
{
    int unused_6;
    unsigned int write_regs[2];
    int last;
    short memory_read;
    short memory_write;
    short opcode;
    int unused_7;
    short index;
    int unused_5;
    unsigned int reads[2];
    shcasm_inst_record *inst_rec;

    // R26's and R28's frames have room for these three.
    (void)unused_5;
    (void)unused_6;
    (void)unused_7;
    last = g_pipeline_window_last_index;
    for (index = 0; index <= last; index++) {
        memory_read = memory_write = 0;
        reads[0] = reads[1] = write_regs[0] = write_regs[1] = 0;
        inst_rec = &g_pipeline_window[index].rec;
        opcode = (short)(inst_rec->opcode & 0xff);
        switch (g_pipeline_op_written_operand[opcode]) {
        case 1:
            if (SHCASM_IN_MEMORY(inst_rec->u1.op1)) {
                memory_write = 1;
                accumulate_operand_register_mask(reads, inst_rec->u1.op1);
                if (STEPS_REGISTER(inst_rec->u1.op1)) {
                    write_regs[0] |= reads[0];
                    write_regs[1] |= reads[1];
                }
            } else {
                accumulate_operand_register_mask(write_regs, inst_rec->u1.op1);
            }
            break;
        case 2:
            if (SHCASM_IN_MEMORY(inst_rec->u2.op2)) {
                memory_write = 1;
                accumulate_operand_register_mask(reads, inst_rec->u2.op2);
                if (STEPS_REGISTER(inst_rec->u2.op2)) {
                    write_regs[0] |= reads[0];
                    write_regs[1] |= reads[1];
                }
            } else {
                accumulate_operand_register_mask(write_regs, inst_rec->u2.op2);
            }
            break;
        }
        if (opcode == SHC_OP_MUL || opcode == SHC_OP_MULS ||
            opcode == SHC_OP_MULU || opcode == SHC_OP_MAC ||
            opcode == SHC_OP_CLRMAC) {
            write_regs[1] |= SPECIAL_BIT(SHC_REG_MACL);
            write_regs[1] |= SPECIAL_BIT(SHC_REG_MACH);
        }
        if (IS_BARRIER(inst_rec, opcode)) {
            write_regs[0] = write_regs[1] = ALL_REGISTERS;
            memory_write = 1;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (SHCASM_VOLATILE_ORDERS(inst_rec)) {
            memory_write = 1;
        }
#endif
        if (g_pipeline_op_t_bit_use[opcode] & SHCASM_PIPELINE_WRITES_T) {
            write_regs[1] |= SPECIAL_BIT(SHC_REG_SR);
        }
        if (g_pipeline_op_t_bit_use[opcode] & SHCASM_PIPELINE_READS_T) {
            reads[1] |= SPECIAL_BIT(SHC_REG_SR);
        }
        if (g_pipeline_op_fpu_flags[opcode] & SHCASM_PIPELINE_WRITES_FPUL) {
            write_regs[1] |= SPECIAL_BIT(SHC_REG_FPUL);
#if SHC_RELEASE == 5010
            write_regs[1] |= SPECIAL_BIT(SHC_REG_FPSCR);
#endif
        }
        g_pipeline_window[index].use_mask[0] |= reads[0];
        g_pipeline_window[index].use_mask[1] |= reads[1];
        g_pipeline_window[index].def_mask[0] |= write_regs[0];
        g_pipeline_window[index].def_mask[1] |= write_regs[1];
        // No access to memory may cross a write of R15, which moves the stack.
        // A pop writes R15 through the operand it reads, which this test
        // doesn't see. In R10 an entry that writes DR0 to XMTRX passes it too,
        // since every register's bit is set.
        if (write_regs[0] & g_register_bit_masks[SHC_REG_SP]) {
            SET_ENTRY_FLAG(index, SHCASM_PIPELINE_MEMORY_WRITE);
        }
        // Nothing here sets memory_read, so this never holds.
        if (memory_read != 0) {
            SET_ENTRY_FLAG(index, SHCASM_PIPELINE_MEMORY_READ);
        }
        if (memory_write != 0) {
            SET_ENTRY_FLAG(index, SHCASM_PIPELINE_MEMORY_WRITE);
        }
    }
}

#define HAS_INDEX(ea)                                                          \
    (SHCASM_EA_MODE(ea) == SHC_EA_INDEXED ||                                   \
     SHCASM_EA_MODE(ea) == SHC_EA_GBR_INDEXED)

// R26 and R28 don't reduce a special register's index into
// g_register_bit_masks. SR and the registers after it read the words past the
// table, where g_output_channels lies.
#if defined(SHC_SATURN) || defined(SHC_SF3)
#define SECOND_WORD_BIT(reg)                                                   \
    (shcasm_specreg_enabled()                                                  \
         ? REGISTER_BIT((reg) - SPECIAL_REGISTER_GAP)                          \
         : g_register_bit_masks[(reg) - SPECIAL_REGISTER_GAP])
#elif SHC_RELEASE == 5026 || SHC_RELEASE == 5028
#define SECOND_WORD_BIT(reg) g_register_bit_masks[(reg) - SPECIAL_REGISTER_GAP]
#else
#define SECOND_WORD_BIT(reg) REGISTER_BIT((reg) - SPECIAL_REGISTER_GAP)
#endif

void SHC_CDECL accumulate_operand_register_mask(unsigned int *mask,
                                                shcasm_ea_operand *op)
{
#if SHC_RELEASE == 5010
    unsigned char reg;
#endif

    if (op == 0 || SHCASM_EA_MODE(op) == SHC_EA_IMMEDIATE) {
        return;
    }
#if SHC_RELEASE == 5010
    reg = (unsigned char)op->reg;
#if !defined(_MSC_VER)
    // For these the original indexes outside mask or g_register_bit_masks.
    if (reg > 128 ||
        (HAS_INDEX(op) && (unsigned char)op->index_reg >= 2 * WORD_BITS)) {
        mask[0] = mask[1] = ALL_REGISTERS;
        return;
    }
#endif
    if (reg >= SHC_REG_DR0 && reg <= SHC_REG_XMTRX) {
        mask[0] = mask[1] = ALL_REGISTERS;
        return;
    }
    if (reg > SHC_REG_XMTRX) {
        reg = (unsigned char)(reg - SPECIAL_REGISTER_GAP);
    }
    mask[reg / WORD_BITS] |= REGISTER_BIT(reg);
    if (HAS_INDEX(op)) {
        mask[op->index_reg / WORD_BITS] |= REGISTER_BIT(op->index_reg);
    }
#else
#if !defined(_MSC_VER)
    // For these the original indexes before g_register_bit_masks.
    if ((SHCASM_EA_REG(op) > SHC_REG_FR15 &&
         SHCASM_EA_REG(op) < SPECIAL_REGISTER_GAP) ||
        (HAS_INDEX(op) &&
         (op->index_reg < 0 || (op->index_reg > SHC_REG_FR15 &&
                                op->index_reg < SPECIAL_REGISTER_GAP)))) {
        mask[0] = mask[1] = ALL_REGISTERS;
        return;
    }
#endif
    if (SHCASM_EA_REG(op) <= SHC_REG_FR15) {
        mask[0] |= g_register_bit_masks[SHCASM_EA_REG(op)];
    } else {
        mask[1] |= SECOND_WORD_BIT(SHCASM_EA_REG(op));
    }
    if (HAS_INDEX(op)) {
        if (op->index_reg <= SHC_REG_FR15) {
            mask[0] |= g_register_bit_masks[(int)op->index_reg];
        } else {
            mask[1] |= SECOND_WORD_BIT((int)op->index_reg);
        }
    }
#endif
    return; // R26's and R28's originals have the jump that this makes.
}

void SHC_CDECL reset_pipeline_state(void)
{
    short index;

#if defined(SHC_SATURN) || defined(SHC_SF3)
    SHCASM_READY_WAVE_RESET();
#endif
    g_pipeline_first_scheduled = SHCASM_PIPELINE_UNSCHEDULED;
    g_pipeline_last_scheduled = SHCASM_PIPELINE_UNSCHEDULED;
    g_pipeline_input_exhausted = g_pipeline_end_of_stream = 0;
    g_pipeline_window_ends_block = g_pipeline_reload_pending = 0;
    g_pipeline_window_last_index = -1;
    g_pipeline_hold = 0;
    g_pipeline_edge_count = 0;
    g_pipeline_drained_count = 0;
    g_pipeline_load_result_regs[0] = g_pipeline_load_result_regs[1] = 0;
    for (index = 0; index < SHCASM_PIPELINE_WINDOW_SIZE; index++) {
        CLEAR_ENTRY(index);
    }
}

void SHC_CDECL mark_pipeline_tail_barrier(void)
{
    int unused_local;
    short last;
    short opcode;

    (void)unused_local; // R26's and R28's frames have room for it.
    last = (short)g_pipeline_window_last_index;
    if (last == 0) {
        return;
    }
    opcode = (short)ENTRY_OPCODE(last);
    if (IS_BRANCH(opcode) || opcode == SHC_OP_ASM ||
        IS_CALL_OR_RETURN(opcode)) {
        g_pipeline_window[last].def_mask[0] = ALL_REGISTERS;
        g_pipeline_window[last].def_mask[1] = ALL_REGISTERS;
        SET_ENTRY_FLAG(last, SHCASM_PIPELINE_MEMORY_WRITE);
    }
}

#define HOLDS_REGISTER(mask, reg)                                              \
    ((mask)[(reg) / WORD_BITS] & REGISTER_BIT(reg))
#define READS_MEMORY(index) ((g_pipeline_window[index].flags >> 15) & 1)
#define WRITES_MEMORY(index) ((g_pipeline_window[index].flags >> 14) & 1)

void SHC_CDECL build_pipeline_dependency_graph(void)
{
    short prior;
    short register_index;
    unsigned int mask[2];
    short index;

    // The originals clear mask first. Without that, R26 and R28 are 13 bytes
    // shorter and VC6's code 5 bytes shorter.
    mask[0] = mask[1] = 0;
    g_pipeline_edge_count = 0;
    for (index = (short)g_pipeline_window_last_index; index >= 0; index--) {
        mask[0] = g_pipeline_window[index].def_mask[0] |
                  g_pipeline_window[index].use_mask[0];
        mask[1] = g_pipeline_window[index].def_mask[1] |
                  g_pipeline_window[index].use_mask[1];
        for (register_index = 0; register_index < TRACKED_REGISTERS;
             register_index++) {
            if (HOLDS_REGISTER(mask, register_index)) {
                for (prior = (short)(index - 1);
                     prior >= 0 &&
                     !HOLDS_REGISTER(g_pipeline_window[prior].def_mask,
                                     register_index);
                     prior--) {
                }
                if (prior >= 0) {
                    add_pipeline_dependency_edge(prior, index);
                }
            }
        }
        mask[0] = g_pipeline_window[index].def_mask[0];
        mask[1] = g_pipeline_window[index].def_mask[1];
        for (register_index = 0; register_index < TRACKED_REGISTERS;
             register_index++) {
            if (HOLDS_REGISTER(mask, register_index)) {
                for (prior = (short)(index - 1); prior >= 0; prior--) {
                    if (HOLDS_REGISTER(g_pipeline_window[prior].use_mask,
                                       register_index)) {
                        add_pipeline_dependency_edge(prior, index);
                    }
                }
            }
        }
        if (READS_MEMORY(index) || WRITES_MEMORY(index)) {
            for (prior = (short)(index - 1);
                 prior >= 0 && !WRITES_MEMORY(prior); prior--) {
            }
            if (prior >= 0) {
                add_pipeline_dependency_edge(prior, index);
            }
        }
        if (WRITES_MEMORY(index)) {
            for (prior = (short)(index - 1); prior >= 0; prior--) {
                if (READS_MEMORY(prior)) {
                    add_pipeline_dependency_edge(prior, index);
                }
            }
        }
    }
}

void SHC_CDECL add_pipeline_dependency_edge(short from_index, short to_index)
{
    short edge;
    short found;

    if (from_index >= 0 &&
        g_pipeline_edge_count <= SHCASM_PIPELINE_EDGE_COUNT - 1) {
        found = 0;
        for (edge = g_pipeline_window[from_index].first_edge; edge != -1;
             edge = g_pipeline_edges[edge].next) {
            if (to_index == g_pipeline_edges[edge].target) {
                found = 1;
                break;
            }
        }
        if (found == 0) {
            if (g_pipeline_window[from_index].first_edge == -1) {
                g_pipeline_window[from_index].first_edge =
                    (short)g_pipeline_edge_count;
            } else {
                for (edge = g_pipeline_window[from_index].first_edge;
                     g_pipeline_edges[edge].next != -1;
                     edge = g_pipeline_edges[edge].next) {
                }
                g_pipeline_edges[edge].next = (short)g_pipeline_edge_count;
            }
            g_pipeline_edges[g_pipeline_edge_count].target = (short)to_index;
            g_pipeline_edges[g_pipeline_edge_count].next = -1;
            g_pipeline_window[to_index].pred_count =
                (short)(g_pipeline_window[to_index].pred_count + 1);
            g_pipeline_edge_count++;
        }
    }
}

#define IS_READY(index)                                                        \
    (g_pipeline_window[index].pred_count == 0 &&                               \
     g_pipeline_window[index].next_sched == SHCASM_PIPELINE_UNSCHEDULED &&     \
     g_pipeline_window[index].rec.opcode != 0)

void SHC_CDECL schedule_pipeline_window(void)
{
    short last;
    short prior_blocked;
    int index;
    short blocked;
#if defined(SHC_SATURN) || defined(SHC_SF3)
    int position;
#endif

    // Scheduling one entry can let in another that was refused. So the passes
    // repeat until the number refused stops changing. Both counts are one more
    // than that number.
    last = (short)g_pipeline_window_last_index;
#if defined(SHC_SATURN) || defined(SHC_SF3)
    SHCASM_READY_WAVE_PREPARE(last);
    prior_blocked = 0;
    blocked = 1;
    while (prior_blocked != blocked) {
        prior_blocked = blocked;
        blocked = 1;
        for (position = 0; position < SHCASM_READY_WAVE_COUNT(last);
             position++) {
            index = SHCASM_READY_WAVE_INDEX(position);
            if (IS_READY(index)) {
                if (shcasm_sched_can_issue(index)) {
                    commit_scheduled_pipeline_entry(index);
                } else {
                    blocked++;
                }
            }
        }
    }
    if (g_pipeline_last_scheduled == SHCASM_PIPELINE_UNSCHEDULED &&
        shcasm_mul_force_pick(last)) {
        return;
    }
    if (g_pipeline_last_scheduled == SHCASM_PIPELINE_UNSCHEDULED) {
        for (position = 0; position < SHCASM_READY_WAVE_COUNT(last);
             position++) {
            index = SHCASM_READY_WAVE_INDEX(position);
            if (IS_READY(index)) {
                commit_scheduled_pipeline_entry(index);
                break;
            }
        }
    }
#else
    prior_blocked = 0;
    blocked = 1;
    while (prior_blocked != blocked) {
        prior_blocked = blocked;
        blocked = 1;
        for (index = 0; index <= last; index++) {
            if (IS_READY(index)) {
                if (can_schedule_pipeline_entry_now(index)) {
                    commit_scheduled_pipeline_entry(index);
                } else {
                    blocked++;
                }
            }
        }
    }
    if (g_pipeline_last_scheduled == SHCASM_PIPELINE_UNSCHEDULED) {
        for (index = 0; index <= last; index++) {
            if (IS_READY(index)) {
                commit_scheduled_pipeline_entry(index);
                break;
            }
        }
    }
#endif
}

int SHC_CDECL pipeline_entry_uses_memory_stage(int index)
{
    int uses;

    uses = 0;
    if (ENTRY_OPCODE(index) == SHC_OP_MUL ||
        ENTRY_OPCODE(index) == SHC_OP_MULS ||
        ENTRY_OPCODE(index) == SHC_OP_MULU) {
        uses = 1;
    }
    if (ENTRY_OP1(index) != 0 && SHCASM_IN_MEMORY(ENTRY_OP1(index))) {
        uses = 1;
    }
    if (ENTRY_OP2(index) != 0 && SHCASM_IN_MEMORY(ENTRY_OP2(index))) {
        uses = 1;
    }
    return uses;
}

#define IS_MAC_REGISTER(ea)                                                    \
    ((ea)->reg == SHC_REG_MACH || (ea)->reg == SHC_REG_MACL)

int SHC_CDECL can_schedule_pipeline_entry_now(int index)
{
#if SHC_RELEASE == 5010
    if (g_request->extra_assembler & SHCASM_R10_SCHEDULE_BY_GROUP) {
        if (g_pipeline_window[index].issue_group ==
                g_pipeline_last_issue_group &&
            g_pipeline_last_issue_group != -1) {
            return 0;
        }
        return 1;
    }
#endif
    // An entry waits for a result that it reads or writes, unless it is an FPU
    // instruction with op2 in memory.
    if (((g_pipeline_window[index].use_mask[0] |
          g_pipeline_window[index].def_mask[0]) &
         g_pipeline_load_result_regs[0]) ||
        ((g_pipeline_window[index].use_mask[1] |
          g_pipeline_window[index].def_mask[1]) &
         g_pipeline_load_result_regs[1])) {
        if (!IS_FPU(ENTRY_OPCODE(index)) || ENTRY_OP2(index) == 0 ||
            !SHCASM_IN_MEMORY(ENTRY_OP2(index))) {
            return 0;
        }
    }
    if (g_pipeline_mac_busy != 0) {
        if (ENTRY_OPCODE(index) == SHC_OP_MUL ||
            ENTRY_OPCODE(index) == SHC_OP_MULS ||
            ENTRY_OPCODE(index) == SHC_OP_MULU ||
            ENTRY_OPCODE(index) == SHC_OP_MAC) {
            return 0;
        } else if (ENTRY_OPCODE(index) == SHC_OP_LDS &&
                   IS_MAC_REGISTER(ENTRY_OP2(index))) {
            return 0;
        } else if (ENTRY_OPCODE(index) == SHC_OP_STS &&
                   IS_MAC_REGISTER(ENTRY_OP1(index))) {
            return 0;
        }
    }
    if ((g_pipeline_fdiv_busy != 0 || g_pipeline_fsqrt_busy != 0) &&
        IS_FPU(ENTRY_OPCODE(index))) {
        return 0;
    }
    // An entry that uses the memory stage goes at a multiple of 4, and any
    // other goes 2 past one. A label, CASEJMP or ASM goes anywhere.
    if (ENTRY_OPCODE(index) != SHC_OP_FLABEL &&
        ENTRY_OPCODE(index) != SHC_OP_LABEL &&
        ENTRY_OPCODE(index) != SHC_OP_CLABEL &&
        ENTRY_OPCODE(index) != SHC_OP_DLABEL &&
        ENTRY_OPCODE(index) != SHC_OP_CASEJMP &&
        ENTRY_OPCODE(index) != SHC_OP_ASM) {
        if ((g_pipeline_code_offset % 4 != 0 &&
             pipeline_entry_uses_memory_stage(index)) ||
            (g_pipeline_code_offset % 4 == 0 &&
             !pipeline_entry_uses_memory_stage(index))) {
            return 0;
        }
    }
    return 1;
}

void SHC_CDECL release_pipeline_entry_successors(short index)
{
    short successor;
    short link;

    // The loop makes this test itself. R26 and R28 make it twice, and without
    // the if they are 24 bytes shorter.
    if (g_pipeline_window[index].first_edge != -1) {
        for (link = g_pipeline_window[index].first_edge; link != -1;
             link = g_pipeline_edges[link].next) {
            successor = g_pipeline_edges[link].target;
            g_pipeline_window[successor].pred_count =
                (short)(g_pipeline_window[successor].pred_count - 1);
            if (g_pipeline_window[successor].pred_count < 0) {
                report_message_at_source_line(
                    g_pipeline_window[successor].rec.file_no,
                    g_pipeline_window[successor].rec.line_no,
                    SHCASM_MSG_PRED_COUNT_NEGATIVE, 0, 0);
            }
        }
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    SHCASM_READY_WAVE_PROMOTE(index);
#endif
}

void SHC_CDECL clear_pipeline_entry_and_dependencies(short index)
{
    short edge;
    short next_edge;

    for (edge = g_pipeline_window[index].first_edge; edge != -1;
         edge = next_edge) {
        g_pipeline_edges[edge].target = -1;
        next_edge = g_pipeline_edges[edge].next;
        g_pipeline_edges[edge].next = -1;
    }
    CLEAR_ENTRY(index);
}

void SHC_CDECL commit_scheduled_pipeline_entry(int index)
{
    short opcode;

    if (g_pipeline_last_scheduled == SHCASM_PIPELINE_UNSCHEDULED) {
        g_pipeline_first_scheduled = index;
    } else {
        g_pipeline_window[g_pipeline_last_scheduled].next_sched = (short)index;
    }
    g_pipeline_last_scheduled = index;
    g_pipeline_window[index].next_sched = SHCASM_PIPELINE_LIST_END;
    opcode = (short)ENTRY_OPCODE(index);
    if (IS_LABEL(opcode)) {
        g_pipeline_code_offset =
            (char)find_symbol_by_id(g_pipeline_window[index].rec.u1.label_id)
                ->addr.value;
        g_pipeline_mac_busy = 0;
        g_pipeline_fdiv_busy = 0;
        g_pipeline_fsqrt_busy = 0;
        g_pipeline_load_result_regs[0] = g_pipeline_load_result_regs[1] = 0;
        SET_LAST_ISSUE_GROUP(-1);
        return;
    } else if (opcode == SHC_OP_BRA || opcode == SHC_OP_BSR ||
               opcode == SHC_OP_JMP || opcode == SHC_OP_JSR ||
               opcode == SHC_OP_RTS || opcode == SHC_OP_BT_S ||
               opcode == SHC_OP_BF_S || opcode == SHC_OP_BSRF ||
               opcode == SHC_OP_BRAF || opcode == SHC_OP_RTE ||
               opcode == SHC_OP_TRAPA) {
        // The delay slot counts too. TRAPA has none but also adds 4.
        g_pipeline_code_offset = (char)(g_pipeline_code_offset + 4);
    } else if (opcode == SHC_OP_ASM) {
        // Only the remainder by 4 counts, and .ALIGN 4 follows the block. So
        // its size isn't added.
        if (g_pipeline_code_offset % 4 != 0) {
            g_pipeline_code_offset = (char)(g_pipeline_code_offset + 2);
        } else {
            // R26 and R28 have the jump that an empty else makes.
        }
        return;
    } else if (opcode == SHC_OP_CASEJMP) {
        return;
    } else {
        g_pipeline_code_offset = (char)(g_pipeline_code_offset + 2);
    }
    if (opcode == SHC_OP_MUL || opcode == SHC_OP_MULS ||
        opcode == SHC_OP_MULU || opcode == SHC_OP_MAC) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        g_pipeline_mac_busy = (char)shcasm_mul_busy_count();
#else
        g_pipeline_mac_busy = MAC_BUSY_INSTRUCTIONS;
#endif
    } else if (opcode == SHC_OP_LDS && IS_MAC_REGISTER(ENTRY_OP2(index))) {
        g_pipeline_mac_busy = 0;
    } else if (opcode == SHC_OP_STS && IS_MAC_REGISTER(ENTRY_OP1(index))) {
        g_pipeline_mac_busy = 0;
    } else if (g_pipeline_mac_busy != 0) {
        g_pipeline_mac_busy--;
    }
    if (opcode == SHC_OP_FDIV) {
        g_pipeline_fdiv_busy = FDIV_BUSY_INSTRUCTIONS;
        g_pipeline_fsqrt_busy = 0;
    } else if (opcode == SHC_OP_FSQRT) {
        g_pipeline_fsqrt_busy = FSQRT_BUSY_INSTRUCTIONS;
        g_pipeline_fdiv_busy = 0;
    } else if (IS_FPU(opcode)) {
        g_pipeline_fdiv_busy = 0;
        g_pipeline_fsqrt_busy = 0;
    } else {
        if (g_pipeline_fdiv_busy != 0) {
            g_pipeline_fdiv_busy--;
        }
        if (g_pipeline_fsqrt_busy != 0) {
            g_pipeline_fsqrt_busy--;
        }
    }
    if ((ENTRY_OP1(index) != 0 && SHCASM_IN_MEMORY(ENTRY_OP1(index))) ||
        IS_FPU(opcode)) {
        g_pipeline_load_result_regs[0] = g_pipeline_window[index].def_mask[0];
        g_pipeline_load_result_regs[1] = g_pipeline_window[index].def_mask[1];
    } else {
        g_pipeline_load_result_regs[0] = g_pipeline_load_result_regs[1] = 0;
    }
    SET_LAST_ISSUE_GROUP((signed char)g_pipeline_window[index].issue_group);
}

void SHC_CDECL refill_pipeline_when_drained(void)
{
    // The second test compares g_pipeline_first_scheduled with
    // g_pipeline_last_scheduled, which is SHCASM_PIPELINE_UNSCHEDULED here.
    // With the constant in its place, VC4's releases are 1 to 4 bytes shorter.
    // VC6 takes either.
    if (g_pipeline_last_scheduled == SHCASM_PIPELINE_UNSCHEDULED &&
        g_pipeline_first_scheduled == g_pipeline_last_scheduled &&
        g_pipeline_hold == 0) {
        if (g_pipeline_window_ends_block == 1) {
            g_pipeline_reload_pending = 1;
        }
        if (g_pipeline_input_exhausted == 1) {
            g_pipeline_end_of_stream = 1;
        }
        if (g_pipeline_window_ends_block == 0 &&
            g_pipeline_input_exhausted == 0) {
            pipeline();
        }
    }
}

void SHC_CDECL dump_pipeline_table(void)
{
    int edge;
    int index;

    for (index = 0; index <= g_pipeline_window_last_index; index++) {
        stock_printf(g_str_pipe_tbl, index,
                     g_pipeline_opcode_name_table[ENTRY_OPCODE(index)],
                     g_pipeline_window[index].use_mask[0],
                     g_pipeline_window[index].use_mask[1],
                     g_pipeline_window[index].def_mask[0],
                     g_pipeline_window[index].def_mask[1],
                     g_pipeline_window[index].flags);
        stock_printf(g_str_pipe_flags, g_pipeline_window[index].flags & 0xffff,
                     g_pipeline_window[index].pred_count,
                     g_pipeline_window[index].next_sched);
        stock_printf(g_str_pipe_depend);
        edge = g_pipeline_window[index].first_edge;
        if (edge == -1) {
            stock_printf(g_str_pipe_non);
        } else {
            stock_printf(g_str_pipe_fmt_first, g_pipeline_edges[edge].target);
            edge = g_pipeline_edges[edge].next;
        }
        for (; edge != -1; edge = g_pipeline_edges[edge].next) {
            stock_printf(g_str_pipe_fmt_next, g_pipeline_edges[edge].target);
        }
        stock_printf(g_str_pipe_nl);
    }
}
