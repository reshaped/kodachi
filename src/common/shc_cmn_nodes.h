// The request's inline and switch-position lists, as their readers expand
// them in memory.
#ifndef SHC_CMN_NODES_H
#define SHC_CMN_NODES_H

// The file omits links and padding and stores asm_size last.
// body_offset counts bytes from the start of .ila for C functions
// and from the start of .asl for assembly bodies. SHCFRT sets automatic
// for a C function it chose itself. If SHCMDL cannot load that body,
// only an explicit request marks the symbol with inline_load_failed.
//
// SHCPREP writes a token ID in sym_id. Its asm_size is provisional
// (zero on native hosts, untouched on Windows). The C++ front end
// replaces the ID with the function symbol and takes the size from
// the pragma tokens. After either front end, asm_size on an assembly
// entry is the declared code length in bytes. Zero asks the back end
// to estimate the length.
typedef struct shc_cmn_inline {
    struct shc_cmn_inline *next;
    int body_offset;
    int asm_size;
    unsigned char automatic;
    unsigned char pad_0d;
    short sym_id;
} shc_cmn_inline;

// The file puts the table offset before the switch ID. With a default,
// SHCGEN saves the last case or default label it emitted for this switch.
// Without a default it saves the break label. SHCASM resolves that ID.
typedef struct shc_cmn_switch {
    struct shc_cmn_switch *next;
    int switch_id;
    int file_offset;
    int label_id;
} shc_cmn_switch;

#endif
