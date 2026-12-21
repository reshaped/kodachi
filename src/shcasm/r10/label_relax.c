// Lay out R10's FADD, FSUB, FMUL and FDIV records, which can expand to
// sequences with labels of their own. r10/record_expand.c writes the sequences
// and gives their reasons.
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

// The offsets of the sequences' labels.
#define FADD_FSUB_FIRST_LABEL 22
#define FADD_LAST_LABEL 28
#define FSUB_LAST_LABEL 30
#define FMUL_FDIV_LABEL 30

void SHC_CDECL relax_fadd_fsub_record(shcasm_relax_record *rec, int pass)
{
    short label;
    char number_be[2];
    shcasm_sym_entry *symbol;

    if ((g_request->extra_assembler & SHCASM_R10_EXPAND_FLOAT_OPS) != 0) {
        SHCASM_LOWER_PC(rec, pass);
        if (pass == 1) {
            SHCASM_TAKE_LABEL_NUMBER(label);
            symbol = create_symbol_entry(SHC_AS_LABEL, 0, label);
            symbol->section.id = g_layout_section_pass1->kind;
            SHCASM_SPOOL_LABEL_NUMBER(label, number_be);
            symbol->addr.value = rec->pc + FADD_FSUB_FIRST_LABEL;

            SHCASM_TAKE_LABEL_NUMBER(label);
            symbol = create_symbol_entry(SHC_AS_LABEL, 0, label);
            symbol->section.id = g_layout_section_pass1->kind;
            SHCASM_SPOOL_LABEL_NUMBER(label, number_be);
            if (SHCASM_OPCODE(rec) == SHC_OP_FADD) {
                symbol->addr.value = rec->pc + FADD_LAST_LABEL;
            } else {
                symbol->addr.value = rec->pc + FSUB_LAST_LABEL;
            }
        }
    }
}

void SHC_CDECL relax_fmul_fdiv_record(shcasm_relax_record *rec, int pass)
{
    short label;
    char number_be[2];
    shcasm_sym_entry *symbol;

    if ((g_request->extra_assembler & SHCASM_R10_EXPAND_FLOAT_OPS) != 0) {
        SHCASM_LOWER_PC(rec, pass);
        add_literal_to_pool_table(SHCASM_FLOAT_SIXTEEN, 0, pass, 1);
        if (pass == 1) {
            SHCASM_TAKE_LABEL_NUMBER(label);
            symbol = create_symbol_entry(SHC_AS_LABEL, 0, label);
            symbol->section.id = g_layout_section_pass1->kind;
            SHCASM_SPOOL_LABEL_NUMBER(label, number_be);
            symbol->addr.value = rec->pc + FMUL_FDIV_LABEL;
        }
    }
}
