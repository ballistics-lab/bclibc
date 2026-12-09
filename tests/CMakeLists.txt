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
#   test_ffi_engine.cpp    the 45 signatures of plan 1.5 at compile time and the phase 3 oracle (see the block below)
#   check_ffi_v3_header.cmake  header text: 45 symbols, no ERR_GENERIC, no removed v2 types, no v2 coexistence remnant
#   check_ffi_exports.cmake    the shared library exports exactly those 45 names (Linux, version script)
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

# The ABI engine tests (phase 3). One binary holds the C ABI layer (bclibc_ffi.cpp compiled in) and the
# C++ core it wraps, as bclibc_test_zero_close_target: linking the shared bclibc_ffi next to bclibc_core would load the core
# twice (an ODR violation under ASan), and the oracle needs the core's own BCLIBC_BaseEngine in the same process.
#   test_ffi_engine.cpp  the direct-core oracle (12 operations x 6 methods, bit for bit), the plan 4.3 cases and the compile-time
#                        signature checks of phase 2. Argument: matrix | chain | cases | all [case name filter]. RED until the
#                        phase 3 engine functions exist (the link fails on them).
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
set_tests_properties(bclibc_test_ffi_engine PROPERTIES TIMEOUT 1800)
set_tests_properties(bclibc_test_ffi_errors PROPERTIES TIMEOUT 900)

# ABI v3 phase 4 (dense TrajSeq, span free functions, stateless helpers); written before the implementation, RED until it lands
# (the link fails on the traj_seq_* / traj_interpolate_at symbols and the v3 helper definitions).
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

# The shared library exports exactly the 45 names of the header. The version script (BCLIBCFFI_* global, the rest local) is
# applied to non-Debug Linux builds only (the top-level CMakeLists.txt), so is the check.
if(LINUX_BUILD AND NOT CMAKE_BUILD_TYPE MATCHES "Debug")
    find_program(BCLIBC_NM_PROGRAM NAMES nm)
    if(BCLIBC_NM_PROGRAM)
        add_test(NAME bclibc_ffi_exports
            COMMAND ${CMAKE_COMMAND} -DLIB=$<TARGET_FILE:bclibc_ffi> -DNM=${BCLIBC_NM_PROGRAM}
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_ffi_exports.cmake")
        set_tests_properties(bclibc_ffi_exports PROPERTIES TIMEOUT 60)
    else()
        message(WARNING "nm not found: bclibc_ffi_exports (the exported symbol count) is not registered")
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

add_test(NAME bclibc_test_zero_downhill COMMAND bclibc_test_zero_downhill)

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

add_test(NAME bclibc_test_windsock_reset COMMAND bclibc_test_windsock_reset)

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
        bclibc_test_gravity_validation
        bclibc_test_zero_no_bracket_message
        bclibc_test_false_root
        bclibc_test_exact_cant
        bclibc_test_cant_max_range_bracket
        bclibc_test_ffi_engine
        bclibc_test_ffi_errors
        bclibc_test_ffi_traj_seq
        bclibc_test_ffi_helpers)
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
