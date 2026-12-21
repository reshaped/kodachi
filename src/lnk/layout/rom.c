// ROM: each named ROM section gets a copy, as a new output section or into an
// empty one the link already has.
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_tables.h"
#include "lnk_types.h"

void SHC_CDECL apply_rom(void)
{
    int target;
    int i, source, first, j, destination;
    const char *name;

    g_rom_commands = g_rom_table;
    g_rom_outputs = g_output_sections;
    for (i = 0; i < g_rom_count; i++) {
        source = 0;
        for (;;) {
            source = find_output_section(g_rom_commands[i].source, source, 0);
            if (source == -1) {
                name = g_string_table + g_rom_commands[i].source + 1;
                report_error(LNK_ROM_SECTION_MISSING, name, 0, 0);
                fatal_exit();
            }
            if (g_rom_outputs[source].number == SECTION_RELOCATABLE &&
                (unsigned char)g_rom_outputs[source].attributes != TYPE_DUMMY) {
                break;
            }
            source++;
        }
        destination = find_output_section(g_rom_commands[i].destination, 0, 0);
        if (destination != -1) {
#if SHC_VC4
            // VC4.1 builds R10's code only through the local attributes. The
            // XOR makes it swap ECX and EDX where it forms the message.
            unsigned char attributes =
                (unsigned char)g_rom_outputs[source].attributes;

            if ((g_rom_outputs[destination].attributes & 255) !=
                (attributes & 255)) {
#elif SHC_VC5
            // VC5.0 builds R26's test only from the XOR, as XOR DL with the
            // byte. The local makes it keep destination on the stack, and
            // compare in DX through MOVZX and AND.
            if ((unsigned char)g_rom_outputs[destination].attributes ^
                (unsigned char)g_rom_outputs[source].attributes) {
#else
            if ((unsigned char)g_rom_outputs[destination].attributes !=
                (unsigned char)g_rom_outputs[source].attributes) {
#endif
                name = g_string_table + g_rom_commands[i].destination + 1;
                report_error(LNK_ILLEGAL_ROM_SECTION, name, 0, 0);
                fatal_exit();
            }
            if (g_rom_outputs[destination].number == SECTION_RELOCATABLE &&
                (unsigned char)g_rom_outputs[destination].attributes !=
                    TYPE_DUMMY) {
                if (merge_rom_inputs(source, destination)) {
                    name = g_string_table + g_rom_commands[i].destination + 1;
                    report_error(LNK_ILLEGAL_ROM_SECTION, name, 0, 0);
                    fatal_exit();
                }
            } else {
                name = g_string_table + g_rom_commands[i].destination + 1;
                report_error(LNK_ILLEGAL_ROM_SECTION, name, 0, 0);
                fatal_exit();
            }
        } else {
            first = copy_rom_inputs(source, g_rom_commands[i].destination);
            target = resize_table(LNK_OUTPUT_SECTIONS, 1);
            g_rom_outputs = g_output_sections;
            g_rom_inputs = g_input_sections;
            for (j = first; j != -1; j = g_rom_inputs[j].next_in_output) {
                g_rom_inputs[j].output = target;
            }
            g_rom_outputs[target].number = g_rom_outputs[source].number;
            g_rom_outputs[target].address = 0;
            g_rom_outputs[target].limit = 0;
            g_rom_outputs[target].size = 0;
            g_rom_outputs[target].alignment = g_rom_outputs[source].alignment;
            g_rom_outputs[target].attributes = g_rom_outputs[source].attributes;
            g_rom_outputs[target].permissions =
                g_rom_outputs[source].permissions;
            g_rom_outputs[target].flags = g_rom_outputs[source].flags;
            g_rom_outputs[target].name = g_rom_commands[i].destination;
            g_rom_outputs[target].first_input = first;
            g_rom_outputs[target].rom_copy = IS_ROM_COPY;
            g_rom_outputs[target].original = target;
            g_rom_outputs[target].info = g_rom_outputs[source].info;
            g_rom_outputs[target].program = g_rom_outputs[source].program;
            g_rom_outputs[target].placed = 0;
            g_rom_outputs[target].fixed = 0;
            g_rom_outputs[source].rom_copy = target;
        }
    }
}

int SHC_CDECL copy_rom_inputs(int source, int name)
{
    int i, j, module, copy, previous, first, count;

    g_rom_commands = g_rom_table;
    g_rom_inputs = g_input_sections;
    g_rom_modules = g_module_table;
    g_rom_outputs = g_output_sections;
#if !defined(_MSC_VER)
    // A source always has an input, so the loop's first pass sets first. The
    // native compiler can't see that, and would warn of an unset value.
    first = -1;
#endif
    i = g_rom_outputs[source].first_input;
    previous = -1;
    count = 0;
    for (; i != -1; count++) {
        module = g_rom_inputs[i].module;
        g_rom_modules[module].section_count++;
        copy = resize_table(LNK_INPUT_SECTIONS, 1);
        g_rom_inputs = g_input_sections;
        if (count == 0) {
            first = copy;
        } else {
            g_rom_inputs[previous].next_in_output = copy;
        }
        g_rom_inputs[copy].relative = g_rom_inputs[i].relative;
        g_rom_inputs[copy].next = -1;
        g_rom_inputs[copy].next_in_output = -1;
        g_rom_inputs[copy].module = module;
        g_rom_inputs[copy].address = 0;
        g_rom_inputs[copy].size = g_rom_inputs[i].size;
        g_rom_inputs[copy].alignment = g_rom_inputs[i].alignment;
        g_rom_inputs[copy].name = name;
        g_rom_inputs[copy].attributes = g_rom_inputs[i].attributes;
        g_rom_inputs[copy].output = -1;
        g_rom_inputs[copy].rom_copy = IS_ROM_COPY;
        j = i;
        while (g_rom_inputs[j].next != -1) {
            j = g_rom_inputs[j].next;
        }
        g_rom_inputs[j].next = copy;
        g_rom_inputs[copy].number = g_rom_inputs[j].number + 1;
        g_rom_inputs[i].rom_copy = copy;
        i = g_rom_inputs[i].next_in_output;
        previous = copy;
    }
    return first;
}

int SHC_CDECL merge_rom_inputs(int source, int destination)
{
    lnk_input_section *inputs;
    lnk_output_section *outputs;
    int first, i, j, next, count, previous, module, copy, tail;

    // inputs and outputs serve the reads up to the check below. resize_table
    // can move the input table, so the merge goes through g_rom_inputs, which
    // it reloads after each growth.
#if SHC_VC5
    // VC5.0 stores g_rom_modules after loading both tables, as R26's original
    // does, only when those loads are volatile.
    g_rom_modules = g_module_table;
    g_rom_inputs = *(lnk_input_section *volatile *)&g_input_sections;
    g_rom_outputs = *(lnk_output_section *volatile *)&g_output_sections;
    inputs = g_rom_inputs;
    outputs = g_rom_outputs;
    first = outputs[destination].first_input;
    i = outputs[source].first_input;
#else
    g_rom_inputs = g_input_sections;
    g_rom_modules = g_module_table;
    g_rom_outputs = g_output_sections;
    inputs = g_input_sections;
    outputs = g_output_sections;
    i = outputs[source].first_input;
    first = outputs[destination].first_input;
#endif
    for (j = first; j != -1; j = inputs[j].next_in_output) {
        if (inputs[j].relative != SECTION_RELOCATABLE || inputs[j].size) {
            return 1;
        }
    }
    next = first;
    count = 0;
    previous = -1;
    while (i != -1) {
        if (next == -1) {
            module = g_rom_inputs[i].module;
            g_rom_modules[module].section_count++;
            copy = resize_table(LNK_INPUT_SECTIONS, 1);
            g_rom_inputs = g_input_sections;
            g_rom_inputs[copy].relative = g_rom_inputs[first].relative;
            g_rom_inputs[copy].next = -1;
            g_rom_inputs[copy].next_in_output = -1;
            g_rom_inputs[copy].module = module;
            g_rom_inputs[copy].name = g_rom_inputs[first].name;
            g_rom_inputs[copy].attributes = g_rom_inputs[first].attributes;
            tail = i;
            while (g_rom_inputs[tail].next != -1) {
                tail = g_rom_inputs[tail].next;
            }
            g_rom_inputs[tail].next = copy;
            g_rom_inputs[copy].number = g_rom_inputs[tail].number + 1;
            g_rom_inputs[previous].next_in_output = copy;
        } else {
            if (g_rom_inputs[i].module == g_rom_inputs[next].module) {
                copy = next;
                next = g_rom_inputs[next].next_in_output;
            } else {
                module = g_rom_inputs[i].module;
                g_rom_modules[module].section_count++;
                copy = resize_table(LNK_INPUT_SECTIONS, 1);
                g_rom_inputs = g_input_sections;
                // Both originals store next in each branch. With one store
                // ahead of the test, VC4.1 and VC5.0 build it once. The
                // function is then 26 bytes shorter in R10 and 13 in R26.
                if (count == 0) {
                    g_rom_outputs[destination].first_input = copy;
                    g_rom_inputs[copy].next_in_output = next;
                } else {
                    g_rom_inputs[copy].next_in_output = next;
                    g_rom_inputs[previous].next_in_output = copy;
                }
                g_rom_inputs[copy].relative = g_rom_inputs[first].relative;
                g_rom_inputs[copy].next = -1;
                g_rom_inputs[copy].module = module;
                g_rom_inputs[copy].name = g_rom_inputs[first].name;
                g_rom_inputs[copy].attributes = g_rom_inputs[first].attributes;
                tail = i;
                while (g_rom_inputs[tail].next != -1) {
                    tail = g_rom_inputs[tail].next;
                }
                g_rom_inputs[tail].next = copy;
                g_rom_inputs[copy].number = g_rom_inputs[tail].number + 1;
                next = g_rom_inputs[copy].next_in_output;
            }
        }
        g_rom_inputs[copy].address = 0;
        g_rom_inputs[copy].size = g_rom_inputs[i].size;
        g_rom_inputs[copy].alignment = g_rom_inputs[i].alignment;
        g_rom_inputs[copy].output = -1;
        g_rom_inputs[copy].rom_copy = IS_ROM_COPY;
        g_rom_inputs[i].rom_copy = copy;
        i = g_rom_inputs[i].next_in_output;
        previous = copy;
        count++;
    }
    for (j = g_rom_outputs[destination].first_input; j != -1;
         j = g_rom_inputs[j].next_in_output) {
        g_rom_inputs[j].output = destination;
        g_rom_inputs[j].rom_copy = IS_ROM_COPY;
    }
    g_rom_outputs[destination].address = 0;
    g_rom_outputs[destination].limit = 0;
    g_rom_outputs[destination].size = 0;
    g_rom_outputs[destination].rom_copy = IS_ROM_COPY;
    g_rom_outputs[destination].original = destination;
    g_rom_outputs[source].rom_copy = destination;
    return 0;
}
