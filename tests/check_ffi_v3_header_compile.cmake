# Compiles tiny translation units against the ABI v3 and v2 headers with the compilers and flags the build system is configured
# with, and checks what the compiler says (ABI v3 phase 4, plan 4.3):
#   - BCLIBC_FFI_PARSE_ONLY: header_parse_only.c parses as C and as C++17 and BCLIBC_API is empty there;
#   - PARSE_ONLY together with BCLIBC_FFI_EXPORT is the documented #error;
#   - the v2 and v3 headers in one translation unit are the documented #error, in both include orders; each header alone
#     compiles without a warning (the control: the #error comes from the pair, not from a broken include path).
#
# The cases are run with try_compile() at configure time, so the compiler is the one CMake configured, with the environment the
# generator set up (a Visual Studio generator provides INCLUDE/LIB; a hand-made `cl` call from ctest does not have them). A
# per-compiler warning set is used: -Wall -Wextra -pedantic -Werror (-Wstrict-prototypes for C) on GCC/Clang, /W4 /WX on MSVC; the
# C cases ask for C99 (CMake leaves MSVC at its default C mode).
#
# This module defines bclibc_check_ffi_headers(<include dir> <tests source dir> <work dir> <result file>); the result file holds
# "OK" or the failures, and the ctest entry bclibc_ffi_v3_header_compile (report_ffi_v3_header_compile.cmake) reports it.

function(bclibc_check_ffi_headers include_dir src_dir work_dir result_file)
    file(MAKE_DIRECTORY "${work_dir}")
    set(_failed "")
    set(_have_c FALSE)
    if(CMAKE_C_COMPILER)
        set(_have_c TRUE)
    endif()

    if(MSVC)
        set(_warn_c /W4 /WX)
        set(_warn_cxx /W4 /WX)
    else()
        set(_warn_c -Wall -Wextra -pedantic -Werror -Wstrict-prototypes)
        set(_warn_cxx -Wall -Wextra -pedantic -Werror)
    endif()

    # the sources: the C++ copy of header_parse_only.c has to carry a C++ extension to be compiled as C++
    configure_file("${src_dir}/header_parse_only.c" "${work_dir}/parse_only.c" COPYONLY)
    configure_file("${src_dir}/header_parse_only.c" "${work_dir}/parse_only.cpp" COPYONLY)
    file(WRITE "${work_dir}/pe.cpp" "#define BCLIBC_FFI_PARSE_ONLY\n#define BCLIBC_FFI_EXPORT\n#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n")
    foreach(_ext c cpp)
        file(WRITE "${work_dir}/v2.${_ext}" "#include \"bclibc/ffi/bclibc_ffi.h\"\n")
        file(WRITE "${work_dir}/v3.${_ext}" "#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n")
        file(WRITE "${work_dir}/v2v3.${_ext}" "#include \"bclibc/ffi/bclibc_ffi.h\"\n#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n")
        file(WRITE "${work_dir}/v3v2.${_ext}" "#include \"bclibc/ffi/bclibc_ffi_v3.h\"\n#include \"bclibc/ffi/bclibc_ffi.h\"\n")
    endforeach()

    # no link step: the sources have no main
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    set(_n 0)

    # run_case(<name> <OK | the text of the expected error> <c | cxx> <source>)
    macro(run_case name expect lang source)
        math(EXPR _n "${_n} + 1")
        set(_var BCLIBC_HDR_CASE_${_n})
        unset(${_var} CACHE)
        if("${lang}" STREQUAL "c")
            try_compile(${_var} "${work_dir}/case${_n}"
                SOURCES "${source}"
                CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${include_dir}"
                COMPILE_DEFINITIONS ${_warn_c}
                C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
                OUTPUT_VARIABLE _out)
        else()
            try_compile(${_var} "${work_dir}/case${_n}"
                SOURCES "${source}"
                CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${include_dir}"
                COMPILE_DEFINITIONS ${_warn_cxx}
                CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
                OUTPUT_VARIABLE _out)
        endif()
        if("${expect}" STREQUAL "OK")
            if(NOT ${_var})
                set(_failed "${_failed}\n[${name}] expected to compile without a warning:\n${_out}")
            endif()
        else()
            if(${_var})
                set(_failed "${_failed}\n[${name}] expected the error \"${expect}\" but the compile succeeded")
            elseif(NOT "${_out}" MATCHES "${expect}")
                set(_failed "${_failed}\n[${name}] failed, but not with \"${expect}\":\n${_out}")
            endif()
        endif()
        unset(${_var} CACHE)
    endmacro()

    set(_pair_error "include one of them per translation unit")

    # 1. PARSE_ONLY from C and from C++
    if(_have_c)
        run_case("parse-only C99" OK c "${work_dir}/parse_only.c")
    endif()
    run_case("parse-only C++17" OK cxx "${work_dir}/parse_only.cpp")

    # 2. PARSE_ONLY with EXPORT
    run_case("parse-only + export" "BCLIBC_FFI_PARSE_ONLY empties BCLIBC_API" cxx "${work_dir}/pe.cpp")

    # 3. v2 and v3 together, and each alone
    run_case("v2 alone (C++)" OK cxx "${work_dir}/v2.cpp")
    run_case("v3 alone (C++)" OK cxx "${work_dir}/v3.cpp")
    run_case("v2 then v3 (C++)" "${_pair_error}" cxx "${work_dir}/v2v3.cpp")
    run_case("v3 then v2 (C++)" "${_pair_error}" cxx "${work_dir}/v3v2.cpp")
    if(_have_c)
        run_case("v2 alone (C)" OK c "${work_dir}/v2.c")
        run_case("v3 alone (C)" OK c "${work_dir}/v3.c")
        run_case("v2 then v3 (C)" "${_pair_error}" c "${work_dir}/v2v3.c")
        run_case("v3 then v2 (C)" "${_pair_error}" c "${work_dir}/v3v2.c")
    else()
        message(WARNING "No C compiler: the C cases of bclibc_ffi_v3_header_compile are skipped")
    endif()

    unset(CMAKE_TRY_COMPILE_TARGET_TYPE)
    if(_failed)
        file(WRITE "${result_file}" "header compile checks failed (${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}):${_failed}\n")
    else()
        file(WRITE "${result_file}" "OK\n")
    endif()
endfunction()
