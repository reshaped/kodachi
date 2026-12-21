// The symbol table, in symbols/table.c. resolve.c resolves its references,
// searching the libraries for any left. defines.c defines the DEFINE
// subcommand's symbols. edits.c makes the RENAME and DELETE edits.
// exchanges.c carries out EXCHANGE. remove.c takes a module's symbols and
// references out of the link.
#ifndef LNK_SYMBOLS_H
#define LNK_SYMBOLS_H

#include "lnk_types.h"

// g_ref_head starts g_ref_table's list. g_symbol_buckets are
// g_symbol_table's hash chains, each -1 when empty. g_new_symbol is the last
// entry added to g_symbol_table and g_symbol_aux_table, by find_symbol or
// read_rof_exports. g_new_ref is the entry append_ref last added to
// g_ref_table.
extern int g_ref_head;
extern int g_symbol_buckets[SYMBOL_BUCKETS], g_new_symbol, g_new_ref;

// Return the first entry on the counted name's chain with SYMBOL_DEFINED or
// SYMBOL_REFERENCED, or -1.
int SHC_CDECL defined_symbol(const char *name);

// Return name's bucket, below SYMBOL_BUCKETS.
int SHC_CDECL symbol_hash(const char *name);

// Append a reference to symbol index at the end of g_ref_table's list.
void SHC_CDECL append_ref(int index);

// Return the symbol whose counted name is name. Failing that, add an entry to
// g_symbol_table and g_symbol_aux_table at g_new_symbol, chained but unnamed,
// and return -1.
int SHC_CDECL find_symbol(const char *name);

// Sort the symbol indices order[first] through order[last] by name.
void SHC_CDECL sort_symbol_names(int *order, int first,
                                 int last);

// The head of each list of the libraries read.
extern int g_library_heads[LIBRARY_LISTS];

// 1 once report_imports reports an undefined symbol.
extern short g_unresolved;

// 1 once search_libraries has opened the libraries for this link.
extern int g_libraries_open;

// The largest offset of an address 0, 1, 2 or 3 bytes wide.
extern const unsigned int g_address_limits[];

// Take module's definitions out of the symbol table. Where module holds a
// symbol's definition, the next definition in the name's chain takes over.
// It becomes defined, takes the name, and takes the reference if there was
// one. The exports and imports of live modules then point at it. Any other
// definition of module's is unlinked from its name's chain.
void SHC_CDECL remove_module_symbols(int module);

// For each import of module, clear its symbol's SYMBOL_REFERENCED. A symbol
// that a module in the link still imports keeps it. The caller has taken module
// out of the link first.
void SHC_CDECL remove_module_references(int module);

// Append to the list in g_ref_table each referenced symbol that has neither
// SYMBOL_DEFINED nor SYMBOL_SEARCHED. Under EXCLUDE a symbol also needs
// SYMBOL_IMPORT_USED.
void SHC_CDECL collect_references(void);

// For each symbol that is referenced but not defined, set or clear
// SYMBOL_IMPORT_USED. It is set if a module in the link imports the symbol
// with used 1. A relocation through an import sets its used. Only a
// module's first import of a symbol is tested.
void SHC_CDECL mark_imports(void);

// Each export in the link of a symbol defined more than once reports
// LNK_DUPLICATE_SYMBOL, the first excepted. A later definition is chained to
// the first through its first field, which is then not -1. The first export of
// such a symbol sets SYMBOL_EXPORT_SEEN, and each one after it reports.
void SHC_CDECL check_duplicates(void);

// Return the g_library_entry_table entry named name in any library, or -1. Each
// library's entries must be sorted by name.
int SHC_CDECL library_lookup(const char *name);

// Look up each symbol of g_ref_head's list in the libraries. Mark the module
// that defines it MODULE_SELECTED, unless it is loaded already. A symbol no
// library defines, or one whose module is loaded, becomes SYMBOL_SEARCHED. Then
// empty the list and g_ref_table, which holds it.
void SHC_CDECL select_modules(void);

// Apply each DEFINE in g_definition_table to its symbol, and store its outcome
// in the entry's resolved. A DEFINE_REDEFINED outcome also reports
// LNK_REDEFINED_SYMBOL. Return 0, or LNK_FAILURE_REPORTED at the first bad
// address it finds, leaving later entries untouched. It doesn't check a
// DEFINE_EXCLUDED entry's address. A bank and offset without banked addresses
// is bad and reports LNK_PAGE_WITHOUT_PAGES. An offset wider than
// g_address_width, or than 16 bits with banked addresses, is bad and reports
// LNK_ADDRESS_OVERFLOW. Either then reports LNK_CANNOT_DEFINE, naming the
// symbol.
int SHC_CDECL resolve_definitions(void);

// Load library modules for the symbols still referenced, until a pass finds
// none to look up. NOLIBRARY searches nothing. Under EXCLUDE only the
// references of used imports count. The libraries open when a reference first
// needs them, and failing to open them is fatal. Then apply the DEFINEs, and
// exit if resolve_definitions finds a bad address.
void SHC_CDECL search_libraries(void);

// Report LNK_CANNOT_DEFINE for each DEFINE whose outcome is none of
// DEFINE_APPLIED, DEFINE_REDEFINED and DEFINE_EXCLUDED. A quoted name prints
// demangled.
void SHC_CDECL report_definitions(void);

// Report LNK_UNDEFINED_SYMBOL for each import of a module in the link whose
// symbol is undefined: it has neither SYMBOL_DEFINED nor SYMBOL_DEFINE_APPLIED.
// Each report sets g_unresolved. Under EXCLUDE, an import of a symbol without
// SYMBOL_IMPORT_USED is passed over. A C++ module's symbol prints demangled.
// With no symbols, nothing is reported.
void SHC_CDECL report_imports(void);

// Report each DELETE and RENAME. A unit edit names its unit, and a symbol edit
// its symbol. An edit that matched reports LNK_DELETED, or LNK_RENAMED for a
// RENAME, resolved times. Each time it takes the language of the edit's first
// match, and a C++ name prints demangled. An edit that matched nothing reports
// LNK_CANNOT_DELETE, or LNK_CANNOT_RENAME for a RENAME. Its name prints
// demangled if it demangles.
void SHC_CDECL report_edits(void);

// The name of the unit the edits are matched against.
extern char *g_edit_name;

// When module index bears edit's name, give it edit's replacement and
// record the match.
void SHC_CDECL rename_module(int index, lnk_edit *edit);

// Return -1 when module index bears edit's name, after recording the
// match, or 0.
int SHC_CDECL delete_module(int index, lnk_edit *edit);

// Return 0 if no live module before module index has its name. Otherwise report
// LNK_DUPLICATE_UNIT, which names the module and the input being read, and
// return -1. Files that EXCHANGE names are skipped. Each input's modules are
// taken as its module_count entries of g_module_table from first_module on.
int SHC_CDECL duplicate_module(int index);

// Match edit against the unit g_edit_name and the symbol name. A match sets the
// edit's resolved to 1 and returns -1. It also adds module index to the edit's
// matches in g_edit_match_table, g_edit_matches. Otherwise return 0. The
// callers pass only an edit not yet resolved, which has no matches.
int SHC_CDECL match_deletion(int index, char *name,
                             int edit);

// Match and record edit as match_deletion does. Return the edit's
// replacement on a match, and name otherwise.
char *SHC_CDECL match_rename(int index, char *name,
                             int edit);

// Apply to name, an export of module, each export edit from g_saved_edit_count
// up. *out becomes name, renamed in turn by each export RENAME that matches. A
// matching export DELETE takes one from module's export count and returns -1.
// Otherwise the result is 0. An edit names module by the name it had when the
// edit was given. To find that name, the later unit RENAMEs with resolved 1 are
// undone, from the last back. An edit matches only while unresolved, so each
// acts on one export at most.
int SHC_CDECL apply_export_edits(int module, char *name,
                                 char **out);

// Apply to name, an import of module, each import RENAME from
// g_saved_edit_count up, as apply_export_edits applies export RENAMEs. Return
// the name they make. match_rename's body stands here in place of a call, as in
// the originals.
char *SHC_CDECL apply_import_edits(int module, char *name);

// Carry out each EXCHANGE command in g_exchange_table. A command selects all
// modules in its file or just those its selections name. Each one still in the
// link replaces the first live module of its name outside the EXCHANGE files.
// The new module takes the old one's place in its chain. The old module, its
// sections and its symbols leave the link. LNK_REPLACED reports the exchange.
//
// If no module outside the EXCHANGE files has the selected module's name,
// report LNK_CANNOT_REPLACE. The selected module, its sections and its symbols
// leave the link.
//
// If a module is named a second time, report LNK_CANNOT_REPLACE. It keeps the
// place its first exchange gave it.
//
// Last, the modules still in the file's chain leave the link but keep their
// sections and symbols. The chain is then emptied.
void SHC_CDECL report_exchanges(void);

// Return the g_module_table index of the module whose counted name is at string
// offset name, or -1. Only a module whose state is 0 matches. Modules of an
// EXCHANGE file are never searched. Each input searched must hold a module,
// since its first_module is read without a test for -1.
int SHC_CDECL find_module(int name);

#endif // LNK_SYMBOLS_H
