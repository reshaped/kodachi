// The driver's global state and the clock that record_stage_time keeps.
// The originals of R04 and later hold the globals in one struct, g_drv.
#ifndef SHC_DRIVER_STATE_H
#define SHC_DRIVER_STATE_H
#include "shc_driver_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct shc_driver_state shc_driver_state;
typedef struct shc_stage_timer shc_stage_timer;

// g_drv's fields. Before R04 each is a global of its own, declared below.
struct shc_driver_state {
    short cur_stage;
    short unit_status;               // SHCPRM's status, then each request's.
    shc_cmn_info *cur_cmn_info;      // Set only once read_cmn_file succeeds.
    shc_file *log_fp;                // log_path while it is open, or 0.
    shc_request_node *request_queue; // The queue, the current request first.
    short compile_mode;              // The request's g_stage_table column.
    short overall_status;            // The worst unit_status of the run.
    char *stk_path;                  // The .stk file SHCPRM writes.
    char *exec_dir;                  // SHC_LIB, where the stages are.
    char *help_dir;                  // Where shchlp.msg is.
    char *tmp_dir;                   // From R08 the run's own directory.
    int driver_flags;                // The request's driver_flags.
    short other_status_a;            // exit_with_status weighs these two.
    short other_status_b;            // Both stay 0 after startup.
};

#if SHC_RELEASE >= 5104
// VC6 builds run_compiler_stages only with these names as g_drv's fields:
// it loads compile_mode as 32 bits and tests the dbx bit in memory.
extern shc_driver_state g_drv;
#define g_cur_stage g_drv.cur_stage
#define g_unit_status g_drv.unit_status
#define g_cur_cmn_info g_drv.cur_cmn_info
#define g_log_fp g_drv.log_fp
#define g_request_queue g_drv.request_queue
#define g_compile_mode g_drv.compile_mode
#define g_overall_status g_drv.overall_status
#define g_stk_path g_drv.stk_path
#define g_exec_dir g_drv.exec_dir
#define g_help_dir g_drv.help_dir
#define g_tmp_dir g_drv.tmp_dir
#define g_driver_flags g_drv.driver_flags
#define g_other_status_a g_drv.other_status_a
#define g_other_status_b g_drv.other_status_b
#else
// Before g_unit_status, so that VC4.1 loads g_overall_status into AX for
// finish_compile_unit's compare in R10 to R03, as the originals do.
extern short g_overall_status;
extern short g_cur_stage;
extern short g_unit_status;
extern shc_cmn_info *g_cur_cmn_info;
extern shc_file *g_log_fp;
extern shc_request_node *g_request_queue;
extern short g_compile_mode;
extern char *g_stk_path;
extern char *g_exec_dir;
extern char *g_help_dir;
extern char *g_tmp_dir;
extern int g_driver_flags;
extern short g_other_status_a; // exit_with_status weighs these two.
extern short g_other_status_b; // Both stay 0 after startup.
#endif
// record_stage_time's clock, in seconds.
struct shc_stage_timer {
    long start_time;
    long elapsed_sum; // The stage times printed so far. No total uses it.
    long total_start;
};

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shc_driver_state, 0x2c);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, cur_stage, 0x00);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, unit_status, 0x02);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, cur_cmn_info, 0x04);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, log_fp, 0x08);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, request_queue, 0x0c);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, compile_mode, 0x10);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, overall_status, 0x12);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, stk_path, 0x14);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, exec_dir, 0x18);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, help_dir, 0x1c);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, tmp_dir, 0x20);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, driver_flags, 0x24);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, other_status_a, 0x28);
SHC_STATIC_ASSERT_OFFSETOF(shc_driver_state, other_status_b, 0x2a);

SHC_STATIC_ASSERT_SIZEOF(shc_stage_timer, 0x0c);
SHC_STATIC_ASSERT_OFFSETOF(shc_stage_timer, start_time, 0x00);
SHC_STATIC_ASSERT_OFFSETOF(shc_stage_timer, elapsed_sum, 0x04);
SHC_STATIC_ASSERT_OFFSETOF(shc_stage_timer, total_start, 0x08);
// Each assert's typedef is named by its tag and line. On eight of these
// lines, shc_driver_types.h has an offset check of the same name. VC4.1
// counts a name once, however often it is declared. Seven or nine shared
// lines change how many names it counts. In every source that includes both
// headers, VC4.1 breaks register and operand ties by that number.
#endif

#ifdef __cplusplus
}
#endif

#endif // SHC_DRIVER_STATE_H
