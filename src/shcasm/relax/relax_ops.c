// Size each layout record in pass zero and again in pass one.

#include "shcasm_expand.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"
#if defined(SHC_SF3)
#include "shcasm_v4_rules.h"
#endif

// compute_record_code_size estimates a nested MOVI from a probe, a scratch
// record of size long. From R01 on the estimate depends on the value, so the
// probe takes an operand.
//
// R01's original frees the operand with free_ea_operand, which follows labels.
// relax_enter_record passes a symbol's ID there, so that build reads through
// a bad pointer. The native build frees the operand alone, as R03 does.
#define START_MOVI_PROBE(probe)                                                \
    ((probe).opcode = SHC_OP_MOVI, (probe).flags = SHC_SIZE_LONG,              \
     (probe).flags2 = 0)
#if SHC_RELEASE >= 5101
#define SET_PROBE_VALUE(probe, value, labels)                                  \
    ((probe).u1.op1 =                                                          \
         alloc_ea_operand(SHC_EA_IMMEDIATE, -1, -1, (value), (labels)))
#if SHC_RELEASE == 5101 && defined(_MSC_VER)
#define FREE_PROBE_VALUE(probe) free_ea_operand((probe).u1.op1)
#else
#define FREE_PROBE_VALUE(probe)                                                \
    pool_free((probe).u1.op1, sizeof(*(probe).u1.op1))
#endif
#else
#define SET_PROBE_VALUE(probe, value, labels) ((void)0)
#define FREE_PROBE_VALUE(probe) ((void)0)
#endif

// Take the size that pass has just given nested, the part of rec whose size
// part keeps. Sizing nested has already added its saving to the pass's, so
// rec->size drops by the same bytes. bytes is the size of rec so far.
#define TAKE_NESTED_SIZE(rec, part, nested, bytes)                             \
    ((rec)->size = (char)((rec)->size - ((rec)->part - (nested).size)),        \
     (bytes) = (char)((bytes) + (nested).size), (rec)->part = (nested).size)

// The frame of the function that relax_enter_record or relax_exit_record
// sizes.
#define FRAME g_aux_record_table[func_index]

void SHC_CDECL relax_enter_record(shcasm_relax_record *rec, int pass)
{
    shcasm_inst_record movi_probe;
    shcasm_relax_record nested_movi;
    shcasm_label_ref sp_variable;
    short func_index;
    short func_id;
    char code_length;

    code_length = 0;
#if SHC_RELEASE >= 5103
    if (pass == 0) {
        func_id = g_function_label_pass0;
    } else {
        func_id = g_function_label_pass1;
    }
#else
    if (pass == 0) {
        func_id = g_ofb_current_label;
    } else {
        func_id = g_layout_symbol_labno_pass1;
    }
#endif
    func_index = find_symbol_by_id(func_id)->aux_index;
    if (SHCASM_SWITCHES_STACK(FRAME)) {
        code_length = (char)(code_length + 2); // MOV.L R0,@-R15
        if ((FRAME.flags & SHC_AUX_SP_MASK) == SHC_AUX_SP_SYMBOL &&
            get_symbol_attribute_bits(FRAME.u10.sym_id) != 0) {
            code_length = (char)(code_length + 2); // MOV.L @(disp,GBR),R0
        } else if ((FRAME.flags & SHC_AUX_SP_MASK) == SHC_AUX_SP_ADDRESS &&
                   get_symbol_attribute_bits(FRAME.u10.sym_id) ==
                       SHCASM_SYM_ATTR_G0) {
            // STC GBR,R0 and ADD #disp,R0
            code_length = (char)(code_length + 4);
        } else {
            nested_movi.opcode = SHC_OP_MOVI;
            if (pass == 0) {
                START_MOVI_PROBE(movi_probe);
#if SHC_RELEASE >= 5101
                // The estimate asks only whether labels is null, so the
                // symbol's ID stands in for a label sum.
                if ((FRAME.flags & SHC_AUX_SP_MASK) == SHC_AUX_SP_INTEGER) {
                    SET_PROBE_VALUE(movi_probe, FRAME.u10.int_val, 0);
                } else {
                    SET_PROBE_VALUE(movi_probe, 0,
                                    (shcasm_label_ref *)(long)FRAME.u10.sym_id);
                }
#endif
                rec->sub_size_0 = (char)compute_record_code_size(&movi_probe);
                FREE_PROBE_VALUE(movi_probe);
            }
            nested_movi.size = rec->sub_size_0;
            nested_movi.flags2 = SHC_SIZE_LONG;
            if ((FRAME.flags & SHC_AUX_SP_MASK) == SHC_AUX_SP_INTEGER) {
                nested_movi.value = FRAME.u10.int_val;
                nested_movi.operand.labels = 0;
            } else {
                nested_movi.value = 0;
                sp_variable.next = 0;
                sp_variable.sym1 = FRAME.u10.sym_id;
                sp_variable.sym2 = 0;
                nested_movi.operand.labels = &sp_variable;
            }
            relax_movi_record(&nested_movi, pass);
            TAKE_NESTED_SIZE(rec, sub_size_0, nested_movi, code_length);
            if ((FRAME.flags & SHC_AUX_SP_MASK) == SHC_AUX_SP_SYMBOL) {
                code_length = (char)(code_length + 2); // MOV.L @R0,R0
            }
        }
        // MOV.L R15,@-R0 and MOV R0,R15
        code_length = (char)(code_length + 4);
    }
    code_length = (char)(code_length + count_saved_registers(func_index) * 2);
    if ((FRAME.flags & SHC_AUX_NO_PR_SAVE) == 0) {
        code_length = (char)(code_length + 2); // STS.L PR,@-R15
    }
    // As in compute_record_code_size, R26 and R28 test for 0 first. Without
    // the empty branch they are 5 bytes shorter.
    if (FRAME.frame_size == 0) {
    } else if (FRAME.frame_size <= SHCASM_ADD_IMMEDIATE_LIMIT) {
        code_length = (char)(code_length + 2); // ADD #-frame_size,R15
    } else {
        nested_movi.opcode = SHC_OP_MOVI;
        if (pass == 0) {
            START_MOVI_PROBE(movi_probe);
            SET_PROBE_VALUE(movi_probe, -FRAME.frame_size, 0);
            rec->sub_size_1 = (char)compute_record_code_size(&movi_probe);
            FREE_PROBE_VALUE(movi_probe);
        }
        nested_movi.size = rec->sub_size_1;
        nested_movi.flags2 = SHC_SIZE_LONG;
        nested_movi.value = -FRAME.frame_size;
        nested_movi.operand.labels = 0;
        relax_movi_record(&nested_movi, pass);
        TAKE_NESTED_SIZE(rec, sub_size_1, nested_movi, code_length);
        code_length = (char)(code_length + 2); // ADD R0,R15
    }
    SHCASM_ADD_SHRINK(pass, rec->size - code_length);
    rec->size = code_length;
}

// The bytes that each CASEJMP's pool takes in the layout stream's offsets.
#define SWITCH_POOL_RESERVATION                                                \
    (SHCASM_SWITCH_POOL_BYTES + SHCASM_LONG_ALIGN_PAD)

// An entry of the table is a word where it can hold the offset.
#define WORD_ENTRY_MAX 0x7fff

// From the shift of the value to BRAF's slot: SHLL or SHLL2, MOV, MOVA,
// MOV @(R0,R1),R0, BRAF and a NOP. The entries count from the next address.
#define BRAF_DISPATCH_BYTES 12

void SHC_CDECL relax_switch_jump_record(shcasm_relax_record *rec, int pass)
{
    shcasm_inst_record size_movi;
    int new_pool_bytes;
    short use_word_table;
    int unused_int;
    short branch_base_label_id;
    char new_size;
    shcasm_relax_record *jump_table_record;
    short table_label_id;
    shcasm_label_ref *otherwise_case;
    int last_code_offset;
    int nested_pc;
    int middle_align;
    char number_be[2];
    shcasm_relax_record nested_layout_record;
    shcasm_sym_entry *local_label_symbol;
    char table_tag;
    int last_labno;
    shcasm_sym_entry *last_sym;

    (void)sizeof(unused_int); // R26's and R28's frames have room for it.
    // SHCASM_TAKE_LABEL_NUMBER sets the number before any read, but every
    // original clears it first. Without the store every release differs.
    branch_base_label_id = 0;
    nested_pc = rec->pc;
    if (pass == 0) {
        if (rec->value < -127 || rec->value > 128) {
            START_MOVI_PROBE(size_movi);
            SET_PROBE_VALUE(size_movi, rec->value, 0);
            // One estimate serves both MOVIs. Where the lowest case needs none,
            // the case count's MOVI starts from 0 bytes.
            rec->sub_size_2 = (char)compute_record_code_size(&size_movi);
            rec->sub_size_0 = rec->sub_size_2;
            FREE_PROBE_VALUE(size_movi);
        }
        size_movi.opcode = SHC_OP_JUMPT;
        size_movi.flags = 0;
        rec->sub_size_3 = (char)compute_record_code_size(&size_movi);
    }
    new_size = 0;
    SHCASM_LOWER_PC(rec, pass);
    if (rec->value == 0) {
        // The value counts from 0 already. R26 and R28 test for that first.
        // Without this branch they are 5 bytes shorter.
    } else {
        if (rec->value < -127 || rec->value > 128) {
            nested_layout_record.opcode = SHC_OP_MOVI;
            nested_layout_record.size = rec->sub_size_0;
            nested_pc += rec->sub_size_0;
            nested_layout_record.flags2 = SHC_SIZE_LONG;
            nested_layout_record.value = rec->value;
            nested_layout_record.operand.labels = 0;
            relax_movi_record(&nested_layout_record, pass);
            TAKE_NESTED_SIZE(rec, sub_size_0, nested_layout_record, new_size);
        }
        new_size = (char)(new_size + 2); // ADD #-value,R0 or SUB R1,R0
        nested_pc += 2;
    }
    nested_layout_record.opcode = SHC_OP_MOVI;
    nested_layout_record.size = rec->sub_size_2;
    nested_pc += rec->sub_size_2;
    nested_layout_record.flags2 = SHC_SIZE_LONG;
    nested_layout_record.value = rec->operand.case_count;
    nested_layout_record.operand.labels = 0;
    relax_movi_record(&nested_layout_record, pass);
    TAKE_NESTED_SIZE(rec, sub_size_2, nested_layout_record, new_size);
    new_size = (char)(new_size + 2); // CMP/HS R1,R0
    nested_pc += 2;
    nested_layout_record.opcode = SHC_OP_JUMPT;
    nested_layout_record.size = rec->sub_size_3;
    nested_layout_record.flags = 0;
    // Pass zero leaves this size unset where the default case is in BT's
    // reach, and copies it to flags2 all the same.
    if (pass == 1) {
        nested_layout_record.sub_size_0 = rec->flags2;
    }
    nested_layout_record.pc = nested_pc;
    nested_pc += rec->sub_size_3;
    nested_layout_record.value = 0;
    otherwise_case = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
    otherwise_case->sym1 = rec->default_label;
    otherwise_case->sym2 = 0;
    nested_layout_record.operand.labels = otherwise_case;
    relax_conditional_jump_record(&nested_layout_record, pass);
    rec->flags2 = nested_layout_record.sub_size_0;
    TAKE_NESTED_SIZE(rec, sub_size_3, nested_layout_record, new_size);
    pool_free(otherwise_case, sizeof(shcasm_label_ref));
    if (pass == 0) {
        if (read_file_bytes(g_ofb_input, &table_tag, 1) == -1) {
            report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
        }
        jump_table_record = read_ofb_layout_record(table_tag);
        jump_table_record->operand.word_entries = 0;
    } else {
        jump_table_record = rec->next;
    }
    if (!find_switch_label(g_request, rec->switch_or_pool_size, &last_labno)) {
        report_message_at_source_line(0, 0, SHCASM_MSG_MISSING_SWITCH_ENTRY, 0,
                                      0);
    }
    last_sym = find_symbol_by_id(last_labno);
    if (g_request->cpu == SHCASM_CPU_SH1) {
        last_code_offset = last_sym->addr.value - jump_table_record->pc;
    } else {
        // nested_pc started from rec->pc, before this pass lowered it. Before
        // R08 rec->pc counts again.
#if SHC_RELEASE >= 5108
        last_code_offset =
            last_sym->addr.value - (nested_pc + BRAF_DISPATCH_BYTES);
#else
        last_code_offset =
            last_sym->addr.value - (rec->pc + nested_pc + BRAF_DISPATCH_BYTES);
#endif
    }
#if SHC_RELEASE < 5108
    if (pass == 0) {
        last_code_offset -= g_layout_shrink_pass0;
    } else if (g_layout_symbol_pass0->order < last_sym->order) {
        last_code_offset -= g_layout_shrink_pass1 + g_layout_shrink_pass0;
    } else {
        last_code_offset -= g_layout_shrink_pass1;
    }
#endif
    if (last_code_offset <= WORD_ENTRY_MAX) {
        if (pass == 1) {
            record_size_decision_byte(1);
        }
        use_word_table = 1;
    } else {
        if (pass == 1) {
            record_size_decision_byte(0);
        }
        use_word_table = 0;
    }
    if (g_request->cpu == SHCASM_CPU_SH1) {
        // The shift and the MOV.L of the table's address.
        new_size = (char)(new_size + 4);
        if (use_word_table == 0) {
            new_size = (char)(new_size + 2); // MOV.L @(R0,R1),R0
        } else {
            // MOV.W @(R0,R1),R0 and ADD R1,R0
            new_size = (char)(new_size + 4);
        }
        new_size = (char)(new_size + 4); // JMP @R0 and its slot
    } else {
        new_size = (char)(new_size + BRAF_DISPATCH_BYTES);
    }
    if (pass == 1) {
        if (g_request->cpu != SHCASM_CPU_SH1) {
            SHCASM_TAKE_LABEL_NUMBER(branch_base_label_id);
            local_label_symbol =
                create_symbol_entry(SHC_AS_LABEL, 0, branch_base_label_id);
            local_label_symbol->addr.value = rec->pc + new_size;
            local_label_symbol->section.id = g_layout_section_pass1->kind;
            SHCASM_SPOOL_LABEL_NUMBER(branch_base_label_id, number_be);
        }
        SHCASM_TAKE_LABEL_NUMBER(table_label_id);
        local_label_symbol =
            create_symbol_entry(SHC_AS_LABEL, 0, table_label_id);
        local_label_symbol->section.id = g_layout_section_pass1->kind;
        SHCASM_SPOOL_LABEL_NUMBER(table_label_id, number_be);
    }
    // SH-1 loads the table's address from one more longword.
    if (pass == 0) {
        if (g_request->cpu == SHCASM_CPU_SH1) {
            new_pool_bytes = g_word_literal_table.count * 2 +
                             (g_long_literal_table.count + 1) * 4 +
                             SHCASM_LONG_ALIGN_PAD;
        } else {
            new_pool_bytes = g_word_literal_table.count * 2 +
                             g_long_literal_table.count * 4 +
                             SHCASM_LONG_ALIGN_PAD;
        }
    } else {
        if (g_request->cpu == SHCASM_CPU_SH1 &&
            g_word_literal_table_pass1.count == 0 &&
            g_long_literal_table_pass1.count == 0) {
            SHCASM_TAKE_LABEL_NUMBER(g_literal_pool_label);
            create_symbol_entry(SHCASM_SYM_POOL_LABEL, 0, g_literal_pool_label)
                ->section.id = g_layout_section_pass1->kind;
            SHCASM_SPOOL_LABEL_NUMBER(g_literal_pool_label, number_be);
        }
        if ((g_word_literal_table_pass1.count * 2 + new_size + rec->pc) % 4 !=
            0) {
            middle_align = SHCASM_LONG_ALIGN_PAD;
        } else {
            middle_align = 0;
        }
        if (g_request->cpu == SHCASM_CPU_SH1) {
            new_pool_bytes = (g_long_literal_table_pass1.count + 1) * 4 +
                             g_word_literal_table_pass1.count * 2 +
                             middle_align;
        } else {
            new_pool_bytes = g_word_literal_table_pass1.count * 2 +
                             g_long_literal_table_pass1.count * 4 +
                             middle_align;
        }
        if (g_request->cpu == SHCASM_CPU_SH1 ||
            g_word_literal_table_pass1.count != 0 ||
            g_long_literal_table_pass1.count != 0) {
            find_symbol_by_id(g_literal_pool_label)->addr.value =
                rec->pc + new_size;
            find_symbol_by_id(g_literal_pool_label)->u24.long_pool_addr =
                find_symbol_by_id(g_literal_pool_label)->addr.value +
                g_word_literal_table_pass1.count * 2 + middle_align;
        }
    }
    if (pass == 0) {
        clear_pool_literal_table(&g_word_literal_table);
        clear_pool_literal_table(&g_long_literal_table);
    } else {
        clear_pool_literal_table(&g_word_literal_table_pass1);
        clear_pool_literal_table(&g_long_literal_table_pass1);
    }
    // VC4's originals test pass again here. With the two tests merged,
    // R10 and R32 to R03 are 9 bytes longer. R26 and R28 are 15 bytes
    // shorter. VC6 takes either.
    if (pass == 0) {
        g_layout_shrink_pass0 +=
            rec->size - new_size - new_pool_bytes + SWITCH_POOL_RESERVATION;
    } else {
        g_layout_shrink_pass1 +=
            (rec->size - new_size) + (rec->switch_pool_size - new_pool_bytes);
    }
    rec->size = new_size;
    rec->switch_pool_size = new_pool_bytes;
    resize_case_table_record(jump_table_record, pass, use_word_table);
    if (pass == 1) {
        local_label_symbol->addr.value = jump_table_record->pc;
    }
}

void SHC_CDECL resize_case_table_record(shcasm_relax_record *rec, int pass,
                                        int is_word)
{
    int bytes;

    // R26 and R28 store the 0 first. Without it they are 7 bytes shorter.
    bytes = 0;
    SHCASM_LOWER_PC(rec, pass);
    if (is_word != rec->operand.word_entries) {
        bytes = rec->value / 2;
    } else {
        bytes = rec->value;
    }
    SHCASM_ADD_SHRINK(pass, rec->value - bytes);
    rec->value = bytes;
    rec->operand.word_entries = is_word;
}

void SHC_CDECL relax_exit_record(shcasm_relax_record *rec, int pass)
{
    shcasm_inst_record movi_probe;
    shcasm_relax_record nested_movi;
    int stack_release;
    int unused_index;
    short func_index;
    short func_id;
    char code_length;
    int spare_int;

    // R26's and R28's frames have room for these two.
    (void)sizeof(unused_index);
    (void)sizeof(spare_int);
    code_length = 0;
    SHCASM_LOWER_PC(rec, pass);
    if (pass == 0) {
        func_id = g_function_label_pass0;
    } else {
        func_id = g_function_label_pass1;
    }
    func_index = find_symbol_by_id(func_id)->aux_index;
    stack_release = FRAME.exit_sp_adjust + FRAME.frame_size;
    // As in relax_enter_record, R26 and R28 test for 0 first. Without the
    // empty branch they are 5 bytes shorter.
    if (stack_release == 0) {
    } else if (stack_release < SHCASM_ADD_IMMEDIATE_LIMIT) {
        code_length = (char)(code_length + 2); // ADD #stack_release,R15
    } else {
        nested_movi.opcode = SHC_OP_MOVI;
        if (pass == 0) {
            START_MOVI_PROBE(movi_probe);
            SET_PROBE_VALUE(movi_probe, stack_release, 0);
            rec->sub_size_0 = (char)compute_record_code_size(&movi_probe);
            FREE_PROBE_VALUE(movi_probe);
        }
        nested_movi.size = rec->sub_size_0;
        nested_movi.flags2 = SHC_SIZE_LONG;
        nested_movi.value = stack_release;
        nested_movi.operand.labels = 0;
        relax_movi_record(&nested_movi, pass);
        TAKE_NESTED_SIZE(rec, sub_size_0, nested_movi, code_length);
        code_length = (char)(code_length + 2); // ADD R1,R15
    }
    if ((FRAME.flags & SHC_AUX_NO_PR_SAVE) == 0) {
        code_length = (char)(code_length + 2); // LDS.L @R15+,PR
    }
    code_length = (char)(code_length + count_saved_registers(func_index) * 2);
    if (SHCASM_SWITCHES_STACK(FRAME)) {
        // MOV.L @R15+,R15 and MOV.L @R15+,R0
        code_length = (char)(code_length + 4);
    }
    if ((FRAME.flags & SHC_AUX_INTERRUPT) &&
        (FRAME.flags & SHC_AUX_TRAPA_EXIT)) {
        code_length = (char)(code_length + 2); // TRAPA
    } else {
        code_length = (char)(code_length + 4); // RTE or RTS, and its slot
        if (g_request->optimize != 0 &&
            (FRAME.flags & SHC_AUX_INTERRUPT) == 0 &&
            (FRAME.save_mask_gp != 0 || FRAME.save_mask_fp != 0 ||
             ((FRAME.flags & SHC_AUX_NO_PR_SAVE) &&
              (stack_release != 0 ||
               (FRAME.sys_mask & (SHC_SAVE_FPUL | SHC_SAVE_FPSCR)) ||
               (FRAME.mac_mask & (SHC_SAVE_MACL | SHC_SAVE_MACH)))))) {
            code_length = (char)(code_length - 2);
        }
    }
    SHCASM_ADD_SHRINK(pass, rec->size - code_length);
    rec->size = code_length;
    layout_literal_pool(rec, pass);
}

void SHC_CDECL relax_return_record(shcasm_relax_record *rec, int pass)
{
    char total_size;
    shcasm_inst_record unused_instruction;
    int unused_word;
    int spare_word;
    int reg_count;
    int unrelaxed_offset;
    short func_index;
    short func_id;
    shcasm_relax_record nested_layout_record;

    // R26's and R28's frames have room for these three.
    (void)sizeof(unused_instruction);
    (void)sizeof(unused_word);
    (void)sizeof(spare_word);
    // The nested record's handler lowers this pc itself.
    unrelaxed_offset = rec->pc;
    total_size = 0;
    SHCASM_LOWER_PC(rec, pass);
    if (pass == 0) {
        func_id = g_function_label_pass0;
    } else {
        func_id = g_function_label_pass1;
    }
    func_index = find_symbol_by_id(func_id)->aux_index;
    if (pass == 0) {
        rec->sub_size_0 = rec->size;
    }
    reg_count = count_saved_registers(func_index);
    if (reg_count >= SHCASM_SHARED_EXIT_REGISTERS) {
        nested_layout_record.opcode = SHC_OP_JUMP;
        nested_layout_record.size = rec->sub_size_0;
        nested_layout_record.flags = SHCASM_RELAX_NO_LIT_BYTE;
        nested_layout_record.pc = unrelaxed_offset;
        nested_layout_record.value = 0;
        nested_layout_record.operand.labels = rec->operand.labels;
        nested_layout_record.switch_or_pool_size = 0;
        relax_jump_record(&nested_layout_record, pass);
    } else {
        nested_layout_record.opcode = SHC_OP_EXIT;
        nested_layout_record.size = rec->sub_size_0;
        nested_layout_record.flags = SHCASM_RELAX_NO_LIT_BYTE;
        // Before R01 the originals leave pc unset. Nothing reads what
        // relax_exit_record makes of it.
#if SHC_RELEASE >= 5101 || !defined(_MSC_VER)
        nested_layout_record.pc = unrelaxed_offset;
#endif
        if (pass == 1) {
            nested_layout_record.sub_size_0 = rec->sub_size_1;
        }
        nested_layout_record.value = 0;
        nested_layout_record.operand.labels = 0;
        nested_layout_record.switch_or_pool_size = 0;
        relax_exit_record(&nested_layout_record, pass);
        rec->sub_size_1 = nested_layout_record.sub_size_0;
    }
    TAKE_NESTED_SIZE(rec, sub_size_0, nested_layout_record, total_size);
    SHCASM_ADD_SHRINK(pass, rec->size - total_size);
    rec->size = total_size;
    layout_literal_pool(rec, pass);
}

// The bytes a branch reaches from its address plus SHCASM_PC_BIAS: BRA_ for BRA
// and BSR, and COND_ for BT, BF, BT/S and BF/S.
#define BRA_MIN_BYTES (-4096)
#define BRA_MAX_BYTES 4094
#define COND_MIN_BYTES (-256)
#define COND_MAX_BYTES 254
#define UNKNOWN_DISPLACEMENT 0x7fffffff

void SHC_CDECL relax_call_record(shcasm_relax_record *rec, int pass){
#if defined(SHC_SF3)
#define SHCASM_RELAX_CALL_SLACK 1
#endif
#include "relax_branch.inc"
#if defined(SHC_SF3)
#undef SHCASM_RELAX_CALL_SLACK
#endif
}

int SHC_CDECL compute_branch_displacement(shcasm_relax_record *rec, int pass)
{
    shcasm_sym_entry *target_sym;
    int displacement;

    if (rec->operand.labels != 0) {
        if (rec->operand.labels->sym2 == 0 &&
            rec->operand.labels->sym1 > SHCASM_LAST_RUNTIME_SYMBOL) {
            target_sym = find_symbol_by_id(rec->operand.labels->sym1);
            if (target_sym->kind >= SHC_AS_FUNCTION_LABEL &&
                target_sym->kind <= SHC_AS_NAMED_LABEL &&
                target_sym->section.id ==
                    (pass == 0 ? g_layout_section_pass0->kind
                               : g_layout_section_pass1->kind)) {
                displacement = target_sym->addr.value - rec->pc;
                if (pass == 0) {
                    if (displacement < 0) {
                        if (g_layout_symbol_pass1->order >= target_sym->order) {
                            if (target_sym->section.id ==
                                g_layout_section_pass1->kind) {
                                displacement += g_layout_shrink_pass1;
                            } else {
                                displacement +=
                                    SHCASM_SECTION_OBJ(
                                        find_section_by_id(
                                            g_request, target_sym->section.id))
                                        ->shrink_pass1;
                            }
                        }
                    } else {
                        displacement -= g_layout_shrink_pass0;
                    }
                } else if (displacement > 0) {
                    if (g_layout_symbol_pass0->order < target_sym->order) {
                        if (target_sym->section.id ==
                            g_layout_section_pass0->kind) {
                            displacement -=
                                g_layout_shrink_pass1 + g_layout_shrink_pass0;
                        } else {
                            displacement -=
                                SHCASM_SECTION_OBJ(
                                    find_section_by_id(g_request,
                                                       target_sym->section.id))
                                    ->shrink_pass0 +
                                g_layout_shrink_pass1;
                        }
                    } else {
                        displacement -= g_layout_shrink_pass1;
                    }
                }
                displacement += rec->value;
                displacement += -SHCASM_PC_BIAS;
            } else {
                displacement = UNKNOWN_DISPLACEMENT;
            }
        } else {
            displacement = UNKNOWN_DISPLACEMENT;
        }
    } else {
        displacement = rec->value;
        displacement -= SHCASM_PC_BIAS;
    }
    return displacement;
}

void SHC_CDECL relax_jump_record(shcasm_relax_record *rec, int pass)
{
#include "relax_branch.inc"
    layout_literal_pool(rec, pass);
}

// The bytes of a conditional branch, with its slot and without.
#define DELAYED_BYTES 4
#define BRANCH_BYTES(rec)                                                      \
    (((rec)->flags & SHCASM_HAS_DELAY_SLOT) ? DELAYED_BYTES : 2)
#if SHC_RELEASE == 5010
#define UNDELAYED_BYTES                                                        \
    ((g_request->extra_assembler & SHCASM_R10_DELAYED_CONDS) ? DELAYED_BYTES   \
                                                             : 2)
#else
#define UNDELAYED_BYTES 2
#endif

// R13 marks a branch that SHCASM_DELAYED_CONDITIONALS delays. Without the
// mark, R04 to R11 put the JUMP it skips 2 bytes too early.
#if SHC_RELEASE >= 5113
#define MARK_FORCED_DELAY(rec)                                                 \
    do {                                                                       \
        if (!((rec)->flags & SHCASM_HAS_DELAY_SLOT) && force_delay == 1) {     \
            (rec)->flags |= SHCASM_HAS_DELAY_SLOT;                             \
        }                                                                      \
    } while (0)
#else
#define MARK_FORCED_DELAY(rec) ((void)0)
#endif

void SHC_CDECL relax_conditional_jump_record(shcasm_relax_record *rec, int pass)
{
    shcasm_inst_record jump_probe;
    shcasm_sym_entry *end_sym;
    short fall_through_label;
    int target_displacement;
    int initial_pc;
    char relaxed_size;
    char label_be[2];
    shcasm_relax_record nested_jump;
#if SHC_RELEASE >= 5104
    char force_delay;
#endif

    initial_pc = rec->pc;
    relaxed_size = 0;
    SHCASM_LOWER_PC(rec, pass);
#if SHC_RELEASE >= 5104
    force_delay = g_request->cpu == SHCASM_CPU_SH2 &&
                  (g_request->extra_assembler & SHCASM_DELAYED_CONDITIONALS);
#define IS_DELAYED(rec)                                                        \
    (((rec)->flags & SHCASM_HAS_DELAY_SLOT) || force_delay == 1)
#else
#define IS_DELAYED(rec) ((rec)->flags & SHCASM_HAS_DELAY_SLOT)
#endif
    target_displacement = compute_branch_displacement(rec, pass);
    if (target_displacement >= COND_MIN_BYTES &&
        target_displacement <= COND_MAX_BYTES) {
        if (IS_DELAYED(rec)) {
            if (pass == 1) {
                record_size_decision_byte(SHCASM_FORM_NEAR_DELAYED);
            }
            relaxed_size = (char)(relaxed_size + DELAYED_BYTES);
            MARK_FORCED_DELAY(rec);
        } else {
            if (pass == 1) {
                record_size_decision_byte(SHCASM_FORM_NEAR);
            }
            relaxed_size = (char)(relaxed_size + UNDELAYED_BYTES);
        }
    } else {
        if (IS_DELAYED(rec)) {
            if (pass == 1) {
                record_size_decision_byte(SHCASM_FORM_FAR_DELAYED);
            }
            relaxed_size = (char)(relaxed_size + DELAYED_BYTES);
            MARK_FORCED_DELAY(rec);
        } else {
            if (pass == 1) {
                record_size_decision_byte(SHCASM_FORM_FAR);
            }
            relaxed_size = (char)(relaxed_size + UNDELAYED_BYTES);
        }
        end_sym = 0;
        if (pass == 1) {
            SHCASM_TAKE_LABEL_NUMBER(fall_through_label);
            end_sym = create_symbol_entry(SHC_AS_LABEL, 0, fall_through_label);
            end_sym->section.id = g_layout_section_pass1->kind;
            SHCASM_SPOOL_LABEL_NUMBER(fall_through_label, label_be);
        }
        nested_jump.opcode = SHC_OP_JUMP;
        if (pass == 0) {
            jump_probe.opcode = SHC_OP_JUMP;
            jump_probe.flags = SHC_SIZE_LONG;
            rec->sub_size_0 = (char)compute_record_code_size(&jump_probe);
        }
        nested_jump.size = rec->sub_size_0;
        nested_jump.flags = SHCASM_RELAX_NO_LIT_BYTE;
#if SHC_RELEASE == 5010
        if ((g_request->extra_assembler & SHCASM_R10_DELAYED_CONDS) == 0) {
            nested_jump.pc = initial_pc + BRANCH_BYTES(rec);
        } else {
            nested_jump.pc = initial_pc + DELAYED_BYTES;
        }
#else
        nested_jump.pc = initial_pc + BRANCH_BYTES(rec);
#endif
        nested_jump.value = rec->value;
        nested_jump.operand.labels = rec->operand.labels;
        nested_jump.switch_or_pool_size = 0;
        relax_jump_record(&nested_jump, pass);
        TAKE_NESTED_SIZE(rec, sub_size_0, nested_jump, relaxed_size);
        // As in relax_mva_fc_record, end_sym is never null here, but the
        // originals test it. Without the test every release differs.
        if (pass == 1 && end_sym != 0) {
            end_sym->addr.value = rec->pc + relaxed_size;
        }
    }
    SHCASM_ADD_SHRINK(pass, rec->size - relaxed_size);
    rec->size = relaxed_size;
}

// Count a load's bytes past its first instruction for value, which lies in 16
// bits but outside -128 to 127. The load takes a word literal, operand plus
// labels, from pass's pool. From R01 on SHCASM_SYNTHESIZE_IMMEDIATE builds the
// value in code instead, as expand_signed_immediate does.
#if SHC_RELEASE >= 5101
#define ADD_WORD_LOAD(bytes, value, operand, labels, pass)                     \
    do {                                                                       \
        if (g_request->extra_assembler & SHCASM_SYNTHESIZE_IMMEDIATE) {        \
            int low = (value) % 256;                                           \
            if ((value) >= 128 && (value) <= 255) {                            \
                (bytes) = (char)((bytes) + 2);                                 \
            } else if ((value) >= 260 && (value) <= 508 && (value) % 4 == 0) { \
                (bytes) = (char)((bytes) + 2);                                 \
            } else if ((value) >= 0x7f80 && (value) <= 0x7ffe) {               \
                (bytes) = (char)((bytes) + 6);                                 \
            } else if ((value) == 0x7fff) {                                    \
                (bytes) = (char)((bytes) + 4);                                 \
            } else if (SHCASM_FITS_BYTE(low)) {                                \
                (bytes) = (char)((bytes) + 2);                                 \
                if (low != 0) {                                                \
                    (bytes) = (char)((bytes) + 2);                             \
                }                                                              \
            } else if ((value) >= 1 && (value) <= 0x7f7f && low >= 128) {      \
                (bytes) = (char)((bytes) + 4);                                 \
            } else if (low < -128) {                                           \
                (bytes) = (char)((bytes) + 4);                                 \
            }                                                                  \
        } else {                                                               \
            add_literal_to_pool_table((operand), (labels), (pass), 0);         \
        }                                                                      \
    } while (0)
#else
#define ADD_WORD_LOAD(bytes, value, operand, labels, pass)                     \
    add_literal_to_pool_table((operand), (labels), (pass), 0)
#endif

void SHC_CDECL relax_mv_loc_record(shcasm_relax_record *rec, int pass)
{
    int row;
    char instruction_bytes;
    int displacement;
    int access;

#if !defined(_MSC_VER)
    // As in compute_record_code_size, a quad access leaves access unset in
    // the original, which indexes g_relax_mv_loc_size_table with it.
    access = rec->flags2 & SHC_SIZE_MASK;
    if (access == SHCASM_SIZE_QUAD) {
        return;
    }
#endif
    // R26 and R28 store the 0 first. Without it they are 4 bytes shorter.
    instruction_bytes = 0;
    displacement = frame_offset_to_sp_displacement_for_pass(
        rec->value, rec->operand.stack_adj, pass);
    if (rec->flags & SHCASM_MOV_LOC_STORE) {
        switch (rec->flags2 & SHC_SIZE_MASK) {
        case SHC_SIZE_BYTE:
            access = SHCASM_STORE_BYTE;
            break;
        case SHC_SIZE_WORD:
            access = SHCASM_STORE_WORD;
            break;
        case SHC_SIZE_LONG:
            if (rec->flags & SHCASM_RELAX_FR_OPERAND) {
                access = SHCASM_STORE_FR;
            } else {
                access = SHCASM_STORE_LONG;
            }
            break;
        default:
            break;
        }
    } else {
        switch (rec->flags2 & SHC_SIZE_MASK) {
        case SHC_SIZE_BYTE:
            access = SHCASM_LOAD_BYTE;
            break;
        case SHC_SIZE_WORD:
            access = SHCASM_LOAD_WORD;
            break;
        case SHC_SIZE_LONG:
            if (rec->flags & SHCASM_RELAX_FR_OPERAND) {
                access = SHCASM_LOAD_FR;
            } else {
                access = SHCASM_LOAD_LONG;
            }
            break;
        default:
            break;
        }
    }
    if (rec->flags & SHCASM_RELAX_SCRATCH_REG) {
        if (displacement == 0) {
            row = SHCASM_SCRATCH_ZERO;
        } else if (SHCASM_FITS_DISP4(displacement,
                                     rec->flags2 & SHC_SIZE_MASK)) {
            row = SHCASM_SCRATCH_DISP4;
        } else if (SHCASM_FITS_BYTE(displacement)) {
            row = SHCASM_SCRATCH_IMM8;
        } else {
            row = SHCASM_SCRATCH_WIDE;
        }
    } else {
        if (displacement == 0) {
            row = SHCASM_R0_ZERO;
        } else if (SHCASM_FITS_DISP4(displacement,
                                     rec->flags2 & SHC_SIZE_MASK)) {
            row = SHCASM_R0_DISP4;
        } else if (SHCASM_FITS_BYTE(displacement)) {
            row = SHCASM_R0_IMM8;
        } else {
            row = SHCASM_R0_WIDE;
        }
    }
    instruction_bytes = g_relax_mv_loc_size_table[row][access];
    if ((g_request->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) &&
        row == SHCASM_R0_DISP4 &&
        (access == SHCASM_STORE_BYTE || access == SHCASM_STORE_WORD) &&
        (rec->flags & SHCASM_RELAX_SCRATCH_REG) == 0 &&
        (rec->flags2 & SHCASM_IN_DELAY_SLOT) == 0) {
        // The NOP after MOV Rm,R0.
        instruction_bytes = (char)(instruction_bytes + 2);
    }
    if (row == SHCASM_R0_DISP4 &&
        (access == SHCASM_LOAD_BYTE || access == SHCASM_LOAD_WORD) &&
        (rec->flags & SHCASM_RELAX_R0_OPERAND)) {
        // A load into R0 needs no MOV R0,Rn after it.
        instruction_bytes = (char)(instruction_bytes - 2);
    }
    if (row == SHCASM_SCRATCH_DISP4 &&
        (access == SHCASM_STORE_BYTE || access == SHCASM_STORE_WORD) &&
        (rec->flags & SHCASM_RELAX_R0_OPERAND)) {
        // A store from R0 reaches @(disp,R15) as it is, and needs neither
        // MOV R15,Rn nor ADD #disp,Rn.
        instruction_bytes = (char)(instruction_bytes - 4);
    }
    if (row == SHCASM_R0_WIDE || row == SHCASM_SCRATCH_WIDE) {
        if (SHCASM_FITS_WORD(displacement)) {
            ADD_WORD_LOAD(instruction_bytes, displacement, displacement, 0,
                          pass);
        } else {
            add_literal_to_pool_table(displacement, 0, pass, 1);
        }
    }
    if (rec->flags2 & SHCASM_IN_DELAY_SLOT) {
        instruction_bytes = (char)(instruction_bytes - 2);
    }
    SHCASM_ADD_SHRINK(pass, rec->size - instruction_bytes);
    rec->size = instruction_bytes;
}

void SHC_CDECL relax_mva_lc_record(shcasm_relax_record *rec, int pass)
{
    char code_bytes;
    int displacement;

    code_bytes = 0;
    displacement = frame_offset_to_sp_displacement_for_pass(
        rec->value, rec->operand.stack_adj, pass);
    if (displacement >= 128 || displacement < -128) {
        code_bytes = (char)(code_bytes + 4);
        if (SHCASM_FITS_WORD(displacement)) {
            ADD_WORD_LOAD(code_bytes, displacement, displacement, 0, pass);
        } else {
            add_literal_to_pool_table(displacement, 0, pass, 1);
        }
    } else if (displacement != 0) {
        code_bytes = (char)(code_bytes + 4);
    } else {
        code_bytes = (char)(code_bytes + 2);
        if ((g_request->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) &&
            (rec->flags2 & SHCASM_IN_DELAY_SLOT) == 0 &&
            (rec->flags2 & SHCASM_RELAX_R0_OPERAND)) {
            code_bytes = (char)(code_bytes + 2);
        }
    }
    if (rec->flags2 & SHCASM_IN_DELAY_SLOT) {
        code_bytes = (char)(code_bytes - 2);
    }
    SHCASM_ADD_SHRINK(pass, rec->size - code_bytes);
    rec->size = code_bytes;
}

// MOVA reaches 255 longwords past its address plus 4, rounded down to a
// multiple of 4. That is 0x3fc bytes past rec->pc + 4 at most, and the bound
// here is 2 more. A target at 0x3fe still gets SHCASM_FORM_MOVA, which
// emit_memory_operand then can't encode. A MOVA_PC of at least 4 bytes gets
// SHCASM_FORM_UNQUEUED for a target up to 127 bytes further.
#define MOVA_MAX_BYTES 0x3fe
#define MOVA_UNQUEUED_MAX_BYTES 0x47d

void SHC_CDECL relax_mva_pc_record(shcasm_relax_record *rec, int pass)
{
    char code_bytes;
    int displacement;

    code_bytes = 0;
    SHCASM_LOWER_PC(rec, pass);
    displacement = compute_branch_displacement(rec, pass);
    if (displacement >= 0 && displacement <= MOVA_MAX_BYTES) {
        code_bytes = (char)(code_bytes + 2);
        if (pass == 1) {
            record_size_decision_byte(SHCASM_FORM_MOVA);
        }
    } else if (displacement > MOVA_MAX_BYTES &&
               displacement <= MOVA_UNQUEUED_MAX_BYTES && rec->size >= 4) {
        code_bytes = (char)(code_bytes + 4);
        if (pass == 1) {
            record_size_decision_byte(SHCASM_FORM_UNQUEUED);
        }
    } else {
        code_bytes = (char)(code_bytes + 2);
        if (pass == 1) {
            record_size_decision_byte(SHCASM_FORM_LITERAL);
        }
        add_literal_to_pool_table(rec->value, rec->operand.labels, pass, 1);
    }
    SHCASM_ADD_SHRINK(pass, rec->size - code_bytes);
    rec->size = code_bytes;
}

void SHC_CDECL relax_movi_record(shcasm_relax_record *rec, int pass)
{
    char code_bytes;
    int immediate_value;
    char gbr_attribute;

    // No record takes the 4 bytes of a zero extension. A MOVI from the stream
    // has flags 0, and a nested one has size long.
    if (((rec->flags2 & SHC_SIZE_MASK) == SHC_SIZE_BYTE ||
         (rec->flags2 & SHC_SIZE_MASK) == SHC_SIZE_WORD) &&
        (rec->flags & SHCASM_ZERO_EXTEND)) {
        code_bytes = 4;
    } else {
        code_bytes = 2;
    }
    if (rec->operand.labels == 0) {
        immediate_value = rec->value;
        if (immediate_value < -128 || immediate_value > 127) {
            if (SHCASM_FITS_WORD(immediate_value)) {
                ADD_WORD_LOAD(code_bytes, immediate_value, rec->value,
                              rec->operand.labels, pass);
            } else {
                add_literal_to_pool_table(rec->value, rec->operand.labels, pass,
                                          1);
            }
        }
    } else {
        gbr_attribute =
            (char)get_gbr_symbol_attribute_bits(rec->operand.labels);
        if (gbr_attribute == 0 &&
            !is_word_symbol_literal(rec->value, rec->operand.labels)) {
            add_literal_to_pool_table(rec->value, rec->operand.labels, pass, 1);
        } else if (gbr_attribute != SHCASM_SYM_ATTR_G0) {
            add_literal_to_pool_table(rec->value, rec->operand.labels, pass, 0);
        }
    }
    if (rec->flags2 & SHCASM_IN_DELAY_SLOT) {
        code_bytes = (char)(code_bytes - 2);
    }
    SHCASM_ADD_SHRINK(pass, rec->size - code_bytes);
    rec->size = code_bytes;
}

void SHC_CDECL relax_movif_record(shcasm_relax_record *rec, int pass)
{
    char size;
    int unused_value;

    if (rec->flags2 & SHCASM_RELAX_SCRATCH_REG) {
        size = 6;
    } else {
        size = 4;
    }
    // R26's and R28's originals store the value here and never read it.
    unused_value = rec->value;
    (void)unused_value;
    add_literal_to_pool_table(rec->value, rec->operand.labels, pass, 1);
    if (rec->flags2 & SHCASM_IN_DELAY_SLOT) {
        size = (char)(size - 2);
    }
    SHCASM_ADD_SHRINK(pass, rec->size - size);
    rec->size = size;
}

void SHC_CDECL relax_mva_fc_record(shcasm_relax_record *rec, int pass)
{
    shcasm_label_ref *literal_terms;
    char code_length;
    shcasm_sym_entry *entry;
    short label_no;
    char number_be[2];

    code_length = 0;
    SHCASM_LOWER_PC(rec, pass);
    if (pass == 1) {
        SHCASM_TAKE_LABEL_NUMBER(label_no);
        entry = create_symbol_entry(SHC_AS_LABEL, 0, label_no);
        entry->section.id = g_layout_section_pass1->kind;
        SHCASM_SPOOL_LABEL_NUMBER(label_no, number_be);
    } else {
        label_no = g_literal_label_serial++;
    }
    code_length = (char)(code_length + 6);
    // create_symbol_entry never returns null, but the originals test entry.
    // Without the test, every release is shorter, by 4 to 10 bytes.
    if (pass == 1 && entry != 0) {
        if ((rec->pc + code_length) & 3) {
            record_size_decision_byte(0);
        } else {
            record_size_decision_byte(1);
        }
        entry->addr.value = (rec->pc + code_length) & ~3;
    }
    literal_terms = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
    literal_terms->sym1 = rec->operand.labels->sym1;
    literal_terms->sym2 = (short)-label_no;
    add_literal_to_pool_table(0, literal_terms, pass, 1);
    pool_free(literal_terms, sizeof(shcasm_label_ref));
    SHCASM_ADD_SHRINK(pass, rec->size - code_length);
    rec->size = code_length;
}

void SHC_CDECL relax_inline_asm_record(shcasm_relax_record *rec, int pass)
{
    SHCASM_LOWER_PC(rec, pass);
    if (pass == 1) {
        if (rec->value == 0) {
            if (rec->pc % 4 != 0) {
                g_layout_shrink_pass1 += 2;
            }
        } else {
            g_layout_shrink_pass1 +=
                ((unsigned int)((rec->value & 1) + rec->pc + rec->value + 2)) %
                4U;
        }
    }
}

void SHC_CDECL relax_fprset_record(shcasm_relax_record *rec, int pass)
{
    char code_length;
    shcasm_inst_record movi_probe;
    shcasm_relax_record nested_movi;

    code_length = 2; // STS FPSCR,Rn
    nested_movi.opcode = SHC_OP_MOVI;
    if (pass == 0) {
        START_MOVI_PROBE(movi_probe);
#if SHC_RELEASE >= 5101
        // Both arms take one mask. The other doesn't fit 16 bits either, so
        // its estimate is the same.
        if ((rec->flags2 & SHC_SIZE_MASK) != SHCASM_SIZE_QUAD) {
            SET_PROBE_VALUE(movi_probe, (int)SHCASM_FPSCR_CLEAR_PR_SZ, 0);
        } else {
            SET_PROBE_VALUE(movi_probe, (int)SHCASM_FPSCR_CLEAR_PR_SZ, 0);
        }
#endif
        rec->sub_size_0 = (char)compute_record_code_size(&movi_probe);
        FREE_PROBE_VALUE(movi_probe);
    }
    nested_movi.size = rec->sub_size_0;
    nested_movi.flags2 = SHC_SIZE_LONG;
    if ((rec->flags2 & SHC_SIZE_MASK) != SHCASM_SIZE_QUAD) {
        nested_movi.value = (int)SHCASM_FPSCR_CLEAR_PR_SZ;
    } else {
        nested_movi.value = SHCASM_FPSCR_PR;
    }
    nested_movi.operand.labels = 0;
    relax_movi_record(&nested_movi, pass);
    TAKE_NESTED_SIZE(rec, sub_size_0, nested_movi, code_length);
    code_length = (char)(code_length + 4); // AND or OR, and LDS Rn,FPSCR
    if (rec->flags2 & SHCASM_IN_DELAY_SLOT) {
        code_length = (char)(code_length - 2);
    }
    SHCASM_ADD_SHRINK(pass, rec->size - code_length);
    rec->size = code_length;
}

void SHC_CDECL relax_unconditional_branch_record(shcasm_relax_record *rec,
                                                 int pass)
{
    SHCASM_LOWER_PC(rec, pass);
    layout_literal_pool(rec, pass);
}
