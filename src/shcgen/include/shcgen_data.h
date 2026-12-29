// SUD, the static data SHCGEN writes for SHCASM. sud_writer.c and
// sud_initializer.c write the objects that INT, SHCFRT's file of initializers,
// has a value for, and bss_variables.c the rest. sud_alignment.c and
// sud_location.c keep the section counters.
#ifndef SHCGEN_DATA_H
#define SHCGEN_DATA_H

#include "shcgen_state.h"

// INT gives each value of an initializer after a tag byte: the value's type,
// or one of these. A string's two-byte length follows its tag, and a gap's
// four bytes of count, a run of zero bytes. OPEN and CLOSE open and close a
// brace level.
#define SHCGEN_INT_STRING 0x98
#define SHCGEN_INT_GAP 0xe0
#define SHCGEN_INT_OPEN 0xe8
#define SHCGEN_INT_CLOSE 0xf0

// SUD's records of data: SHC_OP_DC, SHC_OP_DZ for a zero fill and SHC_OP_DS
// for a reserve. Each is its tag byte, a width code and a four-byte count of
// units of that width. Only a DC record has a payload. Each of its units is
// the unit's bytes, then a four-byte count of the symbols that follow as its
// relocations. A string is a record of its own, SHC_OP_DSTR, with a four-byte
// length.
//
// A DC run is one DC record that successive values share, up to
// SHCGEN_SUD_MAX_DC_UNITS of its units.
#define SHCGEN_SUD_BYTE 0
#define SHCGEN_SUD_WORD 1
#define SHCGEN_SUD_LONG 2
#define SHCGEN_SUD_DC_HEADER_SIZE 2
#define SHCGEN_SUD_DC_COUNT_SIZE 4
#define SHCGEN_SUD_MAX_DC_UNITS 255

// How deep the INT reader stands in an initializer's braces.
extern int g_int_nesting_depth;

// The SUD writer's state. It writes the constant and the writable initializers
// as two streams. One fills g_sud_buffer, from g_sud_buffer_start to
// g_sud_buffer_cursor, while the other waits in the g_sud_hold_length bytes of
// g_sud_hold_buffer. g_sud_buffer_holds_data says which is which.
//
// Each stream has the section it last wrote a section record for, and its open
// DC run: the run's count, and where that count stands in the stream's buffer,
// or null with no run open. g_sud_symx is the object being written,
// g_sud_dc_header and g_sud_dc_unit are the last run's header and units to a
// value, g_sud_dc_elem_type is the type an aggregate's run holds, and
// g_sud_dc_run_closed is set once a gap ends that run.
//
// VC4.1 picks the registers of the byte copies, and the side of the type
// comparison that reads g_sud_dc_elem_type, by the order of these
// declarations.
#define SHCGEN_SUD_BUFFER_BYTES 0xa8c
// The bytes g_sud_string_buffer has for a string from INT. Through R32, SHCFRT
// caps a string literal at 512 bytes; from R01 on it caps it at 32766.
#if SHC_RELEASE >= 5101
#define SHCGEN_SUD_STRING_BYTES 0x8004
#else
#define SHCGEN_SUD_STRING_BYTES 520
#endif
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5010 || SHC_RELEASE == 5026 || SHC_RELEASE == 5103)
extern char g_sud_buffer[];
#if SHC_RELEASE == 5026
extern short g_sud_dc_elem_type;
#endif
extern char *g_sud_const_dc_count_field;
extern char *g_sud_data_dc_count_field;
extern char *g_sud_buffer_cursor;
extern char *g_sud_buffer_start;
extern char g_sud_hold_buffer[];
extern int g_sud_hold_length;
#if SHC_RELEASE == 5010
extern short g_sud_dc_elem_type;
#endif
extern short g_sud_const_section;
#if SHC_RELEASE == 5103
extern short g_sud_dc_elem_type;
#endif
extern short g_sud_data_section;
extern short g_sud_symx;
extern signed char g_sud_buffer_holds_data;
extern unsigned char g_sud_dc_header[2];
extern int g_sud_const_dc_count;
#if SHC_RELEASE == 5010
extern int g_sud_dc_unit;
extern int g_sud_data_dc_count;
#else
extern int g_sud_data_dc_count;
extern int g_sud_dc_unit;
#endif
extern signed char g_sud_dc_run_closed;
extern char g_sud_string_buffer[];
#else
extern char g_sud_buffer[];
extern char *g_sud_buffer_cursor;
extern signed char g_sud_buffer_holds_data;
extern char *g_sud_buffer_start;
extern int g_sud_const_dc_count;
extern char *g_sud_const_dc_count_field;
extern short g_sud_const_section;
extern int g_sud_data_dc_count;
extern char *g_sud_data_dc_count_field;
extern short g_sud_data_section;
extern short g_sud_dc_elem_type;
extern unsigned char g_sud_dc_header[2];
extern signed char g_sud_dc_run_closed;
extern int g_sud_dc_unit;
extern char g_sud_hold_buffer[];
extern int g_sud_hold_length;
extern char g_sud_string_buffer[];
extern short g_sud_symx;
#endif

// Whether symbol id's data goes to the SUD writer's constant stream: its
// type is const and not volatile. id may be negative.
#define SHCGEN_SUD_IS_CONST(id)                                                \
    ((g_symbol_table[SHCGEN_ABS_INDEX((int)(id))].type & SHCGEN_TY_CONST) !=   \
         0 &&                                                                  \
     (g_symbol_table[SHCGEN_ABS_INDEX((int)(id))].type &                       \
      SHCGEN_TY_VOLATILE) == 0)

// append_sud_bytes's modes. OPENS_DC_RUN marks a DC header whose count later
// values raise.
#define SHCGEN_SUD_PLAIN 0
#define SHCGEN_SUD_OPENS_DC_RUN 2

// Close the open DC run of g_sud_symx's stream. Unless elem_type is
// SHCGEN_INT_STRING, open a run for values of that type. Its count starts at
// one value's units: 2 longwords for a double or a long double, and 1 of its
// width for any other.
void SHC_CDECL begin_sud_dc_run(unsigned short elem_type);

// Give storage, in symbol order, to each static-storage object that has no
// initializer and lacks SHCGEN_SYM_EMITTED, and mark it SHCGEN_SYM_EMITTED. An
// object in memory gets an ASA BSS label and a SUD label at its aligned offset.
// A SUD reserve record then takes its bytes. An object in a GBR base takes its
// offset from data_loc and its bytes from a zero fill, though its section
// record and its ASA label stay BSS's. An object kept in a register gets the
// ASA label alone. A SUD section record comes before each change of section,
// even for such an object, and g_current_section changes with it.
//
// A type with no case here reports SHCGEN_MSG_BAD_BSS_TYPE, a bad alignment
// SHCGEN_MSG_BAD_BSS_ALIGNMENT, and a counter that wraps
// SHCGEN_MSG_SECTION_OVERFLOW. Each ends the run.
void SHC_CDECL allocate_bss_variables_and_write_sud(void);

// Write SUD's records of the static objects, starting the SUD buffer
// empty. write_sud_initialized_data writes the objects with initializers,
// flushes both SUD buffers to g_sud_file and marks each object
// SHCGEN_SYM_EMITTED. allocate_bss_variables_and_write_sud then writes the
// rest straight to g_sud_file.
void SHC_CDECL allocate_static_variables_and_write_sud(void);

// Pad *offset, the BSS pass's counter for symbol symno, up to the object's
// alignment. Each unit of padding takes a reserve record, straight to
// g_sud_file, even in a GBR base. unit_class is the object's SUD width code.
// SHCGEN_ATTR_ALIGN8 asks for 8, and from R01 SHCGEN_EXTRA_ALIGN32 for 32.
// Otherwise a word aligns to 2 and anything else to 4. R10 pads to 8 only from
// a four-byte boundary, and reports SHCGEN_MSG_CANNOT_PAD from any other. A
// counter that wraps reports SHCGEN_MSG_SECTION_OVERFLOW. Each ends the
// run.
void SHC_CDECL write_bss_alignment_padding(int unit_class,
                                           unsigned int *offset,
                                           unsigned int symno);

// Advance g_sud_symx's location counter by size bytes of target data. The
// counter is g_current_section's const_loc for a constant, and data_loc for
// any other object and for every object in a GBR base. size leaves out SUD's
// record headers and relocation fields. A counter that wraps reports
// SHCGEN_MSG_SECTION_OVERFLOW, which ends the run.
void SHC_CDECL advance_sud_location_counter(unsigned int size);

// Write the SUD records of g_sud_symx's initializer, whose first value has
// type first_type. Return 0, which the writer it calls returns. A scalar is
// aligned and labeled, then written as a DC record of its own, whose count is
// one value's units. The scalar's SHCGEN_INT_CLOSE is read and dropped. A
// struct or an array goes to write_sud_aggregate_initializer.
int SHC_CDECL write_sud_variable_initializer(short first_type);

// Pad g_sud_symx's section counter, the one advance_sud_location_counter moves,
// up to the object's alignment. Each unit of padding appends a SUD reserve
// record. The alignments are write_bss_alignment_padding's, and a string
// literal's is 4. An object that asks for no more than a byte, a char or a
// byte-aligned struct or array, gets no padding. R10 never pads such an object,
// even one with SHCGEN_ATTR_ALIGN8. A counter that wraps reports
// SHCGEN_MSG_SECTION_OVERFLOW, and in R10 one that can't be padded to 8 reports
// SHCGEN_MSG_CANNOT_PAD. Either ends the run.
void SHC_CDECL align_sud_location_counter(void);

// Copy one value of type elem_type from INT to g_sud_symx's SUD stream, and
// advance the section counter by its size in the target. Return 0. A string
// becomes a record of its own, and from R08 first closes its stream's open DC
// run. A double or long double becomes two DC units, and any other value one. A
// type with no case here writes nothing.
//
// A pointer's unit is its offset, and its symbol follows as the one relocation.
// That symbol gains SHCGEN_SYM_REFERENCED, and from R03
// SHCGEN_EXTRA_ASA_REFERENCE. If it is a function, it loses
// SHCGEN_ATTR_SKIP_BODY, since its address needs a body. If it is a builtin,
// SHCGEN_MSG_RESERVED_NAME is reported, an error, and the run goes on.
int SHC_CDECL write_sud_scalar_initializer(short elem_type);

// Write SUD's records of each object INT initializes, and mark each
// SHCGEN_SYM_EMITTED. A stream writes a section record only for a section other
// than its last. If the first object is a constant, g_sud_hold_buffer takes the
// constants. An object in $G0 or $G1 always takes the hold buffer. Both buffers
// go to g_sud_file at the end, the hold buffer first. g_sud_symx and
// g_current_section follow the object being written.
void SHC_CDECL write_sud_initialized_data(void);

// Give g_sud_symx the section_offset that its ASA label carries.
void SHC_CDECL set_symbol_address_from_location_counter(void);

// Write g_sud_symx's label to ASA and SUD, and end its stream's DC run. The
// ASA record carries the section offset. The SUD record is SHC_OP_LABEL, the
// two-byte symbol number and a four-byte stack adjustment, 0 for data.
void SHC_CDECL write_sud_symbol_label(void);

// Return the SUD width code of a value of type: SHCGEN_SUD_BYTE for a char,
// or a struct or an array aligned to a byte, SHCGEN_SUD_WORD for a short, or
// one aligned to two bytes, and SHCGEN_SUD_LONG for anything else.
short SHC_CDECL dc_size_code_of_type(short type);

// Read INT's next byte, and close one level of g_int_nesting_depth if it
// is SHCGEN_INT_CLOSE. Any other byte is dropped.
void SHC_CDECL skip_int_close_marker(void);

// Write the SUD records of g_sud_symx, a struct or an array, and return 0.
// elem_type is the first tag of its initializer past the SHCGEN_INT_OPENs. The
// object is aligned and labeled. Its values follow in INT's order, up to the
// SHCGEN_INT_CLOSE that matches its outermost SHCGEN_INT_OPEN. Values of one
// type in a row share a DC run. A gap becomes a zero fill, and a string a
// record of its own.
int SHC_CDECL write_sud_aggregate_initializer(short elem_type);

// Append count bytes to g_sud_symx's stream, in the buffer that
// g_sud_buffer_holds_data gives it. With mode SHCGEN_SUD_OPENS_DC_RUN they
// begin with a DC header, which opens a DC run.
//
// A full buffer goes to g_sud_file but for an open DC run, whose count later
// values still raise. That run moves to the start of g_sud_hold_buffer, ahead
// of the new bytes. With no run open, SHCGEN_SUD_PLAIN bytes that don't fit go
// straight to g_sud_file. A stream that fills g_sud_buffer takes
// g_sud_hold_buffer once the other stream's bytes there go out. The other
// stream then writes its section record again.
void SHC_CDECL append_sud_bytes(const char *bytes, int count,
                                signed char mode);

// Padding in SUD, which the buffered and the direct writer share. emit writes
// a reserve record of one unit of its width code.
//
// SHCGEN_PAD_EIGHT_CASES is cases 1 to 7 of a switch on *offset % 8. Each pads
// to the next eight-byte boundary, smallest record first, and adds the padding
// to *offset.
#define SHCGEN_PAD_EIGHT_CASES(offset, emit)                                   \
    case 1:                                                                    \
        emit(SHCGEN_SUD_BYTE);                                                 \
        emit(SHCGEN_SUD_WORD);                                                 \
        emit(SHCGEN_SUD_LONG);                                                 \
        *(offset) += 7;                                                        \
        break;                                                                 \
    case 2:                                                                    \
        emit(SHCGEN_SUD_WORD);                                                 \
        emit(SHCGEN_SUD_LONG);                                                 \
        *(offset) += 6;                                                        \
        break;                                                                 \
    case 3:                                                                    \
        emit(SHCGEN_SUD_BYTE);                                                 \
        emit(SHCGEN_SUD_LONG);                                                 \
        *(offset) += 5;                                                        \
        break;                                                                 \
    case 4:                                                                    \
        emit(SHCGEN_SUD_LONG);                                                 \
        *(offset) += 4;                                                        \
        break;                                                                 \
    case 5:                                                                    \
        emit(SHCGEN_SUD_BYTE);                                                 \
        emit(SHCGEN_SUD_WORD);                                                 \
        *(offset) += 3;                                                        \
        break;                                                                 \
    case 6:                                                                    \
        emit(SHCGEN_SUD_WORD);                                                 \
        *(offset) += 2;                                                        \
        break;                                                                 \
    case 7:                                                                    \
        emit(SHCGEN_SUD_BYTE);                                                 \
        *(offset) += 1;                                                        \
        break

// From R01 on, an object can align to 32. SHCGEN_PAD_LONGWORDS emits longwords
// until fewer than eight bytes remain to the next 32-byte boundary.
// SHCGEN_PAD_EIGHT_CASES then reaches it.
#define SHCGEN_PAD_LONGWORDS(offset, emit)                                     \
    while (*(offset) % 32 != 0 && *(offset) % 32 <= 24) {                      \
        emit(SHCGEN_SUD_LONG);                                                 \
        *(offset) += 4;                                                        \
    }

#endif // SHCGEN_DATA_H
