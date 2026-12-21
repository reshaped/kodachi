// The DSP statements' tables: the mnemonics and the two conditions, the
// registers, the forms each mnemonic may take, the pairs a statement may
// hold, and the code of each pair with the fields that fill it in. The
// rows of each table are counted from 1.
#include "asmsh_dsp.h"

asmsh_dsp_condition g_dsp_conditions[DSP_CONDITION_ROWS] = {
#include "asmsh/dsp_conditions.inc"
};

asmsh_dsp_mnemonic g_dsp_mnemonics[DSP_MNEMONIC_ROWS] = {
#include "asmsh/dsp_mnemonics.inc"
};

// A register code depends on the field that accepts it.
asmsh_dsp_register g_dsp_registers[DSP_REGISTER_ROWS] = {
#include "asmsh/dsp_registers.inc"
};

asmsh_dsp_form g_dsp_operation_forms[] = {
#include "asmsh/dsp_operation_forms.inc"
};

asmsh_dsp_form g_dsp_transfer_forms[] = {
#include "asmsh/dsp_transfer_forms.inc"
};

// Each row selects a range of forms by mnemonic ID.
asmsh_dsp_row g_dsp_operation_rows[DSP_OPERATION_ROWS] = {
#include "asmsh/dsp_operation_rows.inc"
};

asmsh_dsp_row g_dsp_second_operation_rows[DSP_SECOND_OPERATION_ROWS] = {
#include "asmsh/dsp_second_operation_rows.inc"
};

asmsh_dsp_row g_dsp_transfer_rows[DSP_TRANSFER_ROWS] = {
#include "asmsh/dsp_transfer_rows.inc"
};

asmsh_dsp_pair g_dsp_operation_pairs[DSP_OPERATION_PAIRS] = {
#include "asmsh/dsp_operation_pairs.inc"
};

asmsh_dsp_pair g_dsp_transfer_pairs[DSP_TRANSFER_PAIRS] = {
#include "asmsh/dsp_transfer_pairs.inc"
};

asmsh_dsp_operation_field g_dsp_operation_fields[] = {
#include "asmsh/dsp_operation_fields.inc"
};

asmsh_dsp_transfer_field g_dsp_transfer_fields[] = {
#include "asmsh/dsp_transfer_fields.inc"
};

asmsh_dsp_operation_bits g_dsp_operation_bits[] = {
#include "asmsh/dsp_operation_bits.inc"
};

asmsh_dsp_transfer_bits g_dsp_transfer_bits[] = {
#include "asmsh/dsp_transfer_bits.inc"
};
