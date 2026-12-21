// The lines of the assembly text and of the listing, the listing's pages, and
// what they share with the object writer: label sums, relocation expressions,
// symbol and section lookups, and messages (listing). Also the page title
// (platform/listing_title.c).
#ifndef SHCASM_LISTING_H
#define SHCASM_LISTING_H

#include "shcasm_types.h"

// A line's width, where the request gives none.
#define SHCASM_DEFAULT_LINE_WIDTH 132
// The blank lines that end a listing page.
#define SHCASM_PAGE_FOOT_LINES 4
// The bytes of an assembly text line.
#define SHCASM_TEXT_LINE_SIZE 256

// The fields of a line, as put_text_at_column's col numbers them, and where
// each starts. A listing line has 26 columns before its label.
#define SHCASM_FIELD_LABEL 0
#define SHCASM_FIELD_MNEMONIC 1
#define SHCASM_FIELD_OPERAND 2
#define SHCASM_FIELD_COMMENT 3
#define SHCASM_MNEMONIC_COLUMN 10
#define SHCASM_OPERAND_COLUMN 22
#define SHCASM_COMMENT_COLUMN 33

// The object code that waits to be listed: rows of hex digits, one to a listing
// line.
#define SHCASM_CODE_ROWS 256
#define SHCASM_CODE_ROW_WIDTH 10

// The bytes of a section's name, with its NUL.
#define SHCASM_SECTION_NAME_SIZE 32

// The tag of the program's own source file. Any other is an include file's.
#define SHCASM_MAIN_SOURCE_FILE 1

// Where each field starts. The assembly text and the listing share it, and
// open_output_stream points it into the line of the one it opened last.
extern char *g_column_starts[4];
// The listing line's fields before its label. The continuation mark is a '+'
// where the line goes on from the one before.
extern char *g_listing_section_field;
extern char *g_listing_location_field;
extern char *g_listing_code_field;
extern char *g_listing_continuation_mark;

// The code rows, the last of them in use or -1, the next to be listed, and the
// next free column of the last. A full column starts a new row.
extern char g_listing_code_rows[SHCASM_CODE_ROWS][SHCASM_CODE_ROW_WIDTH];
extern short g_listing_code_row_last;
extern short g_listing_code_row_next;
extern short g_listing_code_column_pos;

extern short g_listing_page_number;
// The page's lines, with the one that waits to be written. A page is full at
// the request's list_length less its foot. A list_length of 0 fills a page only
// when this count passes 32767 and turns negative.
extern short g_listing_page_line_count;
#define SHCASM_PAGE_IS_FULL(req)                                               \
    ((g_listing_page_line_count >                                              \
          (req)->list_length - SHCASM_PAGE_FOOT_LINES &&                       \
      (req)->list_length != 0) ||                                              \
     g_listing_page_line_count < 0)
// 1 while inline assembly is copied: text starts at the line's cur whatever its
// col, and a full line goes out with no line end.
extern int g_line_wrap_disabled;

// The file and the line number of the next line of the source listing stream,
// which has them before the line's text.
extern unsigned short g_source_listing_file;
extern unsigned int g_source_listing_line;
// The last that copy_source_lines_to_listing was asked for.
extern short g_listing_last_source_file;
extern unsigned short g_listing_last_source_line;

extern char g_label_name_buffer[];
// write_listing_line puts a line end in it, and the rest stays zero.
extern char g_listing_blank_line[];
extern char g_listing_header_buffer[];
// format_page_number's digits and their count.
extern char g_page_num_buf[];
extern short g_page_num_len;
// "PAGE ". format_listing_page_header adds the spaces that right-align the page
// number, and cuts them off again.
extern char g_page_label_buf[];

// The titles of the C compiler and, before R31, of the C++ compiler.
extern char *g_c_title_str;
#if SHC_RELEASE < 5031
extern char *g_cpp_title_str;
#endif
extern const char *g_hex_digits;
// ".B", ".W" and ".L", by SHC_SIZE_ number.
extern const char *g_size_suffixes[];

extern char g_str_newline[];
extern char g_str_two_spaces[];
extern const char g_str_colon[];
extern const char g_str_disp_4[];
extern const char g_str_disp_8[];
extern const char g_str_disp_16[];
extern const char g_str_disp_32[];
extern const char g_str_file_name_prefix[];
extern const char g_str_file_name_indent[];
extern const char g_str_g0_label[];
extern const char g_str_int_min[];
extern const char g_str_listing_cols_1[];
extern const char g_str_listing_cols_2[];
extern const char g_str_obj_listing_banner[];
extern const char g_str_obj_prog_empty[];
// "PCDB", the letters that name a section whose own name is too long.
extern const char g_str_pcdb[];
extern const char g_str_rparen_label[];
extern const char g_str_sec_g0[];
extern const char g_str_sec_g1[];
extern const char g_str_startof[];

// Add the low byte, the low word or all of value to the code rows as
// append_listing_object_code does.
void SHC_CDECL list_object_code_byte(int value, short reloc_flag);
void SHC_CDECL list_object_code_word(int value, short reloc_flag);
void SHC_CDECL list_object_code_long(int value, short reloc_flag);

// Add the byte, word or longword at ptr, as its SHC_SIZE_ number size_kind
// says. Any other size_kind adds nothing.
void SHC_CDECL list_object_code_value(const void *ptr, short size_kind,
                                      short reloc);

// Add the low nbytes bytes of val to the code rows in hex, high byte first.
// With reloc set they go between '<' and '>' on one row, with a space before
// them unless they start it. Other bytes fill the row and run on to the next.
// Bytes past the last row are dropped.
void SHC_CDECL append_listing_object_code(int val, short nbytes, short reloc);

// Write the low nbytes bytes of val to out as twice as many hex digits, high
// digit first and with no NUL.
void SHC_CDECL format_hex_digits(int val, short nbytes, char *out);

// Write loc in eight hex digits in the listing line's location field.
void SHC_CDECL format_listing_location(int loc);

// Write the first three characters of the current section's name, for sec_kind,
// in the listing line's section field.
void SHC_CDECL format_listing_section_column(short sec_kind);

// Write the label sym_id in field col of chan, after a '-' for a negative ID. A
// symbol with SHC_AS_EXTERN_LINKAGE is '_' and its name, and any other 'L' and
// its ID. SHC_LABEL_GBR_BASE is "-(STARTOF $G0)". In the label field a ':'
// follows, and an 'L' label is counted in g_new_symbol_count. An unknown ID
// ends the run, as find_symbol_by_id says.
void SHC_CDECL write_label_name(short chan, short sym_id, short col);

// Write off in decimal in chan's operand field. Where need_plus is 1, a '+'
// comes before a positive off, and an off of 0 is left out.
void SHC_CDECL write_operand_offset(short chan, int off, short need_plus);

// Write '@' and val in decimal in chan's operand field. Nothing calls it, and
// R10's original lacks it.
void SHC_CDECL write_at_decimal(short chan, int val);

// Write register reg's name, from g_register_names, in chan's operand field.
void SHC_CDECL write_register_name(short chan, short reg);

// Write '#', *val_ptr in decimal and size_kind's suffix in chan's operand
// field. Nothing calls it, and R10's original lacks it.
void SHC_CDECL write_immediate_with_size(short chan, const int *val_ptr,
                                         int size_kind);

// Write ".B", ".W" or ".L" in field col of chan. size_kind must be
// SHC_SIZE_BYTE, SHC_SIZE_WORD or SHC_SIZE_LONG.
void SHC_CDECL write_size_suffix(short chan, short size_kind, short col);

// Write the suffix of a displacement's width in chan's operand field: ":8",
// ":16" or ":32" for the SHC_SIZE_ numbers, and ":4" for SHCASM_DISP4_KIND. Any
// other kind writes nothing. Nothing calls it, and R10's original lacks it.
#define SHCASM_DISP4_KIND 4
void SHC_CDECL write_displacement_width_suffix(short chan, short kind);

// Write val in decimal in field col of chan, after a '-' if it is negative.
void SHC_CDECL write_decimal(short chan, int val, short col);

// Write the low byte, the low word or all of val in hex in field col of
// chan.
void SHC_CDECL write_hex_byte(short chan, int val, short col);
void SHC_CDECL write_hex_word(short chan, int val, short col);
void SHC_CDECL write_hex_long(short chan, int val, short col);

// Write ch as put_text_at_column writes a text.
void SHC_CDECL put_char_at_column(short chan, char ch, short col);

// Write text in chan's line from the start of field col, or from the line's cur
// if that is further. A label that reaches the comment field ends its line.
//
// A full line is broken after its last comma from the operand field on, and
// what follows the comma goes on in field col of a next line, marked '+'. An
// assembly text line with no such comma reports SHCASM_MSG_UNBREAKABLE_LINE,
// which ends the run. g_line_wrap_disabled says what happens while it is 1.
void SHC_CDECL put_text_at_column(short chan, const char *text, short col);

// End chan's line: flush_src_line for the assembly text, and
// flush_listing_entry for any other.
void SHC_CDECL flush_output_line(short chan);

// Write the listing's line, with the next code row in it, where it has text or
// a code row waits. A full page ends first. The line is left blank. A failed
// write reports its message, which ends the run.
void SHC_CDECL flush_listing_line(void);

// Write the listing's line and every code row that waits, one to a line, and
// empty the code rows.
void SHC_CDECL flush_listing_entry(void);

// Write the assembly text's line, if it holds anything, and leave it blank. A
// failed write reports its message, which ends the run.
void SHC_CDECL flush_src_line(void);

// Start a listing page: end the one before with its foot, then write the title
// and a blank line. Page 1 adds the banner and the source file's name, wrapped
// to the line's width. An empty program's page 1 has a notice in the name's
// place. Any other program's every page has the column heads between two blank
// lines.
//
// g_listing_page_line_count then counts those lines and the one that waits to
// be written. An empty program's page 1 leaves that one out.
void SHC_CDECL emit_listing_page_header(void);

// Write blank lines until the page holds the request's list_length.
void SHC_CDECL pad_listing_page(void);

// Write the listing line from start to end, and count it on the page. A line
// end and a NUL replace end[0] and end[1]. A failed write reports its message,
// which ends the run.
void SHC_CDECL write_listing_line(char *start, char *end);

// Copy src and its NUL to dst, and return src's length.
short SHC_CDECL copy_string_count(const char *src, char *dst);

// Copy src to dst, at most the line's width less col characters, and return how
// many. The width is the request's list_width, or SHCASM_DEFAULT_LINE_WIDTH
// where that is 0. dst also gets src's next byte, which is its NUL only if all
// of src fits.
short SHC_CDECL copy_string_to_line_width(const char *src, char *dst,
                                          short col);

// Write a page's title line to buf and return its length without the newline.
// The line is the compiler's title, the request's timestamp, two spaces, "PAGE
// " and page_no at the right of four columns. Spaces pad the title to the
// request's list_width less the 31 columns that follow it, or to 97 columns for
// a list_width of 0. Before R31, a request with a C++ block gets the C++
// compiler's title. A negative page_no reports SHC_MSG_TITLE_FAILED, which ends
// the run. The request is g_common_info's.
short SHC_CDECL format_listing_page_header(char *buf, int page_no);

// Write val in decimal to g_page_num_buf, with a '-' before a negative one, and
// return the count of characters, which g_page_num_len gets too. A count of
// SHCASM_PAGE_NUM_LIMIT or more returns -1, and no int has that many.
#define SHCASM_PAGE_NUM_LIMIT 19
short SHC_CDECL format_page_number(int val);

// Write the file name that ends node's path to out: a byte of its length, then
// the name with no NUL. A null path reports SHCASM_MSG_PATH_MISSING, which ends
// the run. The name must fit in 255 bytes.
void SHC_CDECL get_source_file_basename(char *out,
                                        shc_cmn_file_tag *node);

// Copy the source listing stream's lines up to line linno of file filno into
// the listing, and keep filno and linno. A line of a file other than
// SHCASM_MAIN_SOURCE_FILE is listed only with SHCASM_LIST_INCLUDE. The call
// does nothing for a kind of SHC_OP_CASEJMP, for a linno of 0, or for one no
// later than the last kept for filno. A failed read or write reports its
// message, which ends the run.
//
// A source line of 133 characters or more is read in pieces, and what follows
// the first is taken for the next line's file and number.
void SHC_CDECL copy_source_lines_to_listing(unsigned char kind, short filno,
                                            unsigned short linno);

// Return 0 for a character from ' ' to '~', and 1 for any other.
short SHC_CDECL is_unprintable_char(short ch);

// Return val with its 16 bits in the opposite order. Nothing calls it, and
// R10's original lacks it.
short SHC_CDECL reverse_bits_16(short val);

// Return the narrowest of some immediate widths that holds val: 4, 5, 6, 8, 9
// or 10 bits for a sign_kind of 'u', unsigned, and 8, 9, 10 or 13 for 's',
// signed. Return 32 where none does, and 0 for a val of 0. Nothing calls it,
// and R10's original lacks it.
int SHC_CDECL immediate_bit_width(char sign_kind, int val);

// Store *src in *dst with the bytes of its low word swapped for a size_kind of
// SHC_SIZE_WORD, or all four reversed for SHC_SIZE_LONG. Any other size_kind
// leaves *dst as it was.
void SHC_CDECL byte_swap_value(unsigned int *dst, const int *src,
                               int size_kind);

// Write the label sum ref in chan's operand field, with a '+' before each
// positive label after the first. A nonzero has_prev gives the first one a '+'
// too. A sym1 or a sym2 of 0 ends the sum.
void SHC_CDECL print_label_ref_expression(short chan, shcasm_label_ref *ref,
                                          short has_prev);

// Write the label sum ref in the listing, as print_label_ref_expression does.
// Only a sym1 of 0 ends the sum here, and ref must not be null.
void SHC_CDECL print_label_ref_expression_to_listing(shcasm_label_ref *ref,
                                                     short has_prev);

// Read count label IDs from g_backend_record_input and write their sum in
// chan's operand field, with a '+' before each positive one after the first. A
// need_plus of 1 gives the first one a '+' too. A failed read reports
// SHC_MSG_READ_FAILED, which ends the run.
void SHC_CDECL print_label_sum_from_backend_stream(short chan, short count,
                                                   short need_plus);

// Append a relocation entry for the bit_width-bit field at offset, with the
// label sum ref as a postfix expression, shifted right by shift bits. Return
// what the field itself must hold: addend and the labels' addresses, or 0 where
// the expression holds them. It does for a field of 16 bits or less, and from
// R03 on for any with iop_enabled.
int SHC_CDECL emit_relocation_expression(shcasm_label_ref *ref,
                                         int addend, int offset,
                                         int bit_width, int shift,
                                         int is_rel);

// Append the term of symbol |sym_id| to the relocation's expression. Return the
// symbol's address, which the field must still add, negated for a negative
// sym_id. From R03 on, with iop_enabled, the term of a symbol defined here
// holds its address, and 0 is returned. SHC_LABEL_GBR_BASE is the start of
// $G0's data section, and returns 0.
int SHC_CDECL emit_relocation_symbol_term(short sym_id);

// Return the symbol with this ID. SHC_LABEL_GBR_BASE, which names no symbol,
// reports SHCASM_MSG_G0_START_LOOKUP, and an unknown ID
// SHCASM_MSG_NO_SUCH_SYMBOL. Either ends the run. Another negative ID reads
// before the start of g_symbol_hash, unless SHCASM_SYMBOL_HASH_SIZE divides
// it.
shcasm_sym_entry *SHC_CDECL find_symbol_by_id(short id);

// Return 1 where sym_id's address fits in 16 bits: every symbol's with
// SHCASM_ABS16_ALL, a runtime routine's with SHCASM_ABS16_RUN, and one with
// SHCASM_SYM_ATTR_ABS16. Return 0 for any other. A negative sym_id, which
// subtracts a symbol, counts as a runtime routine's.
int SHC_CDECL symbol_address_is_abs16(short sym_id);

// Return sym_id's SHCASM_SYM_ATTR_GBR_MASK bits, or 0 for a runtime routine and
// for a negative sym_id.
int SHC_CDECL get_symbol_attribute_bits(short sym_id);

// Return req's section of kind sec_id. Where there is none, report
// SHCASM_MSG_NO_SUCH_SECTION, which ends the run.
shc_cmn_section *SHC_CDECL find_section_by_id(shc_cmn_info *req, short sec_id);

// Write the name of sec's part of kind sec_kind to out, and return its length.
// The name is the request's for that kind, then sec's own. A section of the $G0
// or $G1 group has that name for every kind.
//
// A name that doesn't fit in SHCASM_SECTION_NAME_SIZE bytes reports
// SHCASM_MSG_SECTION_NAME_TOO_LONG, an error, and out gets the kind's letter
// from "PCDB". The length passes through a char first. So one of 128 to 255
// counts as negative, and the name overruns out.
char SHC_CDECL build_section_name(char *out, shc_cmn_section *sec,
                                  short sec_kind);

// Report message msgno at line linno of the file tagged filno through
// report_message_by_code, with arg1 as its extra text. arg2 goes unused. Only
// linno's low 16 bits count. An unknown filno passes a null name, which takes
// the first tag. A message from SHCASM_FIRST_FATAL_MESSAGE on deletes the
// temporary files and exits with SHCASM_EXIT_FATAL, or with
// SHCASM_EXIT_INTERNAL from SHCASM_FIRST_INTERNAL_MESSAGE on.
void SHC_CDECL report_message_at_source_line(short filno, int linno,
                                             short msgno, const char *arg1,
                                             const char *arg2);

#endif // SHCASM_LISTING_H
