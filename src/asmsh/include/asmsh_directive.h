// The directives: their dispatch (directive/dispatch.c), the directives of
// the location and the sections (directive/location.c), of symbols
// (directive/assign.c, directive/symbols.c), of data (directive/data.c,
// directive/float.c), of the listing (directive/listing.c, page.c, list.c)
// and of the assembly's settings (directive/control.c, settings.c,
// output.c).
//
// A directive has a handler for the first pass, and one for the second if
// it has anything left to do there. The first reads the statement's
// operands and queues a TAG_DIRECTIVE packet, whose first byte is the
// directive's code. The second finds the packet's data in g_packet.
//
// What the contracts below leave unsaid is common to the handlers. A label
// on a directive that defines none reports
// ASMSH_ILLEGAL_SYMBOL_DEFINITION_811 and is not defined. A missing operand
// reports ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, and one that is no value
// ASMSH_ILLEGAL_OPERAND_506. A value that must be a number and names a
// symbol reports ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502. Text after the last
// operand reports ASMSH_TOO_MANY_OPERANDS_OR_ILLEGAL_COMMENT. A full queue
// reports ASMSH_MEMORY_OVERFLOW_902, which ends the run.
#ifndef ASMSH_DIRECTIVE_H
#define ASMSH_DIRECTIVE_H

#include "asmsh_statement.h"

// A directive's packet, which its handler builds and reads in PACKET, starts
// with the directive's code, which the second pass dispatches by. Its
// operands follow. These are the bytes of a packet that holds a value after
// the code, its high word and then its low, each high byte first, and where
// the low word starts.
#define VALUE_PACKET_BYTES 9
#define VALUE_PACKET_LOW 5

// Set g_render_address_set, for a handler that has set g_render_address.
#if SHC_VC4
// R26's originals of .FDATA's and the .SRES family's handlers store the 1
// from BL, which holds it through the handler. VC4.0 at /O2 holds it there
// only for a volatile store.
#define SET_RENDER_ADDRESS()                                                   \
    (*(volatile unsigned char *)&g_render_address_set = 1)
#else
#define SET_RENDER_ADDRESS() (g_render_address_set = 1)
#endif

// Run the statement's directive in the first pass. A row without a handler
// reports ASMSH_INTERNAL_ERROR_930.
void SHC_CDECL run_directive_first_pass(void);

// Run the second-pass handler of the directive whose code starts g_packet.
// A row without one reports ASMSH_INTERNAL_ERROR_930. For a code that no
// row has, the originals call an unset pointer, and the native build
// reports ASMSH_INTERNAL_ERROR_930.
void SHC_CDECL run_directive_second_pass(void);

// .ALIGN n. Move the location up to a multiple of n, and queue the new
// location. n must be a number from 1 to 2^31, and in a section that LOCATE
// didn't place, no greater than the section's alignment. Any other n reports
// ASMSH_ILLEGAL_BOUNDARY_VALUE_510 and moves nothing. An n that is no power
// of two makes the same report, and the next power of two is used. A gap
// tells the section's REPEAT loop of an alignment.
void SHC_CDECL queue_alignment(void);

// .ALIGN in the second pass. Move the location to the one queued. In a
// CODE or a COMMON section the gap is filled with NOPs, after a byte of 9
// if it is odd. A DATA, STACK or DUMMY section's is left unwritten.
void SHC_CDECL write_alignment(void);

// .ORG address. Set the location and queue it. In a section that LOCATE
// placed, the address must be a number no lower than the section's base. In
// a DUMMY section it must be a number. In any other it may also be an
// address in the current section. An address past 32 bits or below the base
// reports ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND, and any other value
// ASMSH_INVALID_VALUE_IN_OPERAND. The section's end is raised and its REPEAT
// loop told of an .ORG even if the address is then refused.
void SHC_CDECL queue_origin(void);

// .ORG in the second pass: raise the section's end and set the location.
void SHC_CDECL read_origin(void);

// .SECTION name[,type][,LOCATE=address or ALIGN=n]. Make name the current
// section, as a new section or one named before, and queue it. The type is
// CODE, DATA, STACK, COMMON or DUMMY, and CODE if none is given. A new
// section is aligned to 4 unless ALIGN says otherwise. The section left
// has its pool released and its line entries closed, and a new block of
// local labels starts.
//
// Text that is no name reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202, and
// a local label ASMSH_ILLEGAL_LOCAL_LABEL. A name over NAME_LIMIT bytes
// reports ASMSH_INTERNAL_ERROR_812 and is cut to them. A register's name
// reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, and one defined as
// something else ASMSH_MULTIPLE_SYMBOLS. An unknown type or third operand
// reports ASMSH_ILLEGAL_OPERAND_505, and a LOCATE address past 32 bits
// ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND. An ALIGN outside 1 to 2^31 reports
// ASMSH_ILLEGAL_BOUNDARY_VALUE_510 and leaves 4. One that is no power of two
// makes the same report, and the next power of two is used. One below 4
// reports ASMSH_ILLEGAL_BOUNDARY_VALUE_817, and is used. Naming a section
// again with another type, with any LOCATE, or with another ALIGN reports
// ASMSH_SECTION_ATTRIBUTE_MISMATCH and changes none of the three.
//
// A LOCATE whose address is refused still marks a new section as placed,
// at 0. The originals leave parts of the new section's record unset
// before append_section copies it.
void SHC_CDECL queue_section(void);

// .SECTION in the second pass, and each section place_pending_pools
// returns to: raise the end of the section left, and make the one queued
// current.
void SHC_CDECL read_section(void);

// Write out every pool that still holds literals, at .END: the current
// section's first, then each other section's, after queuing a return to
// that section. A pool that isn't due gets a BRA over it. Every pool's
// slot is freed. The last section returned to stays current.
void SHC_CDECL place_pending_pools(void);

// .END [address]. End the first pass: close the line entries, place the
// pending pools, and set and queue the program's entry point. The address
// must be a number in a CODE section that LOCATE placed, or an address in a
// CODE section. Any other value reports
// ASMSH_ILLEGAL_EXECUTION_START_ADDRESS. An .END that the reader supplied at
// the input's end reports ASMSH_END_NOT_FOUND.
void SHC_CDECL queue_end_directive(void);

// .END in the second pass: raise the section's end, list the entry
// address if there is one, and end the pass. With an entry point the
// current section becomes the entry's, though neither its id nor the
// location follows.
void SHC_CDECL read_end_directive(void);

// label .EQU value. Define the label as the value and queue the value for
// the listing. A value that names an import is kept as its terms in the
// symbol's saved, for each use to evaluate. A value that names an undefined
// symbol, that adds an import to an address in a section, or that combines
// addresses reports ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND. A refused
// operand still defines the label, as 0. A failed allocation of the terms
// reports ASMSH_MEMORY_OVERFLOW_958.
//
// A missing label reports ASMSH_SYMBOL_NOT_FOUND, and a local one
// ASMSH_ILLEGAL_LOCAL_LABEL, both before the operand is read. A label that
// is a register's name reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, and
// one defined before ASMSH_MULTIPLE_SYMBOLS.
void SHC_CDECL queue_equate(void);

// .EQU in the second pass: list the value's low word.
void SHC_CDECL read_equate(void);

// label .ASSIGN value. Give the label the value, as .EQU does, but let a
// later .ASSIGN give it another. Only a label defined as something else
// reports ASMSH_MULTIPLE_SYMBOLS. A value that names an import is refused as
// one that names an undefined symbol is. The value is queued with the symbol
// for the second pass to assign again.
void SHC_CDECL queue_assignment(void);

// .ASSIGN in the second pass: list the value's low word, and give the
// symbol the value and the section queued.
void SHC_CDECL read_assignment(void);

// label .REG name or label .REG (name). Define the label as another name
// of a general register, or of an earlier .REG name. Any other name reports
// ASMSH_ILLEGAL_REGISTER_NAME_513, and an unknown one is added to the symbol
// table first. A missing name, a parenthesis without its match and text
// after the name report ASMSH_SYNTAX_ERROR_IN_DIRECTIVE. Text that is no
// name reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202, and a local label
// ASMSH_ILLEGAL_LOCAL_LABEL. A name over NAME_LIMIT bytes reports
// ASMSH_SYMBOL_NAME_TOO_LONG and is cut to them. A refused operand leaves
// the label undefined. The label's own errors are .EQU's.
void SHC_CDECL assign_register(void);

// label .FREG name. As .REG, for a floating-point register: FRn, DRn,
// XDn or FVn, or an earlier .FREG name. On a CPU without a floating-point
// unit it reports ASMSH_ILLEGAL_MNEMONIC and does nothing else.
void SHC_CDECL assign_float_register(void);

// .EXPORT, .IMPORT and .GLOBAL name[,name...]. Flag each name
// SYMBOL_EXPORT, SYMBOL_IMPORT or SYMBOL_GLOBAL, adding it to the symbol
// table if it is new, and queue the symbol. .IMPORT and .GLOBAL note the
// line as the place of a name not yet defined. A name that one of the three
// has declared before reports ASMSH_MULTIPLE_SYMBOLS. Text that is no name
// reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202, a local label
// ASMSH_ILLEGAL_LOCAL_LABEL, and a register's name
// ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201. A name over NAME_LIMIT bytes
// reports ASMSH_SYMBOL_NAME_TOO_LONG and is cut to them.
void SHC_CDECL queue_export_symbols(void);
void SHC_CDECL queue_import_symbols(void);
void SHC_CDECL queue_global_symbols(void);

// .EXPORT, .IMPORT and .GLOBAL in the second pass, when every symbol is
// settled. An export must be a label or an .EQU name, outside a DUMMY
// section, and its value can't be kept as terms. An undefined one reports
// ASMSH_UNDEFINED_EXPORT_SYMBOL and any other ASMSH_INVALID_EXPORT_SYMBOL,
// and both lose SYMBOL_EXPORT. An import that the program defines reports
// ASMSH_INVALID_IMPORT_SYMBOL and loses SYMBOL_IMPORT. A global whose value
// is kept as terms, or that begin_second_pass has left SYMBOL_GLOBAL,
// reports ASMSH_INVALID_EXPORT_SYMBOL and loses the flag.
void SHC_CDECL check_export_symbol(void);
void SHC_CDECL check_import_symbol(void);
void SHC_CDECL check_global_symbol(void);

// .DEBUG ON or .DEBUG OFF. Set g_debug_symbols to DEBUG_SYMBOLS_ON or
// DEBUG_SYMBOLS_OFF. Any other operand reports ASMSH_ILLEGAL_OPERAND_505.
void SHC_CDECL set_debug_symbols(void);

// The data directives each start the same way: open the initial section if
// there is none, flush the pool as at data, open the statement's line
// entry, define the label, and tell the section's REPEAT loop of data. An
// item of 2 or 4 bytes at an address its size doesn't divide reports
// ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, once a statement.
//
// In both passes, .DATAB, .SDATAB, .FDATAB, .RES and .FRES leave their bytes
// in g_statement_size, for the pass to move the location by. The others take
// a list. They move the location past each item and leave g_statement_size
// 0.
//
// .DATA value[,value...] and .XDATA, which reads fixed-point numbers.
// Queue the item size, by the statement's size, then each value's terms,
// and move the location past each. A value that fails keeps its place and
// goes out as 0.
void SHC_CDECL queue_data(void);
void SHC_CDECL queue_xdata(void);

// .DATA and .XDATA in the second pass: evaluate each value, list it and
// write it. A number that fits the item neither signed nor unsigned reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_835 and is cut. The two are the same
// code.
void SHC_CDECL write_data(void);
void SHC_CDECL write_xdata(void);

// .DATAB count,value. Queue the count and the value, to be written count
// times. The count must be a number above 0 whose items' bytes fit 32 bits.
// Any other reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_508 and stores
// nothing.
void SHC_CDECL queue_datab(void);

// .DATAB in the second pass: evaluate the value, list it once and write it
// count times.
void SHC_CDECL write_datab(void);

// .SDATA, .SDATAC and .SDATAZ "string"[,"string"...]. Queue each string
// and move the location past it. .SDATAC puts the string's length before
// it in a byte, and .SDATAZ a 0 after it. .SDATA passes over an empty
// string without a report.
void SHC_CDECL queue_sdata(void);
void SHC_CDECL queue_sdatac(void);
void SHC_CDECL queue_sdataz(void);

// The three in the second pass: list and write each string, with its
// length or its 0.
void SHC_CDECL write_sdata(void);
void SHC_CDECL write_sdatac(void);
void SHC_CDECL write_sdataz(void);

// .SDATAB count,"string". Queue the count and the string, to be written
// count times. A count of 0, or one whose strings' bytes don't fit 32 bits,
// reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_508 and stores nothing. An empty
// string stores nothing, without a report.
void SHC_CDECL queue_sdatab(void);

// .SDATAB in the second pass: list the string once and write it count
// times.
void SHC_CDECL write_sdatab(void);

// .RES count. Reserve count items of the statement's size, and queue the
// bytes. The count is checked as .DATAB's.
void SHC_CDECL queue_res(void);

// .RES in the second pass: list the low word of the bytes reserved.
void SHC_CDECL read_res(void);

// .SRES, .SRESC and .SRESZ size[,size...]. Reserve each size in bytes, and
// queue it. .SRES takes a size above 0 that fits 32 bits. Any other reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_508 and reserves nothing. .SRESC and .SRESZ
// reserve a byte more, for a string's length or its 0, and take a size from
// 0 to 255. Any other reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_508 and counts
// as 255.
void SHC_CDECL queue_sres(void);
void SHC_CDECL queue_sresc(void);
void SHC_CDECL queue_sresz(void);

// The three in the second pass: move the location past each size, and
// list their total. The three are the same code.
void SHC_CDECL write_sres(void);
void SHC_CDECL write_sresc(void);
void SHC_CDECL write_sresz(void);

// 1 once ASMSH_OPTION_MISMATCH_FOR_FLOATING_DIRECTIVE has been reported:
// the warning a floating directive gives once a run, on SH3E or SH2E under
// ROUND=NEAREST or DENORMALIZE=ON.
extern char g_float_warning;

// .FDATA value[,value...]. Queue each floating constant, in the precision
// of the statement's size, S or D, and move the location past it. Each
// single at an address that 4 doesn't divide, and each double where 8
// doesn't, reports ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816.
void SHC_CDECL queue_fdata(void);

// .FDATA in the second pass: write each constant and list it. The listing
// takes the bytes after the object writer has put them in the output's
// order, so a little-endian run lists them reversed, where .DATA does
// not.
void SHC_CDECL write_fdata(void);

// .FDATAB count,value. Queue the count and the constant, to be written
// count times. The count is checked as .DATAB's.
void SHC_CDECL queue_fdatab(void);

// .FDATAB in the second pass: write the constant count times and list it
// once, in the output's order as .FDATA's are.
void SHC_CDECL write_fdatab(void);

// .FRES count. Reserve count singles or doubles, and queue the bytes. The
// count is checked as .DATAB's.
void SHC_CDECL queue_fres(void);

// .FRES in the second pass: list the low word of the bytes reserved.
void SHC_CDECL read_fres(void);

// .FORM LIN=n[,COL=n]. Queue each dimension through queue_page_dimension.
// Any other operand reports ASMSH_ILLEGAL_OPERAND_505.
void SHC_CDECL queue_page_form(void);

// Queue the page dimension that the length bytes at text give, the text
// after LIN or COL, unless the command line set that dimension. kind is
// DIMENSION_LINES or DIMENSION_COLUMNS. Lines are held to 20 to 255 and
// columns to 79 to 255. A negative number becomes 255. Text without an '='
// and a value after it reports ASMSH_SYNTAX_ERROR_IN_DIRECTIVE.
#define DIMENSION_LINES 1
#define DIMENSION_COLUMNS 2
void SHC_CDECL queue_page_dimension(int kind, char *text,
                                    int length);

// .FORM in the second pass: set the page's length or its width.
void SHC_CDECL read_page_dimension(void);

// .HEADING "title". Queue the title, HEADING_BYTES of it at most, where ""
// is one quote. An empty title is one blank. A title without its quotes
// reports ASMSH_SYNTAX_ERROR_IN_DIRECTIVE and is not queued. One left open,
// or with text after its quotes, makes the same report and is queued.
#define HEADING_BYTES 60
void SHC_CDECL queue_page_title(void);

// .HEADING in the second pass: set the page's title.
void SHC_CDECL read_page_title(void);

// .PAGE. Queue a page break. The line itself is not listed.
void SHC_CDECL queue_page_break(void);

// .PAGE in the second pass: have the next line start a page, if the
// listing shows this place.
void SHC_CDECL read_page_break(void);

// .SPACE [n]. Queue n blank lines, 1 without an operand, held to 1 to
// 50. The line itself is not listed.
void SHC_CDECL queue_page_space(void);

// .SPACE in the second pass: list the blank lines, as many as the page
// takes before it is full. In the originals a page that is over full lists
// about 2^32 lines.
void SHC_CDECL read_page_space(void);

// .PRINT option[,option...]. Set the listing's parts, each once: SRC or
// NOSRC, SCT or NOSCT, CREF or NOCREF, LIST or NOLIST. A second setting
// that differs reports ASMSH_EXCLUSIVE_DIRECTIVES, and any other name
// ASMSH_ILLEGAL_OPERAND_505.
void SHC_CDECL set_print_options(void);

// .LIST's options, as the first pass queues them. Each pair turns a part
// of the source listing on and off: the listing itself, the object code
// past a line's first row, the conditionals a branch skips, the macro
// definitions, the macro calls, and the expansions.
#define LIST_ON 1
#define LIST_OFF 2
#define LIST_CODE 3
#define LIST_NOCODE 4
#define LIST_COND 5
#define LIST_NOCOND 6
#define LIST_DEF 7
#define LIST_NODEF 8
#define LIST_CALL 9
#define LIST_NOCALL 10
#define LIST_EXP 11
#define LIST_NOEXP 12

// .LIST option[,option...]. Queue each option. Any other name reports
// ASMSH_ILLEGAL_OPERAND_505. The line itself is not listed.
void SHC_CDECL queue_list_options(void);

// Queue one LIST_ code.
void SHC_CDECL queue_list_option(char code);

// .LIST in the second pass: set the option's entry of g_list_settings.
void SHC_CDECL read_list_option(void);

// .PROGRAM name. Set the object's program name, once: a second .PROGRAM
// reports ASMSH_MULTIPLE_MODULE_NAMES. Text that is no name, a local label
// and a name over NAME_LIMIT bytes report as .SECTION's do. The name is not
// looked up as a symbol.
void SHC_CDECL set_program_name(void);

// .RADIX B, Q, D or H. Set g_default_radix. Any other operand reports
// ASMSH_ILLEGAL_OPERAND_505.
void SHC_CDECL set_default_radix(void);

// .CPU name. Set the target CPU, unless the command line chose one. It
// must come before the first statement that settles the CPU, and only
// once: otherwise it reports ASMSH_ILLEGAL_CPU_POSITION. An unknown name
// reports ASMSH_ILLEGAL_OPERAND_505. A refused .CPU still settles the
// CPU.
void SHC_CDECL set_cpu_directive(void);

// .ENDIAN BIG or .ENDIAN LITTLE. Queue the byte order of the data that
// follows. The program's first .ENDIAN, if it is LITTLE, also sets the
// order the object file states. Any other operand reports
// ASMSH_ILLEGAL_OPERAND_505.
void SHC_CDECL queue_endian(void);

// .ENDIAN in the second pass: set the order the data is written in.
void SHC_CDECL read_endian(void);

// .OUTPUT option[,option...]. Set the object output, each choice once: OBJ
// or NOOBJ, and DBG, NODBG, DBG=SYSROF or DBG=DWARF. A second choice that
// differs reports ASMSH_EXCLUSIVE_DIRECTIVES, and an unknown name
// ASMSH_ILLEGAL_OPERAND_505. DBG with text other than an '=' after it
// reports ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, and another format after DBG=
// ASMSH_ILLEGAL_OPERAND_506. The originals index the character table with
// a signed char after DBG.
void SHC_CDECL set_output_options(void);

// .POOL. Write the section's literal pool here, with a BRA over it unless
// the code before it can't fall through. Under -LITERAL it does so only if
// the option names POOL. At an odd address, in a delay slot, or right
// after an unconditional branch whose delay slot is still to come, it
// reports ASMSH_ILLEGAL_POOL_POSITION. Inside a REPEAT loop it reports
// ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP. A label is defined, and starts
// no block of local labels.
void SHC_CDECL place_pool(void);

// .NOPOOL. Keep the pool that is due after a delay slot from going out
// here. Anywhere but right after a delayed branch's delay slot it reports
// ASMSH_ILLEGAL_NOPOOL_POSITION.
void SHC_CDECL suppress_pool(void);

// .LINE ["file",]n. Map the lines that follow to line n of the file, for
// the debug information and the reports: add a link to the source's line
// map and queue the directive. A new file name joins the object's source
// files. Inside a macro call, an .AWHILE or an .AREPEAT it reports
// ASMSH_ILLEGAL_LINE_POSITION.
//
// A malformed operand and a line of 0 or over g_line_maximum, 65535, report
// ASMSH_ILLEGAL_OPERAND_523. So does a file name whose last part holds a
// blank, a '-' or a byte from 0x80 up, or whose drive has no '\' after it.
// A failed allocation reports ASMSH_MEMORY_OVERFLOW_953.
void SHC_CDECL queue_line_mapping(void);

// .LINE in the second pass: have advance_mapping move to the next link
// once the line is listed.
void SHC_CDECL read_line_mapping(void);

// .COMMAND. Define the label, if there is one, and pass over the operands
// unread. The label is not checked against the section's REPEAT loop.
void SHC_CDECL skip_command(void);

// label .DEFINE "string". Add the label to the names that the source
// reader replaces with the string, and queue the directive. A name that
// -DEFINE gave is left as it was. A label over DEFINE_NAME_BYTES reports
// ASMSH_SYMBOL_NAME_TOO_LONG and is cut to them. A missing label or string,
// a label of '$', a string left open and text right after its quote report
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603, and a local label
// ASMSH_ILLEGAL_LOCAL_LABEL. Text after a blank reports
// ASMSH_UNNECESSARY_CHARACTER, and the name is still added. In the originals
// a string of 255 bytes that never closes gets no terminator.
void SHC_CDECL queue_define(void);

// .DEFINE in the second pass: have mark_define_reached mark the name once
// the line is listed.
void SHC_CDECL read_define(void);

#endif // ASMSH_DIRECTIVE_H
