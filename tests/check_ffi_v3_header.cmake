# Header text checks of the ABI v3 contract (plan 1.1, 1.3, 1.5; roadmap phase 2). Run as a ctest:
#   cmake -DHEADER=<path to bclibc_ffi.h> -P tests/check_ffi_v3_header.cmake
#
# What a compiler cannot see is checked on the text:
#   - the v3 section is delimited by the comment markers  BCLIBCFFI_V3_BEGIN  and  BCLIBCFFI_V3_END  (phase 2 keeps the
#     v2 declarations in the same header; in phase 5 the markers stay around what is then the whole API);
#   - no ERR_GENERIC anywhere in the v3 section (the status 5 is reserved, plan 1.3), not even in a comment: the CI
#     gate of phase 5 is `grep -n ERR_GENERIC src include` empty;
#   - exactly the 45 exported symbols of plan 1.5, each declared once with BCLIBC_API;
#   - none of the v2 types or the wide types the plan removed (comments are stripped first for these).

if(NOT DEFINED HEADER OR NOT EXISTS "${HEADER}")
    message(FATAL_ERROR "HEADER is not set or does not exist: '${HEADER}'")
endif()

file(READ "${HEADER}" _text)

string(FIND "${_text}" "BCLIBCFFI_V3_BEGIN" _begin)
string(FIND "${_text}" "BCLIBCFFI_V3_END" _end)
if(_begin EQUAL -1 OR _end EQUAL -1 OR _end LESS _begin)
    message(FATAL_ERROR "the v3 section markers BCLIBCFFI_V3_BEGIN / BCLIBCFFI_V3_END are missing or out of order in ${HEADER}")
endif()
math(EXPR _len "${_end} - ${_begin}")
string(SUBSTRING "${_text}" ${_begin} ${_len} _v3)

set(_errors "")

# 1. ERR_GENERIC, raw text (a comment counts).
string(FIND "${_v3}" "ERR_GENERIC" _generic)
if(NOT _generic EQUAL -1)
    string(APPEND _errors "ERR_GENERIC appears in the v3 section\n")
endif()

# 2. The 45 symbols.
set(_symbols
    # general (2)
    BCLIBCFFI_get_version BCLIBCFFI_get_layout
    # lifecycle (4)
    BCLIBCFFI_engine_create BCLIBCFFI_engine_destroy BCLIBCFFI_engine_set_method BCLIBCFFI_engine_get_method
    # state (7)
    BCLIBCFFI_engine_set_config BCLIBCFFI_engine_get_config BCLIBCFFI_engine_set_shot
    BCLIBCFFI_engine_set_tolerances BCLIBCFFI_engine_get_tolerances BCLIBCFFI_engine_get_step_stats
    BCLIBCFFI_engine_trajectory_data_from_base
    # operations (12)
    BCLIBCFFI_engine_integrate BCLIBCFFI_engine_integrate_at BCLIBCFFI_engine_find_apex
    BCLIBCFFI_engine_error_at_distance BCLIBCFFI_engine_init_zero_calculation BCLIBCFFI_engine_find_max_range
    BCLIBCFFI_engine_zero_angle_with_fallback BCLIBCFFI_engine_zero_angle BCLIBCFFI_engine_find_zero_angle
    BCLIBCFFI_engine_zero_point_with_fallback BCLIBCFFI_engine_find_zero_point BCLIBCFFI_engine_range_for_angle
    # dense trajectory (9)
    BCLIBCFFI_traj_seq_create BCLIBCFFI_traj_seq_destroy BCLIBCFFI_traj_seq_append BCLIBCFFI_traj_seq_length
    BCLIBCFFI_traj_seq_data BCLIBCFFI_traj_seq_get BCLIBCFFI_traj_seq_get_at BCLIBCFFI_traj_seq_get_at_slant_height
    BCLIBCFFI_traj_seq_interpolate_at
    # span forms (3)
    BCLIBCFFI_traj_get_at BCLIBCFFI_traj_get_at_slant_height BCLIBCFFI_traj_interpolate_at
    # stateless helpers (8)
    BCLIBCFFI_get_correction BCLIBCFFI_calculate_energy BCLIBCFFI_calculate_ogw BCLIBCFFI_hermite
    BCLIBCFFI_interpolate_3pt BCLIBCFFI_interpolate_2pt BCLIBCFFI_base_traj_interpolate
    BCLIBCFFI_interpolate_trajectory_data)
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
        string(APPEND _errors "${_s}: ${_count} BCLIBC_API declarations in the v3 section, expected 1\n")
    endif()
endforeach()

# No other BCLIBC_API declaration: the total is exactly 45.
string(REGEX MATCHALL "BCLIBC_API[ \t\r\n]" _all_api "${_code}")
list(LENGTH _all_api _n_api)
if(NOT _n_api EQUAL 45)
    string(APPEND _errors "${_n_api} BCLIBC_API declarations in the v3 section, expected exactly 45\n")
endif()

# 3. Types the plan removed or forbids (plan 1.1, 1.4 "Removed from v2").
set(_forbidden
    "int64_t" "uint64_t" "size_t" "ssize_t" "ptrdiff_t" "stddef\\.h"
    "BCLIBCFFI_ShotProps" "BCLIBCFFI_Atmosphere" "BCLIBCFFI_Coriolis" "BCLIBCFFI_DragPoint"
    "BCLIBCFFI_TrajectoryRequest" "BCLIBCFFI_Interception" "BCLIBCFFI_BaseTrajBuf" "BCLIBCFFI_DenseStep")
foreach(_f IN LISTS _forbidden)
    if(_code MATCHES "(^|[^A-Za-z0-9_])${_f}($|[^A-Za-z0-9_])")
        string(APPEND _errors "forbidden token in the v3 section: ${_f}\n")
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

# 5. The include-order guard against the v2 header (while both exist).
string(FIND "${_text}" "#ifdef BCLIBC_FFI_H" _guard)
if(_guard EQUAL -1)
    string(APPEND _errors "missing the '#ifdef BCLIBC_FFI_H' / #error guard against the v2 header\n")
endif()

if(_errors)
    message(FATAL_ERROR "ABI v3 header text check failed for ${HEADER}:\n${_errors}")
endif()
message(STATUS "ABI v3 header text check ok: 45 symbols, no ERR_GENERIC, no removed types")
