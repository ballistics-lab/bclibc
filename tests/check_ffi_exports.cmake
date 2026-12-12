# The shared library exports EXACTLY the 45 functions of the header, by name (ABI v3, roadmap phase 5). Run as a ctest:
#   cmake -DLIB=<libbclibc_ffi.so> -DNM=<nm> [-DMODE=elf|macho] -P tests/check_ffi_exports.cmake
#
# MODE elf (the default): `nm -D --defined-only` lists the dynamic symbols the library defines; the version script
# (src/ffi/bclibc_ffi.version) exports BCLIBCFFI_* only and the sources define no other BCLIBCFFI_ name, so the set must equal
# the header's list (ffi_symbols.cmake), no more (a leaked internal symbol, a v2 function that survived), no less. ELF with the
# version script only (a Release/RelWithDebInfo Linux build).
#
# MODE macho (macOS, a .dylib): `nm -gU` lists the external defined symbols, each with one leading underscore. There is no
# version script and no -fvisibility=hidden on macOS, so the core's C++ symbols are exported as well and an exact count cannot
# hold; the check is: all 45 names are exported, and no OTHER name with the BCLIBCFFI_ prefix is (a leaked or a surviving v2
# function). Not run on a Mac in the phase 6 work: the parser is tested against a fake `nm` (see the roadmap).
#
# Windows has no variant here: a DLL exports exactly what the BCLIBC_API (dllexport) declarations of the header name, and
# the presence of every one of the 45 names is checked with GetProcAddress by test_ffi_v3_shared.

cmake_minimum_required(VERSION 3.13) # policies (IN_LIST)
include("${CMAKE_CURRENT_LIST_DIR}/ffi_symbols.cmake")

if(NOT DEFINED LIB OR NOT EXISTS "${LIB}")
    message(FATAL_ERROR "LIB is not set or does not exist: '${LIB}'")
endif()
if(NOT DEFINED NM OR "${NM}" STREQUAL "")
    message(FATAL_ERROR "NM (the nm program) is not set")
endif()

if(NOT DEFINED MODE OR "${MODE}" STREQUAL "")
    set(MODE elf)
endif()
if(NOT MODE STREQUAL "elf" AND NOT MODE STREQUAL "macho")
    message(FATAL_ERROR "MODE must be elf or macho, not '${MODE}'")
endif()

if(MODE STREQUAL "elf")
    set(_nm_args -D --defined-only)
else()
    set(_nm_args -gU)
endif()
execute_process(COMMAND "${NM}" ${_nm_args} "${LIB}"
    OUTPUT_VARIABLE _out ERROR_VARIABLE _err RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "${NM} ${_nm_args} ${LIB} failed (${_rc}): ${_err}")
endif()

string(REPLACE "\n" ";" _lines "${_out}")
set(_found "")
foreach(_l IN LISTS _lines)
    if(MODE STREQUAL "elf")
        # "<address> <type> <name>[@VERSION]"; undefined and non-symbol lines have no such shape
        if(_l MATCHES "^[0-9a-fA-F]+ [A-Za-z] ([^ @]+)")
            list(APPEND _found "${CMAKE_MATCH_1}")
        endif()
    else()
        # "<address> <type> _<name>": the Mach-O C name has one leading underscore
        if(_l MATCHES "^[0-9a-fA-F]+ [A-Za-z] _([^ ]+)")
            list(APPEND _found "${CMAKE_MATCH_1}")
        endif()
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
        # ELF: nothing else may be exported. Mach-O: the C++ symbols of the core are (no visibility control): only a
        # BCLIBCFFI_ name that is not one of the 45 is wrong.
        if(MODE STREQUAL "elf" OR _s MATCHES "^BCLIBCFFI_")
            string(APPEND _errors "unexpected export: ${_s}\n")
        endif()
    endif()
endforeach()
if(MODE STREQUAL "elf" AND NOT _n_found EQUAL 45)
    string(APPEND _errors "the library exports ${_n_found} symbols, expected exactly 45\n")
endif()

if(_errors)
    message(FATAL_ERROR "export check failed for ${LIB}:\n${_errors}")
endif()
if(MODE STREQUAL "elf")
    message(STATUS "export check ok: exactly 45 symbols (${LIB})")
else()
    message(STATUS "export check ok: all 45 symbols are exported, no other BCLIBCFFI_ name (${LIB}, ${_n_found} exports in all)")
endif()
