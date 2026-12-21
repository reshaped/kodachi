// Read the .asa symbols and attach each function's frame to its label.
#include "shc_release.h"

// R28 alone loads g_last_symbol_record and g_symbol_records
// separately at tags 13 and 14. Declaring g_symbol_record_base
// first makes VC4.1 load the base once per tag instead.
#if SHC_VC4 && SHC_RELEASE == 5028
#include "shcpep_state.h"
#endif

#include "shcpep_alloc.h"
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

#define MSG_BAD_STACK_SWITCH 4890
#define MSG_NO_FUNCTION_SYMBOL 4891
#define MSG_BAD_ASA_TAG 4892

#define HAS_AUX_VALUE 0x80
#define SP_VALUE_KIND(tag) ((tag) & 3)

#define FRAME g_func_aux_table[g_aux_record_count]
#define READ_FIELD(field) read_asa_bytes(&(field), sizeof(field))

// VC4.1 and VC6 update the symbol once per bit. Masking all six
// together removes five stores from each of the two read sites.
#define READ_ATTRIBUTES()                                                      \
    do {                                                                       \
        READ_FIELD(attr);                                                      \
        g_current_symbol->attributes |= attr & SHCPEP_ATTR_GBR_BASE;           \
        g_current_symbol->attributes |= attr & SHCPEP_ATTR_GBR_BASE1;          \
        g_current_symbol->attributes |= attr & SHCPEP_ATTR_NOREGSAVE;          \
        g_current_symbol->attributes |= attr & SHCPEP_ATTR_NOREGALLOC;         \
        g_current_symbol->attributes |= attr & SHCPEP_ATTR_REGSAVE;            \
        g_current_symbol->attributes |= attr & SHCPEP_ATTR_ABS16;              \
    } while (0)

#if SHC_RELEASE >= 5104
// With explicit zeros VC6 places these pointers at offsets 0, 4 and 8
// in the loader's uninitialized data.
static char *g_asa_str_cur = 0;
static char *g_asa_str_end = 0;
static char *g_asa_str_base = 0;
#endif

#if SHC_VC6
// VC6 loads four bytes from the buffer before masking.
// A signed char local gives a MOV BL and a sign extension.
#define ASA_KIND (g_asa_read_buffer[0] & SHC_AS_TAG_MASK)
#else
#define ASA_KIND tag
#endif

void SHC_CDECL load_symbol_aux_record_stream(const char *path,
                                             shc_cmn_info *req)
{
#if SHC_VC4 && SHC_RELEASE < 5103
    // Through R01 VC4.1 tests the sp= kind with AND EAX,3.
    // Unsigned bytes add a separate TEST.
    char flags[2];
#else
    unsigned char flags[2];
#endif
    int sp_value;
    unsigned char attr;
    short bucket;
    int done;
    unsigned char remaps;
    unsigned char i;
    shcpep_remap_item *item;
    shcpep_symbol *label;
#if SHC_RELEASE >= 5103
    short j;
    shcpep_call_record *call;
    unsigned char extra;
#endif

    done = 0;
    g_asa_fp = stock_fopen(path, g_mode_rb);
    if (g_asa_fp == 0) {
        report_compiler_message(0, 0, SHC_MSG_OPEN_FAILED, 0, 0);
    }
    g_symbol_record_base =
        stock_calloc(req->label_count, sizeof(*g_symbol_record_base));
    g_symbol_records = g_symbol_record_base;
    if (g_symbol_records == 0) {
        report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
    }
    g_func_aux_table = stock_calloc(req->aux_count, sizeof(*g_func_aux_table));
    if (req->aux_count != 0 && g_func_aux_table == 0) {
        report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
    }
    for (bucket = 0; bucket < SHCPEP_LABEL_BUCKETS; bucket++) {
        g_label_hash_table[bucket] = 0;
    }
    g_last_symbol_record = g_symbol_records;
    g_current_symbol = g_symbol_records;
    g_aux_record_count = 0;
    g_symbol_sequence_counter = 0;
    g_asa_str_cur = 0;
    g_asa_str_end = 0;
    g_asa_str_base = 0;
    do {
#if !SHC_VC6
        signed char tag;
#endif
        read_asa_bytes(g_asa_read_buffer, 1);
#if !SHC_VC6
        tag = g_asa_read_buffer[0] & SHC_AS_TAG_MASK;
#endif
        switch (ASA_KIND) {
        case 0:
        case SHC_AS_END_CODE:
            break;
        case SHC_AS_FUNCTION_LABEL:
        case SHC_AS_LABEL:
        case SHC_AS_CASE_LABEL:
        case SHC_AS_DEFAULT_LABEL:
        case SHC_AS_NAMED_LABEL:
        case SHC_AS_CONST_LABEL:
        case SHC_AS_DATA_LABEL:
        case SHC_AS_BSS_LABEL:
        case SHC_AS_EXTERN_OBJECT:
        case SHC_AS_EXTERN_FUNCTION:
            g_current_symbol->kind = (char)ASA_KIND;
            g_current_symbol->flags = g_asa_read_buffer[0] & SHC_AS_FLAGS;
#if SHC_RELEASE >= 5103
            READ_FIELD(g_current_symbol->labno);
            if ((signed char)(g_current_symbol->kind & SHC_AS_TAG_MASK) >=
                    SHC_AS_CONST_LABEL &&
                (signed char)(g_current_symbol->kind & SHC_AS_TAG_MASK) <=
                    SHC_AS_EXTERN_FUNCTION) {
                READ_FIELD(g_current_symbol->storage_class);
                if (SHCPEP_HAS_EXTRA_VALUE(g_current_symbol)) {
                    READ_FIELD(g_current_symbol->class_value);
                }
            }
            read_asa_bytes(g_asa_read_buffer, 6);
            SHCPEP_COPY_B2_FROM(g_current_symbol->section_id,
                                g_asa_read_buffer);
            SHCPEP_COPY_B4_FROM(g_current_symbol->value, g_asa_read_buffer + 2);
#else
            read_asa_bytes(g_asa_read_buffer, 8);
            SHCPEP_COPY_B2_FROM(g_current_symbol->labno, g_asa_read_buffer);
            SHCPEP_COPY_B2_FROM(g_current_symbol->section_id,
                                g_asa_read_buffer + 2);
            SHCPEP_COPY_B4_FROM(g_current_symbol->value, g_asa_read_buffer + 4);
#endif
            g_current_symbol->hash_next =
                g_label_hash_table[g_current_symbol->labno %
                                   SHCPEP_LABEL_BUCKETS];
            g_label_hash_table[g_current_symbol->labno % SHCPEP_LABEL_BUCKETS] =
                g_current_symbol;
            g_symbol_sequence_counter++;
            g_current_symbol->seq_no = g_symbol_sequence_counter;
            if ((signed char)(g_current_symbol->kind & SHC_AS_TAG_MASK) >=
                SHC_AS_NAMED_LABEL) {
                g_current_symbol->name = read_asa_counted_string();
            }
            if ((signed char)(g_current_symbol->kind & SHC_AS_TAG_MASK) >=
                SHC_AS_CONST_LABEL) {
                READ_ATTRIBUTES();
#if SHC_RELEASE >= 5103
                READ_FIELD(extra);
                g_current_symbol->attr_05 = extra & 0xfc;
                g_current_symbol->attr_08 = extra & 3;
#elif SHC_RELEASE >= 5101
                READ_FIELD(g_current_symbol->attr_05);
#endif
                READ_FIELD(g_current_symbol->attr_03);
                g_last_symbol_record = g_current_symbol;
            }
            break;
        case SHC_AS_FUNCTION:
            g_current_symbol->kind = (char)ASA_KIND;
            g_current_symbol->flags = g_asa_read_buffer[0] & SHC_AS_FLAGS;
            READ_FIELD(g_current_symbol->labno);
#if SHC_RELEASE >= 5103
            READ_FIELD(g_current_symbol->storage_class);
            if (SHCPEP_HAS_EXTRA_VALUE(g_current_symbol)) {
                READ_FIELD(g_current_symbol->class_value);
            }
#endif
            READ_FIELD(FRAME.frame_size);
            READ_FIELD(FRAME.max_frame);
            READ_FIELD(FRAME.exit_sp_adjust);
            READ_FIELD(FRAME.fpr_mask);
            READ_FIELD(FRAME.gpr_mask);
            READ_FIELD(FRAME.mac_mask);
            READ_FIELD(FRAME.sys_mask);
            READ_FIELD(remaps);
            FRAME.remap_count = remaps;
            FRAME.remap_list = 0;
            FRAME.prolog_count = 0;

            // The remapper walks this list from its head. Prepending
            // makes the first mapping in the file win an overlap.
            for (i = 0; i < remaps; i++) {
                item = alloc_zeroed(sizeof(*item));
                if (item == 0) {
                    report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,
                                            0);
                }
                item->next = FRAME.remap_list;
                FRAME.remap_list = item;
                READ_FIELD(item->var_reg);
                READ_FIELD(item->scratch_reg);
                READ_FIELD(item->start_exp);
                READ_FIELD(item->end_exp);
            }
            // Before R03 an extra bit in the first byte cancels
            // the omission of the PR save. The interrupt byte
            // still has to be exactly 1 in every release.
            read_asa_bytes(flags, sizeof(flags));
#if SHC_RELEASE >= 5103
            if ((flags[0] & 1) != 0) {
#else
            if (flags[0] == 1) {
#endif
                // VC4.1 keeps the sign-extended mask 0xffff8000
                // across records. VC6 uses OR with the word 0x8000.
                // An unsigned store gives VC4.1 a zero-extended mask
                // and VC6 a byte OR on the high byte alone.
                *(short *)&FRAME.flags |= (short)SHCPEP_OMIT_PR_SAVE;
            }
#if SHC_RELEASE >= 5103
            // The next four bits reverse order in the in-memory flags.
            FRAME.flags |= (flags[0] & 0x02) << 9;
            FRAME.flags |= (flags[0] & 0x04) << 7;
            FRAME.flags |= (flags[0] & 0x08) << 5;
            FRAME.flags |= (flags[0] & 0x10) << 3;
#endif
            if (flags[1] == 1) {
                FRAME.flags |= SHCPEP_AUX_INTERRUPT;
            }
            READ_FIELD(flags[0]);
            if ((flags[0] & HAS_AUX_VALUE) != 0) {
                // The low two bits name the sp= kind. Code 2 is
                // unused and reaches fatal message 4890.
                switch (SP_VALUE_KIND(flags[0])) {
                case SP_VALUE_KIND(SHC_AS_SP_INTEGER):
                    FRAME.flags |= SHCPEP_AUX_SP_INTEGER;
                    READ_FIELD(FRAME.sp.integer);
                    break;
                case SP_VALUE_KIND(SHC_AS_SP_SYMBOL):
                    FRAME.flags |= SHCPEP_AUX_SP_SYMBOL;
                    READ_FIELD(sp_value);
                    FRAME.sp.label = (short)sp_value;
                    break;
                case SP_VALUE_KIND(SHC_AS_SP_ADDRESS):
                    FRAME.flags |= SHCPEP_AUX_SP_ADDRESS;
                    READ_FIELD(sp_value);
                    FRAME.sp.label = (short)sp_value;
                    break;
                default:
                    report_compiler_message(0, 0, MSG_BAD_STACK_SWITCH, 0, 0);
                    break;
                }
            }
            READ_FIELD(flags[0]);
            if ((flags[0] & HAS_AUX_VALUE) != 0) {
                FRAME.flags |= SHCPEP_AUX_TRAPA_EXIT;
                READ_FIELD(FRAME.trapa_vec);
            }
            g_current_symbol->name = read_asa_counted_string();
            READ_FIELD(FRAME.end_serial);
            READ_ATTRIBUTES();
            read_asa_bytes(FRAME.used_routines, SHC_AS_ROUTINE_BYTES);
            READ_FIELD(FRAME.r0_var_reg);
#if SHC_RELEASE >= 5103
            READ_FIELD(FRAME.call_count);
            for (j = 0; j < FRAME.call_count; j++) {
                call = alloc_zeroed(sizeof(*call));
                if (call == 0) {
                    report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,
                                            0);
                }
                call->next = FRAME.calls;
                FRAME.calls = call;
                READ_FIELD(call->flags);
                READ_FIELD(call->reg_mask);
                READ_FIELD(call->label);
            }
#endif
            g_current_symbol->func_aux_idx = (short)g_aux_record_count;
            g_aux_record_count++;
            g_symbol_sequence_counter++;
            g_current_symbol->seq_no = g_symbol_sequence_counter;
            g_last_symbol_record = g_current_symbol;
            label = find_symbol_record(g_current_symbol->labno);
            if (label == 0) {
                report_compiler_message(0, 0, MSG_NO_FUNCTION_SYMBOL, 0, 0);
            }
            label->name = g_current_symbol->name;
            label->func_aux_idx = g_current_symbol->func_aux_idx;
            label->attributes = g_current_symbol->attributes;
            break;
        case SHC_AS_LABEL_COUNT:
            // g_symbol_records still points to the base. Neither the
            // label count nor the trailer can advance g_last_symbol_record.
            // VC6 in R04 to R13 emits both comparisons with the base on the
            // right. Swapping the C operands reverses each CMP.
            if (g_last_symbol_record == g_symbol_record_base &&
                g_symbol_records != g_symbol_record_base) {
                g_last_symbol_record = g_current_symbol - 1;
            }
            READ_FIELD(g_max_label_no);
            done = 1;
            break;
        case SHC_AS_TRAILER:
            if (g_last_symbol_record == g_symbol_record_base &&
                g_symbol_records != g_symbol_record_base) {
                g_last_symbol_record = g_current_symbol - 1;
            }
            READ_FIELD(g_asb_trailer_field1);
            READ_FIELD(g_asb_trailer_field2);
            read_asa_bytes(g_asb_trailer_block, SHC_AS_TRAILER_BYTES);
            break;
        default:
            report_compiler_message(0, 0, MSG_BAD_ASA_TAG, 0, 0);
            break;
        }
        if (g_current_symbol->kind != 0) {
            g_current_symbol++;
        }
    } while (!done);

    g_aux_record_count = 0;
    if (stock_fclose(g_asa_fp) != 0) {
        report_compiler_message(0, 0, SHC_MSG_CLOSE_FAILED, 0, 0);
    }
}

#if SHC_RELEASE >= 5104
// The loader and read_asa_counted_string share the private pointers
// into the current string block.
#define SHCPEP_ASA_LOADER
#include "asa_helpers.c"
#endif
