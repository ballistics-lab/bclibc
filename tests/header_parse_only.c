/* ABI v3 phase 4: the header parses with BCLIBC_FFI_PARSE_ONLY (what a binding generator defines) from C and from C++, and
 * BCLIBC_API is then empty. Compiled twice by check_ffi_v3_header_compile.cmake (as C99 and as C++17); never linked. */
#define BCLIBC_FFI_PARSE_ONLY
#include "bclibc/ffi/bclibc_ffi_v3.h"

#define BCLIBC_T_STR2(x) #x
#define BCLIBC_T_STR(x) BCLIBC_T_STR2(. x .) /* dots keep the argument non-empty: MSVC drops an empty stringification */

/* BCLIBC_API expands to nothing: the string of ". ." / ".." is at most 4 bytes with the NUL. A visibility attribute or a declspec makes it larger. */
typedef char bclibc_api_is_empty[(sizeof(BCLIBC_T_STR(BCLIBC_API)) <= 4) ? 1 : -1];

/* the declarations are all there: take the size of types and use a few enums */
typedef char bclibc_has_error_type[(sizeof(BCLIBCFFI_Error) > 0) ? 1 : -1];
typedef char bclibc_has_status[(BCLIBCFFI_ERR_OUT_OF_BOUNDS == 8) ? 1 : -1];
