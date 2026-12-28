cmake_minimum_required(VERSION 3.13)

# M_PI and friends are not defined by <cmath> on MSVC unless asked for.
if(MSVC)
    add_compile_definitions(_USE_MATH_DEFINES)
endif()

find_package(Threads REQUIRED)

add_executable(bclibc_tests
    test_traj_data.cpp
)

target_link_libraries(bclibc_tests PRIVATE bclibc_core)
target_compile_features(bclibc_tests PRIVATE cxx_std_17)

add_test(NAME bclibc_tests COMMAND bclibc_tests)

# Separate executable (own main()): exercises BCLIBC_CashKarpIntegrator's
# tolerance/stats API, including the concurrent-sharing pattern documented
# in cash_karp.hpp's class doc comment. Build with BCLIBC_SANITIZE_THREAD=ON
# to actually run its concurrency test under ThreadSanitizer.
add_executable(bclibc_test_rk45_integrators
    test_rk45_integrators.cpp
)

target_link_libraries(bclibc_test_rk45_integrators PRIVATE bclibc_core Threads::Threads)
target_compile_features(bclibc_test_rk45_integrators PRIVATE cxx_std_17)

add_test(NAME bclibc_test_rk45_integrators COMMAND bclibc_test_rk45_integrators)

# The core assertions that the removed Python extension test harness made (ABI v3 plan Q4; roadmap phase 6): the per-Mach drag
# coefficient (knots, 300 random points against an independent PCHIP evaluation, no overshoot, mach_list.size() ==
# curve.size() + 1 for a built shot) and the density ratio / speed of sound of the atmosphere (ISA values, 7 altitudes of a
# non-standard base, non-increasing density, the 30 ft shortcut, the temperature clamp, humidity). The core only, no ABI.
foreach(_t test_core_drag_curve test_core_atmosphere)
    add_executable(bclibc_${_t} ${_t}.cpp)
    target_link_libraries(bclibc_${_t} PRIVATE bclibc_core)
    target_include_directories(bclibc_${_t} PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
    target_compile_features(bclibc_${_t} PRIVATE cxx_std_17)
    add_test(NAME bclibc_${_t} COMMAND bclibc_${_t})
    set_tests_properties(bclibc_${_t} PROPERTIES TIMEOUT 120)
endforeach()

# C ABI checks for the adaptive engine (status codes, per-call tolerances, stats, dense output), through the shared library and
# the one-call helpers of ffi_shot_calls.hpp (ported from the v2 entry points, ABI v3 phase 5).
add_executable(bclibc_test_ffi_adaptive
    test_ffi_adaptive.cpp
)

target_link_libraries(bclibc_test_ffi_adaptive PRIVATE bclibc_ffi)
target_include_directories(bclibc_test_ffi_adaptive PRIVATE "${BCLIBC_INCLUDE_DIR}")
target_compile_features(bclibc_test_ffi_adaptive PRIVATE cxx_std_17)

add_test(NAME bclibc_test_ffi_adaptive COMMAND bclibc_test_ffi_adaptive)

# The zero search does not depend on the early-termination limits (cMaximumDrop, cMinimumAltitude): issue #45.
add_executable(bclibc_test_zero_limits
    test_zero_limits.cpp
)

target_link_libraries(bclibc_test_zero_limits PRIVATE bclibc_ffi)
target_include_directories(bclibc_test_zero_limits PRIVATE "${BCLIBC_INCLUDE_DIR}")
target_compile_features(bclibc_test_zero_limits PRIVATE cxx_std_17)

add_test(NAME bclibc_test_zero_limits COMMAND bclibc_test_zero_limits)

# C ABI checks for the fixed-step integration with its step count (records and integration_step_count), shared library.
add_executable(bclibc_test_ffi_fixed_stats
    test_ffi_fixed_stats.cpp
)

target_link_libraries(bclibc_test_ffi_fixed_stats PRIVATE bclibc_ffi)
target_include_directories(bclibc_test_ffi_fixed_stats PRIVATE "${BCLIBC_INCLUDE_DIR}")
target_compile_features(bclibc_test_ffi_fixed_stats PRIVATE cxx_std_17)

add_test(NAME bclibc_test_ffi_fixed_stats COMMAND bclibc_test_ffi_fixed_stats)

# ---------------------------------------------------------------------------------------------------------------------
# The C ABI (ABI v3, include/bclibc/ffi/bclibc_ffi.h, the only header): the tests below check it.
#
#   test_ffi_layout.c      pure C99, -Wall -Wextra -pedantic -Werror: every offset, size, member type and enum value of
#                          plan 1.3/1.4, and get_layout() against offsetof()
#   test_ffi_engine.cpp    the 45 signatures of plan 1.5 at compile time and the direct-core oracle (see the block below)
#   check_ffi_v3_header.cmake  header text: 45 symbols, no ERR_GENERIC, no removed v2 types, no v2 coexistence remnant
#   check_ffi_exports.cmake    the shared library exports exactly those 45 names (Linux, version script)
#   check_ffi_projection.cmake every core row / error-payload member is read by the FFI layer; check_no_err_generic.cmake
# ---------------------------------------------------------------------------------------------------------------------
set(BCLIBCFFI_HEADER "${BCLIBC_INCLUDE_DIR}/bclibc/ffi/bclibc_ffi.h")

include(CheckLanguage)
check_language(C)
if(CMAKE_C_COMPILER)
    enable_language(C)

    add_executable(bclibc_test_ffi_layout test_ffi_layout.c)
    target_link_libraries(bclibc_test_ffi_layout PRIVATE bclibc_ffi)
    target_include_directories(bclibc_test_ffi_layout PRIVATE "${BCLIBC_INCLUDE_DIR}")
    # C99 proper: no GNU extensions, so the header is proven to be plain C99 (the C test uses no _Static_assert).
    set_target_properties(bclibc_test_ffi_layout PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(bclibc_test_ffi_layout PRIVATE /W4 /WX)
    else()
        target_compile_options(bclibc_test_ffi_layout PRIVATE -Wall -Wextra -pedantic -Werror)
    endif()
    add_test(NAME bclibc_test_ffi_layout COMMAND bclibc_test_ffi_layout)
    set_tests_properties(bclibc_test_ffi_layout PROPERTIES TIMEOUT 60)
else()
    message(WARNING "No C compiler: bclibc_test_ffi_layout (the ABI v3 C99 layout test) is not built")
endif()

# ---------------------------------------------------------------------------------------------------------------------
# Pure C99 consumers of the C ABI (ABI v3 phase 6): C99 proper (-std=c99, no GNU extensions), -Wall -Wextra -pedantic -Werror
# (/W4 /WX on MSVC), including nothing but bclibc/ffi/bclibc_ffi.h, linked by the C linker (no C++ runtime of their own).
#   test_ffi_c99_consumer.c  the public surface end to end: engine, all six methods, searches, dense trajectory, error
#                            paths with their messages. Built twice: against the shared library, and against the C ABI
#                            translation unit and the core linked statically into the executable (C++ linker; the C
#                            file is the same).
#   test_ffi_leak_loops.c    create/destroy loops with failures in the middle (label `leak`: `ctest -L leak`); the ASan job of
#                            CI and the valgrind step give the verdict, a plain run checks the statuses.
# The C flags are per language (generator expression), so the C++ translation unit of the static variant is not affected.
# ---------------------------------------------------------------------------------------------------------------------
if(CMAKE_C_COMPILER)
    function(bclibc_c99_consumer target)
        set_target_properties(${target} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
        target_include_directories(${target} PRIVATE "${BCLIBC_INCLUDE_DIR}")
        if(MSVC)
            target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4> $<$<COMPILE_LANGUAGE:C>:/WX>)
        else()
            target_compile_options(${target} PRIVATE
                $<$<COMPILE_LANGUAGE:C>:-Wall> $<$<COMPILE_LANGUAGE:C>:-Wextra> $<$<COMPILE_LANGUAGE:C>:-pedantic>
                $<$<COMPILE_LANGUAGE:C>:-Werror>)
            target_link_libraries(${target} PRIVATE m)
        endif()
    endfunction()

    add_executable(bclibc_test_ffi_c99_consumer test_ffi_c99_consumer.c)
    target_link_libraries(bclibc_test_ffi_c99_consumer PRIVATE bclibc_ffi)
    bclibc_c99_consumer(bclibc_test_ffi_c99_consumer)
    add_test(NAME bclibc_test_ffi_c99_consumer COMMAND bclibc_test_ffi_c99_consumer)
    set_tests_properties(bclibc_test_ffi_c99_consumer PROPERTIES TIMEOUT 600 LABELS "c_abi")

    # The same C file with the library statically in the executable (one copy of the core, as the C++ ABI tests).
    add_executable(bclibc_test_ffi_c99_consumer_static
        test_ffi_c99_consumer.c
        "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
    )
    target_link_libraries(bclibc_test_ffi_c99_consumer_static PRIVATE bclibc_core)
    target_include_directories(bclibc_test_ffi_c99_consumer_static PRIVATE "${CMAKE_BINARY_DIR}/generated")
    target_compile_features(bclibc_test_ffi_c99_consumer_static PRIVATE cxx_std_17)
    set_target_properties(bclibc_test_ffi_c99_consumer_static PROPERTIES LINKER_LANGUAGE CXX)
    bclibc_c99_consumer(bclibc_test_ffi_c99_consumer_static)
    add_test(NAME bclibc_test_ffi_c99_consumer_static COMMAND bclibc_test_ffi_c99_consumer_static)
    set_tests_properties(bclibc_test_ffi_c99_consumer_static PROPERTIES TIMEOUT 600 LABELS "c_abi")

    add_executable(bclibc_test_ffi_leak_loops test_ffi_leak_loops.c)
    target_link_libraries(bclibc_test_ffi_leak_loops PRIVATE bclibc_ffi)
    bclibc_c99_consumer(bclibc_test_ffi_leak_loops)
    add_test(NAME bclibc_test_ffi_leak_loops COMMAND bclibc_test_ffi_leak_loops)
    set_tests_properties(bclibc_test_ffi_leak_loops PROPERTIES TIMEOUT 900 LABELS "leak;c_abi")
else()
    message(WARNING "No C compiler: the C99 consumer tests (bclibc_test_ffi_c99_consumer*, bclibc_test_ffi_leak_loops) are not built")
endif()

# The ABI engine tests. One binary holds the C ABI layer (bclibc_ffi.cpp compiled in) and the
# C++ core it wraps, as bclibc_test_zero_close_target: linking the shared bclibc_ffi next to bclibc_core would load the core
# twice (an ODR violation under ASan), and the oracle needs the core's own BCLIBC_BaseEngine in the same process.
#   test_ffi_engine.cpp  the direct-core oracle (12 operations x 6 methods, bit for bit), the plan 4.3 cases and the compile-time
#                        signature checks. Argument: matrix | chain | cases | all [case name filter].
#   test_ffi_errors.cpp  Error.message verbatim, the 9 core kinds, payloads, no status 5, NULL arguments, err == NULL
#   test_ffi_enums.cpp   compile-time only: the v3 enums against the core's (no ABI function)
# Both runtime tests take minutes under Debug + ASan (a search is 30 to 100 integrations, run on the ABI path and on the core path).
foreach(_t test_ffi_engine test_ffi_errors test_ffi_traj_seq test_ffi_helpers)
    add_executable(bclibc_${_t}
        ${_t}.cpp
        "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
    )
    target_link_libraries(bclibc_${_t} PRIVATE bclibc_core)
    target_include_directories(bclibc_${_t} PRIVATE "${BCLIBC_INCLUDE_DIR}" "${BCLIBC_SRC_DIR}/ffi" "${CMAKE_BINARY_DIR}/generated")
    target_compile_features(bclibc_${_t} PRIVATE cxx_std_17)
    add_test(NAME bclibc_${_t} COMMAND bclibc_${_t})
endforeach()
# The three suites of test_ffi_engine run as entries of their own (the aggregate takes about 7 minutes under ASan on one thread).
set_tests_properties(bclibc_test_ffi_engine PROPERTIES DISABLED TRUE)
foreach(_suite matrix chain cases)
    add_test(NAME bclibc_test_ffi_engine_${_suite} COMMAND bclibc_test_ffi_engine ${_suite})
    set_tests_properties(bclibc_test_ffi_engine_${_suite} PROPERTIES TIMEOUT 1800)
endforeach()
set_tests_properties(bclibc_test_ffi_errors PROPERTIES TIMEOUT 900)

# ABI v3 dense TrajSeq, span free functions and stateless helpers.
#   test_ffi_traj_seq.cpp  argument cases | dense | golden | all. cases: status codes, payloads, start_from_time, Hermite cases, no
#                          dense copy (an operator new counter), NULL / err == NULL. dense: engine_integrate into a TrajSeq against
#                          integrate_filtered(..., &dense) for 6 methods, append, partial stream after a failure. golden: the
#                          57bc92f dense.txt as hashes (ffi_p4_golden.inc, made by golden/make_ffi_p4_golden.py): bit for bit
#                          where the recording platform class is reproduced (x86_64 glibc, no FMA; BCLIBC_GOLDEN_BITEXACT=1/0
#                          forces it), and on every platform the coarse values of the same goldens within a tolerance.
#   test_ffi_helpers.cpp   get_correction, calculate_energy, calculate_ogw, hermite, interpolate_2pt/3pt, base_traj_interpolate,
#                          interpolate_trajectory_data against the core (bit for bit) and the goldens.
# Explicit TIMEOUTs: Debug + ASan runs the integrations several times slower.
add_test(NAME bclibc_test_ffi_traj_seq_cases COMMAND bclibc_test_ffi_traj_seq cases)
add_test(NAME bclibc_test_ffi_traj_seq_dense COMMAND bclibc_test_ffi_traj_seq dense)
add_test(NAME bclibc_test_ffi_traj_seq_golden COMMAND bclibc_test_ffi_traj_seq golden)
# The foreach above also registered bclibc_test_ffi_traj_seq and bclibc_test_ffi_helpers; the first is replaced by the three suite
# entries (a failure names its suite), so it is disabled.
set_tests_properties(bclibc_test_ffi_traj_seq PROPERTIES DISABLED TRUE)  # the three entries below run the suites
set_tests_properties(bclibc_test_ffi_traj_seq_cases PROPERTIES TIMEOUT 900)
set_tests_properties(bclibc_test_ffi_traj_seq_dense PROPERTIES TIMEOUT 1800)
set_tests_properties(bclibc_test_ffi_traj_seq_golden PROPERTIES TIMEOUT 3600)
set_tests_properties(bclibc_test_ffi_helpers PROPERTIES TIMEOUT 900)

# The ABI through the shared library: the 45 exported names (dlsym on POSIX) and a sequence across the library boundary.
add_executable(bclibc_test_ffi_v3_shared test_ffi_v3_shared.cpp)
target_link_libraries(bclibc_test_ffi_v3_shared PRIVATE bclibc_ffi ${CMAKE_DL_LIBS})
target_include_directories(bclibc_test_ffi_v3_shared PRIVATE "${BCLIBC_INCLUDE_DIR}")
target_compile_features(bclibc_test_ffi_v3_shared PRIVATE cxx_std_17)
add_test(NAME bclibc_test_ffi_v3_shared COMMAND bclibc_test_ffi_v3_shared)
set_tests_properties(bclibc_test_ffi_v3_shared PROPERTIES TIMEOUT 120)

# The header with BCLIBC_FFI_PARSE_ONLY (C99 and C++17), and alone / twice (C99 and C++17): compiler runs.
# The cases are compiled by try_compile() while CMake configures, with the configured C / C++ compilers, their flags and the
# environment of the generator (a hand-made `cl` call from ctest has no INCLUDE / LIB on Windows); the ctest entry reports the result.
include("${CMAKE_CURRENT_SOURCE_DIR}/check_ffi_v3_header_compile.cmake")
bclibc_check_ffi_headers("${BCLIBC_INCLUDE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}/header_compile" "${CMAKE_CURRENT_BINARY_DIR}/header_compile_result.txt")
add_test(NAME bclibc_ffi_v3_header_compile
    COMMAND ${CMAKE_COMMAND} -DRESULT_FILE=${CMAKE_CURRENT_BINARY_DIR}/header_compile_result.txt
            -P "${CMAKE_CURRENT_SOURCE_DIR}/report_ffi_v3_header_compile.cmake")
set_tests_properties(bclibc_ffi_v3_header_compile PROPERTIES TIMEOUT 120)

add_executable(bclibc_test_ffi_enums test_ffi_enums.cpp)
target_link_libraries(bclibc_test_ffi_enums PRIVATE bclibc_core)
target_include_directories(bclibc_test_ffi_enums PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_ffi_enums PRIVATE cxx_std_17)
add_test(NAME bclibc_test_ffi_enums COMMAND bclibc_test_ffi_enums)
set_tests_properties(bclibc_test_ffi_enums PROPERTIES TIMEOUT 120)

add_test(NAME bclibc_ffi_v3_header_text
    COMMAND ${CMAKE_COMMAND} -DHEADER=${BCLIBCFFI_HEADER}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_ffi_v3_header.cmake")
set_tests_properties(bclibc_ffi_v3_header_text PROPERTIES TIMEOUT 60)

# Static gates of roadmap phase 8 (plan 4.6): every core row and error-payload member is read by the FFI layer (the projection
# check), and the reserved status name appears nowhere in include/ or src/.
add_test(NAME bclibc_ffi_projection
    COMMAND ${CMAKE_COMMAND} -DINCLUDE_DIR=${BCLIBC_INCLUDE_DIR} -DSRC_DIR=${BCLIBC_SRC_DIR}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_ffi_projection.cmake")
set_tests_properties(bclibc_ffi_projection PROPERTIES TIMEOUT 60)
add_test(NAME bclibc_no_err_generic
    COMMAND ${CMAKE_COMMAND} -DINCLUDE_DIR=${BCLIBC_INCLUDE_DIR} -DSRC_DIR=${BCLIBC_SRC_DIR}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_no_err_generic.cmake")
set_tests_properties(bclibc_no_err_generic PROPERTIES TIMEOUT 60)

# The shared library exports the 45 names of the header.
#  - Linux, non-Debug: EXACTLY those (the version script, the top-level CMakeLists.txt; a Debug build has no script and exports
#    the core's C++ symbols too).
#  - macOS: all 45 and no other BCLIBCFFI_ name (`nm -gU`; no visibility control, so the core's symbols are exported as well).
#  - Windows: the DLL exports what the BCLIBC_API (dllexport) declarations name; test_ffi_v3_shared looks every one of the 45
#    up with GetProcAddress (a link-time check covers only the functions a test calls).
if(LINUX_BUILD AND NOT CMAKE_BUILD_TYPE MATCHES "Debug")
    find_program(BCLIBC_NM_PROGRAM NAMES nm)
    if(BCLIBC_NM_PROGRAM)
        add_test(NAME bclibc_ffi_exports
            COMMAND ${CMAKE_COMMAND} -DLIB=$<TARGET_FILE:bclibc_ffi> -DNM=${BCLIBC_NM_PROGRAM} -DMODE=elf
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_ffi_exports.cmake")
        set_tests_properties(bclibc_ffi_exports PROPERTIES TIMEOUT 60)
    else()
        message(WARNING "nm not found: bclibc_ffi_exports (the exported symbol count) is not registered")
    endif()
elseif(MACOS_BUILD)
    find_program(BCLIBC_NM_PROGRAM NAMES nm)
    if(BCLIBC_NM_PROGRAM)
        add_test(NAME bclibc_ffi_exports
            COMMAND ${CMAKE_COMMAND} -DLIB=$<TARGET_FILE:bclibc_ffi> -DNM=${BCLIBC_NM_PROGRAM} -DMODE=macho
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_ffi_exports.cmake")
        set_tests_properties(bclibc_ffi_exports PROPERTIES TIMEOUT 60)
    else()
        message(WARNING "nm not found: bclibc_ffi_exports (the exported symbols) is not registered")
    endif()
endif()

# The zero angle of a target closer than about twice the sight height: the shot fired with it must reach the line of
# sight (C ABI and C++ core), and the zero of every farther target is unchanged (recorded values).
# One binary holds both the C ABI layer (compiled in, not linked as the shared library) and the C++ core it wraps:
# linking bclibc_ffi next to bclibc_core would load the core twice (an ODR violation under ASan).
add_executable(bclibc_test_zero_close_target
    test_zero_close_target.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_zero_close_target PRIVATE bclibc_core)
target_include_directories(bclibc_test_zero_close_target PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_zero_close_target PRIVATE cxx_std_17)

add_test(NAME bclibc_test_zero_close_target COMMAND bclibc_test_zero_close_target)

# The angle tolerance of the Ridder zero search (1e-7 rad, as the Python reference): the lofted zero and the high-elevation
# zeros of py-ballisticcalc issue #204 hit the target, the flat 300 m zero is unchanged. One binary with the C ABI layer
# compiled in, as bclibc_test_zero_close_target.
add_executable(bclibc_test_zero_ridder_tol
    test_zero_ridder_tol.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_zero_ridder_tol PRIVATE bclibc_core)
target_include_directories(bclibc_test_zero_ridder_tol PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_zero_ridder_tol PRIVATE cxx_std_17)

add_test(NAME bclibc_test_zero_ridder_tol COMMAND bclibc_test_zero_ridder_tol)

# The zero angle (Ridder path) and the maximum range of a shot with a downhill look angle: the maximum-range search must
# follow the shot down to a line of sight that lies below the muzzle (C ABI and C++ core), and the results that did not
# depend on the defect are unchanged (recorded values).
add_executable(bclibc_test_zero_downhill
    test_zero_downhill.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_zero_downhill PRIVATE bclibc_core)
target_include_directories(bclibc_test_zero_downhill PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_zero_downhill PRIVATE cxx_std_17)

# One ctest entry per part of the file (the part name is the argument; no argument runs them all): the whole file took 25 to 30
# minutes under ASan on one thread, the longest single test of the ASan job; as parts, `ctest -j` runs them side by side.
# The two big grids are cut by method, table and look angle (the part names of the grids); the rest are single parts.
set(_dh_parts abi_reported_repros core_downhill_no_hang abi_downhill_wind_no_hang core_downhill_max_range
    out_of_range_is_reported unchanged_results)
foreach(_mi 0 1)
    foreach(_ti 0 1)
        foreach(_li 0 1 2 3 4)
            list(APPEND _dh_parts abi_downhill_zero_m${_mi}_t${_ti}_l${_li})
        endforeach()
    endforeach()
endforeach()
foreach(_ti 0 1)
    foreach(_li 0 1 2 3 4)
        list(APPEND _dh_parts core_downhill_zero_t${_ti}_l${_li})
    endforeach()
endforeach()
foreach(_part ${_dh_parts})
    add_test(NAME bclibc_test_zero_downhill_${_part} COMMAND bclibc_test_zero_downhill ${_part})
endforeach()

# The wind sock is rewound at the start of every integration: the trial shots of a zero or max-range solve with a wind of
# more than one segment (or one finite segment) must not start with the sock the previous trial left behind.
# C ABI compiled in with the C++ core, as test_zero_close_target (one copy of the core).
add_executable(bclibc_test_windsock_reset
    test_windsock_reset.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_windsock_reset PRIVATE bclibc_core)
target_include_directories(bclibc_test_windsock_reset PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_windsock_reset PRIVATE cxx_std_17)

# One ctest entry per part (see bclibc_test_zero_downhill above): the three C ABI parts, and the core test of each of the five
# integrators with the one-segment and the two-segment wind.
foreach(_part abi_zero_head_wind abi_zero_two_segments abi_max_range_with_wind)
    add_test(NAME bclibc_test_windsock_reset_${_part} COMMAND bclibc_test_windsock_reset ${_part})
endforeach()
foreach(_m rk4 euler verlet cash_karp tsitouras)
    foreach(_w one two)
        add_test(NAME bclibc_test_windsock_reset_core_${_m}_${_w} COMMAND bclibc_test_windsock_reset core_${_m}_${_w})
    endforeach()
endforeach()

# A shot that starts outside a termination limit (minimum velocity above the muzzle velocity, minimum altitude above the
# start) still ends with its terminal row [RANGE t=0, NONE t=dt], as the Python engines. C ABI compiled in with the C++
# core, as bclibc_test_zero_close_target.
add_executable(bclibc_test_start_outside_limit
    test_start_outside_limit.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_start_outside_limit PRIVATE bclibc_core)
target_include_directories(bclibc_test_start_outside_limit PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_start_outside_limit PRIVATE cxx_std_17)

add_test(NAME bclibc_test_start_outside_limit COMMAND bclibc_test_start_outside_limit)

# The time rows of the last step before the range end are kept for the adaptive methods too (they were dropped).
add_executable(bclibc_test_time_rows_before_range_end
    test_time_rows_before_range_end.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)
target_link_libraries(bclibc_test_time_rows_before_range_end PRIVATE bclibc_core)
target_include_directories(bclibc_test_time_rows_before_range_end PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_time_rows_before_range_end PRIVATE cxx_std_17)
add_test(NAME bclibc_test_time_rows_before_range_end COMMAND bclibc_test_time_rows_before_range_end)
set_tests_properties(bclibc_test_time_rows_before_range_end PROPERTIES TIMEOUT 600)

# The adaptive methods end where the fixed-step ones do: no step straddles a wind-segment boundary (Cash-Karp did), and no time
# row lies beyond the range limit when one wide step holds the limit and the rows after it.
add_executable(bclibc_test_adaptive_endings
    test_adaptive_endings.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)
target_link_libraries(bclibc_test_adaptive_endings PRIVATE bclibc_core)
target_include_directories(bclibc_test_adaptive_endings PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_adaptive_endings PRIVATE cxx_std_17)
add_test(NAME bclibc_test_adaptive_endings COMMAND bclibc_test_adaptive_endings)
set_tests_properties(bclibc_test_adaptive_endings PROPERTIES TIMEOUT 600)

# The adaptive methods stop AT a minimum-velocity / minimum-altitude / maximum-drop event (located inside the accepted step on
# its dense output), not at the end of the wide step that crossed it; the fixed-step methods are unchanged.
add_executable(bclibc_test_adaptive_stop_events
    test_adaptive_stop_events.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)
target_link_libraries(bclibc_test_adaptive_stop_events PRIVATE bclibc_core)
target_include_directories(bclibc_test_adaptive_stop_events PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_adaptive_stop_events PRIVATE cxx_std_17)
add_test(NAME bclibc_test_adaptive_stop_events COMMAND bclibc_test_adaptive_stop_events)
set_tests_properties(bclibc_test_adaptive_stop_events PROPERTIES TIMEOUT 600)

# The range limit is not tested before the third integration step, as the Python engines (`or step_count < 3`): start +
# 3 steps are recorded for a limit inside the first steps. The other limits are not gated.
add_executable(bclibc_test_min_steps_gate
    test_min_steps_gate.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_min_steps_gate PRIVATE bclibc_core)
target_include_directories(bclibc_test_min_steps_gate PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_min_steps_gate PRIVATE cxx_std_17)

add_test(NAME bclibc_test_min_steps_gate COMMAND bclibc_test_min_steps_gate)

# find_zero_angle() and find_zero_point() return the same angle for the same search (the bracket-width exit of the
# Ridder loop used to return the midpoint of the bracket without a point and next_angle with one); the angles of searches
# that never took that exit are unchanged (recorded values).
add_executable(bclibc_test_zero_ridder_angle
    test_zero_ridder_angle.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_zero_ridder_angle PRIVATE bclibc_core)
target_include_directories(bclibc_test_zero_ridder_angle PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_zero_ridder_angle PRIVATE cxx_std_17)

add_test(NAME bclibc_test_zero_ridder_angle COMMAND bclibc_test_zero_ridder_angle)

# The upper bound of the lofted zero search is 89.9 degrees (math.radians(89.9), as the Python reference), reported as the
# last barrel elevation of an unreachable lofted zero, on all six engines. C ABI compiled in with the C++ core.
add_executable(bclibc_test_lofted_bound
    test_lofted_bound.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_lofted_bound PRIVATE bclibc_core)
target_include_directories(bclibc_test_lofted_bound PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_lofted_bound PRIVATE cxx_std_17)

add_test(NAME bclibc_test_lofted_bound COMMAND bclibc_test_lofted_bound)

# A key crossing inside the first integration step (the apex of a 0.001 deg shot, integrate_at time 0) is found by the
# single-point handler (find_apex, integrate_at), for RK4, Euler, Velocity Verlet and an adaptive method; crossings in
# later steps are unchanged (recorded values). C ABI compiled in with the C++ core, as test_zero_close_target.
add_executable(bclibc_test_single_point_first_step
    test_single_point_first_step.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_single_point_first_step PRIVATE bclibc_core)
target_include_directories(bclibc_test_single_point_first_step PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_single_point_first_step PRIVATE cxx_std_17)

add_test(NAME bclibc_test_single_point_first_step COMMAND bclibc_test_single_point_first_step)

# The Ridder zero search fails (BCLIBCFFI_ERR_ZERO_FINDING) when it runs out of iterations instead of accepting a narrow
# bracket or a small end error; with the default iterations the same searches converge. C ABI compiled in, as above.
add_executable(bclibc_test_zero_ridder_unconverged
    test_zero_ridder_unconverged.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_zero_ridder_unconverged PRIVATE bclibc_core)
target_include_directories(bclibc_test_zero_ridder_unconverged PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_zero_ridder_unconverged PRIVATE cxx_std_17)

add_test(NAME bclibc_test_zero_ridder_unconverged COMMAND bclibc_test_zero_ridder_unconverged)

# RK4 evaluates the Coriolis acceleration in each of its four stages, with the stage's own velocity (as the Python RK4):
# the 4000 m height and windage of a 30 degree shot match the Python engine to 1e-6 ft, and the result without Coriolis is
# unchanged. C ABI compiled in with the C++ core, as test_zero_close_target (one copy of the core).
add_executable(bclibc_test_rk4_coriolis_stage
    test_rk4_coriolis_stage.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_rk4_coriolis_stage PRIVATE bclibc_core)
target_include_directories(bclibc_test_rk4_coriolis_stage PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_rk4_coriolis_stage PRIVATE cxx_std_17)

add_test(NAME bclibc_test_rk4_coriolis_stage COMMAND bclibc_test_rk4_coriolis_stage)

# The embedded RK45 engines (Cash-Karp, Dormand-Prince, Tsitouras) evaluate the Coriolis acceleration at every stage, with the
# stage's own velocity, so the tolerance controls its error (before, one value per step: the error did not shrink with the
# tolerance); the result without Coriolis is unchanged. C ABI compiled in with the C++ core, as test_zero_close_target.
add_executable(bclibc_test_adaptive_coriolis_stage
    test_adaptive_coriolis_stage.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_adaptive_coriolis_stage PRIVATE bclibc_core)
target_include_directories(bclibc_test_adaptive_coriolis_stage PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_adaptive_coriolis_stage PRIVATE cxx_std_17)

add_test(NAME bclibc_test_adaptive_coriolis_stage COMMAND bclibc_test_adaptive_coriolis_stage)

# One interpolation convention for everything that works with integration steps: the cubic Hermite of the step (positions and
# velocities at its ends), for find_apex, integrate_at (every key), the dense-output queries and the C ABI interpolation, as
# for the rows of the trajectory filter; the 3-point PCHIP is only a fallback. C ABI compiled in with the C++ core, as
# test_zero_close_target.
add_executable(bclibc_test_hermite_single_point
    test_hermite_single_point.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_hermite_single_point PRIVATE bclibc_core)
target_include_directories(bclibc_test_hermite_single_point PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_hermite_single_point PRIVATE cxx_std_17)

add_test(NAME bclibc_test_hermite_single_point COMMAND bclibc_test_hermite_single_point)

# The golden-section search for the maximum range follows the Python reference (cMaxIterations iterations, stop at a
# bracket of 1e-6 rad): the maximum range and its angle equal the recorded Python values. C ABI compiled in with the C++
# core, as bclibc_test_zero_close_target (one copy of the core).
add_executable(bclibc_test_max_range_iterations
    test_max_range_iterations.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_max_range_iterations PRIVATE bclibc_core)
target_include_directories(bclibc_test_max_range_iterations PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_max_range_iterations PRIVATE cxx_std_17)

add_test(NAME bclibc_test_max_range_iterations COMMAND bclibc_test_max_range_iterations)

# A vacuum (pressure 0) is drag-free flight (the density ratio of the altitude was 0 / 0 = NaN and nothing returned), and a
# state that becomes NaN by another route is an error, not a loop. One binary with the C ABI layer compiled in. The
# non-finite part never returned before the finite-state check, so the test has a time limit as a safety net.
add_executable(bclibc_test_vacuum
    test_vacuum.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_vacuum PRIVATE bclibc_core)
target_include_directories(bclibc_test_vacuum PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_vacuum PRIVATE cxx_std_17)

add_test(NAME bclibc_test_vacuum COMMAND bclibc_test_vacuum)
set_tests_properties(bclibc_test_vacuum PROPERTIES TIMEOUT 300)

# The atmosphere of a trajectory row (density_ratio, mach) is taken at the absolute altitude alt0 + height, as in the Python spec
# and the integrators; from_base used to pass the height alone. A 3000 m launch altitude and a steep shot, through the C ABI.
add_executable(bclibc_test_row_altitude
    test_row_altitude.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_row_altitude PRIVATE bclibc_core)
target_include_directories(bclibc_test_row_altitude PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_row_altitude PRIVATE cxx_std_17)

add_test(NAME bclibc_test_row_altitude COMMAND bclibc_test_row_altitude)
set_tests_properties(bclibc_test_row_altitude PROPERTIES TIMEOUT 120)

# A gravity constant that is not a finite negative number (0, positive, NaN, infinity) is a value error from every entry
# class, not a loop that never returns. C ABI compiled in with the C++ core. The bad-gravity calls never returned before the
# check, so the test has a time limit as a safety net.
add_executable(bclibc_test_gravity_validation
    test_gravity_validation.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_gravity_validation PRIVATE bclibc_core)
target_include_directories(bclibc_test_gravity_validation PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_gravity_validation PRIVATE cxx_std_17)

add_test(NAME bclibc_test_gravity_validation COMMAND bclibc_test_gravity_validation)
set_tests_properties(bclibc_test_gravity_validation PROPERTIES TIMEOUT 600)

# The diagnostic text of "no zero trajectory in the elevation bracket" (bracket and misses, as the Python reference) reaches the
# caller in the error, not only the log. C ABI compiled in with the C++ core, as test_zero_close_target (one copy of the core).
add_executable(bclibc_test_zero_no_bracket_message
    test_zero_no_bracket_message.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_zero_no_bracket_message PRIVATE bclibc_core)
target_include_directories(bclibc_test_zero_no_bracket_message PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_zero_no_bracket_message PRIVATE cxx_std_17)

add_test(NAME bclibc_test_zero_no_bracket_message COMMAND bclibc_test_zero_no_bracket_message)

# A lofted zero that is a jump of the error function, not a root (class C18): "No continuous lofted zero", on all six methods;
# real lofted roots (recorded elevations, 1e-7 rad) and the low zero are unchanged. C ABI compiled in with the C++ core.
add_executable(bclibc_test_false_root
    test_false_root.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_false_root PRIVATE bclibc_core)
target_include_directories(bclibc_test_false_root PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_false_root PRIVATE cxx_std_17)

add_test(NAME bclibc_test_false_root COMMAND bclibc_test_false_root)
set_tests_properties(bclibc_test_false_root PROPERTIES TIMEOUT 600)

# The zero, max-range and error searches solve in the exact canted frame (class C37): for every trial elevation the azimuth of the
# canted barrel follows the model (the Python reference's ShotProps.set_pitch), so the shot that is solved is the shot that is
# fired; the closed form of the model is computed in the test. C ABI compiled in with the C++ core. cant == 0 is bit-identical
# (the guards of the other tests).
add_executable(bclibc_test_exact_cant
    test_exact_cant.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_exact_cant PRIVATE bclibc_core)
target_include_directories(bclibc_test_exact_cant PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_exact_cant PRIVATE cxx_std_17)

add_test(NAME bclibc_test_exact_cant COMMAND bclibc_test_exact_cant)
set_tests_properties(bclibc_test_exact_cant PROPERTIES TIMEOUT 600)

# The max-range search of a canted shot brackets only the reachable elevations asin(R) (class C38): the close zero at cant 60 deg
# (the golden-section probes above the limit were all clamped to one state and the search walked away from the maximum) and a
# scan of the reachable elevations as the reference of the maximum range.
add_executable(bclibc_test_cant_max_range_bracket
    test_cant_max_range_bracket.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)

target_link_libraries(bclibc_test_cant_max_range_bracket PRIVATE bclibc_core)
target_include_directories(bclibc_test_cant_max_range_bracket PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_cant_max_range_bracket PRIVATE cxx_std_17)

add_test(NAME bclibc_test_cant_max_range_bracket COMMAND bclibc_test_cant_max_range_bracket)
set_tests_properties(bclibc_test_cant_max_range_bracket PROPERTIES TIMEOUT 600)

# The terminal row of a flight that ends at a limit is a row of its own, also when an event row (the ZERO_DOWN crossing of a max-drop-0
# flight) lies on the last instant: the end point of an incomplete trajectory was lost since #67 (js-ballistics test_end_points_are_included).
add_executable(bclibc_test_terminal_row_after_event
    test_terminal_row_after_event.cpp
    "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp"
)
target_link_libraries(bclibc_test_terminal_row_after_event PRIVATE bclibc_core)
target_include_directories(bclibc_test_terminal_row_after_event PRIVATE "${BCLIBC_INCLUDE_DIR}" "${CMAKE_BINARY_DIR}/generated")
target_compile_features(bclibc_test_terminal_row_after_event PRIVATE cxx_std_17)
add_test(NAME bclibc_test_terminal_row_after_event COMMAND bclibc_test_terminal_row_after_event)
set_tests_properties(bclibc_test_terminal_row_after_event PROPERTIES TIMEOUT 120)

# These tests compile src/ffi/bclibc_ffi.cpp into the executable (one copy of the core, no DLL): on Windows the header
# must declare its functions dllexport (a definition of a dllimport function is an error on MSVC).
if(WIN32)
    foreach(_t
        bclibc_test_zero_close_target
        bclibc_test_zero_ridder_tol
        bclibc_test_zero_downhill
        bclibc_test_windsock_reset
        bclibc_test_start_outside_limit
        bclibc_test_time_rows_before_range_end
        bclibc_test_adaptive_endings
        bclibc_test_adaptive_stop_events
        bclibc_test_terminal_row_after_event
        bclibc_test_min_steps_gate
        bclibc_test_zero_ridder_angle
        bclibc_test_lofted_bound
        bclibc_test_single_point_first_step
        bclibc_test_zero_ridder_unconverged
        bclibc_test_rk4_coriolis_stage
        bclibc_test_adaptive_coriolis_stage
        bclibc_test_hermite_single_point
        bclibc_test_max_range_iterations
        bclibc_test_vacuum
        bclibc_test_row_altitude
        bclibc_test_gravity_validation
        bclibc_test_zero_no_bracket_message
        bclibc_test_false_root
        bclibc_test_exact_cant
        bclibc_test_cant_max_range_bracket
        bclibc_test_ffi_engine
        bclibc_test_ffi_errors
        bclibc_test_ffi_traj_seq
        bclibc_test_ffi_helpers
        bclibc_test_ffi_c99_consumer_static)
        if(TARGET ${_t})
            target_compile_definitions(${_t} PRIVATE BCLIBC_FFI_EXPORT)
        endif()
    endforeach()
endif()

# The tests that link the shared bclibc_ffi need bclibc_ffi.dll next to the executable on Windows: the DLL is built into
# ${CMAKE_BINARY_DIR}/bin, the tests into this directory, and a missing DLL makes the process wait for a system error
# dialog nobody closes on a CI runner (the test hangs instead of failing).
# One copy rule for all of them (they share one directory): per-test POST_BUILD copies of the same file to the same
# destination race under `cmake --build --parallel`. A single target does the copy, and the tests depend on it.
# The destination is a directory fixed here (RUNTIME_OUTPUT_DIRECTORY of those tests), never $<TARGET_FILE_DIR:test>: a
# generator expression naming a test inside the copy target makes the target depend on that test, and with the
# tests depending on the copy target that is a dependency cycle (CMake refuses to configure).
if(WIN32)
    set(_ffi_dll_tests)
    foreach(_t
        bclibc_test_ffi_adaptive
        bclibc_test_zero_limits
        bclibc_test_ffi_fixed_stats
        bclibc_test_ffi_layout
        bclibc_test_ffi_c99_consumer
        bclibc_test_ffi_leak_loops
        bclibc_test_ffi_v3_shared)
        if(TARGET ${_t})
            list(APPEND _ffi_dll_tests ${_t})
        endif()
    endforeach()
    if(_ffi_dll_tests)
        set(_ffi_dll_dir "${CMAKE_CURRENT_BINARY_DIR}/ffi_dll_tests/$<CONFIG>")
        add_custom_target(bclibc_ffi_dll_for_tests
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_ffi_dll_dir}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:bclibc_ffi> "${_ffi_dll_dir}"
            DEPENDS bclibc_ffi
            COMMENT "bclibc_ffi.dll next to the tests")
        foreach(_t ${_ffi_dll_tests})
            set_target_properties(${_t} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_ffi_dll_dir}")
            add_dependencies(${_t} bclibc_ffi_dll_for_tests)
        endforeach()
    endif()
endif()

# -ffast-math (-ffinite-math-only) makes the headers warn at compile time (it removes the NaN/Inf checks): compiling a
# header with it must print the warning, so the guard cannot silently disappear. GCC/Clang only (no such macro in MSVC).
if(NOT MSVC)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/fast_math_probe.cpp" "#include \"bclibc/base_types.hpp\"\nint main() {}\n")
    add_test(NAME fast_math_warns
        COMMAND ${CMAKE_CXX_COMPILER} -std=c++17 -ffast-math -fsyntax-only
                -I${BCLIBC_INCLUDE_DIR} "${CMAKE_CURRENT_BINARY_DIR}/fast_math_probe.cpp")
    set_tests_properties(fast_math_warns PROPERTIES PASS_REGULAR_EXPRESSION "ffast-math.*unsupported" TIMEOUT 60)
endif()

# SysV i386 (Linux i686 wheels, Android x86): a double inside a struct is 4-aligned there, so the core's own structs are smaller than
# on every other target (BCLIBC_TrajectoryData is 124 bytes, not 128). The static_asserts that pin the core against the ABI structs
# (bclibc_ffi_detail.hpp, bclibc_ffi.cpp) and the layout table (BCLIBCFFI_get_layout) must hold there too: the ABI unit and the layout
# test are compiled with -m32 (syntax only, nothing is linked or run, so the 32-bit libraries are not needed, only the 32-bit headers:
# gcc-multilib / g++-multilib on Debian and Ubuntu). Registered only where the compiler takes -m32 and finds its headers;
# BCLIBC_REQUIRE_M32=ON (CI, ubuntu-latest) makes the lack a configure error.
option(BCLIBC_REQUIRE_M32 "Fail to configure when the -m32 layout check cannot be built" OFF)
set(_m32_ok FALSE)
if((CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
   AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$" AND NOT APPLE AND NOT WIN32)
    include(CheckCXXSourceCompiles)
    set(_saved_flags "${CMAKE_REQUIRED_FLAGS}")
    set(CMAKE_REQUIRED_FLAGS "-m32")
    set(_saved_ttt "${CMAKE_TRY_COMPILE_TARGET_TYPE}")
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY) # compile only: the 32-bit libraries are not needed
    check_cxx_source_compiles("#include <cstdint>\n#include <type_traits>\nstatic_assert(sizeof(int) == 4, \"\");\nint f() { return 0; }" BCLIBC_M32_SYNTAX_OK)
    set(CMAKE_REQUIRED_FLAGS "${_saved_flags}")
    set(CMAKE_TRY_COMPILE_TARGET_TYPE "${_saved_ttt}")
    set(_m32_ok ${BCLIBC_M32_SYNTAX_OK})
endif()
if(_m32_ok)
    add_test(NAME bclibc_ffi_layout_i386
        COMMAND ${CMAKE_CXX_COMPILER} -m32 -std=c++17 -fsyntax-only -I "${BCLIBC_INCLUDE_DIR}" -I "${BCLIBC_SRC_DIR}"
                "${BCLIBC_SRC_DIR}/ffi/bclibc_ffi.cpp")
    set_tests_properties(bclibc_ffi_layout_i386 PROPERTIES TIMEOUT 300)
    # The C99 layout test (every offset and size of the ABI structs, 164 bytes for BCLIBCFFI_Shot on i386) compiled for i386 too.
    if(CMAKE_C_COMPILER)
        add_test(NAME bclibc_ffi_layout_c_i386
            COMMAND ${CMAKE_C_COMPILER} -m32 -std=c99 -Wall -Wextra -pedantic -Werror -fsyntax-only -I "${BCLIBC_INCLUDE_DIR}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/test_ffi_layout.c")
        set_tests_properties(bclibc_ffi_layout_c_i386 PROPERTIES TIMEOUT 120)
    endif()
elseif(BCLIBC_REQUIRE_M32)
    message(FATAL_ERROR "BCLIBC_REQUIRE_M32: the compiler cannot compile with -m32 (install g++-multilib)")
else()
    message(STATUS "bclibc_ffi_layout_i386 not registered: no -m32 support (gcc-multilib / g++-multilib)")
endif()
