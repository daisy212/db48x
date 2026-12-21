// ****************************************************************************
//  dbx_err.h  --  PARTIE 1 : checks of HAL return values, fatal error handler
// ****************************************************************************
//  Included by dbx_board.h (forced into every part 1 file). No HAL header is
//  included here : the macros only name HAL_StatusTypeDef / HAL_OK, which are
//  known at the place where they are used (files that call the HAL).
//
//  DBX_HAL(call)      fatal check : call must return HAL_StatusTypeDef ; if it
//                     is not HAL_OK -> Error_Handler (screen, RTT, halt/reset)
//  DBX_HAL_RTT(call)  non fatal check (DeInit, Stop, ADC reads...) : RTT only
//  DBX_FAIL(text)     fatal error that does not come from the HAL
//  DBX_FAIL_ST(text, status)  fatal error, HAL status already in a variable
//
//  The screen shows the HAL function name (text of the call cut at '('), the
//  HAL status, the calling function N with its line, and the return address
//  of N, i.e. the place in its caller N+1 (look it up in the .map or with
//  Ctrl+G in the SES disassembly).
// ****************************************************************************
#if !defined(DBX_ERR_H) && !defined(__ASSEMBLER__)
#define DBX_ERR_H

// No #include here : this file is forced into every file (c_include_files) before
// any system header ; including <stdint.h> first makes the SEGGER RTL configuration
// (__SEGGER_RTL_Arm_Conf.h, __has_builtin) fail with gcc. Plain int types only.

#ifdef __cplusplus
extern "C" {
#endif

void Error_Handler(const char *what, int status, const char *fn, int line, void *caller);
void dbx_hal_warn(const char *what, int status, const char *fn, int line);

// Crash log (DBX_HAS_CRASH_LOG, Release) : the error is saved in BKPSRAM, then reset ;
// shown at the next start (screen, /sys_err.txt, [ENTER]). IWDG 32 s, frozen in STOP2.
enum { DBX_CRASH_NONE, DBX_CRASH_FAULT, DBX_CRASH_EMBOS, DBX_CRASH_EMFILE, DBX_CRASH_EMNET,
       DBX_CRASH_EMUSB, DBX_CRASH_HAL, DBX_CRASH_WDG, DBX_CRASH_WDG_EWI };
void dbx_crash_save(unsigned type, int code, const char *text, const char *where,
                    const unsigned int *frame, unsigned int caller);   // never returns
void dbx_fatal_os(int code);                                   // embOS OS_Error
void dbx_fatal_panic(const char *lib, const char *text, int code); // emFile / emNet / emUSB
void dbx_fatal_fault(unsigned int *pStack);                    // Cortex-M fault
void dbx_crash_boot(void);         // main() first : reset cause, option bytes, IWDG start
int  dbx_crash_pending(void);      // a crash report is waiting
void dbx_crash_log(void);          // db48x task start, before the state load : /sys_err.txt + RTT
void dbx_crash_report(void);       // after dbx_signal_app_ready (keyboard on) : screen, wait [ENTER]
void dbx_wdg_refresh(void);        // IWDG reload (OS_Idle, reset_auto_off)

#ifdef __cplusplus
}
#endif

// Compile time check that the call returns a HAL status (SES, armclang / MDK AC6, GCC).
// Rejects void, pointers, 8/16/64-bit integers and any other enum (..._StateTypeDef).
// Limit : C makes an enum compatible with its underlying type (unsigned int), so a
// function returning uint32_t / unsigned int is NOT caught here ; at run time a value
// above HAL_TIMEOUT (3) is shown as "not a HAL status" by Error_Handler.
// Other compilers (armcc AC5...) : no check, the rest works the same.
#if !defined(__cplusplus) && (defined(__clang__) || defined(__GNUC__))
#define DBX_HAL_TYPE_CHECK(call)                                                \
    _Static_assert(__builtin_types_compatible_p(__typeof__(call),               \
                                                HAL_StatusTypeDef),             \
                   "DBX_HAL : not a HAL_StatusTypeDef function");
#else
#define DBX_HAL_TYPE_CHECK(call)
#endif

#define DBX_HAL(call)                                                           \
    do {                                                                        \
        DBX_HAL_TYPE_CHECK(call)                                                \
        HAL_StatusTypeDef st_ = (call);                                         \
        if (st_ != HAL_OK)                                                      \
            Error_Handler(#call, (int)st_, __func__, __LINE__,              \
                          __builtin_return_address(0));                         \
    } while (0)

#define DBX_HAL_RTT(call)                                                       \
    do {                                                                        \
        DBX_HAL_TYPE_CHECK(call)                                                \
        HAL_StatusTypeDef st_ = (call);                                         \
        if (st_ != HAL_OK)                                                      \
            dbx_hal_warn(#call, (int)st_, __func__, __LINE__);              \
    } while (0)

#define DBX_FAIL(text)                                                          \
    Error_Handler((text), -1, __func__, __LINE__, __builtin_return_address(0))

// Fatal error with a HAL status already in hand (status variable, own function)
#define DBX_FAIL_ST(text, status)                                               \
    Error_Handler((text), (int)(status), __func__, __LINE__,                \
                  __builtin_return_address(0))

#endif // DBX_ERR_H
