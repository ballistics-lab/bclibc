// ABI v3 oracle skeleton (plan 4.3 `test_ffi_engine.cpp`; roadmap phase 2).
//
// RED UNTIL THE v3 HEADER LANDS: written before the header, against the declarations of plan sections 1.2, 1.3 and 1.5.
//
// This file checks NOTHING behavioural: phase 3 fills it with the direct-core oracle (ABI path against the hand-written
// BCLIBC_BaseEngine path, bit for bit, 12 operations x 6 methods). What it pins now, at compile time and without
// linking a single v3 function:
//   - the header compiles as C++ (extern "C" guards) and defines BCLIBCFFI_LAYOUT_FIELD_COUNT;
//   - all 45 exported symbols are declared with exactly the plan's signatures (counts and indices are int32_t, enum
//     values travel as int32_t, handles are opaque pointers, no int64_t, no size_t);
//   - BCLIBCFFI_Engine and BCLIBCFFI_TrajSeq are incomplete types;
//   - none of the listed status enumerators has the value 5 (the v2 GENERIC slot; the text check covers ERR_GENERIC), and
// The header text checks (no ERR_GENERIC in the v3 section, symbol count, forbidden v2 types) are the ctest
// `bclibc_ffi_v3_header_text` (tests/check_ffi_v3_header.cmake).
//
// Function types are compared through decltype(&f): nothing is odr-used, so this needs no v3 implementation yet.
#include <cstdint>
#include <cstdio>
#include <type_traits>

#ifndef BCLIBCFFI_TEST_HEADER
#define BCLIBCFFI_TEST_HEADER "bclibc/ffi/bclibc_ffi.h"
#endif
#include BCLIBCFFI_TEST_HEADER

#ifndef BCLIBCFFI_LAYOUT_FIELD_COUNT
#error "the ABI v3 header must define BCLIBCFFI_LAYOUT_FIELD_COUNT (plan 1.5, 1.6)"
#endif

namespace
{
    using Eng = BCLIBCFFI_Engine;
    using Seq = BCLIBCFFI_TrajSeq;
    using Err = BCLIBCFFI_Error;
    using Base = BCLIBCFFI_BaseTrajData;
    using Traj = BCLIBCFFI_TrajectoryData;
    using i32 = std::int32_t;

    template <class T, class = void>
    struct is_complete : std::false_type
    {
    };
    template <class T>
    struct is_complete<T, decltype(void(sizeof(T)))> : std::true_type
    {
    };

    // Opaque handles: declared, never defined in the public header.
    static_assert(!is_complete<Eng>::value, "BCLIBCFFI_Engine must be opaque (plan 1.2)");
    static_assert(!is_complete<Seq>::value, "BCLIBCFFI_TrajSeq must be opaque (plan 1.2)");

#define BC_SIG(fn, ...) static_assert(std::is_same<decltype(&fn), __VA_ARGS__>::value, "signature of " #fn)

    // ---- General (2) ----
    BC_SIG(BCLIBCFFI_get_version, const char *(*)());
    BC_SIG(BCLIBCFFI_get_layout, i32 (*)(i32 *, i32));

    // ---- Engine lifecycle (4) ----
    BC_SIG(BCLIBCFFI_engine_create, i32 (*)(Eng **, Err *));
    BC_SIG(BCLIBCFFI_engine_destroy, void (*)(Eng *));
    BC_SIG(BCLIBCFFI_engine_set_method, i32 (*)(Eng *, i32, Err *));
    BC_SIG(BCLIBCFFI_engine_get_method, i32 (*)(const Eng *));

    // ---- Engine state (7) ----
    BC_SIG(BCLIBCFFI_engine_set_config, i32 (*)(Eng *, const BCLIBCFFI_Config *, Err *));
    BC_SIG(BCLIBCFFI_engine_get_config, i32 (*)(const Eng *, BCLIBCFFI_Config *, Err *));
    BC_SIG(BCLIBCFFI_engine_set_shot, i32 (*)(Eng *, const BCLIBCFFI_Shot *, Err *));
    BC_SIG(BCLIBCFFI_engine_set_tolerances, i32 (*)(Eng *, double, double, Err *));
    BC_SIG(BCLIBCFFI_engine_get_tolerances, i32 (*)(const Eng *, double *, double *, Err *));
    BC_SIG(BCLIBCFFI_engine_get_step_stats, i32 (*)(const Eng *, BCLIBCFFI_StepStats *, Err *));
    BC_SIG(BCLIBCFFI_engine_trajectory_data_from_base, i32 (*)(const Eng *, const Base *, i32, Traj *, Err *));

    // ---- Engine operations (12) ----
    BC_SIG(BCLIBCFFI_engine_integrate,
           i32 (*)(Eng *, double, double, double, i32, Seq *, const Traj **, i32 *, i32 *, Err *));
    BC_SIG(BCLIBCFFI_engine_integrate_at, i32 (*)(Eng *, i32, double, Base *, Traj *, Err *));
    BC_SIG(BCLIBCFFI_engine_find_apex, i32 (*)(Eng *, Base *, Err *));
    BC_SIG(BCLIBCFFI_engine_error_at_distance, i32 (*)(Eng *, double, double, double, double *, Base *, Err *));
    BC_SIG(BCLIBCFFI_engine_init_zero_calculation, i32 (*)(Eng *, double, double, double, BCLIBCFFI_ZeroInit *, Err *));
    BC_SIG(BCLIBCFFI_engine_find_max_range, i32 (*)(Eng *, double, double, double, BCLIBCFFI_MaxRangeResult *, Err *));
    BC_SIG(BCLIBCFFI_engine_zero_angle_with_fallback, i32 (*)(Eng *, double, double, double, double *, Err *));
    BC_SIG(BCLIBCFFI_engine_zero_angle, i32 (*)(Eng *, double, double, double, double *, Err *));
    BC_SIG(BCLIBCFFI_engine_find_zero_angle, i32 (*)(Eng *, double, i32, double, double, double *, Err *));
    BC_SIG(BCLIBCFFI_engine_zero_point_with_fallback,
           i32 (*)(Eng *, double, double, double, BCLIBCFFI_ZeroPointResult *, Err *));
    BC_SIG(BCLIBCFFI_engine_find_zero_point,
           i32 (*)(Eng *, double, i32, double, double, BCLIBCFFI_ZeroPointResult *, Err *));
    BC_SIG(BCLIBCFFI_engine_range_for_angle, i32 (*)(Eng *, double, double *, Err *));

    // ---- Dense trajectory (9) ----
    BC_SIG(BCLIBCFFI_traj_seq_create, i32 (*)(Seq **, Err *));
    BC_SIG(BCLIBCFFI_traj_seq_destroy, void (*)(Seq *));
    BC_SIG(BCLIBCFFI_traj_seq_append, i32 (*)(Seq *, const Base *, Err *));
    BC_SIG(BCLIBCFFI_traj_seq_length, i32 (*)(const Seq *));
    BC_SIG(BCLIBCFFI_traj_seq_data, const Base *(*)(const Seq *, i32 *));
    BC_SIG(BCLIBCFFI_traj_seq_get, i32 (*)(const Seq *, i32, Base *, Err *));
    BC_SIG(BCLIBCFFI_traj_seq_get_at, i32 (*)(const Seq *, i32, double, double, Base *, Err *));
    BC_SIG(BCLIBCFFI_traj_seq_get_at_slant_height, i32 (*)(const Seq *, double, double, Base *, Err *));
    BC_SIG(BCLIBCFFI_traj_seq_interpolate_at, i32 (*)(const Seq *, i32, i32, double, Base *, Err *));

    // ---- Span forms (3) ----
    BC_SIG(BCLIBCFFI_traj_get_at, i32 (*)(const Base *, i32, i32, double, double, Base *, Err *));
    BC_SIG(BCLIBCFFI_traj_get_at_slant_height, i32 (*)(const Base *, i32, double, double, Base *, Err *));
    BC_SIG(BCLIBCFFI_traj_interpolate_at, i32 (*)(const Base *, i32, i32, i32, double, Base *, Err *));

    // ---- Stateless helpers (8) ----
    BC_SIG(BCLIBCFFI_get_correction, double (*)(double, double));
    BC_SIG(BCLIBCFFI_calculate_energy, double (*)(double, double));
    BC_SIG(BCLIBCFFI_calculate_ogw, double (*)(double, double));
    BC_SIG(BCLIBCFFI_hermite, double (*)(double, double, double, double, double, double, double));
    BC_SIG(BCLIBCFFI_interpolate_3pt, double (*)(double, double, double, double, double, double, double));
    BC_SIG(BCLIBCFFI_interpolate_2pt, i32 (*)(double, double, double, double, double, double *, Err *));
    BC_SIG(BCLIBCFFI_base_traj_interpolate, i32 (*)(i32, double, const Base *, const Base *, const Base *, Base *, Err *));
    BC_SIG(BCLIBCFFI_interpolate_trajectory_data,
           i32 (*)(i32, double, const Traj *, const Traj *, const Traj *, i32, i32, Traj *, Err *));

    // The 45 above: 2 + 4 + 7 + 12 + 9 + 3 + 8 (plan 1.5). The ctest bclibc_ffi_v3_header_text counts the
    // declarations in the header text; here the signatures are pinned one by one.

    // ---- Status enum: 5 is reserved, never a member (plan 1.3) ----
    constexpr int kStatuses[] = {
        BCLIBCFFI_OK,
        BCLIBCFFI_ERR_SOLVER_RUNTIME,
        BCLIBCFFI_ERR_OUT_OF_RANGE,
        BCLIBCFFI_ERR_ZERO_FINDING,
        BCLIBCFFI_ERR_INTERCEPTION,
        BCLIBCFFI_ERR_DOMAIN,
        BCLIBCFFI_ERR_INVALID_ARGUMENT,
        BCLIBCFFI_ERR_OUT_OF_BOUNDS,
        BCLIBCFFI_ERR_LOGIC,
        BCLIBCFFI_ERR_RUNTIME,
    };

    constexpr bool no_status_equals(int v)
    {
        for (int s : kStatuses)
            if (s == v)
                return false;
        return true;
    }
    static_assert(no_status_equals(5), "status 5 (v2 GENERIC) is reserved and has no v3 member");

    // The enums keep their values from C++ as well (the C test checks them in C99).
    static_assert(BCLIBCFFI_INTEGRATION_NONE == -1 && BCLIBCFFI_INTEGRATION_TSITOURAS == 5, "method values");
    static_assert(BCLIBCFFI_TRAJ_FLAG_ALL == 31 && BCLIBCFFI_TRAJ_FLAG_MRT == 32, "TrajFlag values");

    // Layout numbers a C++ consumer relies on (the full set is in test_ffi_layout.c).
    static_assert(sizeof(Base) == 64 && sizeof(Traj) == 128 && sizeof(Err) == 744, "struct sizes (plan 1.4)");
    static_assert(std::is_standard_layout<Err>::value && std::is_trivial<Err>::value, "Error is a plain C struct");
    static_assert(BCLIBCFFI_LAYOUT_FIELD_COUNT > 0, "BCLIBCFFI_LAYOUT_FIELD_COUNT is generated");
} // namespace

int main()
{
    // Nothing behavioural in phase 2. Phase 3 replaces this with the oracle comparison.
    std::printf("test_ffi_engine (skeleton): v3 header declarations ok, %d layout fields\n",
                static_cast<int>(BCLIBCFFI_LAYOUT_FIELD_COUNT));
    return 0;
}
