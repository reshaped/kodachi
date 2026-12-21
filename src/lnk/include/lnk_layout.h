// The output's layout: its sections grouped and placed (layout/sections.c),
// START (layout/start.c), ROM (layout/rom.c) and the entry point
// (layout/entry.c).
#ifndef LNK_LAYOUT_H
#define LNK_LAYOUT_H

#include "lnk_types.h"

// The records g_start_records has room for.
extern unsigned int g_start_capacity;

// Copies of g_string_table and g_output_sections that the placement passes
// take on entry, and "%lx", the format an address takes in their messages.
extern char *g_output_names;
extern const char g_layout_hex[];
extern lnk_output_section *g_placement_outputs;
extern lnk_output_section *g_unplaced_outputs;

// Report LNK_NO_START_ADDRESS for each output section that START could have
// placed but didn't name. Such a section is OUTPUT_START_UNNAMED and
// SECTION_RELOCATABLE, has an input, and isn't DUMMY.
void SHC_CDECL warn_unplaced_sections(void);

// Lay out the output sections. Prune the START groups and apply START. Then
// place the sections, resolve their symbols and check the result. AUTOPAGE
// without banked addresses reports LNK_AUTOPAGE_WITHOUT_PAGES, and START groups
// with banked addresses LNK_DUPLICATE_PAGE_START, and either exits. With no
// output sections, only START is applied, if given.
void SHC_CDECL layout_sections(void);

// Place the output sections in placement order. Each gets its address, limit
// and size, and each of its inputs an address. A START entry's first section
// keeps START's address. Any other starts at 0 in a relocatable output. In an
// absolute one it follows the section before, aligned. After a START group it
// starts past the highest end any group reached. A section's inputs follow one
// another, but a shared section's all start at its address. Under AUTOPAGE, a
// section or input that would cross a bank's end moves to the next bank. A
// section that starts past g_address_width's reach reports LNK_SECTION_OVERFLOW
// and exits. So does the last placed section's end. With banked addresses the
// reach is 24 bits, and the code LNK_PAGE_OVERFLOW. With 32-bit addresses, an
// end at exactly 2^32 ends the space, unless a START group placed its section.
// Placing any more bytes after that reports LNK_SECTION_OVERFLOW and exits.
// Placement stops at the first section that is DUMMY, absolute or without
// inputs. The absolute sections from there are measured.
void SHC_CDECL place_sections(void);

// Set absolute output's address, limit and size from its inputs. It must have
// an input, and they must start in address order. All empty, they give size 0.
// Once an end wraps past 0xffffffff, only wrapped ends can raise the limit.
void SHC_CDECL measure_absolute_section(lnk_output_section *output);

// Give each export of each module in the link its value, and set its
// SYMBOL_HAS_VALUE. A symbol that already has that bit keeps its value. The
// export's info gives its offset in an input section and that section's
// position in its module's chain. An export in a section that ROM copies is
// resolved in the copy. Its info->section becomes the copy's number. An export
// in a section of a ROM destination, whose rom_copy is IS_ROM_COPY, reports
// LNK_ILLEGAL_ROM_SECTION and exits. Under FORM=R the value is the
// offset. Otherwise it is the section's address plus the offset. A sum past the
// address width, or past 24 bits with banked addresses, reports
// LNK_SYMBOL_OVERFLOW and exits.
void SHC_CDECL resolve_output_symbols(void);

// Sort the output sections into address order, through buffer, which holds
// as many. The sort ends at the first DUMMY section or section without
// inputs. The sections from there on keep their order. Sections at one
// address keep table order. Under FORM=R, nothing moves when every
// section is SECTION_RELOCATABLE. When the first section numbered otherwise is
// absolute, the sections before it stay first, unsorted.
void SHC_CDECL sort_output_sections(lnk_output_section *buffer);

// Report LNK_ADDRESS_SPACE_DUPLICATE where an output section starts at or
// before the end of the one before it. The section's address and the earlier
// one's end are passed, but the message prints neither. Both sections must
// have a size, and two that START groups placed may overlap. The check stops
// at the first DUMMY section or section with no inputs.
void SHC_CDECL check_section_overlap(void);

// Check the output sections against the CPU file's ranges. The check stops at
// the first DUMMY section or section without inputs. A section that reaches
// into a RANGE_INACCESSIBLE range reports LNK_INACCESSIBLE_RANGE. One that
// overlaps another range and runs past its end reports LNK_SECTION_SPANS_AREAS.
// The code gives the addresses past that end. Under CPUCHECK either reports
// LNK_INVALID_MEMORY_MAP instead, and exits. The ranges must ascend: the scan
// for a section stops at the first past its end.
void SHC_CDECL check_cpu_ranges(void);

// Report LNK_SECTION_CROSSES_PAGE for each output section whose address and
// limit lie in different banks. The check stops at the first DUMMY section or
// section without inputs.
void SHC_CDECL check_section_banks(void);

// Grow g_section_map by a slot per output section. Store each section's index
// now in the slot of its original index. Relocations name a section by its
// index from before the sort.
void SHC_CDECL map_output_sections(void);

// Return the first section from index named by the counted string at offset
// name, or -1. A section with no inputs or numbered NUMBER_COPIED is skipped.
// A null sections means g_output_sections.
int SHC_CDECL find_output_section(int name, int index,
                                  const lnk_output_section *sections);

// Copy the output sections into buffer in the order placement takes them.
// The sections with no inputs go last. Before them go the other DUMMY
// sections, and before those the other absolute ones. Each of these groups
// keeps table order. The rest come first in table order, each followed by
// the later sections of its name. Every section in g_output_sections is left
// NUMBER_COPIED, for the caller to copy buffer back over.
void SHC_CDECL partition_sections(lnk_output_section *buffer);

// Number the modules, then gather the input sections of each file that EXCHANGE
// doesn't name into output sections. An input joins the first output of its
// name that matches it. Their numbers, alignments and three attribute bytes
// must be equal. Under ALIGN_SECTION the alignment may differ. An input that no
// output takes starts one of its own. If an output of its name exists,
// LNK_ATTRIBUTE_MISMATCH is reported first. An input joins the end of its
// output's chain. An absolute output's chain is then kept in address order.
void SHC_CDECL group_input_sections(void);

// The caller has just appended a section to output's chain. Move it before
// the first section with a higher address. It stays after any section at its
// own address.
void SHC_CDECL order_input_section(lnk_output_section *output);

// Set number in each module in the link, from 0 in table order. Set
// g_output_modules to their count. The SYSROF output and the entry point name a
// module by this number. Files that EXCHANGE names are skipped. Modules that
// have left the link are unlinked from their chains. A count over 65535 reports
// LNK_TOO_MANY_UNITS and exits.
void SHC_CDECL number_rof_modules(void);

// Return 0 if the counted names a and b are equal, or -1.
int SHC_CDECL compare_names(const char *a, const char *b);

// Copies of g_section_table, g_start_table and g_input_sections that START's
// passes take on entry.
extern int *g_placement_names;
extern lnk_start *g_placement_starts;
extern lnk_input_section *g_placement_inputs;

// Sort g_start_table by the address each entry gives, with its bank above
// bit 15, lowest first. The sort is not stable.
void SHC_CDECL sort_start_groups(void);

// Sort g_start_table, then copy buffer's output sections into g_output_sections
// in placement order. buffer holds them in partition_sections' order, where
// each name's later sections follow its first. The sections START names come
// first, OUTPUT_START_NAMED, with the entry's group in placed. Each brings its
// name's later sections, up to one that is DUMMY or absolute. The first section
// placed for an entry takes the entry's address. The rest follow,
// OUTPUT_START_UNNAMED. Each section copied is left numbered NUMBER_COPIED in
// buffer. A name that buffer doesn't hold reports LNK_SECTION_NOT_FOUND and is
// skipped. Each of these reports its code and exits: a bank:offset address
// without banked addresses, LNK_PAGE_WITHOUT_PAGES; an address wider than
// g_address_width, LNK_SECTION_OVERFLOW; a named section that is DUMMY or not
// SECTION_RELOCATABLE, LNK_ILLEGAL_START_SECTION; a first section the address
// misaligns, LNK_ILLEGAL_START_ALIGNMENT.
void SHC_CDECL apply_start_groups(lnk_output_section *buffer);

// Return 1 if an entry of g_start_table belongs to a START group, or 0.
int SHC_CDECL has_start_group(void);

// Report LNK_ADDRESS_SPACE_DUPLICATE for each START group that begins inside
// the span of the group before it. A group's span is its largest entry's, since
// its entries overlay each other at its address. set_start_size stores that
// span in the group's START record. The span of a one-entry group at the end of
// g_start_table is never stored, and stays 0. A pair of groups passes when
// either span is 0.
void SHC_CDECL check_start_groups(void);

// Return how many START groups remain. Each group has one START record,
// with group 1 until clear_start_group dissolves the group.
int SHC_CDECL count_start_groups(void);

// Report LNK_ADDRESS_SPACE_DUPLICATE for each START record that starts inside
// the span of the one before it. records holds count of them, sorted by
// address, and each one's size holds its span in bytes. A pair passes if
// either has no span. In the originals a count of 0 wraps count - 1, and the
// walk reads past records. The native build returns for it instead.
void SHC_CDECL check_start_overlap(const lnk_start_record *records,
                                   unsigned int count);

// Return the bytes that count sections take when laid end to end.
// g_section_table holds their names from index first. After each section but
// the last, the total rounds up to that section's alignment. A name that no
// output section holds adds nothing.
unsigned int SHC_CDECL measure_start_sections(int count, int first);

// Store size as the span of the first START record at address.
void SHC_CDECL set_start_size(unsigned int address,
                              unsigned int size);

// Sort the START records by address.
void SHC_CDECL sort_start_records(void);

// Search the count START entries at start for the first that names the
// section name. Return its index, or -1.
int SHC_CDECL start_for_section(const char *name,
                                const lnk_start *start, int count);

// Mark each START entry that names no output section START_EMPTY. Then take
// from each group's length the marked entries in it and in the groups before
// it. A group left under 2 is dissolved, but a one-entry group at the table's
// end is never tested. clear_start_group ungroups a dissolved group's START
// record, and each of its entries gains START_DISSOLVED.
void SHC_CDECL prune_start_groups(void);

// Ungroup the first START record at address.
void SHC_CDECL clear_start_group(unsigned int address);

// Copies of g_input_sections, g_output_sections, g_module_table and
// g_rom_table that ROM's passes take on entry.
extern lnk_input_section *g_rom_inputs;
extern lnk_output_section *g_rom_outputs;
extern lnk_module *g_rom_modules;
extern lnk_rom_pair *g_rom_commands;

// Apply each ROM pair. A section serves as a source or destination only if it
// is SECTION_RELOCATABLE and its attribute byte isn't TYPE_DUMMY, a bare DUMMY.
// The source is the first such section of its name, and none reports
// LNK_ROM_SECTION_MISSING. A destination section that exists must serve, have
// the source's attribute byte, and take merge_rom_inputs' copies. Otherwise it
// reports LNK_ILLEGAL_ROM_SECTION. Without one, a new output section of the
// destination's name gets copies of the source's inputs, with rom_copy
// IS_ROM_COPY, and the source's rom_copy names it. Each report exits.
void SHC_CDECL apply_rom(void);

// Copy each input section of output section source, naming the copy name.
// A copy ends its module's chain and adds to its section_count. The copies
// link through next_in_output, and each original's rom_copy names its copy.
// Return the first copy, which exists since source has an input.
int SHC_CDECL copy_rom_inputs(int source, int name);

// Make output section destination the copy of output section source that a
// ROM pair asks for. Return 0. destination must have an input if source has
// one. An input of destination that has a size, or isn't
// SECTION_RELOCATABLE, returns 1 at once. Each input of source gets a copy in
// destination with its size and alignment. The copy is destination's next
// input if that is from the same module. Otherwise it is a new input of the
// source input's module. A new input takes relative, name and attributes from
// destination's first input. Each source input's rom_copy then names its
// copy, and source's names destination. destination and its inputs get
// rom_copy IS_ROM_COPY, which marks what ROM added.
int SHC_CDECL merge_rom_inputs(int source, int destination);

// The entry point's module, by number_rof_modules' number, its section, and
// its bank.
extern int g_entry_module, g_entry_section;
extern unsigned int g_entry_bank;

// Find the output's entry point, and set g_has_entry if there is one. The
// symbol ENTRY names gives it, if a module in the link defines that symbol.
// Otherwise LNK_ILLEGAL_SYMBOL_NAME reports the name. Next, the first input
// that names an entry in a module of the link gives it. A second such input
// reports LNK_ENTRY_REDEFINED. Last, an absolute output takes the address of
// its first code section, if that section has inputs. A banked address splits
// into g_entry_bank and g_entry_address.
void SHC_CDECL resolve_entry(void);

#endif // LNK_LAYOUT_H
