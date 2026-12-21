// The operation fields that begin a DSP statement and a REPEAT.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"

// The most bytes a name takes with the sizes after it.
#define DSP_SIZED_LIMIT 40

// The bytes of "REPEAT".
#define REPEAT_LENGTH 6

#if SHC_VC4 && SHC_RELEASE == 5010
short SHC_CDECL identify_dsp_opcode(const char *source, short length)
#else
short SHC_CDECL identify_dsp_opcode(const char *source, int length)
#endif
{
    // built_name is the name with the sizes after it.
    char stripped[DSP_NAME_LIMIT], built_name[DSP_SIZED_LIMIT];
    char dsp_op_text[DSP_NAME_LIMIT], delimiter;
    int length_read;
    char *saved_text, *current_token;
    short operand_count, field_kind, base_size, size_mode, opcode, cond_id;
    short code_result;
    int read_status;
    int index;
    const char *name;
    short name_chars;
    int dsp_size_read;

    name = source;
    name_chars = (short)length;
    cond_id = 0;
    if ((signed char)g_cpu != CPU_SHDSP && (signed char)g_cpu != CPU_SH3DSP) {
        return 0;
    }
#if !defined(_MSC_VER)
    // built_name holds a name of 1 to 32 bytes, as every caller passes.
    if (length < 1 || length > DSP_NAME_LIMIT) {
        return 0;
    }
#endif
    reset_dsp_state();
    code_result = find_dsp_condition(name, name_chars);
    if (code_result) {
        cond_id = code_result;
        if (*g_field_text == '.' || *g_field_text == '/') {
            return -1;
        } else {
            read_status = read_statement_token(READ_FIELD, &current_token,
                                               &length_read, &delimiter);
            if (read_status) {
                return -1;
            }
            g_field_status = (char)read_status;
            g_field_text = current_token;
            g_field_length = (short)length_read;
            g_field_separator = delimiter;
            dsp_size_read = read_opcode_name(NAME_BEFORE_QUALIFIER, dsp_op_text,
                                             DSP_NAME_LIMIT);
            if (!dsp_size_read) {
                return -1;
            }
        }
        name = dsp_op_text;
        name_chars = (short)dsp_size_read;
    }
    saved_text = g_field_text;
    if (*g_field_text == '/') {
        return 0;
    } else if (*g_field_text == '.') {
        for (index = 0; index < name_chars; index++) {
            built_name[index] = name[index];
        }
        while (*g_field_text == '.') {
#if !defined(_MSC_VER)
            // A size takes up to three bytes here, which the originals
            // don't check room for.
            if (name_chars > DSP_SIZED_LIMIT - 3) {
                return -1;
            }
#endif
            g_field_text++;
            g_field_length--;
            built_name[name_chars++] = '.';
            dsp_size_read =
                read_opcode_name(NAME_ALONE, built_name + name_chars, 2);
            name_chars = (short)(name_chars + dsp_size_read);
        }
        name = built_name;
    }
    size_mode = split_dsp_size(name, name_chars, stripped, &base_size);
    opcode = find_dsp_opcode(stripped, base_size, &field_kind, &operand_count);
    if (!opcode) {
        g_field_text = saved_text;
        if (!cond_id) {
            code_result = 0;
        } else {
            code_result = -1;
        }
    } else {
        g_dsp_encoding.condition = cond_id;
        if (size_mode == -1) {
            report_dsp_error(ASMSH_ILLEGAL_OPERATION_SIZE_702, NULL, opcode, 0);
            size_mode = DSP_SIZE_NONE;
        } else {
            code_result = check_dsp_size(opcode, size_mode);
            if (code_result == 1) {
                size_mode = DSP_SIZE_NONE;
            }
        }
        if (field_kind == DSP_OPERATION) {
            g_dsp_encoding.flags = DSP_FIRST_OPERATION;
            g_dsp_encoding.slots[0]->opcode = opcode;
            g_dsp_encoding.slots[0]->count = operand_count;
            g_dsp_encoding.slots[0]->size = (char)size_mode;
        } else {
            g_dsp_encoding.flags = DSP_FIRST_TRANSFER;
            g_dsp_encoding.slots[2]->opcode = opcode;
            g_dsp_encoding.slots[2]->count = operand_count;
            g_dsp_encoding.slots[2]->size = (char)size_mode;
        }
        code_result = 1;
    }
    return code_result;
}

short SHC_CDECL identify_dsp_repeat(const char *name, int length)
{
    short has_suffix = 0;
    short result;
    int suffix_chars, cmp_result;
    char *cursor;
    char text[2];

    if ((signed char)g_cpu != CPU_SHDSP && (signed char)g_cpu != CPU_SH3DSP) {
        return 0;
    }
    cursor = g_field_text;
    if (*g_field_text == '/') {
        return 0;
    } else if (*g_field_text == '.') {
        has_suffix = 1;
        while (*g_field_text == '.') {
            g_field_text++;
            g_field_length--;
            // R10's original stores the size's length, which nothing
            // reads.
            suffix_chars = read_opcode_name(NAME_ALONE, text, 1);
            (void)suffix_chars;
        }
    }
    // Both originals compare length as a short. Without the cast, R10's code
    // is 3 bytes shorter and R26's 1.
    if ((short)length != REPEAT_LENGTH) {
        g_field_text = cursor;
        result = 0;
    } else {
        cmp_result = strncmp(g_repeat_opcode, name, REPEAT_LENGTH);
        if (cmp_result == 0) {
            result = 1;
            if (has_suffix == 1) {
                report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
            }
        } else {
            g_field_text = cursor;
            result = 0;
        }
    }
    return result;
}
