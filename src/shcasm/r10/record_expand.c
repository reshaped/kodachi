// R10's expansions of FADD, FSUB, FMUL and FDIV, and of SHAD and SHLD, which
// -extra=asm asks for. The first four work in two FR registers that they save
// on the stack.

#include "shcasm_queue.h"

// Queue opcode as an instruction that the schedulers move nothing across.
// QUEUE_FIXED_SLOT puts it in the delay slot of the branch queued next.
#define QUEUE_FIXED(rec, opcode, source, destination)                          \
    do {                                                                       \
        BEGIN_ENTRY(rec, opcode, SHC_SIZE_LONG);                               \
        NEXT_ENTRY.u1.op1 = (source);                                          \
        NEXT_ENTRY.u2.op2 = (destination);                                     \
        NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;                           \
        g_expand_write_cnt++;                                                  \
    } while (0)
#define QUEUE_FIXED_SLOT(rec, opcode, source, destination)                     \
    do {                                                                       \
        BEGIN_ENTRY(rec, opcode, SHC_SIZE_LONG);                               \
        NEXT_ENTRY.u1.op1 = (source);                                          \
        NEXT_ENTRY.u2.op2 = (destination);                                     \
        NEXT_ENTRY.flags |= SHCASM_IN_DELAY_SLOT;                              \
        NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;                           \
        g_expand_write_cnt++;                                                  \
    } while (0)

// Queue opcode as a branch to the next label of the spool, and set label to
// that label's number.
#define QUEUE_FIXED_BRANCH(rec, opcode, label)                                 \
    do {                                                                       \
        BEGIN_ENTRY(rec, opcode, SHC_SIZE_LONG);                               \
        READ_SPOOLED_LABEL(spooled_label, &(label));                           \
        NEW_LABEL_REF(target, label);                                          \
        NEXT_ENTRY.u1.op1 = LABEL_EA(target);                                  \
        NEXT_ENTRY.u2.op2 = 0;                                                 \
        NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;                           \
        g_expand_write_cnt++;                                                  \
    } while (0)

void SHC_CDECL expand_fadd_fsub(shcasm_inst_record *rec)
{
    int reg_no;
    char first;
    char second;
    short smaller_label;
    short done_label;
    char spooled_label[2];
    shcasm_label_ref *target;

    // Take the first two of FR0 to FR3 that neither operand names. The operands
    // rule out two at most, so each loop finds one.
#if !defined(_MSC_VER)
    first = SHC_REG_FR2;
    second = SHC_REG_FR3;
#endif
    for (reg_no = SHC_REG_FR0; reg_no < SHC_REG_FR3; reg_no++) {
        if (rec->u1.op1->reg != reg_no && rec->u2.op2->reg != reg_no) {
            first = (char)reg_no;
            reg_no++;
            break;
        }
    }
    for (; reg_no <= SHC_REG_FR3; reg_no++) {
        if (rec->u1.op1->reg != reg_no && rec->u2.op2->reg != reg_no) {
            second = (char)reg_no;
            break;
        }
    }

    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(first), PUSH_EA);
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(second), PUSH_EA);
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(rec->u1.op1->reg), REG_EA(first));
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(rec->u2.op2->reg), REG_EA(second));
    QUEUE_FIXED(rec, SHC_OP_FABS, REG_EA(first), 0);
    QUEUE_FIXED(rec, SHC_OP_FABS, REG_EA(second), 0);
    QUEUE_FIXED(rec, SHC_OP_FCMP_GT, REG_EA(second), REG_EA(first));
    QUEUE_FIXED_SLOT(rec, SHC_OP_FMOV, POP_EA, REG_EA(second));
    QUEUE_FIXED_BRANCH(rec, SHC_OP_BF_S, smaller_label);
    QUEUE_FIXED_SLOT(rec, SHCASM_OPCODE(rec), REG_EA(rec->u1.op1->reg),
                     REG_EA(rec->u2.op2->reg));
    QUEUE_FIXED_BRANCH(rec, SHC_OP_BRA, done_label);
    // op1 is no larger, so op2 is the source. FSUB then gives the difference
    // the other way round.
    QUEUE_LABEL(rec, smaller_label);
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(rec->u1.op1->reg), REG_EA(first));
    QUEUE_FIXED(rec, SHCASM_OPCODE(rec), REG_EA(rec->u2.op2->reg),
                REG_EA(first));
    if (SHCASM_OPCODE(rec) == SHC_OP_FSUB) {
        QUEUE_FIXED(rec, SHC_OP_FNEG, REG_EA(first), 0);
    }
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(first), REG_EA(rec->u2.op2->reg));
    QUEUE_LABEL(rec, done_label);
    QUEUE_FIXED(rec, SHC_OP_FMOV, POP_EA, REG_EA(first));
}

void SHC_CDECL expand_shad_shld(shcasm_inst_record *rec)
{
    QUEUE_FIXED(rec, SHC_OP_NOP, 0, 0);
    QUEUE_FIXED(rec, SHCASM_OPCODE(rec), REG_EA(rec->u1.op1->reg),
                REG_EA(rec->u2.op2->reg));
}

void SHC_CDECL expand_fmul_fdiv(shcasm_inst_record *rec)
{
    int reg_no;
    char first;
    char second;
    short done_label;
    char spooled_label[2];
    shcasm_label_ref *target;
    int offset;
    int table_place;

    // Take two registers as expand_fadd_fsub does.
#if !defined(_MSC_VER)
    first = SHC_REG_FR2;
    second = SHC_REG_FR3;
#endif
    for (reg_no = SHC_REG_FR0; reg_no < SHC_REG_FR3; reg_no++) {
        if (rec->u1.op1->reg != reg_no && rec->u2.op2->reg != reg_no) {
            first = (char)reg_no;
            reg_no++;
            break;
        }
    }
    for (; reg_no <= SHC_REG_FR3; reg_no++) {
        if (rec->u1.op1->reg != reg_no && rec->u2.op2->reg != reg_no) {
            second = (char)reg_no;
            break;
        }
    }

    QUEUE_FIXED(rec, SHC_OP_MOV, REG_EA(SHC_REG_R0), PUSH_EA);
    BEGIN_ENTRY(rec, SHC_OP_MOVA, SHC_SIZE_LONG);
    READ_POOL_LABEL(spooled_label);
    ENTER_LITERAL(&g_long_literal_table, SHCASM_FLOAT_SIXTEEN, 0,
                  SHCASM_LITERAL_VALUE);
    table_place =
        find_literal_pool_index(&g_long_literal_table, SHCASM_FLOAT_SIXTEEN, 0);
    offset = LONG_LITERAL_OFFSET(table_place);
    END_POOL_LOAD(target, offset, SHC_REG_R0);

    // first takes sixteen times the result, and second 0.
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(first), PUSH_EA);
    QUEUE_FIXED(rec, SHC_OP_FMOV, INDIRECT_EA(SHC_REG_R0), REG_EA(first));
    QUEUE_FIXED(rec, SHC_OP_FMOV, REG_EA(second), PUSH_EA);
    QUEUE_FIXED(rec, SHC_OP_FMUL, REG_EA(rec->u2.op2->reg), REG_EA(first));
    QUEUE_FIXED(rec, SHC_OP_FLDI0, REG_EA(second), 0);
    QUEUE_FIXED(rec, SHCASM_OPCODE(rec), REG_EA(rec->u1.op1->reg),
                REG_EA(first));
    QUEUE_FIXED(rec, SHC_OP_FCMP_EQ, REG_EA(second), REG_EA(first));
    QUEUE_FIXED(rec, SHC_OP_FMOV, POP_EA, REG_EA(second));
    QUEUE_FIXED(rec, SHCASM_OPCODE(rec), REG_EA(rec->u1.op1->reg),
                REG_EA(rec->u2.op2->reg));
    QUEUE_FIXED(rec, SHC_OP_FMOV, POP_EA, REG_EA(first));
    QUEUE_FIXED_SLOT(rec, SHC_OP_MOV, POP_EA, REG_EA(SHC_REG_R0));
    QUEUE_FIXED_BRANCH(rec, SHC_OP_BF_S, done_label);
    QUEUE_FIXED(rec, SHC_OP_FLDI0, REG_EA(rec->u2.op2->reg), 0);
    QUEUE_LABEL(rec, done_label);
}
