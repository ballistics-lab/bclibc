# The shared library exports EXACTLY the 45 functions of the header, by name (ABI v3, roadmap phase 5). Run as a ctest:
#   cmake -DLIB=<libbclibc_ffi.so> -DNM=<nm> -P tests/check_ffi_exports.cmake
#
# `nm -D --defined-only` lists the dynamic symbols the library defines; the version script (src/ffi/bclibc_ffi.version)
# exports BCLIBCFFI_* only and the sources define no other BCLIBCFFI_ name, so the set must equal the header's list
# (ffi_symbols.cmake), no more (a leaked internal symbol, a v2 function that survived), no less.
# ELF with the version script only (a Release/RelWithDebInfo Linux build): the other platforms export through the macros of the header.

cmake_minimum_required(VERSION 3.13) # policies (IN_LIST)
include("${CMAKE_CURRENT_LIST_DIR}/ffi_symbols.cmake")

if(NOT DEFINED LIB OR NOT EXISTS "${LIB}")
    message(FATAL_ERROR "LIB is not set or does not exist: '${LIB}'")
endif()
if(NOT DEFINED NM OR "${NM}" STREQUAL "")
    message(FATAL_ERROR "NM (the nm program) is not set")
endif()

execute_process(COMMAND "${NM}" -D --defined-only "${LIB}"
    OUTPUT_VARIABLE _out ERROR_VARIABLE _err RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "${NM} -D --defined-only ${LIB} failed (${_rc}): ${_err}")
endif()

string(REPLACE "\n" ";" _lines "${_out}")
set(_found "")
foreach(_l IN LISTS _lines)
    # "<address> <type> <name>[@VERSION]"; undefined and non-symbol lines have no such shape
    if(_l MATCHES "^[0-9a-fA-F]+ [A-Za-z] ([^ @]+)")
        list(APPEND _found "${CMAKE_MATCH_1}")
    endif()
endforeach()
list(REMOVE_DUPLICATES _found)
list(SORT _found)

set(_expected ${BCLIBCFFI_EXPECTED_SYMBOLS})
list(SORT _expected)
list(LENGTH _found _n_found)
list(LENGTH _expected _n_expected)

set(_errors "")
if(NOT _n_expected EQUAL 45)
    string(APPEND _errors "the expected list has ${_n_expected} names, not 45\n")
endif()
foreach(_s IN LISTS _expected)
    if(NOT _s IN_LIST _found)
        string(APPEND _errors "missing export: ${_s}\n")
    endif()
endforeach()
foreach(_s IN LISTS _found)
    if(NOT _s IN_LIST _expected)
        string(APPEND _errors "unexpected export: ${_s}\n")
    endif()
endforeach()
if(NOT _n_found EQUAL 45)
    string(APPEND _errors "the library exports ${_n_found} symbols, expected exactly 45\n")
endif()

if(_errors)
    message(FATAL_ERROR "export check failed for ${LIB}:\n${_errors}")
endif()
message(STATUS "export check ok: exactly 45 symbols (${LIB})")
