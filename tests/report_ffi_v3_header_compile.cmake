# ctest entry of bclibc_ffi_v3_header_compile: the cases were compiled at configure time (check_ffi_v3_header_compile.cmake, with
# the compilers and the environment of the build); this reports their result.
#   cmake -DRESULT_FILE=<file> -P report_ffi_v3_header_compile.cmake
if(NOT DEFINED RESULT_FILE OR NOT EXISTS "${RESULT_FILE}")
    message(FATAL_ERROR "RESULT_FILE is not set or does not exist: '${RESULT_FILE}'")
endif()
file(READ "${RESULT_FILE}" _r)
string(STRIP "${_r}" _r)
if(NOT _r STREQUAL "OK")
    message(FATAL_ERROR "${_r}")
endif()
message(STATUS "header compile checks passed (compiled at configure time)")
