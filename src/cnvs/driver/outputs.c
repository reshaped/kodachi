// The list of outputs: append and free them, and check each range
// against the command and the input.
#include "cnvs_command.h"
#include "cnvs_sysrof.h"
#include <stdlib.h>

// A record type forced to n takes an address of this many bits.
#define FORCED_ADDRESS_BITS(n) ((n) * 8 + 8)

int SHC_CDECL validate_elf_ranges(void)
{
    cnvs_output *output;

    for (output = &g_first_output; output != NULL; output = output->next) {
        if (output->range_kind == CNVS_SEGMENT_RANGE) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
    }
    return 0;
}

int SHC_CDECL validate_output_range(void)
{
    unsigned int last_high;

    switch (g_output->range_kind) {
    case CNVS_ADDRESS_RANGE:
        if (g_output->first > g_output->last) {
            report_error(CNVS_BAD_RANGE, NULL);
            return 1;
        }
        break;
    case CNVS_SEGMENT_RANGE:
        if (g_output->first_segment > g_output->last_segment) {
            report_error(CNVS_BAD_RANGE, NULL);
            return 1;
        }
        if (g_output->first_segment == g_output->last_segment &&
            g_output->first > g_output->last) {
            report_error(CNVS_BAD_RANGE, NULL);
            return 1;
        }
        // VC4.0 matches the original with last's high half in a local. With
        // both halves in the test, VC4.0 emits 10 fewer bytes.
        last_high = g_output->last >> 16;
        if ((g_output->first >> 16) || last_high) {
            report_error(CNVS_BAD_RANGE, NULL);
            return 1;
        }
        break;
    }
    return 0;
}

int SHC_CDECL append_output(void)
{
    cnvs_output *output;

    output = malloc(sizeof(cnvs_output));
    if (!output) {
        report_error(CNVS_OUT_OF_MEMORY, NULL);
        return 1;
    }
    output->pending_bytes = 0;
    output->next = NULL;
    output->range_kind = CNVS_FULL_OUTPUT;
    output->range_bytes = 0;
    output->first_segment = 0;
    output->last_segment = 0;
    output->record = g_record_words;
    output->has_prior_data = 0;
    output->first = 0;
    output->last = 0;
    g_output->next = output;
    g_output = output;
    return 0;
}

int SHC_CDECL parse_hex_field(const char *text, unsigned int *value)
{
    char digit;
    unsigned int number;
    unsigned int previous = 0;

    if (!*text) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    number = 0;
    for (digit = *text; digit; digit = *++text) {
        if (number < previous) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        previous = number;
        number <<= 4;
        if (digit >= '0' && digit <= '9') {
            number += digit - '0';
        } else if (digit >= 'A' && digit <= 'F') {
            number += digit - 'A' + 10;
        } else {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
    }
    *value = number;
    return 0;
}

void SHC_CDECL free_outputs(void)
{
    cnvs_output *next;

    g_output = g_first_output.next;
    while (g_output != NULL) {
        next = g_output->next;
        free(g_output);
        g_output = next;
    }
}

int SHC_CDECL prepare_outputs(void)
{
    cnvs_output *output;

    if (g_forced_record_type == 0) {
        return 0;
    }
    // A start with a bit above the forced type's address overflows it.
    // Each test skips S3, which takes any start. Its shift of 32 would
    // be undefined.
    for (output = &g_first_output; output != NULL; output = output->next) {
        switch (output->range_kind) {
        case CNVS_ADDRESS_RANGE:
            if (g_forced_record_type != 3 &&
                (output->first >> FORCED_ADDRESS_BITS(g_forced_record_type)) !=
                    0) {
                report_error(CNVS_ADDRESS_OVERFLOW, NULL);
                return 1;
            }
            break;
        case CNVS_SEGMENT_RANGE:
            // The test reads g_output, the last output the command named,
            // in place of the loop's output. It tests only g_output's
            // segment base, not its offset.
            if (g_forced_record_type != 3 &&
                ((int)((unsigned int)g_output->first_segment
                       << g_segment_shift) >>
                 FORCED_ADDRESS_BITS(g_forced_record_type)) != 0) {
                report_error(CNVS_ADDRESS_OVERFLOW, NULL);
                return 1;
            }
            break;
        }
    }
    return 0;
}

int SHC_CDECL prepare_sysrof_ranges(void)
{
    cnvs_output *output;

    for (output = &g_first_output; output != NULL; output = output->next) {
        if (!g_segmented) {
            if (output->range_kind == CNVS_SEGMENT_RANGE) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
        } else if (output->range_kind == CNVS_ADDRESS_RANGE) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        } else if (output->range_kind == CNVS_SEGMENT_RANGE) {
            output->first += (unsigned int)output->first_segment
                             << g_segment_shift;
            output->last += (unsigned int)output->last_segment
                            << g_segment_shift;
        }
    }
    return 0;
}
