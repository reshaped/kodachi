// The symbol table: a statement's names (symbol/name.c), the table's one
// lookup (symbol/table.c), the blocks of local labels (symbol/blocks.c), and
// the label of a directive that stores data (directive/fields.c). A label,
// an EQU, an import, a section's name, a literal's name and a .REG name are
// all symbols, in one table.
#ifndef ASMSH_SYMBOL_H
#define ASMSH_SYMBOL_H

#include "asmsh_types.h"

// Whether the char c is a letter, in either case.
#define IS_LETTER(c) (((c) >= 'A' && (c) <= 'Z') || ((c) >= 'a' && (c) <= 'z'))

// What read_symbol_name found: no name, a name cut to NAME_LIMIT bytes, or
// a local label, which starts with '?'.
#define NAME_BAD 1
#define NAME_TRUNCATED 2
#define NAME_LOCAL 4

// Read the name of length bytes at text into out, and return its NAME_
// bits, or 0 for a name that has none. A name starts with a letter, '$' or
// '_', and goes on with those and digits. A local label is '?' and 1 to 15
// such bytes, and its spelling gets the six digits of g_local_block after
// it, so that the same label names another symbol in each block. out's line,
// file and origin are the line being read.
//
// Text that is no name returns NAME_BAD, which may come with other bits. It
// sets nothing of out but its size, and an empty text sets nothing at
// all.
char SHC_CDECL read_symbol_name(const char *text, int length,
                                asmsh_symbol_name *out);

// The number of the block of local labels, from 0. A label that isn't
// local starts a new block, and so does a section.
#define LOCAL_BLOCK_LIMIT 1000000
extern int g_local_block;

// Start a new block of local labels. Block LOCAL_BLOCK_LIMIT reports
// ASMSH_LOCAL_BLOCK_NUMBER_OVERFLOW, which ends the run.
void SHC_CDECL begin_local_block(void);

// What .DEBUG last said, or 0 before any. A symbol defined while it isn't
// DEBUG_SYMBOLS_OFF is flagged SYMBOL_DEBUG.
#define DEBUG_SYMBOLS_ON 1
#define DEBUG_SYMBOLS_OFF 2
extern char g_debug_symbols;

// The symbols by the first byte of their names, each group in the order of
// its names: '!', '$', '%', '?', A to Z, '_', a to z and '~'. The listing's
// cross reference reads them. A symbol joins its group only while the
// listing and its cross reference are on.
#define SYMBOL_GROUPS 58
extern asmsh_symbol *g_sorted_symbols[SYMBOL_GROUPS];

// What lookup_symbol is to do with the name. LOOKUP_DEFINE defines it as a
// label at the location. LOOKUP_REFER notes the line as one that names
// it. LOOKUP_DECLARE makes the line the symbol's file, line and origin,
// and notes it as one that defines it. LOOKUP_USE does as LOOKUP_REFER, and
// sets the symbol's used.
#define LOOKUP_DEFINE 1
#define LOOKUP_REFER 2
#define LOOKUP_DECLARE 3
#define LOOKUP_USE 4

// lookup_symbol's results beside 0: FOUND_REGISTER with a register's code
// in FOUND_CODE's bits, and FOUND_REDEFINED for a label defined before.
#define FOUND_CODE 0xff
#define FOUND_REGISTER 0x100
#define FOUND_REDEFINED 0x200

// Find name in the symbol table, or add it, and set *out to its symbol.
// A register's name, in either case, sets *out to its row of
// g_register_names and returns FOUND_REGISTER with its code. The first
// call filters the instructions and the register names by the CPU, which
// every call settles.
//
// LOOKUP_DEFINE gives a symbol the location, the section, the name's file,
// line and origin, and SYMBOL_DEFINED. SYMBOL_DEBUG is set with it, unless
// .DEBUG OFF was the last .DEBUG. A symbol that is defined already, or is a
// literal's name, gets SYMBOL_REDEFINED instead and returns
// FOUND_REDEFINED. Every other case returns 0. A new symbol is zeroed,
// and a local label's is flagged SYMBOL_LOCAL. The lines go to its
// references while the listing and its cross reference are on. A full pool
// reports ASMSH_MEMORY_OVERFLOW_906.
//
// A redefinition is still listed among the lines that define the symbol.
// A mode that is none of the four adds the symbol and does nothing else.
// Every byte from 'a' up in a register's name loses 32 before the names
// compare, letter or not.
short SHC_CDECL lookup_symbol(int mode,
                              const asmsh_symbol_name *name,
                              asmsh_symbol **out);

// Add line to the lines that name symbol, as the line that defines it if
// definition is 1. A full pool reports ASMSH_MEMORY_OVERFLOW_906. A plain
// line 0 is stored as a free slot.
void SHC_CDECL append_symbol_reference(asmsh_symbol *symbol,
                                       int definition, int line);

// Set symbol's value to value's low word.
void SHC_CDECL assign_symbol_value(asmsh_symbol *symbol,
                                   const asmsh_value *value);

// Set symbol's value as assign_symbol_value does, and its section.
void SHC_CDECL assign_symbol_section(asmsh_symbol *symbol,
                                     const asmsh_value *value,
                                     unsigned short id,
                                     const asmsh_section *section);

// Define the statement's label, if it has one, at the location, for a
// directive that stores data. A label that is a register's name reports
// ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, and one defined before
// ASMSH_MULTIPLE_SYMBOLS. Any other starts a block of local labels,
// unless it is local itself, and is checked against the section's REPEAT
// loop.
void SHC_CDECL define_directive_label(void);

#endif // ASMSH_SYMBOL_H
