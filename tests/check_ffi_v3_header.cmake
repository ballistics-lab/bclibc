# Header text checks of the ABI v3 contract (plan 1.1, 1.3, 1.5; roadmap phase 2). Run as a ctest:
#   cmake -DHEADER=<path to bclibc_ffi.h> -P tests/check_ffi_v3_header.cmake
#
# What a compiler cannot see is checked on the text:
#   - the API is delimited by the comment markers  BCLIBCFFI_API_BEGIN  and  BCLIBCFFI_API_END;
#   - no ERR_GENERIC anywhere in the header (the status 5 is reserved, plan 1.3), not even in a comment: the CI
#     gate of phase 5 is `grep -n ERR_GENERIC src include` empty;
#   - no remnant of the v2 coexistence: the BCLIBC_FFI_V3_H guard, the COEXIST macros, a `BCLIBCFFI_v3_` name;
#   - exactly the 45 exported symbols of plan 1.5, each declared once with BCLIBC_API;
#   - none of the v2 types or the wide types the plan removed (comments are stripped first for these).

if(NOT DEFINED HEADER OR NOT EXISTS "${HEADER}")
    message(FATAL_ERROR "HEADER is not set or does not exist: '${HEADER}'")
endif()

file(READ "${HEADER}" _text)

string(FIND "${_text}" "BCLIBCFFI_API_BEGIN" _begin)
string(FIND "${_text}" "BCLIBCFFI_API_END" _end)
if(_begin EQUAL -1 OR _end EQUAL -1 OR _end LESS _begin)
    message(FATAL_ERROR "the markers BCLIBCFFI_API_BEGIN / BCLIBCFFI_API_END are missing or out of order in ${HEADER}")
endif()
math(EXPR _len "${_end} - ${_begin}")
string(SUBSTRING "${_text}" ${_begin} ${_len} _v3)

set(_errors "")

# 1. ERR_GENERIC, raw text (a comment counts), in the whole header; and no v2 coexistence remnant.
string(FIND "${_text}" "ERR_GENERIC" _generic)
if(NOT _generic EQUAL -1)
    string(APPEND _errors "ERR_GENERIC appears in the header\n")
endif()
foreach(_old "BCLIBC_FFI_V3_H" "COEXIST" "BCLIBCFFI_v3_" "bclibc_ffi_v3.h")
    string(FIND "${_text}" "${_old}" _pos)
    if(NOT _pos EQUAL -1)
        string(APPEND _errors "v2 coexistence remnant in the header: ${_old}\n")
    endif()
endforeach()

# 2. The 45 symbols.
include("${CMAKE_CURRENT_LIST_DIR}/ffi_symbols.cmake")
set(_symbols ${BCLIBCFFI_EXPECTED_SYMBOLS})
list(LENGTH _symbols _n_symbols)
if(NOT _n_symbols EQUAL 45)
    message(FATAL_ERROR "this script lists ${_n_symbols} symbols, the plan has 45 (2+4+7+12+9+3+8)")
endif()

# Comments out, for the declaration and type checks (a comment may say "never int64_t").
string(REGEX REPLACE "/\\*[^*]*\\*+([^/*][^*]*\\*+)*/" " " _code "${_v3}")
string(REGEX REPLACE "//[^\n]*" " " _code "${_code}")

foreach(_s IN LISTS _symbols)
    # BCLIBC_API <return type> <name>(   : the name is preceded by a non-identifier character and followed by "(".
    string(REGEX MATCHALL "BCLIBC_API[^;{}()]*[^A-Za-z0-9_]${_s}[ \t\r\n]*\\(" _decl "${_code}")
    list(LENGTH _decl _count)
    if(NOT _count EQUAL 1)
        string(APPEND _errors "${_s}: ${_count} BCLIBC_API declarations in the header, expected 1\n")
    endif()
endforeach()

# No other BCLIBC_API declaration: the total is exactly 45.
string(REGEX MATCHALL "BCLIBC_API[ \t\r\n]" _all_api "${_code}")
list(LENGTH _all_api _n_api)
if(NOT _n_api EQUAL 45)
    string(APPEND _errors "${_n_api} BCLIBC_API declarations in the header, expected exactly 45\n")
endif()

# 3. Types the plan removed or forbids (plan 1.1, 1.4 "Removed from v2").
set(_forbidden
    "int64_t" "uint64_t" "size_t" "ssize_t" "ptrdiff_t" "stddef\\.h"
    "BCLIBCFFI_ShotProps" "BCLIBCFFI_Atmosphere" "BCLIBCFFI_Coriolis" "BCLIBCFFI_DragPoint"
    "BCLIBCFFI_TrajectoryRequest" "BCLIBCFFI_Interception" "BCLIBCFFI_BaseTrajBuf" "BCLIBCFFI_DenseStep")
foreach(_f IN LISTS _forbidden)
    if(_code MATCHES "(^|[^A-Za-z0-9_])${_f}($|[^A-Za-z0-9_])")
        string(APPEND _errors "forbidden token in the header: ${_f}\n")
    endif()
endforeach()

# 4. Struct members that carry an enum type: members and parameters are int32_t (plan 1.1).
foreach(_e BCLIBCFFI_Status BCLIBCFFI_TrajFlag BCLIBCFFI_TerminationReason BCLIBCFFI_BaseTrajInterpKey
        BCLIBCFFI_TrajectoryInterpKey BCLIBCFFI_InterpMethod BCLIBCFFI_ZeroInitStatus BCLIBCFFI_IntegrationMethod)
    # "}  Name;" closes the typedef enum itself; any other use as a type is a violation.
    string(REGEX MATCHALL "[^A-Za-z0-9_}][ \t\r\n]*${_e}[ \t\r\n]+[A-Za-z_*]" _uses "${_code}")
    # The typedef line "typedef enum BCLIBCFFI_Status {" has the name followed by "{", which this pattern excludes.
    if(_uses)
        string(APPEND _errors "enum type used as a member or parameter type (must be int32_t): ${_e}\n")
    endif()
endforeach()

# 5a. The ABI version macros (3.0.0) and the documented guarantee of get_version (a "MAJOR.MINOR.PATCH" prefix), plan 1.1.
foreach(_v MAJOR:3 MINOR:0 PATCH:0)
    string(REPLACE ":" ";" _kv "${_v}")
    list(GET _kv 0 _k)
    list(GET _kv 1 _val)
    if(NOT _text MATCHES "#define BCLIBCFFI_ABI_VERSION_${_k}[ \t]+${_val}[ \t\r\n]")
        string(APPEND _errors "missing or wrong '#define BCLIBCFFI_ABI_VERSION_${_k} ${_val}'\n")
    endif()
endforeach()
string(FIND "${_text}" "\"MAJOR.MINOR.PATCH\"" _vprefix)
if(_vprefix EQUAL -1)
    string(APPEND _errors "the header does not document that get_version starts with \"MAJOR.MINOR.PATCH\"\n")
endif()
# The freeze definition (content frozen after phase 2, symbol binding after phase 5) is stated in the header's first comment.
string(FIND "${_text}" "SYMBOL BINDING is frozen at the end of phase 5" _freeze)
if(_freeze EQUAL -1)
    string(APPEND _errors "the header does not state that the symbol binding is frozen at the end of phase 5\n")
endif()

if(_errors)
    message(FATAL_ERROR "ABI v3 header text check failed for ${HEADER}:\n${_errors}")
endif()
message(STATUS "ABI header text check ok: 45 symbols, no ERR_GENERIC, no removed types, no v2 coexistence remnant")
