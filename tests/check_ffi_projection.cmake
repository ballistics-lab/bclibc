# Projection check of the ABI v3 (plan 4.6 static checks; roadmap phase 8): every member of a core result row and of a core error payload
# is read by the FFI layer, so a member added to the core cannot be silently dropped at the boundary (the v2 interface lost three of
# them). Run as a ctest:
#   cmake -DINCLUDE_DIR=<include> -DSRC_DIR=<src> -P tests/check_ffi_projection.cmake
#
# What is checked, on the text of the headers:
#   1. rows:    every data member of BCLIBC_TrajectoryData is named by a BCLIBC_ROW_OFF() of bclibc_ffi_detail.hpp (the layout pin
#               that makes the row memcpy valid), and every member of BCLIBC_BaseTrajData is copied by to_c();
#   2. errors:  every BCLIBC_*Error payload struct of error.hpp / exceptions.hpp that has data members (other than its message text):
#               each member is read as `p->member` by fail_core();
#   3. kinds:   every BCLIBC_Error::Kind enumerator has a `case` in both switches of fail_core() (the status and the payload).
# A new member or kind fails here with its name; the fix is to project it (and give the ABI a place for it) or to say in the header
# comment of that struct why it stays inside the core and extend the EXEMPT list below with the reason.

cmake_minimum_required(VERSION 3.20) # list(IN_LIST) policy, CMP0007

if(NOT DEFINED INCLUDE_DIR OR NOT DEFINED SRC_DIR)
    message(FATAL_ERROR "INCLUDE_DIR and SRC_DIR must be set")
endif()

set(_detail "${SRC_DIR}/ffi/bclibc_ffi_detail.hpp")
foreach(_f "${_detail}" "${INCLUDE_DIR}/bclibc/traj_data.hpp" "${INCLUDE_DIR}/bclibc/error.hpp" "${INCLUDE_DIR}/bclibc/exceptions.hpp")
    if(NOT EXISTS "${_f}")
        message(FATAL_ERROR "missing ${_f}")
    endif()
endforeach()
file(READ "${_detail}" _detail_text)
string(FIND "${_detail_text}" "inline int32_t fail_core(" _fc_pos)
if(_fc_pos EQUAL -1)
    message(FATAL_ERROR "fail_core() not found in ${_detail}")
endif()
string(SUBSTRING "${_detail_text}" ${_fc_pos} -1 _fail_core) # the payload reads and the case labels are all inside fail_core()
file(READ "${INCLUDE_DIR}/bclibc/traj_data.hpp" _traj_text)
file(READ "${INCLUDE_DIR}/bclibc/error.hpp" _error_text)
file(READ "${INCLUDE_DIR}/bclibc/exceptions.hpp" _exc_text)

# Members that stay in the core on purpose: "Struct.member" -> reason. Empty: nothing is held back today.
set(_EXEMPT "")

set(_errors "")
set(_checked 0)

# The data members of `struct <name>` in <text>: 8-space-indented declarations of a numeric or core type, up to the closing "    };".
function(_struct_members text name out)
    string(REGEX MATCH "struct ${name}[^\n]*\n[ \t]*\\{.*" _tail "${text}")
    if(_tail STREQUAL "")
        set(${out} "NOTFOUND" PARENT_SCOPE)
        return()
    endif()
    string(FIND "${_tail}" "\n    };" _end)
    if(_end EQUAL -1)
        message(FATAL_ERROR "struct ${name}: no closing '    };' (the layout of the header changed; update this script)")
    endif()
    string(SUBSTRING "${_tail}" 0 ${_end} _body)
    string(REPLACE ";" "<SC>" _body "${_body}") # a ';' would split the match list
    string(REGEX MATCHALL "\n        (double|int|BCLIBC_BaseTrajData|BCLIBC_TrajectoryData|BCLIBC_TrajFlag) +[a-z_0-9]+[ \t]*(=[^<(]*)?<SC>" _decls "${_body}")
    set(_names "")
    foreach(_d IN LISTS _decls)
        string(REGEX REPLACE "^\n        [A-Za-z_0-9]+ +([a-z_0-9]+).*$" "\\1" _n "${_d}")
        list(APPEND _names "${_n}")
    endforeach()
    set(${out} "${_names}" PARENT_SCOPE)
endfunction()

# 1. rows
_struct_members("${_traj_text}" "BCLIBC_TrajectoryData" _row_members)
list(LENGTH _row_members _n)
if(NOT _n EQUAL 16)
    string(APPEND _errors "BCLIBC_TrajectoryData: found ${_n} data members (${_row_members}), expected 16 (15 doubles and flag): update the ABI row or this script\n")
endif()
foreach(_m IN LISTS _row_members)
    math(EXPR _checked "${_checked} + 1")
    if(NOT _detail_text MATCHES "\n        BCLIBC_ROW_OFF\\(${_m}\\);")
        string(APPEND _errors "BCLIBC_TrajectoryData.${_m} is not projected (no BCLIBC_ROW_OFF(${_m}) in bclibc_ffi_detail.hpp)\n")
    endif()
endforeach()

_struct_members("${_traj_text}" "BCLIBC_BaseTrajData" _base_members)
list(LENGTH _base_members _n)
if(NOT _n EQUAL 8)
    string(APPEND _errors "BCLIBC_BaseTrajData: found ${_n} data members (${_base_members}), expected 8: update the ABI row or this script\n")
endif()
foreach(_m IN LISTS _base_members)
    math(EXPR _checked "${_checked} + 1")
    if(NOT _detail_text MATCHES "d\\.${_m} = s\\.${_m};")
        string(APPEND _errors "BCLIBC_BaseTrajData.${_m} is not copied by to_c(BCLIBC_BaseTrajData) in bclibc_ffi_detail.hpp\n")
    endif()
endforeach()

# 2. error payloads: every struct named BCLIBC_*Error in the two headers
set(_payloads "")
foreach(_text "${_error_text}" "${_exc_text}")
    string(REGEX MATCHALL "\n    struct BCLIBC_[A-Za-z]*Error" _s "${_text}")
    foreach(_x IN LISTS _s)
        string(REGEX REPLACE "^\n    struct " "" _x "${_x}")
        list(APPEND _payloads "${_x}")
    endforeach()
endforeach()
list(LENGTH _payloads _n)
if(_n LESS 9)
    string(APPEND _errors "found ${_n} error payload structs, expected at least 9 (the variant of exceptions.hpp)\n")
endif()
foreach(_p IN LISTS _payloads)
    _struct_members("${_error_text}" "${_p}" _members)
    if(_members STREQUAL "NOTFOUND")
        _struct_members("${_exc_text}" "${_p}" _members)
    endif()
    foreach(_m IN LISTS _members)
        math(EXPR _checked "${_checked} + 1")
        if("${_p}.${_m}" IN_LIST _EXEMPT)
            continue()
        endif()
        if(NOT _fail_core MATCHES "p->${_m}[^A-Za-z_0-9]")
            string(APPEND _errors "${_p}.${_m} is never read by fail_core() (no `p->${_m}` in bclibc_ffi_detail.hpp)\n")
        endif()
    endforeach()
endforeach()

# 3. kinds
string(REGEX MATCH "enum class Kind[^{]*\\{([^}]*)\\}" _kind_block "${_exc_text}")
string(REGEX MATCHALL "[A-Za-z]+," _kinds "${CMAKE_MATCH_1}")
list(LENGTH _kinds _n)
if(NOT _n EQUAL 9)
    string(APPEND _errors "BCLIBC_Error::Kind has ${_n} enumerators, expected 9: update fail_core() and this script\n")
endif()
foreach(_k IN LISTS _kinds)
    string(REPLACE "," "" _k "${_k}")
    string(REGEX MATCHALL "case BCLIBC_Error::Kind::${_k}:" _cases "${_fail_core}")
    list(LENGTH _cases _c)
    if(NOT _c EQUAL 2)
        string(APPEND _errors "Kind::${_k}: ${_c} case labels in fail_core(), expected 2 (the status switch and the payload switch)\n")
    endif()
endforeach()

if(_errors)
    message(FATAL_ERROR "projection check failed:\n${_errors}")
endif()
message(STATUS "projection check ok: ${_checked} core members, ${_n} error kinds, all read by the FFI layer")
