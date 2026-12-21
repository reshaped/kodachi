// The request's option bits and values, SHCPRM's driver actions and the
// request's C++ block.
#ifndef SHC_CMN_OPTIONS_H
#define SHC_CMN_OPTIONS_H

// SHCPRM places these -extra=cnt bits in the request. SHC_CMN_STAGE_TIMES
// has SHC print how long each stage ran. SHC_CMN_KEEP_INTERMEDIATES changes
// the names SHCPRM writes, the files SHC deletes and the paths SHCTIL
// renames. SHC_CMN_SHOW_INFO has SHC and the stages also record messages
// whose codes are below 1000. SHC_CMN_TRAILER_ONLY stops SHCPRM after the
// current request.
#define SHC_CMN_STAGE_TIMES 0x01
#define SHC_CMN_KEEP_INTERMEDIATES 0x04
#define SHC_CMN_SHOW_INFO 0x08
#define SHC_CMN_TRAILER_ONLY 0x10000U

// SHCPRM can return a driver action in place of a severity. These are
// the values before finish_and_exit doubles them and adds one. SHC
// decodes the child exit code before applying the mask.
#define SHCPRM_REQUEST_MASK 0x70
#define SHCPRM_STATUS_TRAILER 0x10
#define SHCPRM_STATUS_HELP 0x20

// Each -show starts with object and statistics. With no listing,
// SHCPRM clears list_flags when it finishes the request.
#define SHC_LIST_SOURCE 0x01
#define SHC_LIST_OBJECT 0x02
#define SHC_LIST_STATISTICS 0x04
#define SHC_LIST_INCLUDE 0x08
#define SHC_LIST_EXPANSION 0x10

// A sidecar file's kind, which gives its final name: .dtb, .dwi or .iop.
// SHCPRM checks the final name, and SHCTIL renames the temporary file to it.
#define SHC_SIDECAR_DTB 1
#define SHC_SIDECAR_DWI 2
#define SHC_SIDECAR_IOP 3

// Bits of fpu_flags. An SH2E or SH3E sets the first two. The SH4's options
// decide them, except in R10, whose SH4 sets both. From R31 on every CPU with
// an FPU sets SHC_FPU_PRESENT, and before that none does.
#define SHC_FPU_FLUSH_DENORMALS 0x01
#define SHC_FPU_ROUND_TO_ZERO 0x02
#define SHC_FPU_PRESENT 0x04

// input_encoding and output_encoding.
#define SHC_ENCODING_EUC 0
#define SHC_ENCODING_SHIFT_JIS 1

// A zero size in the request omits this block. Otherwise SHCPRM writes
// four option bytes and five pointer slots, then the count five and five
// counted strings. Each reader replaces the pointers with its own copies.
// C requests can carry the block too. The parent request selects the
// language independently of these options.
struct shc_cmn_cpp_info {
    // Whether to output text instead of tokens.
    unsigned char preprocessor;
    // Whether to write cross-references to dtb_path.
    unsigned char browser;
    // Whether to define __embeddedcplusplus.
    unsigned char ecpp;
    unsigned char flag_3;
    char *tkn_path;
    char *id_path;
    char *preprocessor_path;
    char *dtb_path;
    char *path_14; // SHC and SHCTIL delete this file if it is set.
};
// The block's size in a Windows build, whose pointers are 32-bit.
#define SHC_CMN_CPP_INFO_SIZE 0x18

// The counted strings that follow the block, tkn_path to path_14.
#define SHC_CMN_CPP_STRING_COUNT 5

#endif
