# Compiles tiny translation units against the ABI v3 header and checks what the compiler says (ABI v3 phase 4, plan 4.3):
#   - BCLIBC_FFI_PARSE_ONLY: header_parse_only.c parses as C99 and as C++17 and BCLIBC_API is empty there;
#   - PARSE_ONLY together with BCLIBC_FFI_EXPORT is the documented #error;
#   - the v2 and v3 headers in one translation unit are the documented #error, in both include orders; each header alone
#     compiles (the control: the #error comes from the pair, not from a broken include path).
# cmake -DCC=<c compiler> -DCXX=<c++ compiler> -DINCLUDE_DIR=<include> -DSRC=<tests dir> -DWORK=<scratch dir> [-DMSVC=1] -P ...
foreach(_v CC CXX INCLUDE_DIR SRC WORK)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "${_v} is not set")
    endif()
endforeach()
file(MAKE_DIRECTORY "${WORK}")
set(_failed "")

# run(<name> <expect: OK | the text of the error> <compiler> <c|c++> <source> [extra compiler args])
function(run_case name expect compiler lang source)
    if(MSVC)
        set(_args /nologo /Zs /W4 /I "${INCLUDE_DIR}")
        if(lang STREQUAL "c")
            list(APPEND _args /TC)
        else()
            list(APPEND _args /TP /std:c++17)
        endif()
    else()
        if(lang STREQUAL "c")
            set(_args -x c -std=c99 -pedantic -Wall -Wextra -fsyntax-only -I "${INCLUDE_DIR}")
        else()
            set(_args -x c++ -std=c++17 -pedantic -Wall -Wextra -fsyntax-only -I "${INCLUDE_DIR}")
        endif()
    endif()
    execute_process(COMMAND "${compiler}" ${_args} ${ARGN} "${source}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    set(_all "${_out}${_err}")
    if(expect STREQUAL "OK")
        if(NOT _rc EQUAL 0)
            set(_failed "${_failed}\n[${name}] expected to compile, exit ${_rc}:\n${_all}" PARENT_SCOPE)
        elseif(_all MATCHES "warning")
            set(_failed "${_failed}\n[${name}] compiled with warnings:\n${_all}" PARENT_SCOPE)
        endif()
    else()
        if(_rc EQUAL 0)
            set(_failed "${_failed}\n[${name}] expected the error \"${expect}\" but the compile succeeded" PARENT_SCOPE)
        elseif(NOT _all MATCHES "${expect}")
            set(_failed "${_failed}\n[${name}] failed, but not with \"${expect}\":\n${_all}" PARENT_SCOPE)
        endif()
    endif()
endfunction()

# 1. PARSE_ONLY from C and from C++
run_case("parse-only C99" OK "${CC}" c "${SRC}/header_parse_only.c")
run_case("parse-only C++17" OK "${CXX}" c++ "${SRC}/header_parse_only.c")

# 2. PARSE_ONLY with EXPORT
file(WRITE "${WORK}/pe.c" "#define BCLIBC_FFI_PARSE_ONLY\n#define BCLIBC_FFI_EXPORT\n#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n")
run_case("parse-only + export" "BCLIBC_FFI_PARSE_ONLY empties BCLIBC_API" "${CXX}" c++ "${WORK}/pe.c")

# 3. v2 and v3 together
file(WRITE "${WORK}/v2.c" "#include \"bclibc/ffi/bclibc_ffi.h\"\n")
file(WRITE "${WORK}/v3.c" "#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n")
file(WRITE "${WORK}/v2v3.c" "#include \"bclibc/ffi/bclibc_ffi.h\"\n#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n")
file(WRITE "${WORK}/v3v2.c" "#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n#include \"bclibc/ffi/bclibc_ffi.h\"\n")
run_case("v2 alone (C++)" OK "${CXX}" c++ "${WORK}/v2.c")
run_case("v3 alone (C++)" OK "${CXX}" c++ "${WORK}/v3.c")
run_case("v2 alone (C)" OK "${CC}" c "${WORK}/v2.c")
run_case("v3 alone (C)" OK "${CC}" c "${WORK}/v3.c")
run_case("v2 then v3 (C++)" "include one of them per translation unit" "${CXX}" c++ "${WORK}/v2v3.c")
run_case("v3 then v2 (C++)" "include one of them per translation unit" "${CXX}" c++ "${WORK}/v3v2.c")
run_case("v2 then v3 (C)" "include one of them per translation unit" "${CC}" c "${WORK}/v2v3.c")
run_case("v3 then v2 (C)" "include one of them per translation unit" "${CC}" c "${WORK}/v3v2.c")

if(_failed)
    message(FATAL_ERROR "header compile checks failed:${_failed}")
endif()
message(STATUS "header compile checks passed")
