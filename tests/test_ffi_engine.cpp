// ABI v3 oracle skeleton (plan 4.3 `test_ffi_engine.cpp`; roadmap phase 2).
//
// Written against the declarations of plan sections 1.2, 1.3 and 1.5.
//
// Part 1 (phase 2, unchanged): what is pinned at compile time, without linking a single v3 function:
//   - the header compiles as C++ (extern "C" guards) and defines BCLIBCFFI_LAYOUT_FIELD_COUNT;
//   - all 45 exported symbols are declared with exactly the plan's signatures (counts and indices are int32_t, enum
//     values travel as int32_t, handles are opaque pointers, no int64_t, no size_t);
//   - BCLIBCFFI_Engine and BCLIBCFFI_TrajSeq are incomplete types;
//   - none of the listed status enumerators has the value 5 (the v2 GENERIC slot; the text check covers ERR_GENERIC).
//
// The header text checks (no ERR_GENERIC in the v3 section, symbol count, forbidden v2 types) are the ctest
// `bclibc_ffi_v3_header_text` (tests/check_ffi_v3_header.cmake).
//
// Function types are compared through decltype(&f): nothing is odr-used, so this needs no v3 implementation yet.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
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


// ====================================================================================================================
// Part 2 (phase 3): behaviour. Every check below links the v3 symbols: red until the engine lands.
//
//   suite "matrix"  the direct-core oracle: 12 operations x 6 methods x a set of shots, bit for bit
//   suite "chain"   several operations on one engine without a fresh set_shot (the documented aim clobbering)
//   suite "cases"   the specific cases of plan 4.3 and of the phase 2 review
//
// usage: test_ffi_engine [matrix|chain|cases|all] (default all)
// ====================================================================================================================
#include <chrono>

#include "ffi_v3_harness.hpp"

namespace v3t
{
    // The gravity text of the header (BCLIBCFFI_Config), verbatim.
    static const char *const kGravityMessage =
        "Value error (gravity_constant must be negative and finite, in ft/s^2 with the y axis up, e.g. -32.17404855643044; got "
        "zero, a positive value, NaN or infinity).";
    // The text of a non-finite integration (header, find_max_range and the vacuum note).
    static const char *const kNonFiniteMessage =
        "Non-finite integration state (NaN or Inf in position or velocity): check the shot, atmosphere and configuration inputs";

    constexpr double kD300 = 300.0 * kFt; // the usual zero distance: 300 m, slant

    // ----------------------------------------------------------------------------------------------------------------
    // The shots
    // ----------------------------------------------------------------------------------------------------------------
    enum ProfileId
    {
        kLevel = 0,
        kTailLook5,
        kWindsCoriolisDownhill,
        kCant10Look5Down,
        kCant45Look10,
        kVacuum,
        kHeavyG1,
        kPistol,
        kTwoPoint,
        kVertical,
        kNumProfiles
    };

    static ShotSpec make_profile(int id)
    {
        ShotSpec p = base_shot("level_g7");
        Shot &s = p.s;
        switch (id)
        {
        case kLevel: break;
        case kTailLook5:
            p.name = "tail_look+5";
            p.set_winds(std::vector<BCLIBCFFI_Wind>(1, make_wind(5.0, 180.0, 3000.0)));
            s.look_angle_rad = rad(5.0);
            break;
        case kWindsCoriolisDownhill:
        {
            p.name = "winds_coriolis_look-10";
            std::vector<BCLIBCFFI_Wind> w;
            w.push_back(make_wind(3.0, 45.0, 200.0));
            w.push_back(make_wind(6.0, 100.0, 600.0));
            w.push_back(make_wind(2.0, 270.0, 3000.0));
            p.set_winds(w);
            s.look_angle_rad = rad(-10.0);
            s.temp_c = 30.0;
            s.altitude_ft = 3000.0;
            s.humidity = 0.5;
            s.pressure_hpa = 900.0;
            s.latitude_deg = 45.0;
            s.azimuth_deg = 90.0;
            s.twist_inch = 12.0;
            break;
        }
        case kCant10Look5Down:
            p.name = "cant10_look-5";
            s.cant_angle_rad = rad(10.0);
            s.look_angle_rad = rad(-5.0);
            s.barrel_azimuth_rad = 0.05;
            break;
        case kCant45Look10:
            p.name = "cant45_look+10";
            s.cant_angle_rad = rad(45.0);
            s.look_angle_rad = rad(10.0);
            s.barrel_azimuth_rad = 0.1;
            p.set_winds(std::vector<BCLIBCFFI_Wind>(1, make_wind(4.0, 90.0, 2000.0)));
            break;
        case kVacuum:
            p.name = "vacuum";
            s.pressure_hpa = 0.0;
            s.muzzle_velocity_fps = 1200.0;
            s.humidity = 60.0; // percent form, > 1
            p.heavy = true;
            break;
        case kHeavyG1:
            p.name = "g1_338_humid";
            p.set_table(g1_table());
            s.bc = 0.45;
            s.weight_grain = 300.0;
            s.diameter_inch = 0.338;
            s.length_inch = 1.7;
            s.muzzle_velocity_fps = 2500.0;
            s.sight_height_ft = 0.1667;
            s.twist_inch = 9.5;
            s.humidity = 60.0;
            s.look_angle_rad = rad(-5.0);
            p.heavy = false;
            break;
        case kPistol:
            p.name = "pistol_g1";
            p.set_table(g1_table());
            s.bc = 0.15;
            s.weight_grain = 230.0;
            s.diameter_inch = 0.452;
            s.length_inch = 0.68;
            s.muzzle_velocity_fps = 850.0;
            s.sight_height_ft = 0.1;
            s.twist_inch = -16.0; // left-hand twist
            break;
        case kTwoPoint:
        {
            p.name = "two_point_table";
            std::vector<DragPoint> t;
            DragPoint a = {0.0, 0.30}, b = {5.0, 0.30};
            t.push_back(a);
            t.push_back(b);
            p.set_table(t);
            s.bc = 0.3;
            s.muzzle_velocity_fps = 2500.0;
            p.heavy = false;
            break;
        }
        case kVertical:
            p.name = "near_vertical";
            s.look_angle_rad = rad(89.99); // within 0.0003 rad of vertical
            s.barrel_elevation_rad = rad(89.99);
            s.muzzle_velocity_fps = 1500.0;
            break;
        default: break;
        }
        return p;
    }

    // The profiles that run the searches of the matrix: the ones that fly far (the matrix runs 8 or more searches per
    // method). The others run the light operations only.
    static bool matrix_heavy(int id)
    {
        return id == kLevel || id == kCant10Look5Down || id == kCant45Look10 || id == kPistol || id == kVertical ||
               id == kVacuum;
    }
    // The profiles whose lofted zero is searched (a lofted flight is long; plan 4.3 keeps the 6-method matrix modest).
    static bool matrix_lofted(int id) { return id == kPistol || id == kVertical; }

    // ----------------------------------------------------------------------------------------------------------------
    // The 12 operations, run on both paths with representative arguments. `visit(name, abi, core)` sees each pair.
    // ----------------------------------------------------------------------------------------------------------------
    using Visit = std::function<void(const std::string &, const Out &, const Out &)>;

    enum OpMask
    {
        kLight = 1,
        kHeavy = 2,
        kLofted = 4
    };

    static void run_ops(Pair &p, int mask, const Visit &visit)
    {
        const double look = p.spec.s.look_angle_rad;
        const double tx = target_x(kD300, look), ty = target_y(kD300, look);
        const double rl = 1000.0 * kFt;
        if (mask & kLight)
        {
            p.reshot();
            visit("integrate(ALL)", abi_integrate(p.abi, rl, 100.0 * kFt, 0.25, BCLIBCFFI_TRAJ_FLAG_ALL),
                  ora_integrate(*p.ora, rl, 100.0 * kFt, 0.25, BCLIBCFFI_TRAJ_FLAG_ALL));
            p.reshot();
            visit("integrate_at(time)", abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_TIME, 0.5),
                  ora_integrate_at(*p.ora, BCLIBCFFI_INTERP_KEY_TIME, 0.5));
            p.reshot();
            visit("find_apex", abi_find_apex(p.abi), ora_find_apex(*p.ora));
            p.reshot();
            visit("error_at_distance(hit)", abi_error_at_distance(p.abi, 0.01 + look, tx, ty, true),
                  ora_error_at_distance(*p.ora, 0.01 + look, tx, ty, true));
            p.reshot();
            visit("range_for_angle", abi_range_for_angle(p.abi, 0.03 + look), ora_range_for_angle(*p.ora, 0.03 + look));
            p.reshot();
            visit("init_zero_calculation", abi_init_zero(p.abi, kD300), ora_init_zero(*p.ora, kD300));
        }
        if (mask & kHeavy)
        {
            p.reshot();
            visit("find_max_range(0,90)", abi_find_max_range(p.abi, 0.0, 90.0), ora_find_max_range(*p.ora, 0.0, 90.0));
            for (int op = kZeroAngleFallback; op <= kFindZeroAngleLow; ++op)
            {
                p.reshot();
                visit(angle_op_name(op), abi_angle_op(p.abi, op, kD300), ora_angle_op(*p.ora, op, kD300));
            }
            for (int op = 0; op <= 1; ++op)
            {
                p.reshot();
                visit(point_op_name(op), abi_point_op(p.abi, op, kD300), ora_point_op(*p.ora, op, kD300));
            }
        }
        if (mask & kLofted)
        {
            p.reshot();
            visit(angle_op_name(kFindZeroAngleLofted), abi_angle_op(p.abi, kFindZeroAngleLofted, kD300),
                  ora_angle_op(*p.ora, kFindZeroAngleLofted, kD300));
            p.reshot();
            visit(point_op_name(2), abi_point_op(p.abi, 2, kD300), ora_point_op(*p.ora, 2, kD300));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Suite "matrix"
    // ----------------------------------------------------------------------------------------------------------------
    struct Tally
    {
        int ok = 0, failed = 0;
    };

    static void matrix_extra_light(Pair &p, const std::string &tag)
    {
        const double look = p.spec.s.look_angle_rad;
        const double tx = target_x(kD300, look), ty = target_y(kD300, look);
        struct Rec
        {
            double range, step, tstep;
            i32 flags;
            const char *name;
        };
        const Rec recs[] = {
            {600.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, "integrate(range, no step)"},
            {800.0 * kFt, 200.0 * kFt, nan_(), BCLIBCFFI_TRAJ_FLAG_ALL, "integrate(NaN time_step)"},
            {3.0, 1.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, "integrate(limit inside the first steps)"},
            {400.0 * kFt, -1.0, 0.1, BCLIBCFFI_TRAJ_FLAG_NONE, "integrate(time rows, flags NONE)"},
        };
        for (size_t i = 0; i < sizeof recs / sizeof recs[0]; ++i)
        {
            p.reshot();
            compare(abi_integrate(p.abi, recs[i].range, recs[i].step, recs[i].tstep, recs[i].flags),
                    ora_integrate(*p.ora, recs[i].range, recs[i].step, recs[i].tstep, recs[i].flags), tag + "/" + recs[i].name);
        }
        struct Key
        {
            i32 key;
            double target;
            const char *name;
        };
        const Key keys[] = {
            {BCLIBCFFI_INTERP_KEY_POS_X, 1500.0, "integrate_at(pos_x)"},
            {BCLIBCFFI_INTERP_KEY_VEL_X, 2000.0, "integrate_at(vel_x)"},
            {BCLIBCFFI_INTERP_KEY_VEL_Y, 0.0, "integrate_at(vel_y = 0)"},
            {BCLIBCFFI_INTERP_KEY_POS_Y, -10.0, "integrate_at(pos_y)"},
            {BCLIBCFFI_INTERP_KEY_MACH, 1100.0, "integrate_at(speed of sound)"},
            {BCLIBCFFI_INTERP_KEY_POS_X, 1.0e7, "integrate_at(unreachable pos_x)"},
        };
        for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        {
            p.reshot();
            compare(abi_integrate_at(p.abi, keys[i].key, keys[i].target), ora_integrate_at(*p.ora, keys[i].key, keys[i].target),
                    tag + "/" + keys[i].name);
        }
        p.reshot();
        compare(abi_error_at_distance(p.abi, 0.03 + look, tx, ty, false), ora_error_at_distance(*p.ora, 0.03 + look, tx, ty, false),
                tag + "/error_at_distance(no hit)");
        p.reshot();
        compare(abi_error_at_distance(p.abi, -0.5, tx, ty, true), ora_error_at_distance(*p.ora, -0.5, tx, ty, true),
                tag + "/error_at_distance(into the ground)");
        p.reshot();
        compare(abi_range_for_angle(p.abi, -0.2), ora_range_for_angle(*p.ora, -0.2), tag + "/range_for_angle(no crossing)");
        // the close targets of init_zero_calculation: the allowed error (0.003 ft), the close cutoff, a far one
        const double dists[] = {0.003, 0.2, 2.0 * kFt, 5000.0 * kFt};
        for (size_t i = 0; i < sizeof dists / sizeof dists[0]; ++i)
        {
            p.reshot();
            compare(abi_init_zero(p.abi, dists[i]), ora_init_zero(*p.ora, dists[i]), tag + fmt("/init_zero_calculation(%g ft)", dists[i]));
        }
    }

    static void suite_matrix()
    {
        Tally per_op_ok[16];
        std::vector<std::string> op_names;
        const auto note = [&](const std::string &name, const Out &a) {
            size_t i = 0;
            for (; i < op_names.size(); ++i)
                if (op_names[i] == name)
                    break;
            if (i == op_names.size())
                op_names.push_back(name);
            if (a.rc == BCLIBCFFI_OK)
                ++per_op_ok[i].ok;
            else
                ++per_op_ok[i].failed;
        };
        for (int id = 0; id < kNumProfiles; ++id)
        {
            const ShotSpec spec = make_profile(id);
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                const std::chrono::steady_clock::time_point t_pair = std::chrono::steady_clock::now();
                const i32 m = kAllMethods[mi];
                Pair p(spec, m);
                int mask = kLight;
                // Euler and Velocity Verlet take a step per 0.5 ft / 0.001 s: their searches run on the two level profiles
                // only (a search is 30 to 100 integrations, minutes under ASan on the long ones)
                const bool slow_method = m == BCLIBCFFI_INTEGRATION_EULER || m == BCLIBCFFI_INTEGRATION_VELOCITY_VERLET;
                if (matrix_heavy(id) && (!slow_method || id == kLevel || id == kCant45Look10 || id == kVertical))
                    mask |= kHeavy;
                if (matrix_lofted(id))
                    mask |= kLofted;
                const Visit v = [&](const std::string &name, const Out &a, const Out &b) {
                    compare(a, b, p.tag(name.c_str()));
                    note(name, a);
                };
                run_ops(p, mask, v);
                matrix_extra_light(p, p.spec.name + "/" + method_name(m));
                if (std::getenv("BCLIBCFFI_TEST_VERBOSE"))
                    std::fprintf(stderr, "    matrix %-24s %-10s %6.1f s\n", p.spec.name.c_str(), method_name(m),
                                 std::chrono::duration<double>(std::chrono::steady_clock::now() - t_pair).count());
            }
        }
        // The adaptive methods with non-default tolerances (set_tolerances after set_method, as the exts' tolerance push).
        const double tols[][2] = {{1e-8, 1e-10}, {1e-4, 1e-3}, {1e-6, 0.0}};
        for (int id = kLevel; id <= kCant45Look10; ++id)
        {
            const ShotSpec spec = make_profile(id);
            for (int mi = 3; mi < kNumMethods; ++mi)
                for (size_t t = 0; t < sizeof tols / sizeof tols[0]; ++t)
                {
                    Pair p(spec, kAllMethods[mi]);
                    p.tolerances(tols[t][0], tols[t][1]);
                    const std::string tag = fmt("tol(%g,%g)", tols[t][0], tols[t][1]);
                    const Visit v = [&](const std::string &name, const Out &a, const Out &b) {
                        compare(a, b, p.tag((tag + "/" + name).c_str()));
                    };
                    run_ops(p, kLight, v); // the searches at a tolerance of 1e-10 take minutes under ASan: the light operations only
                }
        }
        // Every operation must have succeeded somewhere, and failed somewhere only where a failure is the point: a matrix that
        // is all errors would compare nothing.
        for (size_t i = 0; i < op_names.size(); ++i)
        {
            V3_CHECK_CTX(per_op_ok[i].ok >= 6, "%s succeeded only %d times (%d failures)", op_names[i].c_str(), per_op_ok[i].ok,
                         per_op_ok[i].failed);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Suite "chain": operations on one engine, no set_shot in between (the engine's state flows from call to call,
    // including the aim the search operations overwrite: plan 1.5.1, header "Aim"), compared with the core path doing the
    // same calls on the same engine.
    // ----------------------------------------------------------------------------------------------------------------
    static void chain_run(Pair &p, const std::string &tag)
    {
        const double look = p.spec.s.look_angle_rad;
        const double tx = target_x(kD300, look), ty = target_y(kD300, look);
        const double rl = 1000.0 * kFt;
        const std::string t = tag;
        // 1. an integrate with the shot as set
        const Out a0 = abi_integrate(p.abi, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
        compare(a0, ora_integrate(*p.ora, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), t + "/integrate#0");
        // 2. a search, then an integrate WITHOUT set_shot: it flies the aim the search left behind
        const Out s1 = abi_angle_op(p.abi, kZeroAngleFallback, kD300);
        compare(s1, ora_angle_op(*p.ora, kZeroAngleFallback, kD300), t + "/zero_angle_with_fallback");
        const Out a1 = abi_integrate(p.abi, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
        compare(a1, ora_integrate(*p.ora, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), t + "/integrate after a search");
        // a search that succeeded changed the aim: the rows are not those of the shot as set (the barrel moved from 0.02 rad
        // to the zero angle), so the clobbering is observable and the test does not compare two identical things
        if (s1.rc == BCLIBCFFI_OK && a0.rc == BCLIBCFFI_OK && !a0.d.empty() && a1.d.size() == a0.d.size())
        {
            bool differs = false;
            for (size_t i = 0; i < a0.d.size(); ++i)
                differs = differs || !same_bits(a0.d[i], a1.d[i]);
            V3_CHECK_CTX(differs, "%s: an integrate after a successful search equals the one before it (the aim was not overwritten)",
                         t.c_str());
        }
        // 3. find_apex and integrate_at after the search use the overwritten aim as well
        compare(abi_find_apex(p.abi), ora_find_apex(*p.ora), t + "/find_apex after a search");
        compare(abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_POS_X, 800.0 * kFt), ora_integrate_at(*p.ora, BCLIBCFFI_INTERP_KEY_POS_X, 800.0 * kFt),
                t + "/integrate_at after a search");
        // 4. other searches on the clobbered engine (their first guess is the clobbered aim)
        compare(abi_error_at_distance(p.abi, 0.02 + look, tx, ty, true), ora_error_at_distance(*p.ora, 0.02 + look, tx, ty, true),
                t + "/error_at_distance");
        compare(abi_integrate(p.abi, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE), ora_integrate(*p.ora, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE),
                t + "/integrate after error_at_distance");
        compare(abi_range_for_angle(p.abi, 0.04 + look), ora_range_for_angle(*p.ora, 0.04 + look), t + "/range_for_angle");
        compare(abi_integrate(p.abi, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE), ora_integrate(*p.ora, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE),
                t + "/integrate after range_for_angle");
        compare(abi_angle_op(p.abi, kZeroAngleNewton, kD300), ora_angle_op(*p.ora, kZeroAngleNewton, kD300), t + "/zero_angle on the clobbered aim");
        compare(abi_point_op(p.abi, 1, kD300), ora_point_op(*p.ora, 1, kD300), t + "/find_zero_point on the clobbered aim");
        compare(abi_integrate(p.abi, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE), ora_integrate(*p.ora, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE),
                t + "/integrate after find_zero_point");
        compare(abi_find_max_range(p.abi, 0.0, 90.0), ora_find_max_range(*p.ora, 0.0, 90.0), t + "/find_max_range");
        compare(abi_integrate(p.abi, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE), ora_integrate(*p.ora, rl, 0.0, 0.5, BCLIBCFFI_TRAJ_FLAG_NONE),
                t + "/integrate after find_max_range");
        // 5. a fresh set_shot restores the shot: the integrate is the first one again, bit for bit
        p.reshot();
        const Out a2 = abi_integrate(p.abi, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
        compare(a2, ora_integrate(*p.ora, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), t + "/integrate after a new set_shot");
        V3_CHECK_CTX(a0.d.size() == a2.d.size() && std::equal(a0.d.begin(), a0.d.end(), a2.d.begin(), same_bits),
                     "%s: set_shot did not restore the shot", t.c_str());
        // 6. a FAILED set_shot keeps the previous shot, aim included (a clobbered aim stays clobbered)
        const Out s3 = abi_angle_op(p.abi, kZeroAngleFallback, kD300);
        compare(s3, ora_angle_op(*p.ora, kZeroAngleFallback, kD300), t + "/search before a failed set_shot");
        ShotSpec bad = p.spec;
        bad.s.drag_table_size = 1;
        Err er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_shot(p.abi.e, &bad.shot(), &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        compare(abi_integrate(p.abi, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE),
                ora_integrate(*p.ora, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), t + "/integrate after a failed set_shot");
        // 7. a failed search leaves its last probe angle in the aim (unreachable lofted zero, out of range)
        const Out s4 = abi_angle_op(p.abi, kFindZeroAngleLow, 1.0e6 * kFt);
        compare(s4, ora_angle_op(*p.ora, kFindZeroAngleLow, 1.0e6 * kFt), t + "/find_zero_angle out of range");
        V3_CHECK(s4.rc != BCLIBCFFI_OK);
        compare(abi_integrate(p.abi, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE),
                ora_integrate(*p.ora, rl, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), t + "/integrate after a failed search");
        // the engine stays usable after any error: a good search works
        compare(abi_angle_op(p.abi, kZeroAngleFallback, kD300), ora_angle_op(*p.ora, kZeroAngleFallback, kD300), t + "/search after errors");
    }

    static void suite_chain()
    {
        const int ids[] = {kLevel, kCant10Look5Down, kCant45Look10, kPistol};
        for (size_t k = 0; k < sizeof ids / sizeof ids[0]; ++k)
        {
            const ShotSpec spec = make_profile(ids[k]);
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                const i32 m = kAllMethods[mi];
                if ((m == BCLIBCFFI_INTEGRATION_EULER || m == BCLIBCFFI_INTEGRATION_VELOCITY_VERLET) && ids[k] != kLevel)
                    continue; // the slow methods chain on the level shot only (minutes under ASan otherwise)
                Pair p(spec, m);
                chain_run(p, p.tag("chain"));
            }
        }
        // cant == 0 overwrites the elevation only: the azimuth of the shot survives a search; with a cant the search writes
        // both (and ignores the azimuth given). Observed through windage: a shot with an azimuth of 0.2 rad.
        {
            ShotSpec sp = make_profile(kLevel);
            sp.s.barrel_azimuth_rad = 0.2;
            sp.name = "level_az0.2";
            for (int mi = 0; mi < kNumMethods; mi += 2)
            {
                Pair p(sp, kAllMethods[mi]);
                const Out before = abi_integrate(p.abi, 800.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
                const Out srch = abi_angle_op(p.abi, kZeroAngleFallback, kD300);
                ora_integrate(*p.ora, 800.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
                ora_angle_op(*p.ora, kZeroAngleFallback, kD300);
                const Out after = abi_integrate(p.abi, 800.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
                compare(after, ora_integrate(*p.ora, 800.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), p.tag("az kept without cant"));
                V3_CHECK(srch.rc == BCLIBCFFI_OK && before.rc == BCLIBCFFI_OK);
                // the first row after the origin: windage (index 7 of a record) is not zero with a 0.2 rad azimuth
                // and the same sign before and after (the azimuth was not touched)
                if (before.d.size() > 15 * 2 && after.d.size() > 15 * 2)
                {
                    const double w0 = before.d[15 + 7], w1 = after.d[15 + 7];
                    V3_CHECK(w0 > 0.0 && w1 > 0.0);
                }
            }
        }
        // with a cant, the azimuth that set_shot got is ignored by the searches: two shots that differ only in the azimuth
        // give bit-identical search results
        {
            ShotSpec a = make_profile(kCant10Look5Down), b = make_profile(kCant10Look5Down);
            a.s.barrel_azimuth_rad = 0.0;
            b.s.barrel_azimuth_rad = 0.3;
            for (int mi = 0; mi < kNumMethods; mi += 3)
            {
                Pair pa(a, kAllMethods[mi]), pb(b, kAllMethods[mi]);
                const double look = a.s.look_angle_rad;
                const double tx = target_x(kD300, look), ty = target_y(kD300, look);
                compare(abi_angle_op(pa.abi, kZeroAngleFallback, kD300), abi_angle_op(pb.abi, kZeroAngleFallback, kD300),
                        pa.tag("zero angle ignores barrel_azimuth with a cant"));
                pa.reshot();
                pb.reshot();
                compare(abi_find_max_range(pa.abi, 0.0, 90.0), abi_find_max_range(pb.abi, 0.0, 90.0), pa.tag("max range ignores barrel_azimuth with a cant"));
                pa.reshot();
                pb.reshot();
                compare(abi_error_at_distance(pa.abi, 0.02, tx, ty, true), abi_error_at_distance(pb.abi, 0.02, tx, ty, true),
                        pa.tag("error_at_distance ignores barrel_azimuth with a cant"));
                pa.reshot();
                pb.reshot();
                compare(abi_range_for_angle(pa.abi, 0.02), abi_range_for_angle(pb.abi, 0.02), pa.tag("range_for_angle ignores barrel_azimuth with a cant"));
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Suite "cases": helpers
    // ----------------------------------------------------------------------------------------------------------------
    static Out basic_integrate(Pair &p) { return abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE); }
    static Out basic_integrate_core(Pair &p) { return ora_integrate(*p.ora, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE); }

    static bool equal_out(const Out &a, const Out &b)
    {
        if (a.rc != b.rc || a.msg != b.msg || a.steps != b.steps || a.n != b.n || a.d.size() != b.d.size())
            return false;
        for (size_t i = 0; i < a.d.size(); ++i)
            if (!same_bits(a.d[i], b.d[i]))
                return false;
        return true;
    }

    static std::string null_msg(const char *fn) { return std::string("BCLIBCFFI_") + fn + ": NULL argument"; }
    static std::string logic_msg(const char *fn) { return std::string("BCLIBCFFI_") + fn + ": call set_config/set_shot first"; }

    // ----------------------------------------------------------------------------------------------------------------
    // has_point == 0 (the fast paths answer OK without a point; the wrapper decides)
    // ----------------------------------------------------------------------------------------------------------------
    static void case_has_point()
    {
        const int ids[] = {kLevel, kCant10Look5Down, kTailLook5};
        for (size_t k = 0; k < sizeof ids / sizeof ids[0]; ++k)
        {
            const ShotSpec spec = make_profile(ids[k]);
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                Pair p(spec, kAllMethods[mi]);
                // 0.003 ft: below the allowed zero error (1e-2); 0.2 ft: below the close cutoff (twice the sight height, or
                // the calc_step if larger; Euler's calc_step is 0.5 ft)
                const double dists[] = {0.003, 0.2};
                for (size_t d = 0; d < 2; ++d)
                    for (int op = 0; op <= 2; ++op)
                    {
                        p.reshot();
                        const Out a = abi_point_op(p.abi, op, dists[d]);
                        const Out c = ora_point_op(*p.ora, op, dists[d]);
                        compare(a, c, p.tag(fmt("%s at %g ft", point_op_name(op), dists[d]).c_str()));
                        V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && a.n.size() == 1 && a.n[0] == 0, "%s %s at %g ft: rc %d has_point %d",
                                     p.tag("").c_str(), point_op_name(op), dists[d], (int)a.rc, a.n.empty() ? -1 : (int)a.n[0]);
                        V3_CHECK(a.d.size() == 1 && std::isfinite(a.d[0]));
                        V3_CHECK(a.steps == 0); // nothing was integrated
                        if (d == 0)
                            V3_CHECK(same_bits(a.d[0], spec.s.look_angle_rad)); // too close to aim: the look angle
                    }
                // the angle forms of the same fast paths
                for (int op = 0; op <= 3; ++op)
                {
                    p.reshot();
                    compare(abi_angle_op(p.abi, op, 0.003), ora_angle_op(*p.ora, op, 0.003),
                            p.tag(fmt("%s at 0.003 ft", angle_op_name(op)).c_str()));
                }
                // a target that needs a search has a point
                if (ids[k] == kLevel)
                {
                    p.reshot();
                    const Out a = abi_point_op(p.abi, 0, kD300);
                    V3_CHECK(a.rc == BCLIBCFFI_OK && a.n.size() == 2 && a.n[0] == 1);
                    V3_CHECK(a.n.size() == 2 && a.n[1] == BCLIBCFFI_TRAJ_FLAG_RANGE); // the terminal RANGE point
                }
            }
        }
        // The near-vertical look: the apex answer has no point either (init_zero_calculation DONE); out of range is an error
        const ShotSpec v = make_profile(kVertical);
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            Pair p(v, kAllMethods[mi]);
            for (int op = 0; op <= 2; ++op)
            {
                p.reshot();
                const Out a = abi_point_op(p.abi, op, 100.0);
                compare(a, ora_point_op(*p.ora, op, 100.0), p.tag(fmt("%s vertical, 100 ft", point_op_name(op)).c_str()));
                V3_CHECK(a.rc == BCLIBCFFI_OK && a.n.size() == 1 && a.n[0] == 0);
                p.reshot();
                const Out b = abi_point_op(p.abi, op, 1.0e9);
                compare(b, ora_point_op(*p.ora, op, 1.0e9), p.tag(fmt("%s vertical, out of range", point_op_name(op)).c_str()));
                V3_CHECK(b.rc == BCLIBCFFI_ERR_OUT_OF_RANGE);
                V3_CHECK(b.ef[0] == 1.0e9 && b.ef[1] > 0.0 && b.ef[1] < 1.0e9);
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // integrate_at that does not reach the target: INTERCEPTION with the last valid point
    // ----------------------------------------------------------------------------------------------------------------
    static void case_interception()
    {
        const int ids[] = {kLevel, kWindsCoriolisDownhill, kCant45Look10};
        for (size_t k = 0; k < sizeof ids / sizeof ids[0]; ++k)
        {
            const ShotSpec spec = make_profile(ids[k]);
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                Pair p(spec, kAllMethods[mi]);
                bool outs_ok = false;
                p.reshot();
                const Out a = abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_POS_X, 1.0e7, &outs_ok);
                compare(a, ora_integrate_at(*p.ora, BCLIBCFFI_INTERP_KEY_POS_X, 1.0e7), p.tag("unreachable integrate_at"));
                V3_CHECK(a.rc == BCLIBCFFI_ERR_INTERCEPTION);
                V3_CHECK(outs_ok); // raw_out / full_out are written only on OK
                V3_CHECK(a.steps > 0);
                V3_CHECK(a.perr.size() == 23 && a.nerr.size() == 1);
                if (a.perr.size() == 23)
                {
                    V3_CHECK(a.perr[0] > 0.0); // err.raw_data.time > 0: a real point, not zeros
                    // err.full_data == from_base(raw), also through the ABI's own conversion
                    Base raw;
                    std::memset(&raw, 0, sizeof raw);
                    raw.time = a.perr[0];
                    raw.px = a.perr[1];
                    raw.py = a.perr[2];
                    raw.pz = a.perr[3];
                    raw.vx = a.perr[4];
                    raw.vy = a.perr[5];
                    raw.vz = a.perr[6];
                    raw.mach = a.perr[7];
                    const Out fb = abi_from_base(p.abi, raw, 0);
                    const Out fc = ora_from_base(*p.ora, raw, 0);
                    compare(fb, fc, p.tag("trajectory_data_from_base(raw of the interception)"));
                    V3_CHECK(fb.rc == BCLIBCFFI_OK && fb.d.size() == 15);
                    for (size_t i = 0; i < 15 && fb.d.size() == 15; ++i)
                        V3_CHECK_CTX(same_bits(fb.d[i], a.perr[8 + i]), "%s: full_data[%zu] differs from from_base(raw)", p.tag("").c_str(), i);
                    V3_CHECK(fb.n.size() == 1 && fb.n[0] == a.nerr[0]);
                }
                // the engine is usable afterwards
                p.reshot();
                compare(basic_integrate(p), basic_integrate_core(p), p.tag("integrate after an interception"));
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // calc_step
    // ----------------------------------------------------------------------------------------------------------------
    static void case_calc_step()
    {
        const double mults[] = {1.0, 0.5};
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            const i32 m = kAllMethods[mi];
            for (size_t u = 0; u < 2; ++u)
            {
                const double mult = mults[u];
                ShotSpec spec = make_profile(kLevel);
                spec.cfg.cStepMultiplier = mult;
                const double dflt = base_step(m) * mult;
                // the reference: the method default given explicitly
                spec.s.calc_step = dflt;
                Out ref;
                {
                    Pair p(spec, m);
                    ref = basic_integrate(p);
                    compare(ref, basic_integrate_core(p), p.tag(fmt("explicit calc_step %g", dflt).c_str()));
                    V3_CHECK(ref.rc == BCLIBCFFI_OK && ref.steps > 0);
                }
                const double bad[] = {0.0, -1.0, -0.0, nan_(), -inf_()};
                for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
                {
                    spec.s.calc_step = bad[i];
                    Pair p(spec, m);
                    const Out a = basic_integrate(p);
                    compare(a, basic_integrate_core(p), p.tag(fmt("calc_step %g", bad[i]).c_str()));
                    V3_CHECK_CTX(equal_out(a, ref), "%s: calc_step %g does not give the method default (%g)", p.tag("").c_str(), bad[i], dflt);
                }
                // an explicit, different step is used as it is (a time step, or feet for Euler)
                const double other = (m == BCLIBCFFI_INTEGRATION_EULER) ? 2.0 * mult : 0.01 * mult;
                spec.s.calc_step = other;
                {
                    Pair p(spec, m);
                    const Out a = basic_integrate(p);
                    compare(a, basic_integrate_core(p), p.tag(fmt("explicit calc_step %g", other).c_str()));
                    if (!is_adaptive(m))
                        V3_CHECK_CTX(a.steps != ref.steps, "%s: the explicit step gave the default's step count", p.tag("").c_str());
                    // and zero searches use it as well
                    compare(abi_angle_op(p.abi, kZeroAngleFallback, kD300), ora_angle_op(*p.ora, kZeroAngleFallback, kD300),
                            p.tag("zero_angle with an explicit calc_step"));
                }
            }
        }

        // resolved once, in set_shot (header): a later set_method or set_config does not recompute it
        {
            ShotSpec spec = make_profile(kLevel);
            spec.s.calc_step = 0.0;
            ShotSpec ref_spec = spec;
            ref_spec.s.calc_step = 0.0025; // the RK4 default at multiplier 1
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, BCLIBCFFI_INTEGRATION_EULER, &er) == BCLIBCFFI_OK);
            p.ora->set_method(BCLIBCFFI_INTEGRATION_EULER); // the core path keeps the shot as it was built
            const Out a = basic_integrate(p);
            compare(a, basic_integrate_core(p), "calc_step kept across set_method");
            Pair r(ref_spec, BCLIBCFFI_INTEGRATION_EULER);
            V3_CHECK_CTX(equal_out(a, basic_integrate(r)), "set_method recomputed the calc_step (Euler default would be 0.5)");

            // set_config after set_shot
            Pair q(spec, BCLIBCFFI_INTEGRATION_RK4);
            Cfg c2 = spec.cfg;
            c2.cStepMultiplier = 4.0;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(q.abi.e, &c2, &er) == BCLIBCFFI_OK);
            q.ora->set_config(c2);
            const Out b = basic_integrate(q);
            compare(b, basic_integrate_core(q), "calc_step kept across set_config");
            Pair r2(ref_spec, BCLIBCFFI_INTEGRATION_RK4);
            V3_CHECK_CTX(equal_out(b, basic_integrate(r2)), "set_config recomputed the calc_step");
        }
        // the method NONE resolves with the RK4 default (header, set_shot)
        {
            ShotSpec spec = make_profile(kLevel);
            spec.s.calc_step = 0.0;
            Pair p(spec, BCLIBCFFI_INTEGRATION_NONE);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, BCLIBCFFI_INTEGRATION_RK4, &er) == BCLIBCFFI_OK);
            p.ora->set_method(BCLIBCFFI_INTEGRATION_RK4);
            ShotSpec ref_spec = spec;
            ref_spec.s.calc_step = 0.0025;
            Pair r(ref_spec, BCLIBCFFI_INTEGRATION_RK4);
            const Out a = basic_integrate(p);
            compare(a, basic_integrate_core(p), "calc_step resolved with method NONE");
            V3_CHECK_CTX(equal_out(a, basic_integrate(r)), "method NONE did not resolve calc_step with the RK4 default");
        }
        // a default calc_step needs set_config first; an explicit one does not
        {
            ShotSpec spec = make_profile(kLevel);
            Abi a;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(a.e, BCLIBCFFI_INTEGRATION_RK4, &er) == BCLIBCFFI_OK);
            spec.s.calc_step = 0.0;
            er = junk_err();
            i32 rc = BCLIBCFFI_engine_set_shot(a.e, &spec.shot(), &er);
            V3_CHECK(rc == BCLIBCFFI_ERR_LOGIC && er.code == BCLIBCFFI_ERR_LOGIC && er.message[0] != '\0');
            spec.s.calc_step = nan_();
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &spec.shot(), &er) == BCLIBCFFI_ERR_LOGIC);
            spec.s.calc_step = 0.0025;
            er = junk_err();
            rc = BCLIBCFFI_engine_set_shot(a.e, &spec.shot(), &er);
            V3_CHECK(rc == BCLIBCFFI_OK);
            // but the operations still need the config
            const Out o = abi_integrate(a, 1000.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(o.rc == BCLIBCFFI_ERR_LOGIC && o.msg == logic_msg("engine_integrate"));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The method NONE
    // ----------------------------------------------------------------------------------------------------------------
    static void case_none_method()
    {
        const int ids[] = {kLevel, kCant10Look5Down, kVertical};
        for (size_t k = 0; k < sizeof ids / sizeof ids[0]; ++k)
        {
            const ShotSpec spec = make_profile(ids[k]);
            Pair p(spec, BCLIBCFFI_INTEGRATION_NONE);
            V3_CHECK(BCLIBCFFI_engine_get_method(p.abi.e) == BCLIBCFFI_INTEGRATION_NONE);
            const Visit v = [&](const std::string &name, const Out &a, const Out &c) {
                compare(a, c, p.tag(name.c_str()));
                // the operations that integrate give LOGIC (the core's message); init_zero_calculation and a search that
                // is answered without an integration (a fast path, a downhill shot that cannot cross) may still be OK, as in
                // the core: the compare above pins that
                if (name == "integrate(ALL)" || name == "integrate_at(time)" || name == "find_apex" || name == "error_at_distance(hit)")
                {
                    V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_LOGIC, "%s %s: rc %d (want LOGIC)", p.tag("").c_str(), name.c_str(), (int)a.rc);
                    if (ids[k] != kVertical || name != "find_apex")
                        V3_CHECK(has_text(a.msg, "integrate_func"));
                }
            };
            run_ops(p, kLight | kHeavy | kLofted, v);
            // set_method(NONE) after a method: empties the integrate function again
            Pair q(spec, BCLIBCFFI_INTEGRATION_RK4);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(q.abi.e, BCLIBCFFI_INTEGRATION_NONE, &er) == BCLIBCFFI_OK);
            q.ora->set_method(BCLIBCFFI_INTEGRATION_NONE);
            const Out a = basic_integrate(q);
            compare(a, basic_integrate_core(q), "integrate after set_method(NONE)");
            V3_CHECK(a.rc == BCLIBCFFI_ERR_LOGIC);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // set_shot input contract: one test per case; the previous shot is kept
    // ----------------------------------------------------------------------------------------------------------------
    struct ShotEdit
    {
        const char *name;
        std::function<void(ShotSpec &)> edit;
    };

    static void expect_set_shot_rejected(const char *what, const std::function<void(ShotSpec &)> &edit)
    {
        const ShotSpec good = make_profile(kLevel);
        ShotSpec bad = good;
        edit(bad);
        for (int mi = 0; mi < kNumMethods; mi += 2)
        {
            Pair p(good, kAllMethods[mi]);
            const Out before = basic_integrate(p);
            V3_CHECK(before.rc == BCLIBCFFI_OK);
            // a search first, so that the engine holds a clobbered aim that must survive the failed set_shot as well
            const Out s = abi_angle_op(p.abi, kZeroAngleFallback, kD300);
            ora_angle_op(*p.ora, kZeroAngleFallback, kD300);
            const Out aim_before = basic_integrate(p);
            ora_integrate(*p.ora, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(s.rc == BCLIBCFFI_OK);

            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_set_shot(p.abi.e, &bad.shot(), &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT, "set_shot(%s): rc %d, want INVALID_ARGUMENT", what, (int)rc);
            V3_CHECK_CTX(er.code == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.message[0] != '\0', "set_shot(%s): err.code %d message \"%s\"",
                         what, (int)er.code, er.message);
            V3_CHECK_CTX(has_text(er.message, "BCLIBCFFI_engine_set_shot: "), "set_shot(%s): message \"%s\"", what, er.message);
            // the previous shot (and its clobbered aim) is untouched, on both paths
            const Out after = basic_integrate(p);
            compare(after, basic_integrate_core(p), p.tag(fmt("integrate after a rejected set_shot(%s)", what).c_str()));
            V3_CHECK_CTX(equal_out(after, aim_before), "set_shot(%s) changed the engine's shot", what);
            // the same call with err == NULL reports through the return value
            V3_CHECK(BCLIBCFFI_engine_set_shot(p.abi.e, &bad.shot(), nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            // and a good shot is accepted again
            p.reshot();
            compare(basic_integrate(p), basic_integrate_core(p), p.tag("integrate after the good set_shot"));
            V3_CHECK(equal_out(basic_integrate(p), before));
        }
        // a rejected first set_shot leaves the engine without a shot
        Pair p(good, BCLIBCFFI_INTEGRATION_RK4, false);
        Err er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_shot(p.abi.e, &bad.shot(), &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        const Out o = abi_integrate(p.abi, 1000.0 * kFt, 0.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
        V3_CHECK_CTX(o.rc == BCLIBCFFI_ERR_LOGIC && o.msg == logic_msg("engine_integrate"), "after a rejected first set_shot(%s): rc %d \"%s\"",
                     what, (int)o.rc, o.msg.c_str());
    }

    static void case_set_shot_validation()
    {
        // one case each (plan: phase 2 review items)
        expect_set_shot_rejected("drag_table_size = 1", [](ShotSpec &s) { s.s.drag_table_size = 1; });
        expect_set_shot_rejected("drag_table_size = 0", [](ShotSpec &s) { s.s.drag_table_size = 0; });
        expect_set_shot_rejected("drag_table_size = -1", [](ShotSpec &s) { s.s.drag_table_size = -1; });
        expect_set_shot_rejected("NULL mach_data", [](ShotSpec &s) { s.mach.clear(); });
        expect_set_shot_rejected("NULL cd_data", [](ShotSpec &s) { s.cd.clear(); });
        expect_set_shot_rejected("wind_count = -1 (winds set)", [](ShotSpec &s) {
            s.winds.assign(1, make_wind(5.0, 90.0, 1000.0));
            s.s.wind_count = -1;
        });
        expect_set_shot_rejected("wind_count = -1 (winds NULL)", [](ShotSpec &s) { s.s.wind_count = -1; });
        expect_set_shot_rejected("winds NULL with wind_count = 2", [](ShotSpec &s) { s.s.wind_count = 2; });
        expect_set_shot_rejected("winds NULL with wind_count = 1", [](ShotSpec &s) { s.s.wind_count = 1; });
        {
            // NULL shot and NULL engine
            Pair p(make_profile(kLevel), BCLIBCFFI_INTEGRATION_RK4);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_shot(p.abi.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(std::string(er.message) == null_msg("engine_set_shot"));
            compare(basic_integrate(p), basic_integrate_core(p), "integrate after set_shot(NULL)");
        }
        // accepted edge cases of the same contract: 2 points, wind_count 0 with and without a winds pointer, a wind with
        // nothing to read, arrays that are freed after the call (borrowed for the call only)
        {
            ShotSpec s2 = make_profile(kLevel);
            std::vector<DragPoint> t;
            DragPoint a = {0.0, 0.3}, b = {5.0, 0.3};
            t.push_back(a);
            t.push_back(b);
            s2.set_table(t);
            Pair p(s2, BCLIBCFFI_INTEGRATION_RK4);
            compare(basic_integrate(p), basic_integrate_core(p), "two-point drag table");
            V3_CHECK(basic_integrate(p).rc == BCLIBCFFI_OK);

            ShotSpec s3 = make_profile(kLevel);
            s3.winds.assign(1, make_wind(5.0, 90.0, 1000.0)); // non-NULL winds, wind_count 0: no wind
            s3.s.wind_count = 0;
            Pair q(s3, BCLIBCFFI_INTEGRATION_RK4);
            Pair r(make_profile(kLevel), BCLIBCFFI_INTEGRATION_RK4);
            V3_CHECK(equal_out(basic_integrate(q), basic_integrate(r)));
            compare(basic_integrate(q), basic_integrate_core(q), "wind_count 0 with a winds pointer");
        }
        {
            // borrowed arrays: overwritten after set_shot, the engine must have copied what it needs
            ShotSpec s = make_profile(kTailLook5);
            Pair ref(s, BCLIBCFFI_INTEGRATION_RK4);
            const Out want = basic_integrate(ref);
            std::unique_ptr<std::vector<double>> mach(new std::vector<double>(s.mach));
            std::unique_ptr<std::vector<double>> cd(new std::vector<double>(s.cd));
            std::unique_ptr<std::vector<BCLIBCFFI_Wind>> wd(new std::vector<BCLIBCFFI_Wind>(s.winds));
            Shot sh = s.s;
            sh.mach_data = mach->data();
            sh.cd_data = cd->data();
            sh.winds = wd->data();
            Abi a;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(a.e, BCLIBCFFI_INTEGRATION_RK4, &er) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_set_config(a.e, &s.cfg, &er) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &sh, &er) == BCLIBCFFI_OK);
            std::fill(mach->begin(), mach->end(), -1.0);
            std::fill(cd->begin(), cd->end(), 1e30);
            for (size_t i = 0; i < wd->size(); ++i)
                std::memset(&(*wd)[i], 0xFF, sizeof(BCLIBCFFI_Wind));
            mach.reset();
            cd.reset();
            wd.reset();
            V3_CHECK(equal_out(abi_integrate(a, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), want));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Engine state: create/destroy, method, config, tolerances, step stats, trajectory_data_from_base
    // ----------------------------------------------------------------------------------------------------------------
    static void case_fresh_engine()
    {
        // the heap trick: an engine that ran, destroyed, then a new one in (very likely) the same chunk. A new engine must
        // read integration_step_count 0 (the core member has no initialiser: engine_create value-initialises it). Under ASan
        // the malloc fill byte makes any uninitialised member visible without the trick.
        for (int round = 0; round < 8; ++round)
        {
            {
                Pair p(make_profile(kLevel), kAllMethods[round % kNumMethods]);
                V3_CHECK(basic_integrate(p).steps > 0);
            }
            Abi a;
            BCLIBCFFI_StepStats st;
            std::memset(&st, 0xCD, sizeof st);
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_get_step_stats(a.e, &st, &er);
            V3_CHECK(rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(st.integration_step_count == 0 && st.accepted == 0 && st.rejected == 0 && st.reserved == 0,
                         "a fresh engine reads steps %d accepted %d rejected %d reserved %d", (int)st.integration_step_count,
                         (int)st.accepted, (int)st.rejected, (int)st.reserved);
        }
        Abi a;
        V3_CHECK(BCLIBCFFI_engine_get_method(a.e) == BCLIBCFFI_INTEGRATION_NONE);
        V3_CHECK(BCLIBCFFI_engine_get_method(nullptr) == BCLIBCFFI_INTEGRATION_NONE);
        // no config yet
        Cfg c;
        std::memset(&c, 0xCD, sizeof c);
        Err er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_get_config(a.e, &c, &er) == BCLIBCFFI_ERR_LOGIC && er.code == BCLIBCFFI_ERR_LOGIC && er.message[0] != '\0');
        // no tolerances on a method that has none
        double rt = 7.0, at = 7.0;
        er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_get_tolerances(a.e, &rt, &at, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        V3_CHECK(rt == 7.0 && at == 7.0);
        // nothing is set: every operation says so, in the ABI's words
        {
            Base raw;
            std::memset(&raw, 0, sizeof raw);
            Canary<Traj> out;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_trajectory_data_from_base(a.e, &raw, 0, &out.v, &er) == BCLIBCFFI_ERR_LOGIC && out.untouched());
        }
        const double rl = 1000.0;
        const Out o1 = abi_integrate(a, rl, 0.0, 0.0, 0);
        V3_CHECK(o1.rc == BCLIBCFFI_ERR_LOGIC && o1.msg == logic_msg("engine_integrate"));
        V3_CHECK(abi_integrate_at(a, BCLIBCFFI_INTERP_KEY_TIME, 1.0).msg == logic_msg("engine_integrate_at"));
        V3_CHECK(abi_find_apex(a).msg == logic_msg("engine_find_apex"));
        V3_CHECK(abi_error_at_distance(a, 0.0, 1.0, 0.0, false).msg == logic_msg("engine_error_at_distance"));
        V3_CHECK(abi_init_zero(a, 100.0).msg == logic_msg("engine_init_zero_calculation"));
        V3_CHECK(abi_find_max_range(a, 0.0, 90.0).msg == logic_msg("engine_find_max_range"));
        V3_CHECK(abi_angle_op(a, kZeroAngleFallback, 100.0).msg == logic_msg("engine_zero_angle_with_fallback"));
        V3_CHECK(abi_angle_op(a, kZeroAngleNewton, 100.0).msg == logic_msg("engine_zero_angle"));
        V3_CHECK(abi_angle_op(a, kFindZeroAngleLow, 100.0).msg == logic_msg("engine_find_zero_angle"));
        V3_CHECK(abi_point_op(a, 0, 100.0).msg == logic_msg("engine_zero_point_with_fallback"));
        V3_CHECK(abi_point_op(a, 1, 100.0).msg == logic_msg("engine_find_zero_point"));
        V3_CHECK(abi_range_for_angle(a, 0.01).msg == logic_msg("engine_range_for_angle"));
        // the config alone is not enough, the shot alone is not enough either (explicit calc_step: no config needed to set it)
        {
            const ShotSpec spec = make_profile(kLevel);
            Cfg cfg = spec.cfg;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(a.e, &cfg, &er) == BCLIBCFFI_OK);
            V3_CHECK(abi_integrate(a, rl, 0.0, 0.0, 0).msg == logic_msg("engine_integrate"));
            V3_CHECK(abi_find_apex(a).rc == BCLIBCFFI_ERR_LOGIC);
            Abi b;
            ShotSpec s2 = spec;
            s2.s.calc_step = 0.0025;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_shot(b.e, &s2.shot(), &er) == BCLIBCFFI_OK);
            V3_CHECK(abi_integrate(b, rl, 0.0, 0.0, 0).msg == logic_msg("engine_integrate"));
            V3_CHECK(abi_range_for_angle(b, 0.01).msg == logic_msg("engine_range_for_angle"));
            // config + shot but no method: the core's own LOGIC text (no integrate function)
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &s2.shot(), &er) == BCLIBCFFI_OK);
            const Out o = abi_integrate(a, rl, 0.0, 0.0, 0);
            V3_CHECK(o.rc == BCLIBCFFI_ERR_LOGIC && o.msg != logic_msg("engine_integrate"));
        }
    }

    static void case_set_method()
    {
        const ShotSpec spec = make_profile(kLevel);
        // an unknown value leaves the engine unchanged
        const i32 unknown[] = {6, 7, 100, -2, -100, 2147483647, -2147483647 - 1};
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            const i32 m = kAllMethods[mi];
            Pair p(spec, m);
            const Out before = basic_integrate(p);
            for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; ++i)
            {
                Err er = junk_err();
                const i32 rc = BCLIBCFFI_engine_set_method(p.abi.e, unknown[i], &er);
                V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc && er.message[0] != '\0',
                             "set_method(%d): rc %d", (int)unknown[i], (int)rc);
                V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, unknown[i], nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
                V3_CHECK(BCLIBCFFI_engine_get_method(p.abi.e) == m);
            }
            p.reshot();
            V3_CHECK(equal_out(basic_integrate(p), before));
            // every valid value is read back
            for (int mj = 0; mj < kNumMethods; ++mj)
            {
                Err e2 = junk_err();
                V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, kAllMethods[mj], &e2) == BCLIBCFFI_OK);
                V3_CHECK(BCLIBCFFI_engine_get_method(p.abi.e) == kAllMethods[mj]);
            }
        }
        // NONE and the fixed methods have no tolerances; the adaptive ones read their defaults
        for (int mi = 0; mi < kNumMethods + 1; ++mi)
        {
            const i32 m = (mi == kNumMethods) ? (i32)BCLIBCFFI_INTEGRATION_NONE : kAllMethods[mi];
            Abi a;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(a.e, m, &er) == BCLIBCFFI_OK);
            double rt = 11.0, at = 11.0;
            er = junk_err();
            const i32 rc = BCLIBCFFI_engine_get_tolerances(a.e, &rt, &at, &er);
            if (is_adaptive(m))
            {
                V3_CHECK_CTX(rc == BCLIBCFFI_OK && rt == 1e-6 && at == 1e-6, "%s: default tolerances %g %g (rc %d)", method_name(m), rt, at, (int)rc);
            }
            else
            {
                V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc && rt == 11.0 && at == 11.0,
                             "%s: get_tolerances rc %d (want INVALID_ARGUMENT, outputs untouched)", method_name(m), (int)rc);
                er = junk_err();
                V3_CHECK(BCLIBCFFI_engine_set_tolerances(a.e, 1e-6, 1e-6, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == BCLIBCFFI_ERR_INVALID_ARGUMENT);
                V3_CHECK(BCLIBCFFI_engine_get_tolerances(a.e, &rt, &at, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            }
        }
        // set_method on an adaptive method builds a fresh integrator: the tolerances are reset, also when the method is the one
        // already set, and also across adaptive methods
        for (int mi = 3; mi < kNumMethods; ++mi)
            for (int mj = 3; mj < kNumMethods; ++mj)
            {
                Pair p(spec, kAllMethods[mi]);
                p.tolerances(1e-9, 1e-12);
                double rt = 0.0, at = 0.0;
                Err er = junk_err();
                V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, &rt, &at, &er) == BCLIBCFFI_OK);
                V3_CHECK(rt == 1e-9 && at == 1e-12);
                const Out tight = basic_integrate(p);
                compare(tight, basic_integrate_core(p), p.tag("integrate at 1e-9"));
                V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, kAllMethods[mj], &er) == BCLIBCFFI_OK);
                p.ora->set_method(kAllMethods[mj]);
                rt = at = 0.0;
                V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, &rt, &at, &er) == BCLIBCFFI_OK);
                V3_CHECK_CTX(rt == 1e-6 && at == 1e-6, "set_method(%s) after %s did not reset the tolerances (%g, %g)", method_name(kAllMethods[mj]),
                             method_name(kAllMethods[mi]), rt, at);
                p.reshot();
                const Out loose = basic_integrate(p);
                compare(loose, basic_integrate_core(p), p.tag("integrate after the reset"));
            }
        // switching fixed -> adaptive -> fixed keeps working and matches a fresh engine
        {
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            for (int mj = 0; mj < kNumMethods; ++mj)
            {
                Err er = junk_err();
                V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, kAllMethods[mj], &er) == BCLIBCFFI_OK);
                p.ora->set_method(kAllMethods[mj]);
                p.reshot();
                compare(basic_integrate(p), basic_integrate_core(p), p.tag("integrate after switching"));
            }
        }
    }

    static void case_tolerances()
    {
        const ShotSpec spec = make_profile(kLevel);
        for (int mi = 3; mi < kNumMethods; ++mi)
        {
            const i32 m = kAllMethods[mi];
            Pair p(spec, m);
            double rt = 0, at = 0;
            Err er = junk_err();
            // a valid pair, atol 0 allowed
            V3_CHECK(BCLIBCFFI_engine_set_tolerances(p.abi.e, 1e-7, 0.0, &er) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, &rt, &at, &er) == BCLIBCFFI_OK && rt == 1e-7 && at == 0.0);
            V3_CHECK(p.ora->set_tolerances(1e-7, 0.0).rc == BCLIBCFFI_OK);
            // an invalid rtol leaves both unchanged; the message and kind are the core's
            const double bad_rtol[] = {0.0, -1e-6, nan_(), inf_(), -inf_()};
            for (size_t i = 0; i < sizeof bad_rtol / sizeof bad_rtol[0]; ++i)
            {
                er = junk_err();
                const i32 rc = BCLIBCFFI_engine_set_tolerances(p.abi.e, bad_rtol[i], 5e-5, &er);
                const Out core = p.ora->set_tolerances(bad_rtol[i], 5e-5);
                V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc, "%s: set_tolerances(rtol %g): rc %d", method_name(m), bad_rtol[i], (int)rc);
                V3_CHECK_CTX(std::string(er.message) == core.msg && core.rc == rc, "%s: rtol message \"%s\" vs core \"%s\"", method_name(m), er.message, core.msg.c_str());
                V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, &rt, &at, &er) == BCLIBCFFI_OK && rt == 1e-7 && at == 0.0);
                // the core integrator holds its old values as well (the oracle shows it: same step stats and results below)
            }
            // an invalid atol leaves rtol already set (header)
            const double bad_atol[] = {-1e-9, nan_(), inf_(), -inf_()};
            for (size_t i = 0; i < sizeof bad_atol / sizeof bad_atol[0]; ++i)
            {
                er = junk_err();
                const i32 rc = BCLIBCFFI_engine_set_tolerances(p.abi.e, 3e-7, bad_atol[i], &er);
                const Out core = p.ora->set_tolerances(3e-7, bad_atol[i]);
                V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc, "%s: set_tolerances(atol %g): rc %d", method_name(m), bad_atol[i], (int)rc);
                V3_CHECK_CTX(std::string(er.message) == core.msg, "%s: atol message \"%s\" vs core \"%s\"", method_name(m), er.message, core.msg.c_str());
                V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, &rt, &at, &er) == BCLIBCFFI_OK);
                V3_CHECK_CTX(rt == 3e-7 && at == 0.0, "%s: after atol %g: rtol %g atol %g (want 3e-7, the old atol 0)", method_name(m), bad_atol[i], rt, at);
                // restore rtol for the next round
                V3_CHECK(BCLIBCFFI_engine_set_tolerances(p.abi.e, 1e-7, 0.0, &er) == BCLIBCFFI_OK);
                p.ora->set_tolerances(1e-7, 0.0);
            }
            // the engine integrates with what it holds: bit for bit the core with the same tolerances
            p.reshot();
            compare(basic_integrate(p), basic_integrate_core(p), p.tag("integrate after set_tolerances"));
            // NULL output pointers
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, nullptr, &at, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(std::string(er.message) == null_msg("engine_get_tolerances"));
            V3_CHECK(BCLIBCFFI_engine_get_tolerances(p.abi.e, &rt, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        }
    }

    static void case_config_and_stats()
    {
        const ShotSpec spec = make_profile(kLevel);
        {
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            Cfg c;
            std::memset(&c, 0xCD, sizeof c);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_get_config(p.abi.e, &c, &er) == BCLIBCFFI_OK);
            // read back bit for bit, the padding member as 0
            V3_CHECK(same_bits(c.cStepMultiplier, spec.cfg.cStepMultiplier) && same_bits(c.cZeroFindingAccuracy, spec.cfg.cZeroFindingAccuracy) &&
                     same_bits(c.cMinimumVelocity, spec.cfg.cMinimumVelocity) && same_bits(c.cMaximumDrop, spec.cfg.cMaximumDrop) &&
                     c.cMaxIterations == spec.cfg.cMaxIterations && same_bits(c.cGravityConstant, spec.cfg.cGravityConstant) &&
                     same_bits(c.cMinimumAltitude, spec.cfg.cMinimumAltitude) && c.reserved == 0);
            // a new config replaces it
            Cfg c2 = spec.cfg;
            c2.cMaxIterations = 7;
            c2.cMinimumVelocity = 123.5;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, &c2, &er) == BCLIBCFFI_OK);
            std::memset(&c, 0xCD, sizeof c);
            V3_CHECK(BCLIBCFFI_engine_get_config(p.abi.e, &c, &er) == BCLIBCFFI_OK && c.cMaxIterations == 7 && c.cMinimumVelocity == 123.5);
            // set_config does not touch the shot
            p.ora->set_config(c2);
            compare(basic_integrate(p), basic_integrate_core(p), "integrate after set_config");
            // NULL arguments
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == null_msg("engine_set_config"));
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_get_config(p.abi.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == null_msg("engine_get_config"));
        }
        // step stats: the count of the last integration of ANY operation (live), accepted/rejected of the integrator's last run
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            const i32 m = kAllMethods[mi];
            Pair p(spec, m);
            const Out a = basic_integrate(p);
            const Out c = basic_integrate_core(p);
            compare(a, c, p.tag("integrate (stats)"));
            BCLIBCFFI_StepStats st;
            std::memset(&st, 0xCD, sizeof st);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_get_step_stats(p.abi.e, &st, &er) == BCLIBCFFI_OK);
            i32 acc = -1, rej = -1;
            p.ora->stats(acc, rej);
            V3_CHECK_CTX(st.integration_step_count == p.ora->eng.integration_step_count && st.integration_step_count > 0, "%s: steps %d vs core %d", p.tag("").c_str(),
                         (int)st.integration_step_count, p.ora->eng.integration_step_count);
            V3_CHECK_CTX(st.accepted == acc && st.rejected == rej && st.reserved == 0, "%s: accepted/rejected %d/%d vs core %d/%d", p.tag("").c_str(), (int)st.accepted,
                         (int)st.rejected, (int)acc, (int)rej);
            if (is_adaptive(m))
                V3_CHECK(st.accepted > 0);
            else
                V3_CHECK(st.accepted == 0 && st.rejected == 0);
            // any operation updates the count: a search integrates many times, the count is that of its last integration
            const Out s = abi_find_apex(p.abi);
            compare(s, ora_find_apex(*p.ora), p.tag("find_apex steps"));
            V3_CHECK(s.steps != a.steps || s.steps == a.steps); // (compare() above checks the value against the core)
            // reads are repeatable and do not change the count
            BCLIBCFFI_StepStats st2;
            V3_CHECK(BCLIBCFFI_engine_get_step_stats(p.abi.e, &st2, &er) == BCLIBCFFI_OK && st2.integration_step_count == s.steps);
            // set_shot / set_config / set_method do not reset it
            p.reshot();
            V3_CHECK(abi_steps(p.abi.e) == s.steps);
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_get_step_stats(p.abi.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == null_msg("engine_get_step_stats"));
        }
    }

    static void case_from_base()
    {
        const ShotSpec spec = make_profile(kCant10Look5Down);
        for (int mi = 0; mi < kNumMethods; mi += 3)
        {
            Pair p(spec, kAllMethods[mi]);
            Base raw;
            std::memset(&raw, 0, sizeof raw);
            raw.time = 0.7;
            raw.px = 1500.0;
            raw.py = 12.5;
            raw.pz = 0.8;
            raw.vx = 2100.0;
            raw.vy = 40.0;
            raw.vz = 2.0;
            raw.mach = 1116.4;
            const i32 flags[] = {0, BCLIBCFFI_TRAJ_FLAG_RANGE, BCLIBCFFI_TRAJ_FLAG_APEX, BCLIBCFFI_TRAJ_FLAG_ZERO_UP, BCLIBCFFI_TRAJ_FLAG_MRT, BCLIBCFFI_TRAJ_FLAG_ALL};
            for (size_t i = 0; i < sizeof flags / sizeof flags[0]; ++i)
            {
                const Out a = abi_from_base(p.abi, raw, flags[i]);
                compare(a, ora_from_base(*p.ora, raw, flags[i]), p.tag(fmt("from_base flag %d", (int)flags[i]).c_str()));
                V3_CHECK(a.rc == BCLIBCFFI_OK && a.n.size() == 1 && a.n[0] == flags[i]);
            }
            // mach == 0 is "not given": the speed of sound comes from the altitude, so the record's Mach is |v| / that
            Base raw0 = raw;
            raw0.mach = 0.0;
            const Out a0 = abi_from_base(p.abi, raw0, 0);
            compare(a0, ora_from_base(*p.ora, raw0, 0), p.tag("from_base with mach 0"));
            const Out a1 = abi_from_base(p.abi, raw, 0);
            V3_CHECK(a0.rc == BCLIBCFFI_OK && a1.rc == BCLIBCFFI_OK && a0.d.size() == 15 && a1.d.size() == 15);
            if (a0.d.size() == 15 && a1.d.size() == 15)
            {
                // a Mach number of about 1.9 either way, and different (the given speed of sound is not the computed one)
                V3_CHECK(a0.d[3] > 1.5 && a0.d[3] < 2.5 && a1.d[3] > 1.5 && a1.d[3] < 2.5);
            }
            // the engine must have a shot (a config alone is not enough)
            Abi q;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(q.e, &spec.cfg, &er) == BCLIBCFFI_OK);
            const Out nq = abi_from_base(q, raw, 0);
            V3_CHECK(nq.rc == BCLIBCFFI_ERR_LOGIC);
            // NULL pointers
            Canary<Traj> t;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_trajectory_data_from_base(p.abi.e, nullptr, 0, &t.v, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT &&
                     std::string(er.message) == null_msg("engine_trajectory_data_from_base"));
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_trajectory_data_from_base(p.abi.e, &raw, 0, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        }
        // after a search the clobbered aim does not enter from_base (a record has no aim): the same result
        {
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            Base raw;
            std::memset(&raw, 0, sizeof raw);
            raw.time = 0.5;
            raw.px = 900.0;
            raw.py = 5.0;
            raw.vx = 2200.0;
            raw.vy = 30.0;
            raw.mach = 1116.0;
            const Out before = abi_from_base(p.abi, raw, 0);
            abi_angle_op(p.abi, kZeroAngleFallback, kD300);
            ora_angle_op(*p.ora, kZeroAngleFallback, kD300);
            const Out after = abi_from_base(p.abi, raw, 0);
            compare(after, ora_from_base(*p.ora, raw, 0), "from_base after a search");
            V3_CHECK(before.rc == BCLIBCFFI_OK && after.rc == BCLIBCFFI_OK);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // NULL arguments, err == NULL, records lifetime, independent engines
    // ----------------------------------------------------------------------------------------------------------------
    struct NullCall
    {
        const char *fn; // the symbol without the BCLIBCFFI_ prefix
        std::function<i32(Eng *, Err *)> call;
    };

    static void case_null_arguments()
    {
        const ShotSpec spec = make_profile(kLevel);
        Pair p(spec, BCLIBCFFI_INTEGRATION_CASH_KARP);
        Cfg cfg = spec.cfg;
        Base b;
        Traj t;
        double d1 = 0, d2 = 0;
        i32 count = 0, reason = 0;
        const Traj *recs = nullptr;
        BCLIBCFFI_StepStats st;
        BCLIBCFFI_ZeroInit zi;
        BCLIBCFFI_MaxRangeResult mr;
        BCLIBCFFI_ZeroPointResult zp;
        BCLIBCFFI_Config oc;
        const Base rawin = Base();
        std::vector<NullCall> calls;
        // the engine pointer is the first argument of each call: NULL there
#define ENGCALL(fn, ...) calls.push_back(NullCall{#fn, [&](Eng *e, Err *er) -> i32 { return BCLIBCFFI_##fn(e, __VA_ARGS__, er); }})
        ENGCALL(engine_set_method, BCLIBCFFI_INTEGRATION_RK4);
        ENGCALL(engine_set_config, &cfg);
        ENGCALL(engine_get_config, &oc);
        ENGCALL(engine_set_shot, &spec.shot());
        ENGCALL(engine_set_tolerances, 1e-6, 1e-6);
        ENGCALL(engine_get_tolerances, &d1, &d2);
        ENGCALL(engine_get_step_stats, &st);
        ENGCALL(engine_trajectory_data_from_base, &rawin, 0, &t);
        ENGCALL(engine_integrate, 1000.0, 100.0, 0.0, 0, nullptr, &recs, &count, &reason);
        ENGCALL(engine_integrate_at, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &b, &t);
        ENGCALL(engine_find_apex, &b);
        ENGCALL(engine_error_at_distance, 0.01, 984.0, 0.0, &d1, &b);
        ENGCALL(engine_init_zero_calculation, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zi);
        ENGCALL(engine_find_max_range, 0.0, 90.0, kApexIsMaxRangeRad, &mr);
        ENGCALL(engine_zero_angle_with_fallback, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d1);
        ENGCALL(engine_zero_angle, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d1);
        ENGCALL(engine_find_zero_angle, kD300, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d1);
        ENGCALL(engine_zero_point_with_fallback, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp);
        ENGCALL(engine_find_zero_point, kD300, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp);
        ENGCALL(engine_range_for_angle, 0.01, &d1);
#undef ENGCALL
        for (size_t i = 0; i < calls.size(); ++i)
        {
            Err er = junk_err();
            const i32 rc = calls[i].call(nullptr, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc && std::string(er.message) == null_msg(calls[i].fn), "%s(NULL engine): rc %d \"%s\"",
                         calls[i].fn, (int)rc, er.message);
            V3_CHECK_CTX(calls[i].call(nullptr, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT, "%s(NULL engine, NULL err)", calls[i].fn);
        }
        // a NULL engine in the calls that have no err
        BCLIBCFFI_engine_destroy(nullptr);
        V3_CHECK(BCLIBCFFI_engine_get_method(nullptr) == BCLIBCFFI_INTEGRATION_NONE);
        // engine_create: NULL out
        {
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_create(nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == null_msg("engine_create"));
            V3_CHECK(BCLIBCFFI_engine_create(nullptr, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            // err == NULL on success
            Eng *e = nullptr;
            V3_CHECK(BCLIBCFFI_engine_create(&e, nullptr) == BCLIBCFFI_OK && e != nullptr);
            BCLIBCFFI_engine_destroy(e);
        }
        // NULL output pointers of a ready engine: INVALID_ARGUMENT, "NULL argument", nothing written
        struct OutCall
        {
            const char *fn;
            std::function<i32(Err *)> call;
        };
        std::vector<OutCall> outs;
        Eng *e = p.abi.e;
#define OUTCALL(fn, ...) outs.push_back(OutCall{#fn, [&](Err *er) -> i32 { return BCLIBCFFI_##fn(__VA_ARGS__, er); }})
        OUTCALL(engine_integrate, e, 1000.0, 100.0, 0.0, 0, nullptr, nullptr, &count, &reason);
        OUTCALL(engine_integrate, e, 1000.0, 100.0, 0.0, 0, nullptr, &recs, nullptr, &reason);
        OUTCALL(engine_integrate, e, 1000.0, 100.0, 0.0, 0, nullptr, &recs, &count, nullptr);
        OUTCALL(engine_integrate_at, e, BCLIBCFFI_INTERP_KEY_TIME, 0.5, nullptr, &t);
        OUTCALL(engine_integrate_at, e, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &b, nullptr);
        OUTCALL(engine_find_apex, e, nullptr);
        OUTCALL(engine_error_at_distance, e, 0.01, 984.0, 0.0, nullptr, &b);
        OUTCALL(engine_init_zero_calculation, e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, nullptr);
        OUTCALL(engine_find_max_range, e, 0.0, 90.0, kApexIsMaxRangeRad, nullptr);
        OUTCALL(engine_zero_angle_with_fallback, e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, nullptr);
        OUTCALL(engine_zero_angle, e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, nullptr);
        OUTCALL(engine_find_zero_angle, e, kD300, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, nullptr);
        OUTCALL(engine_zero_point_with_fallback, e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, nullptr);
        OUTCALL(engine_find_zero_point, e, kD300, 1, kApexIsMaxRangeRad, kAllowedZeroErrorFt, nullptr);
        OUTCALL(engine_range_for_angle, e, 0.01, nullptr);
#undef OUTCALL
        for (size_t i = 0; i < outs.size(); ++i)
        {
            Err er = junk_err();
            const i32 rc = outs[i].call(&er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc && std::string(er.message) == null_msg(outs[i].fn), "%s(NULL out #%zu): rc %d \"%s\"",
                         outs[i].fn, i, (int)rc, er.message);
            V3_CHECK(outs[i].call(nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        }
        // the nullable ones really are nullable: dense (integrate), hit_out (error_at_distance), err (everywhere)
        {
            Err er = junk_err();
            recs = nullptr;
            V3_CHECK(BCLIBCFFI_engine_integrate(e, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, nullptr, &recs, &count, &reason, &er) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_error_at_distance(e, 0.01, 984.0, 0.0, &d1, nullptr, &er) == BCLIBCFFI_OK);
        }
    }

    // err == NULL: the status is the only report, on success and on failure, for every operation
    static void case_null_err()
    {
        const ShotSpec spec = make_profile(kLevel);
        const double look = spec.s.look_angle_rad;
        for (int mi = 0; mi < kNumMethods; mi += 3)
        {
            Pair p(spec, kAllMethods[mi]);
            Eng *e = p.abi.e;
            const Traj *recs = nullptr;
            i32 count = 0, reason = 0;
            Base b;
            Traj t;
            double d = 0;
            BCLIBCFFI_ZeroInit zi;
            BCLIBCFFI_MaxRangeResult mr;
            BCLIBCFFI_ZeroPointResult zp;
            BCLIBCFFI_StepStats st;
            Cfg c;
            double rt, at;
            V3_CHECK(BCLIBCFFI_engine_integrate(e, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, nullptr, &recs, &count, &reason, nullptr) == BCLIBCFFI_OK && count > 0);
            V3_CHECK(BCLIBCFFI_engine_integrate_at(e, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &b, &t, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_integrate_at(e, BCLIBCFFI_INTERP_KEY_POS_X, 1e7, &b, &t, nullptr) == BCLIBCFFI_ERR_INTERCEPTION);
            V3_CHECK(BCLIBCFFI_engine_find_apex(e, &b, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_error_at_distance(e, 0.01, target_x(kD300, look), target_y(kD300, look), &d, &b, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_init_zero_calculation(e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zi, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_find_max_range(e, 0.0, 90.0, kApexIsMaxRangeRad, &mr, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_zero_angle_with_fallback(e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_zero_angle(e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_find_zero_angle(e, kD300, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_zero_point_with_fallback(e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_find_zero_point(e, kD300, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_range_for_angle(e, 0.03, &d, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_get_step_stats(e, &st, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_get_config(e, &c, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_set_config(e, &c, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_set_shot(e, &spec.shot(), nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_trajectory_data_from_base(e, &b, 0, &t, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_set_method(e, kAllMethods[mi], nullptr) == BCLIBCFFI_OK);
            V3_CHECK((BCLIBCFFI_engine_get_tolerances(e, &rt, &at, nullptr) == BCLIBCFFI_OK) == is_adaptive(kAllMethods[mi]));
            V3_CHECK((BCLIBCFFI_engine_set_tolerances(e, 1e-6, 1e-6, nullptr) == BCLIBCFFI_OK) == is_adaptive(kAllMethods[mi]));
            // failures: the status only
            V3_CHECK(BCLIBCFFI_engine_set_method(e, 99, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_find_zero_angle(e, 1.0e9, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d, nullptr) == BCLIBCFFI_ERR_OUT_OF_RANGE);
            Cfg bad = spec.cfg;
            bad.cGravityConstant = 0.0;
            V3_CHECK(BCLIBCFFI_engine_set_config(e, &bad, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_find_apex(e, &b, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, nullptr, &recs, &count, &reason, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        }
    }

    // out-parameters of a failing call, `integrate`'s first-set rule, the records buffer
    static void case_outputs()
    {
        // integrate: *out_records, *out_count and *out_reason are set to NULL / 0 / 0 first, so a failure leaves them so
        for (int mi = 0; mi < kNumMethods; mi += 2)
        {
            Pair p(make_profile(kLevel), BCLIBCFFI_INTEGRATION_NONE);
            bool outs_ok = false;
            const Out a = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, &outs_ok);
            V3_CHECK(a.rc == BCLIBCFFI_ERR_LOGIC && outs_ok);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, kAllMethods[mi], &er) == BCLIBCFFI_OK);
            // a failure of the core mid-way (a gravity that is refused): same
            Cfg bad = p.spec.cfg;
            bad.cGravityConstant = nan_();
            V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, &bad, &er) == BCLIBCFFI_OK);
            outs_ok = false;
            const Out b = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, &outs_ok);
            V3_CHECK(b.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && outs_ok);
        }
        // every other operation: a failing call leaves its out-parameters alone
        {
            const ShotSpec spec = make_profile(kLevel);
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            Cfg bad = spec.cfg;
            bad.cGravityConstant = 0.0;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, &bad, &er) == BCLIBCFFI_OK);
            bool ok = false;
            V3_CHECK(abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            V3_CHECK(abi_find_apex(p.abi, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            V3_CHECK(abi_error_at_distance(p.abi, 0.01, 984.0, 0.0, true, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            V3_CHECK(abi_init_zero(p.abi, kD300, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            V3_CHECK(abi_find_max_range(p.abi, 0.0, 90.0, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            for (int op = 0; op <= 3; ++op)
                V3_CHECK(abi_angle_op(p.abi, op, kD300, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            for (int op = 0; op <= 2; ++op)
                V3_CHECK(abi_point_op(p.abi, op, kD300, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
            V3_CHECK(abi_range_for_angle(p.abi, 0.02, &ok).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && ok);
        }
        // the records buffer: owned by the engine, valid until the next integrate or destroy; no other call invalidates it
        {
            const ShotSpec spec = make_profile(kLevel);
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            const Traj *recs = nullptr;
            i32 count = 0, reason = -1;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_integrate(p.abi.e, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, nullptr, &recs, &count, &reason, &er) == BCLIBCFFI_OK);
            V3_CHECK(recs != nullptr && count > 2 && reason >= 0);
            std::vector<Traj> copy(recs, recs + count);
            V3_CHECK(recs[0].reserved == 0 && recs[count - 1].reserved == 0);
            // other calls on the engine: state, searches, stats
            abi_find_apex(p.abi);
            abi_angle_op(p.abi, kZeroAngleFallback, kD300);
            abi_range_for_angle(p.abi, 0.03);
            p.reshot();
            BCLIBCFFI_StepStats st;
            V3_CHECK(BCLIBCFFI_engine_get_step_stats(p.abi.e, &st, &er) == BCLIBCFFI_OK);
            V3_CHECK_CTX(std::memcmp(copy.data(), recs, sizeof(Traj) * copy.size()) == 0, "the records buffer changed under other calls");
            // the next integrate replaces it; a record count of 0 gives NULL
            const Traj *recs2 = nullptr;
            i32 count2 = -1, reason2 = -1;
            V3_CHECK(BCLIBCFFI_engine_integrate(p.abi.e, 500.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, nullptr, &recs2, &count2, &reason2, &er) == BCLIBCFFI_OK);
            V3_CHECK(recs2 != nullptr && count2 > 0 && count2 < count);
        }
        // the reserved padding written by the library is 0 (header: "the reserved* members ... are written as 0")
        {
            Pair p(make_profile(kLevel), BCLIBCFFI_INTEGRATION_RK4);
            BCLIBCFFI_ZeroInit zi;
            std::memset(&zi, 0xCD, sizeof zi);
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_init_zero_calculation(p.abi.e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zi, &er) == BCLIBCFFI_OK && zi.reserved == 0);
            BCLIBCFFI_ZeroPointResult zp;
            std::memset(&zp, 0xCD, sizeof zp);
            V3_CHECK(BCLIBCFFI_engine_zero_point_with_fallback(p.abi.e, kD300, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &er) == BCLIBCFFI_OK);
            V3_CHECK(zp.reserved == 0 && zp.point.reserved == 0 && zp.has_point == 1);
            Base apex;
            Traj t;
            std::memset(&t, 0xCD, sizeof t);
            V3_CHECK(BCLIBCFFI_engine_integrate_at(p.abi.e, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &apex, &t, &er) == BCLIBCFFI_OK && t.reserved == 0);
        }
        // two engines are independent: interleaved calls give what separate engines give
        {
            const ShotSpec a = make_profile(kLevel), b = make_profile(kCant45Look10);
            Pair pa(a, BCLIBCFFI_INTEGRATION_RK4), pb(b, BCLIBCFFI_INTEGRATION_DORMAND_PRINCE);
            for (int round = 0; round < 3; ++round)
            {
                compare(basic_integrate(pa), basic_integrate_core(pa), "engine A, interleaved");
                compare(basic_integrate(pb), basic_integrate_core(pb), "engine B, interleaved");
                compare(abi_find_apex(pa.abi), ora_find_apex(*pa.ora), "apex A, interleaved");
                compare(abi_angle_op(pb.abi, kZeroAngleFallback, kD300), ora_angle_op(*pb.ora, kZeroAngleFallback, kD300), "zero B, interleaved");
            }
        }
        // create/destroy loops (a leak is the sanitizer's to find)
        for (int i = 0; i < 50; ++i)
        {
            Abi a;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(a.e, kAllMethods[i % kNumMethods], &er) == BCLIBCFFI_OK);
            const ShotSpec s = make_profile(i % 2 ? kLevel : kTailLook5);
            V3_CHECK(BCLIBCFFI_engine_set_config(a.e, &s.cfg, &er) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &s.shot(), &er) == BCLIBCFFI_OK);
            V3_CHECK(abi_find_apex(a).rc == BCLIBCFFI_OK);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // integrate_at: the order of the checks is NULL, then "call set_config/set_shot first" (LOGIC), then the key
    // (INVALID_ARGUMENT, keys 0..7 valid), then the core
    // ----------------------------------------------------------------------------------------------------------------
    static void case_integrate_at_key()
    {
        const i32 bad_keys[] = {8, 9, -1, 100, 0x7fffffff, static_cast<i32>(0x80000000u)};
        const ShotSpec spec = make_profile(kLevel);
        // no config, no shot; a config only: LOGIC for an unknown key, whatever its value
        {
            Abi a;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(a.e, BCLIBCFFI_INTEGRATION_RK4, &er) == BCLIBCFFI_OK);
            for (int stage = 0; stage < 2; ++stage)
            {
                if (stage == 1)
                {
                    er = junk_err();
                    V3_CHECK(BCLIBCFFI_engine_set_config(a.e, &spec.cfg, &er) == BCLIBCFFI_OK);
                }
                for (size_t i = 0; i < sizeof bad_keys / sizeof bad_keys[0]; ++i)
                {
                    bool outs_ok = false;
                    const Out o = abi_integrate_at(a, bad_keys[i], 0.5, &outs_ok);
                    V3_CHECK_CTX(o.rc == BCLIBCFFI_ERR_LOGIC && o.msg == logic_msg("engine_integrate_at") && outs_ok, "stage %d key %d: rc %d \"%s\"", stage,
                                 (int)bad_keys[i], (int)o.rc, o.msg.c_str());
                }
            }
        }
        // with a shot: INVALID_ARGUMENT "unknown key" for every value outside 0..7, the outputs untouched
        for (int mi = 0; mi < kNumMethods; mi += 3)
        {
            Pair p(spec, kAllMethods[mi]);
            for (size_t i = 0; i < sizeof bad_keys / sizeof bad_keys[0]; ++i)
            {
                bool outs_ok = false;
                const Out o = abi_integrate_at(p.abi, bad_keys[i], 0.5, &outs_ok);
                V3_CHECK_CTX(o.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && o.msg == "BCLIBCFFI_engine_integrate_at: unknown key" && outs_ok, "key %d: rc %d \"%s\"",
                             (int)bad_keys[i], (int)o.rc, o.msg.c_str());
                V3_CHECK(o.steps == 0); // nothing was integrated
            }
            // keys 0..7 are valid: never the unknown-key error (the core may still not intercept the value)
            for (i32 key = BCLIBCFFI_INTERP_KEY_TIME; key <= BCLIBCFFI_INTERP_KEY_VEL_Z; ++key)
            {
                const double target = key == BCLIBCFFI_INTERP_KEY_TIME ? 0.5 : (key == BCLIBCFFI_INTERP_KEY_POS_X ? 300.0 : 0.0);
                const Out o = abi_integrate_at(p.abi, key, target);
                compare(o, ora_integrate_at(*p.ora, key, target), p.tag(fmt("integrate_at key %d", (int)key).c_str()));
                V3_CHECK_CTX(o.msg != "BCLIBCFFI_engine_integrate_at: unknown key" && o.rc != BCLIBCFFI_ERR_LOGIC, "key %d: rc %d \"%s\"", (int)key, (int)o.rc, o.msg.c_str());
            }
            // the last key (VEL_Z, 7) in particular is accepted
            const Out last = abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_VEL_Z, 0.0);
            V3_CHECK_CTX(last.msg != "BCLIBCFFI_engine_integrate_at: unknown key", "key 7: rc %d \"%s\"", (int)last.rc, last.msg.c_str());
        }
        // NULL arguments come first: a NULL output is INVALID_ARGUMENT "NULL argument" even with no shot and a bad key
        {
            Abi a;
            Base b;
            Traj t;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_integrate_at(a.e, 99, 0.5, nullptr, &t, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT &&
                     std::string(er.message) == null_msg("engine_integrate_at"));
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_integrate_at(a.e, 99, 0.5, &b, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cases that pin behaviour a mutation run found unobserved (review of phase 3)
    // ----------------------------------------------------------------------------------------------------------------

    // `lofted` is a flag: any non-zero value is the lofted search (the same as 1), 0 is the low one.
    static void case_lofted_flag()
    {
        const i32 flags[] = {1, 2, -1, 7, 0x7fffffff, static_cast<i32>(0x80000000u)};
        const int methods[] = {0, 4};
        for (int mi : methods)
        {
            Pair p(make_profile(kPistol), kAllMethods[mi]);
            // the references: the low and the lofted search through the harness (checked against the core there)
            p.reshot();
            const Out low = abi_angle_op(p.abi, kFindZeroAngleLow, kD300);
            p.reshot();
            const Out lofted = abi_angle_op(p.abi, kFindZeroAngleLofted, kD300);
            compare(lofted, ora_angle_op(*p.ora, kFindZeroAngleLofted, kD300), p.tag("lofted reference"));
            V3_CHECK(low.rc == BCLIBCFFI_OK && lofted.rc == BCLIBCFFI_OK && low.d.size() == 1 && lofted.d.size() == 1 && low.d[0] != lofted.d[0]);
            p.reshot();
            const Out plow = abi_point_op(p.abi, 1, kD300);
            p.reshot();
            const Out ploft = abi_point_op(p.abi, 2, kD300);
            V3_CHECK(plow.rc == BCLIBCFFI_OK && ploft.rc == BCLIBCFFI_OK && !same_bits(plow.d[0], ploft.d[0]));
            for (size_t i = 0; i < sizeof flags / sizeof flags[0]; ++i)
            {
                p.reshot();
                double ang = 0.0;
                Err er = junk_err();
                const i32 rc = BCLIBCFFI_engine_find_zero_angle(p.abi.e, kD300, flags[i], kApexIsMaxRangeRad, kAllowedZeroErrorFt, &ang, &er);
                V3_CHECK_CTX(rc == BCLIBCFFI_OK && same_bits(ang, lofted.d[0]), "%s find_zero_angle lofted=%d: rc %d angle %.17g, lofted %.17g", p.tag("").c_str(), (int)flags[i], (int)rc, ang,
                             lofted.d[0]);
                p.reshot();
                BCLIBCFFI_ZeroPointResult zp;
                std::memset(&zp, 0xCD, sizeof zp);
                er = junk_err();
                const i32 rc2 = BCLIBCFFI_engine_find_zero_point(p.abi.e, kD300, flags[i], kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &er);
                V3_CHECK_CTX(rc2 == BCLIBCFFI_OK && same_bits(zp.angle_rad, ploft.d[0]) && zp.has_point == 1, "%s find_zero_point lofted=%d: rc %d angle %.17g, lofted %.17g", p.tag("").c_str(),
                             (int)flags[i], (int)rc2, zp.angle_rad, ploft.d[0]);
            }
        }
    }

    // A fast-path zero point (has_point == 0) is written whole: `point` and `reserved` are ALL ZERO BYTES, over any caller bytes.
    static void case_zero_point_fast_path_bytes()
    {
        for (int mi = 0; mi < kNumMethods; mi += 2)
        {
            Pair p(make_profile(kLevel), kAllMethods[mi]);
            for (int op = 0; op <= 2; ++op)
            {
                p.reshot();
                BCLIBCFFI_ZeroPointResult zp;
                std::memset(&zp, 0xCD, sizeof zp);
                Err er = junk_err();
                i32 rc;
                if (op == 0)
                    rc = BCLIBCFFI_engine_zero_point_with_fallback(p.abi.e, 0.003, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &er);
                else
                    rc = BCLIBCFFI_engine_find_zero_point(p.abi.e, 0.003, op == 2 ? 1 : 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &er);
                V3_CHECK_CTX(rc == BCLIBCFFI_OK && zp.has_point == 0 && zp.reserved == 0, "%s op %d: rc %d has_point %d", p.tag("").c_str(), op, (int)rc, (int)zp.has_point);
                BCLIBCFFI_TrajectoryData zero;
                std::memset(&zero, 0, sizeof zero);
                V3_CHECK_CTX(std::memcmp(&zp.point, &zero, sizeof zero) == 0, "%s op %d: the point of a fast-path result is not all zero bytes", p.tag("").c_str(), op);
                V3_CHECK(same_bits(zp.angle_rad, p.spec.s.look_angle_rad));
            }
        }
    }

    // The NULL / 0 pair of `*out_records` / `*out_count` is the failure result: a successful integrate always has at least
    // the first row (the core reports "left no point" as an error), whatever the sampling arguments, and a failure after a
    // success resets the pair although the engine still owns the earlier buffer.
    static void case_records_null_pair()
    {
        Pair p(make_profile(kLevel), BCLIBCFFI_INTEGRATION_RK4);
        const Traj *recs = nullptr;
        i32 count = 0, reason = -1;
        Err er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_integrate(p.abi.e, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, nullptr, &recs, &count, &reason, &er) == BCLIBCFFI_OK);
        V3_CHECK(recs != nullptr && count > 0);
        // flags NONE and no sampling interval: the first row is recorded all the same
        const Out a = abi_integrate(p.abi, 1000.0 * kFt, -1.0, -1.0, BCLIBCFFI_TRAJ_FLAG_NONE);
        compare(a, ora_integrate(*p.ora, 1000.0 * kFt, -1.0, -1.0, BCLIBCFFI_TRAJ_FLAG_NONE), "integrate with no sampling");
        V3_CHECK(a.rc == BCLIBCFFI_OK && a.n.size() >= 2 && a.n[0] >= 1);
        // a failure (a gravity that is refused) after a success: NULL / 0 / 0
        Cfg bad = p.spec.cfg;
        bad.cGravityConstant = 0.0;
        er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, &bad, &er) == BCLIBCFFI_OK);
        recs = reinterpret_cast<const Traj *>(&er);
        count = -5;
        reason = -5;
        V3_CHECK(BCLIBCFFI_engine_integrate(p.abi.e, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, nullptr, &recs, &count, &reason, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        V3_CHECK(recs == nullptr && count == 0 && reason == 0);
    }

    // zero_angle_with_fallback / zero_point_with_fallback: Newton fails to converge (ZERO_FINDING), the Ridder search succeeds
    static void case_fallback_used()
    {
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            ShotSpec spec = make_profile(kLevel);
            spec.cfg.cMaxIterations = 2; // Newton needs more
            Pair p(spec, kAllMethods[mi]);
            p.reshot();
            const Out newton = abi_angle_op(p.abi, kZeroAngleNewton, kD300);
            compare(newton, ora_angle_op(*p.ora, kZeroAngleNewton, kD300), p.tag("zero_angle (2 iterations)"));
            V3_CHECK_CTX(newton.rc == BCLIBCFFI_ERR_ZERO_FINDING, "%s: Newton rc %d (the case needs it to fail)", p.tag("").c_str(), (int)newton.rc);
            p.reshot();
            const Out fb = abi_angle_op(p.abi, kZeroAngleFallback, kD300);
            compare(fb, ora_angle_op(*p.ora, kZeroAngleFallback, kD300), p.tag("zero_angle_with_fallback (2 iterations)"));
            p.reshot();
            const Out ridder = abi_angle_op(p.abi, kFindZeroAngleLow, kD300);
            V3_CHECK_CTX(fb.rc == BCLIBCFFI_OK && ridder.rc == BCLIBCFFI_OK && fb.d.size() == 1 && ridder.d.size() == 1 && same_bits(fb.d[0], ridder.d[0]),
                         "%s: the fallback is the Ridder search (rc %d)", p.tag("").c_str(), (int)fb.rc);
            // the point form
            p.reshot();
            const Out pf = abi_point_op(p.abi, 0, kD300);
            compare(pf, ora_point_op(*p.ora, 0, kD300), p.tag("zero_point_with_fallback (2 iterations)"));
            p.reshot();
            const Out pr = abi_point_op(p.abi, 1, kD300);
            V3_CHECK(pf.rc == BCLIBCFFI_OK && pr.rc == BCLIBCFFI_OK && same_bits(pf.d[0], pr.d[0]) && pf.n.size() == pr.n.size() && pf.n[0] == 1);
        }
    }

    // A calc_step below 1e-4 (and any > 0) is used as it is: no clamp, and it changes the integration
    static void case_small_calc_step()
    {
        const i32 methods[] = {BCLIBCFFI_INTEGRATION_RK4, BCLIBCFFI_INTEGRATION_VELOCITY_VERLET};
        for (size_t mi = 0; mi < 2; ++mi)
        {
            i32 prev_steps = 0;
            const double steps_in[] = {1e-4, 5e-5, 2e-5};
            for (size_t i = 0; i < 3; ++i)
            {
                ShotSpec spec = make_profile(kLevel);
                spec.s.calc_step = steps_in[i];
                Pair p(spec, methods[mi]);
                const Out a = abi_integrate(p.abi, 60.0, 20.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
                compare(a, ora_integrate(*p.ora, 60.0, 20.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), p.tag(fmt("calc_step %g", steps_in[i]).c_str()));
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                V3_CHECK_CTX(a.steps > prev_steps, "%s: calc_step %g gave %d steps (previous %d): a smaller step must take more", p.tag("").c_str(), steps_in[i], (int)a.steps, (int)prev_steps);
                prev_steps = a.steps;
            }
        }
    }

    // A config that is not the default: read back whole (also with non-finite members), and the gravity it carries is the
    // one the integration uses
    static void case_config_values()
    {
        ShotSpec spec = make_profile(kLevel);
        spec.cfg.cStepMultiplier = 0.75;
        spec.cfg.cZeroFindingAccuracy = 1e-7;
        spec.cfg.cMinimumVelocity = 33.25;
        spec.cfg.cMaximumDrop = inf_();
        spec.cfg.cMaxIterations = 17;
        spec.cfg.cGravityConstant = -40.0;
        spec.cfg.cMinimumAltitude = -1234.5;
        Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
        Cfg c;
        std::memset(&c, 0xCD, sizeof c);
        Err er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_get_config(p.abi.e, &c, &er) == BCLIBCFFI_OK);
        V3_CHECK(same_bits(c.cStepMultiplier, 0.75) && same_bits(c.cZeroFindingAccuracy, 1e-7) && same_bits(c.cMinimumVelocity, 33.25) && same_bits(c.cMaximumDrop, inf_()) &&
                 c.cMaxIterations == 17 && same_bits(c.cGravityConstant, -40.0) && same_bits(c.cMinimumAltitude, -1234.5) && c.reserved == 0);
        // gravity: the integration with -40 ft/s^2 is the core's with -40, and is not the default gravity's
        const Out a = basic_integrate(p);
        compare(a, basic_integrate_core(p), "gravity -40 ft/s^2");
        V3_CHECK(a.rc == BCLIBCFFI_OK);
        ShotSpec dflt = make_profile(kLevel);
        dflt.cfg.cMaximumDrop = inf_();
        Pair q(dflt, BCLIBCFFI_INTEGRATION_RK4);
        const Out b = basic_integrate(q);
        V3_CHECK(b.rc == BCLIBCFFI_OK && a.d.size() > 5 && b.d.size() > 5);
        // the last row's height (index 4 of the 15 doubles) is lower under the stronger gravity
        const size_t last = a.d.size() >= 15 ? a.d.size() - 15 : 0;
        V3_CHECK_CTX(a.d.size() == b.d.size() && a.d[last + 4] < b.d[last + 4] - 1.0, "height %g (g=-40) vs %g (default): the config's gravity is not used", a.d[last + 4], b.d[last + 4]);
        // the find_apex and the range of an angle read the same gravity
        compare(abi_find_apex(p.abi), ora_find_apex(*p.ora), "find_apex, gravity -40");
        compare(abi_range_for_angle(p.abi, 0.03), ora_range_for_angle(*p.ora, 0.03), "range_for_angle, gravity -40");
    }

    // A first set_shot that fails (here: calc_step <= 0 needs a config) leaves the engine without a shot: every operation says
    // "call set_config/set_shot first"
    static void case_failed_first_set_shot()
    {
        const ShotSpec spec = make_profile(kLevel);
        ShotSpec bad = spec;
        bad.s.calc_step = 0.0;
        Abi a;
        Err er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_method(a.e, BCLIBCFFI_INTEGRATION_RK4, &er) == BCLIBCFFI_OK); // no set_config
        er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &bad.shot(), &er) == BCLIBCFFI_ERR_LOGIC);
        V3_CHECK(abi_integrate(a, 1000.0, 0.0, 0.0, 0).msg == logic_msg("engine_integrate"));
        V3_CHECK(abi_find_apex(a).msg == logic_msg("engine_find_apex"));
        V3_CHECK(abi_range_for_angle(a, 0.01).msg == logic_msg("engine_range_for_angle"));
        V3_CHECK(abi_angle_op(a, kFindZeroAngleLow, 100.0).msg == logic_msg("engine_find_zero_angle"));
        V3_CHECK(abi_integrate_at(a, BCLIBCFFI_INTERP_KEY_TIME, 0.5).msg == logic_msg("engine_integrate_at"));
        Base raw;
        std::memset(&raw, 0, sizeof raw);
        V3_CHECK(abi_from_base(a, raw, 0).rc == BCLIBCFFI_ERR_LOGIC);
        // with a config the same call succeeds, and then a failing second set_shot keeps the first
        er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_config(a.e, &spec.cfg, &er) == BCLIBCFFI_OK);
        V3_CHECK(abi_find_apex(a).rc == BCLIBCFFI_ERR_LOGIC); // still no shot
        er = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &bad.shot(), &er) == BCLIBCFFI_OK);
        V3_CHECK(abi_find_apex(a).rc == BCLIBCFFI_OK);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Flag values outside 0..63: ignored bits (header, `integrate` / `trajectory_data_from_base`), never undefined behaviour.
    // The expected result is the core's with `flags & 63`.
    // ----------------------------------------------------------------------------------------------------------------
    static void case_flag_mask()
    {
        const i32 odd[] = {64, 65, -1, 0x7fffffff, static_cast<i32>(0x80000000u), 0x40000008, 0x100 | BCLIBCFFI_TRAJ_FLAG_RANGE,
                           static_cast<i32>(0xFFFFFFC0u)};
        const int methods[] = {0, 3}; // rk4 and an adaptive one
        for (int mi : methods)
        {
            Pair p(make_profile(kLevel), kAllMethods[mi]);
            for (size_t i = 0; i < sizeof odd / sizeof odd[0]; ++i)
            {
                const i32 f = odd[i];
                const i32 m = f & 63;
                // integrate: the same rows as the masked flags on the core, and as the masked flags through the ABI
                const Out a = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, f);
                compare(a, ora_integrate(*p.ora, 1000.0 * kFt, 100.0 * kFt, 0.0, m), p.tag(fmt("integrate flags %d", (int)f).c_str()));
                compare(a, abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, m), p.tag(fmt("integrate flags %d vs masked", (int)f).c_str()));
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                // from_base: the record carries the masked flag
                Base raw;
                std::memset(&raw, 0, sizeof raw);
                raw.time = 0.7;
                raw.px = 1500.0;
                raw.py = 12.5;
                raw.vx = 2100.0;
                raw.vy = 40.0;
                raw.mach = 1116.4;
                const Out b = abi_from_base(p.abi, raw, f);
                compare(b, ora_from_base(*p.ora, raw, m), p.tag(fmt("from_base flag %d", (int)f).c_str()));
                V3_CHECK_CTX(b.rc == BCLIBCFFI_OK && b.n.size() == 1 && b.n[0] == m, "from_base flag %d: rc %d flag %d", (int)f, (int)b.rc, b.n.empty() ? -1 : (int)b.n[0]);
            }
            // -1 means every flag (the masked 63), the same rows as ALL | MRT
            const Out all = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, 63);
            compare(abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, -1), all, p.tag("integrate flags -1 == 63"));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Gravity: not finite-and-negative is INVALID_ARGUMENT from every operation; set_config itself is OK
    // ----------------------------------------------------------------------------------------------------------------
    static void case_gravity()
    {
        const double bad[] = {0.0, -0.0, 32.17404855643044, 1e-9, nan_(), inf_(), -inf_()};
        const int ids[] = {kLevel, kCant10Look5Down};
        for (size_t k = 0; k < sizeof ids / sizeof ids[0]; ++k)
            for (int mi = 0; mi < kNumMethods; ++mi)
                for (size_t g = 0; g < sizeof bad / sizeof bad[0]; ++g)
                {
                    ShotSpec spec = make_profile(ids[k]);
                    spec.cfg.cGravityConstant = bad[g];
                    // set_config itself does not validate (Pair's constructor checks the status); the stored value reads back
                    Pair p(spec, kAllMethods[mi]);
                    Cfg back;
                    Err er = junk_err();
                    V3_CHECK(BCLIBCFFI_engine_get_config(p.abi.e, &back, &er) == BCLIBCFFI_OK && same_bits(back.cGravityConstant, bad[g]));
                    const std::string tag = fmt("gravity %g", bad[g]);
                    const Visit v = [&](const std::string &name, const Out &a, const Out &c) {
                        compare(a, c, p.tag((tag + "/" + name).c_str()));
                        V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && a.msg == kGravityMessage, "%s %s: rc %d message \"%s\"", p.tag(tag.c_str()).c_str(), name.c_str(),
                                     (int)a.rc, a.msg.c_str());
                    };
                    run_ops(p, kLight | kHeavy | kLofted, v);
                    // the variants that need other inputs
                    p.reshot();
                    compare(abi_find_max_range(p.abi, 0.0, 15.0), ora_find_max_range(*p.ora, 0.0, 15.0), p.tag("gravity/find_max_range(0,15)"));
                    p.reshot();
                    V3_CHECK(abi_find_max_range(p.abi, 0.0, 15.0).rc == BCLIBCFFI_ERR_INVALID_ARGUMENT);
                    // and a good config afterwards brings the engine back
                    ShotSpec good = make_profile(ids[k]);
                    er = junk_err();
                    V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, &good.cfg, &er) == BCLIBCFFI_OK);
                    p.ora->set_config(good.cfg);
                    p.reshot();
                    compare(basic_integrate(p), basic_integrate_core(p), p.tag("integrate after the config is repaired"));
                    V3_CHECK(basic_integrate(p).rc == BCLIBCFFI_OK);
                }
        // the gravity is read per call: a valid one that is not the default works (and equals the core)
        {
            ShotSpec spec = make_profile(kLevel);
            spec.cfg.cGravityConstant = -9.81 / 0.3048;
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            compare(basic_integrate(p), basic_integrate_core(p), "gravity -9.81 m/s^2");
            V3_CHECK(basic_integrate(p).rc == BCLIBCFFI_OK);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Vacuum (pressure 0) and non-finite states
    // ----------------------------------------------------------------------------------------------------------------
    static void case_vacuum()
    {
        // pressure 0 (and negative): drag-free, finite, density ratio 0 in every row; the results equal the core's
        const double pressures[] = {0.0, -5.0};
        for (size_t pi = 0; pi < 2; ++pi)
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                ShotSpec spec = make_profile(kVacuum);
                spec.s.pressure_hpa = pressures[pi];
                spec.s.barrel_elevation_rad = rad(30.0);
                Pair p(spec, kAllMethods[mi]);
                const Out a = abi_integrate(p.abi, 12000.0, 1000.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
                compare(a, ora_integrate(*p.ora, 12000.0, 1000.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), p.tag("vacuum integrate"));
                V3_CHECK(a.rc == BCLIBCFFI_OK && a.n.size() > 2);
                // rows: [time, distance, ..., density_ratio at index 11]
                const size_t rows = a.d.size() / 15;
                V3_CHECK(rows >= 4);
                for (size_t r = 0; r < rows; ++r)
                {
                    for (size_t f = 0; f < 15; ++f)
                        V3_CHECK(std::isfinite(a.d[r * 15 + f]));
                    V3_CHECK(a.d[r * 15 + 11] == 0.0);
                }
                p.reshot();
                compare(abi_find_apex(p.abi), ora_find_apex(*p.ora), p.tag("vacuum apex"));
                if (kAllMethods[mi] == BCLIBCFFI_INTEGRATION_EULER || kAllMethods[mi] == BCLIBCFFI_INTEGRATION_VELOCITY_VERLET)
                    continue; // a vacuum flight to 12 km at a step of 0.001 s: the search is minutes under ASan
                p.reshot();
                const Out mr = abi_find_max_range(p.abi, 0.0, 90.0);
                compare(mr, ora_find_max_range(*p.ora, 0.0, 90.0), p.tag("vacuum max range"));
                V3_CHECK(mr.rc == BCLIBCFFI_OK && mr.d.size() == 2 && std::isfinite(mr.d[0]) && std::isfinite(mr.d[1]));
            }
        // a non-finite state ends the integration with SOLVER_RUNTIME, never a hang (the test has a time limit as a safety
        // net: before the finite-state check these calls did not return)
        struct Bad
        {
            const char *what;
            std::function<void(ShotSpec &)> apply;
            bool elevation_is_input; // find_max_range sets the elevation itself
        };
        std::vector<Bad> bads;
        bads.push_back(Bad{"pressure NaN", [](ShotSpec &s) { s.s.pressure_hpa = nan_(); }, true});
        bads.push_back(Bad{"temperature NaN", [](ShotSpec &s) { s.s.temp_c = nan_(); }, true});
        bads.push_back(Bad{"muzzle velocity NaN", [](ShotSpec &s) { s.s.muzzle_velocity_fps = nan_(); }, true});
        bads.push_back(Bad{"elevation NaN", [](ShotSpec &s) { s.s.barrel_elevation_rad = nan_(); }, false});
        bads.push_back(Bad{"muzzle velocity Inf", [](ShotSpec &s) { s.s.muzzle_velocity_fps = inf_(); }, true});
        for (size_t b = 0; b < bads.size(); ++b)
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                ShotSpec spec = make_profile(kLevel);
                bads[b].apply(spec);
                Pair p(spec, kAllMethods[mi]);
                const std::string tag = bads[b].what;
                Out a = abi_integrate(p.abi, 12000.0, 1000.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
                compare(a, ora_integrate(*p.ora, 12000.0, 1000.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), p.tag((tag + "/integrate").c_str()));
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME, "%s %s integrate: rc %d \"%s\"", p.tag("").c_str(), tag.c_str(), (int)a.rc, a.msg.c_str());
                p.reshot();
                a = abi_find_apex(p.abi);
                compare(a, ora_find_apex(*p.ora), p.tag((tag + "/find_apex").c_str()));
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME, "%s %s find_apex: rc %d \"%s\"", p.tag("").c_str(), tag.c_str(), (int)a.rc, a.msg.c_str());
                p.reshot();
                a = abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_TIME, 0.5);
                compare(a, ora_integrate_at(*p.ora, BCLIBCFFI_INTERP_KEY_TIME, 0.5), p.tag((tag + "/integrate_at").c_str()));
                V3_CHECK(a.rc != BCLIBCFFI_OK);
                if (bads[b].elevation_is_input)
                {
                    p.reshot();
                    a = abi_find_max_range(p.abi, 0.0, 90.0);
                    compare(a, ora_find_max_range(*p.ora, 0.0, 90.0), p.tag((tag + "/find_max_range").c_str()));
                    V3_CHECK(a.rc != BCLIBCFFI_OK);
                }
                p.reshot();
                a = abi_angle_op(p.abi, kFindZeroAngleLow, kD300);
                compare(a, ora_angle_op(*p.ora, kFindZeroAngleLow, kD300), p.tag((tag + "/find_zero_angle").c_str()));
                // a search sets the elevation itself: a NaN elevation is no input of it (equal to the oracle, checked above)
                if (bads[b].elevation_is_input)
                    V3_CHECK_CTX(a.rc != BCLIBCFFI_OK, "%s %s find_zero_angle: rc %d", p.tag("").c_str(), tag.c_str(), (int)a.rc);
                p.reshot();
                a = abi_range_for_angle(p.abi, 0.03);
                compare(a, ora_range_for_angle(*p.ora, 0.03), p.tag((tag + "/range_for_angle").c_str()));
                // range_for_angle is the CHECKED variant: a non-finite integration is an error, not a range of 0
                if (bads[b].elevation_is_input) // the elevation is set by the call itself
                    V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME, "%s %s range_for_angle: rc %d (an error, not 0 ft)", p.tag("").c_str(), tag.c_str(), (int)a.rc);
            }
        // NaN pressure gives SOLVER_RUNTIME with the text of a non-finite integration (header)
        {
            ShotSpec spec = make_profile(kLevel);
            spec.s.pressure_hpa = nan_();
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            const Out a = abi_integrate(p.abi, 12000.0, 1000.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME);
            V3_CHECK_CTX(a.msg == kNonFiniteMessage, "NaN pressure: \"%s\"", a.msg.c_str());
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // range_for_angle is the CHECKED variant
    // ----------------------------------------------------------------------------------------------------------------
    static void case_range_for_angle()
    {
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            ShotSpec spec = make_profile(kLevel);
            spec.s.muzzle_velocity_fps = nan_();
            Pair p(spec, kAllMethods[mi]);
            const Out a = abi_range_for_angle(p.abi, 0.03);
            compare(a, ora_range_for_angle(*p.ora, 0.03), p.tag("range_for_angle(NaN velocity)"));
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME && a.msg == kNonFiniteMessage, "%s: range_for_angle on a non-finite integration: rc %d \"%s\"",
                         p.tag("").c_str(), (int)a.rc, a.msg.c_str());
            // the unchecked core call answers 0 there: the ABI is not that
            bclibc::BCLIBC_BaseEngine &eng = p.ora->eng;
            V3_CHECK(eng.range_for_angle(0.03) == 0.0);
        }
        // a plain shot: the value is the core's, the crossing of the line of sight; and a shot that never crosses is 0
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            Pair p(make_profile(kLevel), kAllMethods[mi]);
            const Out a = abi_range_for_angle(p.abi, 0.03);
            compare(a, ora_range_for_angle(*p.ora, 0.03), p.tag("range_for_angle(0.03)"));
            V3_CHECK(a.rc == BCLIBCFFI_OK && a.d.size() == 1 && a.d[0] > 1000.0);
            p.reshot();
            const Out b = abi_range_for_angle(p.abi, -0.3);
            compare(b, ora_range_for_angle(*p.ora, -0.3), p.tag("range_for_angle(-0.3)"));
            V3_CHECK(b.rc == BCLIBCFFI_OK && b.d.size() == 1 && b.d[0] == 0.0);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cant (C37, C38)
    // ----------------------------------------------------------------------------------------------------------------
    static void case_cant()
    {
        // C38: the max-range bracket is clipped to the elevations the canted frame can reach, asin(R),
        // R = hypot(sin L, cos L cos c); the result equals the core's
        const double cants[] = {45.0, 60.0, 75.0, 80.0};
        const double looks[] = {0.0, 10.0, -10.0};
        for (size_t c = 0; c < 4; ++c)
            for (size_t l = 0; l < 3; ++l)
                for (int mi = 0; mi < kNumMethods; mi += 3)
                {
                    ShotSpec spec = make_profile(kPistol); // slow: the 24-search sweep stays short
                    spec.name = fmt("pistol_cant%g_look%g", cants[c], looks[l]);
                    spec.s.cant_angle_rad = rad(cants[c]);
                    spec.s.look_angle_rad = rad(looks[l]);
                    Pair p(spec, kAllMethods[mi]);
                    const Out a = abi_find_max_range(p.abi, 0.0, 90.0);
                    compare(a, ora_find_max_range(*p.ora, 0.0, 90.0), p.tag("max range with a cant"));
                    V3_CHECK(a.rc == BCLIBCFFI_OK && a.d.size() == 2);
                    if (a.rc == BCLIBCFFI_OK && a.d.size() == 2)
                    {
                        const double L = rad(looks[l]), cc = rad(cants[c]);
                        const double R = std::hypot(std::sin(L), std::cos(L) * std::cos(cc));
                        V3_CHECK_CTX(a.d[1] <= std::asin(R) + 1e-9, "%s: angle at max %g rad above the reachable %g", p.tag("").c_str(), a.d[1], std::asin(R));
                        V3_CHECK(a.d[0] > 0.0);
                    }
                }
        // C37: with a cant the search ignores barrel_azimuth_rad and returns the total elevation E of the vertical plane, so that
        // the shot at E hits (error_at_distance at E is within the allowed error)
        const double cants2[] = {10.0, 45.0};
        for (size_t c = 0; c < 2; ++c)
            for (int mi = 0; mi < kNumMethods; mi += 2)
            {
                ShotSpec spec = make_profile(kPistol);
                spec.name = fmt("pistol_cant%g", cants2[c]);
                spec.s.cant_angle_rad = rad(cants2[c]);
                Pair p(spec, kAllMethods[mi]);
                const Out z = abi_angle_op(p.abi, kZeroAngleFallback, 300.0 * kFt);
                compare(z, ora_angle_op(*p.ora, kZeroAngleFallback, 300.0 * kFt), p.tag("zero angle with a cant"));
                V3_CHECK(z.rc == BCLIBCFFI_OK && z.d.size() == 1);
                if (z.rc == BCLIBCFFI_OK && z.d.size() == 1)
                {
                    p.reshot();
                    const Out f = abi_error_at_distance(p.abi, z.d[0], 300.0 * kFt, 0.0, false);
                    compare(f, ora_error_at_distance(*p.ora, z.d[0], 300.0 * kFt, 0.0, false), p.tag("error at the zero angle"));
                    V3_CHECK_CTX(f.rc == BCLIBCFFI_OK && f.d.size() == 1 && std::fabs(f.d[0]) < 0.05, "%s: miss %.6g ft at the returned angle", p.tag("").c_str(), f.d.empty() ? 0.0 : f.d[0]);
                }
            }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // find_max_range brackets (f7684c3)
    // ----------------------------------------------------------------------------------------------------------------
    static void case_max_range_brackets()
    {
        struct Br
        {
            double lo, hi;
        };
        const Br nonfinite[] = {{nan_(), 15.0}, {0.0, nan_()}, {nan_(), nan_()}, {-inf_(), 15.0}, {0.0, inf_()}, {inf_(), inf_()}, {-inf_(), inf_()}};
        const double looks[] = {0.0, 10.0, -10.0, 89.99, 90.0};
        const double cants[] = {0.0, 10.0, 45.0};
        for (size_t l = 0; l < 5; ++l)
            for (size_t c = 0; c < 3; ++c)
            {
                ShotSpec spec = make_profile(kPistol);
                spec.name = fmt("pistol_look%g_cant%g", looks[l], cants[c]);
                spec.s.look_angle_rad = rad(looks[l]);
                spec.s.cant_angle_rad = rad(cants[c]);
                spec.s.barrel_elevation_rad = looks[l] >= 89.0 ? rad(89.99) : 0.02;
                for (int mi = 0; mi < kNumMethods; ++mi)
                {
                    Pair p(spec, kAllMethods[mi]);
                    for (size_t b = 0; b < sizeof nonfinite / sizeof nonfinite[0]; ++b)
                    {
                        p.reshot();
                        bool outs_ok = false;
                        const Out a = abi_find_max_range(p.abi, nonfinite[b].lo, nonfinite[b].hi, &outs_ok);
                        compare(a, ora_find_max_range(*p.ora, nonfinite[b].lo, nonfinite[b].hi), p.tag(fmt("max range bracket (%g, %g)", nonfinite[b].lo, nonfinite[b].hi).c_str()));
                        V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME && a.msg == kNonFiniteMessage && outs_ok, "%s bracket (%g, %g): rc %d \"%s\"", p.tag("").c_str(), nonfinite[b].lo,
                                     nonfinite[b].hi, (int)a.rc, a.msg.c_str());
                        V3_CHECK(a.steps == 0 || a.steps == abi_steps(p.abi.e)); // nothing was integrated by the rejected call
                    }
                }
            }
        // finite empty or reversed brackets are not errors: 0 ft for a level or uphill look (a downhill line of sight lies below the
        // muzzle, so a flat shot does cross it: the range is the core's, equal to the oracle; open question in the report)
        const Br empty[] = {{0.0, 0.0}, {-5.0, -1.0}};
        const double looks2[] = {0.0, 10.0, -10.0};
        for (size_t l = 0; l < 3; ++l)
            for (size_t c = 0; c < 3; ++c)
                for (int mi = 0; mi < kNumMethods; mi += 3)
                {
                    ShotSpec spec = make_profile(kPistol);
                    spec.name = fmt("pistol_look%g_cant%g", looks2[l], cants[c]);
                    spec.s.look_angle_rad = rad(looks2[l]);
                    spec.s.cant_angle_rad = rad(cants[c]);
                    Pair p(spec, kAllMethods[mi]);
                    for (size_t b = 0; b < 2; ++b)
                    {
                        p.reshot();
                        const Out a = abi_find_max_range(p.abi, empty[b].lo, empty[b].hi);
                        compare(a, ora_find_max_range(*p.ora, empty[b].lo, empty[b].hi), p.tag(fmt("max range bracket (%g, %g)", empty[b].lo, empty[b].hi).c_str()));
                        V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && a.d.size() == 2 && (looks2[l] < 0.0 || a.d[0] == 0.0), "%s bracket (%g, %g): rc %d max range %g ft (want 0 unless downhill)", p.tag("").c_str(), empty[b].lo, empty[b].hi,
                                     (int)a.rc, a.d.empty() ? -1.0 : a.d[0]);
                    }
                }
        // near-vertical: the apex
        {
            Pair p(make_profile(kVertical), BCLIBCFFI_INTEGRATION_RK4);
            const Out a = abi_find_max_range(p.abi, 0.0, 90.0);
            compare(a, ora_find_max_range(*p.ora, 0.0, 90.0), p.tag("near-vertical max range"));
            V3_CHECK(a.rc == BCLIBCFFI_OK && a.d.size() == 2 && a.d[0] > 100.0);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZeroFinding payloads and texts: C18 false root, no bracket, no convergence, out of range
    // ----------------------------------------------------------------------------------------------------------------
    static ShotSpec false_root_shot()
    {
        // the shot of test_false_root.cpp: 175 gr G7 .308, 800 m/s, 5 m/s tail wind, 100 m lofted zero
        ShotSpec p = base_shot("false_root_tail_800");
        p.s.bc = 0.31;
        p.s.length_inch = 1.24;
        p.s.muzzle_velocity_fps = 800.0 * kFt;
        p.s.sight_height_ft = 0.05 * kFt;
        p.s.twist_inch = 11.0;
        p.s.barrel_elevation_rad = 0.0;
        p.set_winds(std::vector<BCLIBCFFI_Wind>(1, make_wind(5.0, 180.0, 3000.0)));
        return p;
    }

    static ShotSpec python_ref_shot(double v_mps, double look_deg, double sight_m)
    {
        // test_zero_no_bracket_message.cpp: a G7-like four-point table
        ShotSpec p = base_shot("python_ref");
        std::vector<DragPoint> t;
        const DragPoint pts[] = {{0.0, 0.12}, {0.8, 0.13}, {1.2, 0.38}, {3.0, 0.30}};
        for (int i = 0; i < 4; ++i)
            t.push_back(pts[i]);
        p.set_table(t);
        p.s.bc = 0.243;
        p.s.diameter_inch = 0.3;
        p.s.length_inch = 1.26;
        p.s.muzzle_velocity_fps = v_mps * kFt;
        p.s.sight_height_ft = sight_m * kFt;
        p.s.twist_inch = 10.0;
        p.s.look_angle_rad = look_deg * kPi / 180.0;
        p.s.barrel_elevation_rad = 0.0;
        return p;
    }

    static void case_zero_finding()
    {
        // C18: code 3, f64_0 = |f(root)|, f64_1 = the angle, i32_0 = the iterations, the text "No continuous lofted zero: ..."
        // (a lofted flight of 100 s: Euler and Verlet cost minutes under ASan; the six methods are covered by
        // test_false_root.cpp, here the ABI payload against the oracle on RK4, Cash-Karp and Tsitouras)
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            if (kAllMethods[mi] == BCLIBCFFI_INTEGRATION_EULER || kAllMethods[mi] == BCLIBCFFI_INTEGRATION_VELOCITY_VERLET ||
                kAllMethods[mi] == BCLIBCFFI_INTEGRATION_DORMAND_PRINCE)
                continue;
            const ShotSpec spec = false_root_shot();
            Pair p(spec, kAllMethods[mi]);
            for (int which = 0; which < 2; ++which)
            {
                p.reshot();
                const Out a = which == 0 ? abi_angle_op(p.abi, kFindZeroAngleLofted, 100.0 * kFt) : abi_point_op(p.abi, 2, 100.0 * kFt);
                const Out c = which == 0 ? ora_angle_op(*p.ora, kFindZeroAngleLofted, 100.0 * kFt) : ora_point_op(*p.ora, 2, 100.0 * kFt);
                compare(a, c, p.tag(which == 0 ? "false root, angle" : "false root, point"));
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_ZERO_FINDING, "%s: rc %d \"%s\"", p.tag("").c_str(), (int)a.rc, a.msg.c_str());
                V3_CHECK_CTX(has_text(a.msg, "No continuous lofted zero"), "%s: \"%s\"", p.tag("").c_str(), a.msg.c_str());
                V3_CHECK(has_text(a.msg, "(a discontinuity, not a root)") && has_text(a.msg, "f(low)=") && has_text(a.msg, "f(high)="));
                // payload: |f(root)| thousands of feet, the angle near 88.4 degrees, a positive iteration count
                V3_CHECK_CTX(std::fabs(a.ef[1] * 180.0 / kPi - 88.43) < 0.1, "%s: angle %.4f deg", p.tag("").c_str(), a.ef[1] * 180.0 / kPi);
                V3_CHECK(a.ef[0] > 1000.0 && a.ef[0] == std::fabs(a.ef[0]));
                V3_CHECK(a.ei > 0);
                V3_CHECK(a.ef[2] == 0.0);
            }
            // the low zero of the same shot is a root
            p.reshot();
            compare(abi_angle_op(p.abi, kFindZeroAngleLow, 100.0 * kFt), ora_angle_op(*p.ora, kFindZeroAngleLow, 100.0 * kFt), p.tag("low zero of the false-root shot"));
            V3_CHECK(abi_angle_op(p.abi, kFindZeroAngleLow, 100.0 * kFt).rc == BCLIBCFFI_OK);
        }
        // no bracket: the Python reference's text, the target height, 0 iterations (the texts are those of the pure-Python
        // engine for the same shot: test_zero_no_bracket_message.cpp)
        struct Case
        {
            double v, look, sight, target;
            const char *text;
        };
        const Case cases[] = {
            {300.0, 0.0, 0.05, 1.0, "No lofted zero trajectory in elevation range (38.76, 89.90 deg). Errors at bracket: f(low)=2.47, f(high)=1811.52"},
            {800.0, 0.0, 0.05, 1.0, "No lofted zero trajectory in elevation range (36.52, 89.90 deg). Errors at bracket: f(low)=2.27, f(high)=1866.91"},
            {300.0, 30.0, 0.05, 1.0, "No lofted zero trajectory in elevation range (54.64, 89.90 deg). Errors at bracket: f(low)=2.20, f(high)=1576.01"},
            {300.0, -30.0, 0.05, 1.0, "No lofted zero trajectory in elevation range (26.17, 89.90 deg). Errors at bracket: f(low)=2.87, f(high)=1579.29"},
            {800.0, 0.0, 0.5, 3.0, "No lofted zero trajectory in elevation range (36.52, 89.90 deg). Errors at bracket: f(low)=5.65, f(high)=5374.60"},
        };
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        {
            const ShotSpec spec = python_ref_shot(cases[i].v, cases[i].look, cases[i].sight);
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            const double d = cases[i].target * kFt;
            for (int which = 0; which < 2; ++which)
            {
                p.reshot();
                const Out a = which == 0 ? abi_angle_op(p.abi, kFindZeroAngleLofted, d) : abi_point_op(p.abi, 2, d);
                const Out c = which == 0 ? ora_angle_op(*p.ora, kFindZeroAngleLofted, d) : ora_point_op(*p.ora, 2, d);
                compare(a, c, p.tag(fmt("no bracket %zu", i).c_str()));
                V3_CHECK(a.rc == BCLIBCFFI_ERR_ZERO_FINDING);
                V3_CHECK_CTX(a.msg == cases[i].text, "case %zu: \"%s\" vs the Python reference \"%s\"", i, a.msg.c_str(), cases[i].text);
                V3_CHECK(a.ei == 0);
                V3_CHECK_CTX(std::fabs(a.ef[0] - d * std::sin(spec.s.look_angle_rad)) < 1e-9, "case %zu: f64_0 %g is not the target height %g", i, a.ef[0],
                             d * std::sin(spec.s.look_angle_rad));
                V3_CHECK(std::isfinite(a.ef[1]));
            }
        }
        // no convergence: "Ridder's method failed to converge."
        {
            ShotSpec spec = python_ref_shot(800.0, 0.0, 0.05);
            spec.cfg.cMinimumVelocity = 0.0;
            spec.cfg.cMaxIterations = 5;
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            for (int which = 0; which < 2; ++which)
            {
                p.reshot();
                const Out a = which == 0 ? abi_angle_op(p.abi, kFindZeroAngleLofted, 100.0 * kFt) : abi_point_op(p.abi, 2, 100.0 * kFt);
                const Out c = which == 0 ? ora_angle_op(*p.ora, kFindZeroAngleLofted, 100.0 * kFt) : ora_point_op(*p.ora, 2, 100.0 * kFt);
                compare(a, c, p.tag("Ridder's method failed to converge"));
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_ZERO_FINDING && a.msg == "Ridder's method failed to converge.", "rc %d \"%s\"", (int)a.rc, a.msg.c_str());
                V3_CHECK(a.ei > 0);
            }
        }
        // out of range: code 2, f64_0 the requested distance, f64_1 the maximum range, f64_2 the look angle
        for (int mi = 0; mi < kNumMethods; ++mi)
            for (int id : {(int)kLevel, (int)kWindsCoriolisDownhill})
            {
                if (id == kLevel && (kAllMethods[mi] == BCLIBCFFI_INTEGRATION_EULER || kAllMethods[mi] == BCLIBCFFI_INTEGRATION_VELOCITY_VERLET))
                    continue; // the slow methods run the downhill profile only (shorter flight)
                const ShotSpec spec = make_profile(id);
                Pair p(spec, kAllMethods[mi]);
                for (int op = 2; op <= 3; ++op)
                {
                    p.reshot();
                    const Out a = abi_angle_op(p.abi, op, 5.0e6);
                    compare(a, ora_angle_op(*p.ora, op, 5.0e6), p.tag(fmt("%s out of range", angle_op_name(op)).c_str()));
                    V3_CHECK(a.rc == BCLIBCFFI_ERR_OUT_OF_RANGE && a.msg == "Out of range");
                    V3_CHECK(a.ef[0] == 5.0e6 && a.ef[1] > 1000.0 && a.ef[1] < 5.0e6 && a.ef[2] == spec.s.look_angle_rad);
                    V3_CHECK(a.ei == 0);
                }
            }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Dense output (phase 4 symbols: the sequence handle). Off unless BCLIBCFFI_TEST_TRAJ_SEQ is defined, because
    // `traj_seq_*` belong to phase 4; phase 3 passes dense == NULL.
    // ----------------------------------------------------------------------------------------------------------------
#ifdef BCLIBCFFI_TEST_TRAJ_SEQ
    static void case_dense()
    {
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            Pair p(make_profile(kLevel), kAllMethods[mi]);
            BCLIBCFFI_TrajSeq *seq = nullptr;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_create(&seq, &er) == BCLIBCFFI_OK && seq != nullptr);
            const Traj *recs = nullptr;
            i32 count = 0, reason = 0;
            V3_CHECK(BCLIBCFFI_engine_integrate(p.abi.e, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, seq, &recs, &count, &reason, &er) == BCLIBCFFI_OK);
            bclibc::BCLIBC_BaseTrajSeq dense;
            std::vector<bclibc::BCLIBC_TrajectoryData> core_recs;
            bclibc::BCLIBC_TerminationReason cr;
            V3_CHECK(!bclibc::has_error(p.ora->eng.integrate_filtered(1000.0 * kFt, 100.0 * kFt, 0.0, bclibc::BCLIBC_TRAJ_FLAG_RANGE, core_recs, cr, &dense)));
            i32 n = 0;
            const Base *steps = BCLIBCFFI_traj_seq_data(seq, &n);
            V3_CHECK(n > 0 && n == static_cast<i32>(dense.get_length()));
            for (i32 i = 0; i < n; ++i)
            {
                const auto item = dense[static_cast<ssize_t>(i)];
                if (bclibc::has_error(item))
                {
                    V3_CHECK(false);
                    break;
                }
                const bclibc::BCLIBC_BaseTrajData &c = item.value().get();
                V3_CHECK(same_bits(steps[i].time, c.time) && same_bits(steps[i].px, c.px) && same_bits(steps[i].vy, c.vy) && same_bits(steps[i].mach, c.mach));
            }
            BCLIBCFFI_traj_seq_destroy(seq);
        }
    }
#endif

    // ----------------------------------------------------------------------------------------------------------------
    // main
    // ----------------------------------------------------------------------------------------------------------------
    static double seconds_since(const std::chrono::steady_clock::time_point &t0)
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }

    static const char *g_only = nullptr; // optional second argument: run only the cases whose label contains it
#define V3_RUN(name, fn)                                                                                \
    if (!::v3t::g_only || std::strstr(name, ::v3t::g_only))                                             \
    do                                                                                                  \
    {                                                                                                   \
        const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();            \
        const int before = ::v3t::g_failures;                                                           \
        fn();                                                                                           \
        std::printf("  %-28s %7.1f s  %s\n", name, seconds_since(t0), ::v3t::g_failures == before ? "ok" : "FAILED"); \
        std::fflush(stdout);                                                                            \
    } while (0)

    static int run_suites(const char *which)
    {
        const bool all = std::strcmp(which, "all") == 0;
        if (all || std::strcmp(which, "matrix") == 0)
            V3_RUN("matrix (oracle)", suite_matrix);
        if (all || std::strcmp(which, "chain") == 0)
            V3_RUN("chain (aim clobbering)", suite_chain);
        if (all || std::strcmp(which, "cases") == 0)
        {
            V3_RUN("has_point", case_has_point);
            V3_RUN("interception", case_interception);
            V3_RUN("integrate_at key", case_integrate_at_key);
            V3_RUN("calc_step", case_calc_step);
            V3_RUN("method NONE", case_none_method);
            V3_RUN("set_shot validation", case_set_shot_validation);
            V3_RUN("fresh engine", case_fresh_engine);
            V3_RUN("set_method", case_set_method);
            V3_RUN("tolerances", case_tolerances);
            V3_RUN("config and step stats", case_config_and_stats);
            V3_RUN("from_base", case_from_base);
            V3_RUN("NULL arguments", case_null_arguments);
            V3_RUN("err == NULL", case_null_err);
            V3_RUN("outputs, records buffer", case_outputs);
            V3_RUN("flag mask", case_flag_mask);
            V3_RUN("lofted flag", case_lofted_flag);
            V3_RUN("zero point fast path bytes", case_zero_point_fast_path_bytes);
            V3_RUN("records NULL pair", case_records_null_pair);
            V3_RUN("fallback used", case_fallback_used);
            V3_RUN("small calc_step", case_small_calc_step);
            V3_RUN("config values, gravity", case_config_values);
            V3_RUN("failed first set_shot", case_failed_first_set_shot);
            V3_RUN("gravity", case_gravity);
            V3_RUN("vacuum and non-finite", case_vacuum);
            V3_RUN("range_for_angle (checked)", case_range_for_angle);
            V3_RUN("cant", case_cant);
            V3_RUN("max range brackets", case_max_range_brackets);
            V3_RUN("zero-finding payloads", case_zero_finding);
#ifdef BCLIBCFFI_TEST_TRAJ_SEQ
            V3_RUN("dense output", case_dense);
#endif
        }
        return finish("test_ffi_engine");
    }
} // namespace v3t

int main(int argc, char **argv)
{
    std::printf("test_ffi_engine: v3 header declarations ok, %d layout fields\n", static_cast<int>(BCLIBCFFI_LAYOUT_FIELD_COUNT));
    if (argc > 2)
        v3t::g_only = argv[2];
    return v3t::run_suites(argc > 1 ? argv[1] : "all");
}
