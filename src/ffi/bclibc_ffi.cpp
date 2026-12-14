// The bclibc C ABI (ABI v3), the implementation of include/bclibc/ffi/bclibc_ffi.h.
//
// The layout table, the engine descriptor (lifecycle, state and the 12 operations, each a one-to-one call of the core
// BCLIBC_BaseEngine method behind the opaque BCLIBCFFI_Engine), the dense trajectory, the span functions and the stateless
// helpers: the 45 exported functions of the header.
#include "bclibc/ffi/bclibc_ffi.h"
#include "bclibc_ffi_detail.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "bclibc/base_types.hpp"
#include "bclibc/cash_karp.hpp"
#include "bclibc/dormand_prince.hpp"
#include "bclibc/embedded_rk45.hpp"
#include "bclibc/engine.hpp"
#include "bclibc/euler.hpp"
#include "bclibc/exceptions.hpp"
#include "bclibc/rk4.hpp"
#include "bclibc/traj_data.hpp"
#include "bclibc/tsitouras.hpp"
#include "bclibc/velocity_verlet.hpp"
// BCLIBC_VERSION comes from the file that CMake generates (version.h.in). A consumer that compiles this unit into its own
// module without CMake (a Python extension, for one) may not have it: the string is then the ABI version of the header,
// which is what `BCLIBCFFI_get_version` promises to start with from the v3.0.0 tag on.
#if defined(__has_include)
#if __has_include("bclibc/version.h")
#include "bclibc/version.h"
#endif
#endif
#ifndef BCLIBC_VERSION
#define BCLIBC_STR_(x) #x
#define BCLIBC_STR(x) BCLIBC_STR_(x)
#define BCLIBC_VERSION                                                                                        \
    BCLIBC_STR(BCLIBCFFI_ABI_VERSION_MAJOR) "." BCLIBC_STR(BCLIBCFFI_ABI_VERSION_MINOR) "." BCLIBC_STR(BCLIBCFFI_ABI_VERSION_PATCH)
#endif

namespace
{
    // The table of BCLIBCFFI_get_layout: sizeof, then the offsetof of every member in declaration order, struct by
    // struct, in the order of the plan's section 1.4. The header documents it; test_ffi_layout.c re-derives it with
    // offsetof() in its own file and compares.
#define BCLIBC_LAYOUT_SIZE(T) static_cast<int32_t>(sizeof(T)),
#define BCLIBC_LAYOUT_OFF(T, m) static_cast<int32_t>(offsetof(T, m)),

    constexpr int32_t kLayout[] = {
        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_BaseTrajData)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, time)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, px)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, py)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, pz)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, vx)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, vy)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, vz)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, mach)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_TrajectoryData)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, time)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, distance_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, velocity_fps)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, mach)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, height_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, slant_height_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, drop_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, windage_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, windage_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, slant_distance_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, density_ratio)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, drag)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, energy_ft_lb)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, ogw_lb)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, flag)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, reserved)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Error)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, code)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, reserved0)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, message)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, f64_0)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, f64_1)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, f64_2)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, i32_0)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, reserved1)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, raw_data)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, full_data)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Config)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cStepMultiplier)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cZeroFindingAccuracy)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMinimumVelocity)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMaximumDrop)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMaxIterations)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, reserved)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cGravityConstant)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMinimumAltitude)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Wind)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, velocity_fps)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, direction_from_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, until_distance_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, max_distance_ft)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Shot)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, bc)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, weight_grain)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, diameter_inch)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, length_inch)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, muzzle_velocity_fps)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, sight_height_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, twist_inch)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, temp_c)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, pressure_hpa)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, altitude_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, humidity)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, look_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, barrel_elevation_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, barrel_azimuth_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, cant_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, latitude_deg)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, azimuth_deg)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, calc_step)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, drag_table_size)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, wind_count)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, mach_data)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, cd_data)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, winds)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_MaxRangeResult)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_MaxRangeResult, max_range_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_MaxRangeResult, angle_at_max_rad)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_ZeroPointResult)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, point)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, has_point)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, reserved)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_ZeroInit)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, status)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, reserved)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, look_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, slant_range_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, target_x_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, target_y_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, start_height_ft)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_StepStats)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, integration_step_count)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, accepted)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, rejected)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, reserved)};

#undef BCLIBC_LAYOUT_SIZE
#undef BCLIBC_LAYOUT_OFF

    constexpr int32_t kLayoutCount = static_cast<int32_t>(sizeof(kLayout) / sizeof(kLayout[0]));
    static_assert(kLayoutCount == BCLIBCFFI_LAYOUT_FIELD_COUNT,
                  "BCLIBCFFI_LAYOUT_FIELD_COUNT in the header must equal the number of values of the table");
} // namespace

using namespace bclibc;
using namespace bclibcffi::detail;

// ============================================================================
// The opaque handles
//
// BCLIBCFFI_Engine mirrors BCLIBC_BaseEngine (the core engine, whose config, shot and integrate function it holds) and
// adds what the C ABI needs around it: the method value, the integrator of an adaptive method (the core engine only
// holds a reference to it), a copy of its tolerances (the core has no getter), the two "has been set" flags that the
// operations test, and the records buffers of `engine_integrate`. It is created on the heap, never copied or moved (the
// engine holds a mutex and a reference into `integ`).
//
// BCLIBCFFI_TrajSeq is the dense trajectory (the `traj_seq_*` functions below); `engine_integrate` appends the accepted-step
// stream to it in place. It holds the core BCLIBC_BaseTrajSeq and nothing else.
// ============================================================================
using BCLIBCFFI_AdaptiveIntegrator = std::variant<std::monostate, BCLIBC_CashKarpIntegrator, BCLIBC_DormandPrinceIntegrator,
                                                  BCLIBC_TsitourasIntegrator>;

struct BCLIBCFFI_Engine
{
    BCLIBC_BaseEngine eng;
    int32_t method;
    BCLIBCFFI_AdaptiveIntegrator integ;
    double rtol;
    double atol;
    bool has_config;
    bool has_shot;
    std::vector<BCLIBC_TrajectoryData> records;       // what the core fills
    // The same rows in the ABI layout: what `out_records` points into. A plain array grown with the nothrow `new[]`, which
    // does not zero the rows (a vector's resize would, and every row is written right after); the capacity is kept. A raw
    // pointer, not a smart pointer or a vector (no standard template is instantiated over BCLIBCFFI_TrajectoryData).
    BCLIBCFFI_TrajectoryData *records_c;
    std::size_t records_c_capacity;

    BCLIBCFFI_Engine()
        : method(BCLIBCFFI_INTEGRATION_NONE),
          rtol(embedded_rk45_detail::default_tolerance),
          atol(embedded_rk45_detail::default_tolerance),
          has_config(false),
          has_shot(false),
          records_c(nullptr),
          records_c_capacity(0)
    {
        // The core member has no initialiser: a fresh engine must read 0 from get_step_stats.
        eng.integration_step_count = 0;
    }
    ~BCLIBCFFI_Engine() { delete[] records_c; }
    BCLIBCFFI_Engine(const BCLIBCFFI_Engine &) = delete;
    BCLIBCFFI_Engine &operator=(const BCLIBCFFI_Engine &) = delete;
};

struct BCLIBCFFI_TrajSeq
{
    BCLIBC_BaseTrajSeq seq;
};

namespace
{
    // The header's enums travel as int32_t and are cast to the core's: the values are the same (test_ffi_enums.cpp pins
    // every constant; the ones this file casts are pinned here as well, so a renumbering stops this file from building).
    static_assert(static_cast<int>(BCLIBCFFI_INTERP_KEY_TIME) == static_cast<int>(BCLIBC_BaseTrajData_InterpKey::TIME) &&
                      static_cast<int>(BCLIBCFFI_INTERP_KEY_VEL_Z) == static_cast<int>(BCLIBC_BaseTrajData_InterpKey::VEL_Z),
                  "BaseTrajData interpolation keys");
    static_assert(static_cast<int>(BCLIBCFFI_TRAJ_FLAG_ALL) == static_cast<int>(BCLIBC_TRAJ_FLAG_ALL) &&
                      static_cast<int>(BCLIBCFFI_TRAJ_FLAG_MRT) == static_cast<int>(BCLIBC_TRAJ_FLAG_MRT) &&
                      static_cast<int>(BCLIBCFFI_TRAJ_FLAG_RANGE) == static_cast<int>(BCLIBC_TRAJ_FLAG_RANGE),
                  "trajectory flags");
    static_assert(static_cast<int>(BCLIBCFFI_TRAJ_KEY_FLAG) == static_cast<int>(BCLIBC_TrajectoryData_InterpKey::FLAG) &&
                      static_cast<int>(BCLIBCFFI_TRAJ_KEY_DISTANCE) == static_cast<int>(BCLIBC_TrajectoryData_InterpKey::DISTANCE) &&
                      static_cast<int>(BCLIBCFFI_INTERP_PCHIP) == static_cast<int>(BCLIBC_InterpMethod::PCHIP) &&
                      static_cast<int>(BCLIBCFFI_INTERP_LINEAR) == static_cast<int>(BCLIBC_InterpMethod::LINEAR),
                  "trajectory-record interpolation keys and methods");
    static_assert(static_cast<int>(BCLIBCFFI_TERM_HANDLER_REQUESTED_STOP) ==
                      static_cast<int>(BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP),
                  "termination reasons");
    static_assert(static_cast<int>(BCLIBCFFI_ZERO_INIT_DONE) == static_cast<int>(BCLIBC_ZeroInitialStatus::DONE) &&
                      static_cast<int>(BCLIBCFFI_ZERO_INIT_CONTINUE) == static_cast<int>(BCLIBC_ZeroInitialStatus::CONTINUE),
                  "zero-initialisation status");

    // The valid bits of a trajectory-flag value, derived from the core's enum. The core's BCLIBC_TrajFlag has no fixed
    // underlying type, so converting an int outside 0..63 to it is undefined behaviour: a flag value from the wrapper is
    // masked with this first (unknown bits are ignored, documented in the header) and only then cast.
    constexpr int32_t kTrajFlagMask = static_cast<int32_t>(BCLIBC_TRAJ_FLAG_ALL | BCLIBC_TRAJ_FLAG_MRT);
    static_assert(kTrajFlagMask == 63 && (kTrajFlagMask & (kTrajFlagMask + 1)) == 0,
                  "the valid trajectory-flag bits must be the contiguous low bits 0..5 (the enum's value range is 0..63)");

    inline BCLIBC_TrajFlag to_core_flag(int32_t flag)
    {
        return static_cast<BCLIBC_TrajFlag>(flag & kTrajFlagMask);
    }

    // ------------------------------------------------------------------------------------------------------------
    // Error struct helpers
    //
    // Every exit of a fallible function goes through `ok` or one of the `fail*` functions, so the error struct is written
    // exactly once per call, with no clearing on entry. `ok` zeroes the WHOLE struct (reserved members, message bytes,
    // raw_data and full_data included). A failure writes the code, the message (NUL-terminated, the tail zeroed) and the
    // payload members its code uses, and zeroes every other member except raw_data / full_data, which only an INTERCEPTION
    // writes (any other code leaves the caller's bytes). `err` may be NULL: the status is then the only report.
    // ------------------------------------------------------------------------------------------------------------
    constexpr double kDefaultTolerance = embedded_rk45_detail::default_tolerance;

    inline int32_t ok(BCLIBCFFI_Error *err)
    {
        if (err != nullptr)
            std::memset(err, 0, sizeof(*err));
        return BCLIBCFFI_OK;
    }

    inline int32_t fail(BCLIBCFFI_Error *err, int32_t code, const char *msg)
    {
        if (err != nullptr)
            begin_failure(*err, code, msg);
        return code;
    }

    // The two texts that originate in this ABI (header, "Status codes"): `name` is the exported name without the
    // BCLIBCFFI_ prefix, written as a string literal at the call site.
#define BCLIBCFFI_FAIL_NULL(err, name) fail((err), BCLIBCFFI_ERR_INVALID_ARGUMENT, "BCLIBCFFI_" name ": NULL argument")
#define BCLIBCFFI_FAIL_NOT_READY(err, name) fail((err), BCLIBCFFI_ERR_LOGIC, "BCLIBCFFI_" name ": call set_config/set_shot first")
#define BCLIBCFFI_FAIL_REASON(err, code, name, reason) fail((err), (code), "BCLIBCFFI_" name ": " reason)

    inline bool ready(const BCLIBCFFI_Engine *e)
    {
        return e->has_config && e->has_shot;
    }

    // ------------------------------------------------------------------------------------------------------------
    // Conversions
    // ------------------------------------------------------------------------------------------------------------
    inline BCLIBC_BaseTrajData from_c(const BCLIBCFFI_BaseTrajData &s)
    {
        return BCLIBC_BaseTrajData(s.time, s.px, s.py, s.pz, s.vx, s.vy, s.vz, s.mach);
    }

    // A trajectory record in the ABI layout -> the core's: the 15 doubles are copied as one block (the layouts are pinned in
    // bclibc_ffi_detail.hpp). The core row's flag is NONE: `interpolate` overwrites it with its `flag` argument, and the
    // ABI value is not converted (an int outside 0..63 is not a valid value of the core's enum).
    inline void from_c(const BCLIBCFFI_TrajectoryData &s, BCLIBC_TrajectoryData &d)
    {
        std::memcpy(static_cast<void *>(&d), static_cast<const void *>(&s), kTrajRowDoubles);
        d.flag = BCLIBC_TRAJ_FLAG_NONE;
    }

    // The dense steps. BCLIBC_BaseTrajData and BCLIBCFFI_BaseTrajData are the same eight doubles at the same offsets (pinned
    // here), so a span of the one is read as a span of the other: this is what lets the span forms (X6) and `traj_seq_data`
    // work in place, with no copy. The library never reads a caller's steps through the ABI type, only through the core type.
    static_assert(sizeof(BCLIBC_BaseTrajData) == sizeof(BCLIBCFFI_BaseTrajData) && sizeof(BCLIBCFFI_BaseTrajData) == 8 * sizeof(double) &&
                      alignof(BCLIBC_BaseTrajData) == alignof(BCLIBCFFI_BaseTrajData),
                  "BaseTrajData: the core step and the ABI step are both eight doubles");
    static_assert(std::is_standard_layout<BCLIBC_BaseTrajData>::value && std::is_trivially_copyable<BCLIBC_BaseTrajData>::value &&
                      std::is_trivially_copyable<BCLIBCFFI_BaseTrajData>::value,
                  "BaseTrajData steps are read in place");
#define BCLIBC_STEP_OFF(m) \
    static_assert(offsetof(BCLIBC_BaseTrajData, m) == offsetof(BCLIBCFFI_BaseTrajData, m), "BaseTrajData layout: " #m)
    BCLIBC_STEP_OFF(time);
    BCLIBC_STEP_OFF(px);
    BCLIBC_STEP_OFF(py);
    BCLIBC_STEP_OFF(pz);
    BCLIBC_STEP_OFF(vx);
    BCLIBC_STEP_OFF(vy);
    BCLIBC_STEP_OFF(vz);
    BCLIBC_STEP_OFF(mach);
#undef BCLIBC_STEP_OFF

    inline const BCLIBC_BaseTrajData *steps_core(const BCLIBCFFI_BaseTrajData *p)
    {
        return reinterpret_cast<const BCLIBC_BaseTrajData *>(p);
    }
    inline const BCLIBCFFI_BaseTrajData *steps_c(const BCLIBC_BaseTrajData *p)
    {
        return reinterpret_cast<const BCLIBCFFI_BaseTrajData *>(p);
    }

    // A BCLIBCFFI_BaseTrajInterpKey value (0..7).
    inline bool valid_step_key(int32_t key)
    {
        return key >= BCLIBCFFI_INTERP_KEY_TIME && key <= BCLIBCFFI_INTERP_KEY_VEL_Z;
    }

    // A fast-path result (has_point == 0) has `point` written as ALL ZERO BYTES, the reserved member 0.
    inline void to_c(const BCLIBC_ZeroPointResult &s, BCLIBCFFI_ZeroPointResult &d)
    {
        std::memset(&d, 0, sizeof(d));
        d.angle_rad = s.angle_rad;
        if (s.has_point)
        {
            bclibcffi::detail::to_c(s.point, d.point);
            d.has_point = 1;
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // Methods
    // ------------------------------------------------------------------------------------------------------------
    inline bool is_adaptive(int32_t method)
    {
        return method == BCLIBCFFI_INTEGRATION_CASH_KARP || method == BCLIBCFFI_INTEGRATION_DORMAND_PRINCE ||
               method == BCLIBCFFI_INTEGRATION_TSITOURAS;
    }

    // The method default of `Shot.calc_step` (before the multiplier); the method NONE takes the RK4 default.
    inline double default_step(int32_t method)
    {
        switch (method)
        {
        case BCLIBCFFI_INTEGRATION_VELOCITY_VERLET:
            return 0.001;
        case BCLIBCFFI_INTEGRATION_EULER:
            return 0.5;
        default:
            return 0.0025;
        }
    }
} // namespace

extern "C"
{
    const char *BCLIBCFFI_get_version(void)
    {
        return BCLIBC_VERSION;
    }

    int32_t BCLIBCFFI_get_layout(int32_t *out, int32_t out_len)
    {
        if (out != nullptr)
        {
            const int32_t n = out_len < kLayoutCount ? out_len : kLayoutCount;
            for (int32_t i = 0; i < n; ++i) // n <= 0 writes nothing
                out[i] = kLayout[i];
        }
        return kLayoutCount;
    }

    // ============================================================================
    // Engine lifecycle
    // ============================================================================
    int32_t BCLIBCFFI_engine_create(BCLIBCFFI_Engine **out, BCLIBCFFI_Error *err)
    {
        if (out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_create");
        *out = nullptr;
        // No exceptions in this build: the nothrow form reports an allocation failure as NULL.
        BCLIBCFFI_Engine *e = new (std::nothrow) BCLIBCFFI_Engine();
        if (e == nullptr)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_RUNTIME, "engine_create", "out of memory");
        *out = e;
        return ok(err);
    }

    void BCLIBCFFI_engine_destroy(BCLIBCFFI_Engine *eng)
    {
        delete eng;
    }

    int32_t BCLIBCFFI_engine_set_method(BCLIBCFFI_Engine *eng, int32_t method, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_set_method");
        switch (method)
        {
        case BCLIBCFFI_INTEGRATION_NONE:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable();
            eng->integ.emplace<std::monostate>();
            break;
        case BCLIBCFFI_INTEGRATION_RK4:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable(BCLIBC_integrateRK4);
            eng->integ.emplace<std::monostate>();
            break;
        case BCLIBCFFI_INTEGRATION_EULER:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable(BCLIBC_integrateEULER);
            eng->integ.emplace<std::monostate>();
            break;
        case BCLIBCFFI_INTEGRATION_VELOCITY_VERLET:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable(BCLIBC_integrateVELOCITY_VERLET);
            eng->integ.emplace<std::monostate>();
            break;
        // An adaptive method builds a fresh integrator at the default tolerances, also when it is the method already
        // set: the tolerances are reset (header, `set_method`).
        case BCLIBCFFI_INTEGRATION_CASH_KARP:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable(std::ref(eng->integ.emplace<BCLIBC_CashKarpIntegrator>()));
            break;
        case BCLIBCFFI_INTEGRATION_DORMAND_PRINCE:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable(std::ref(eng->integ.emplace<BCLIBC_DormandPrinceIntegrator>()));
            break;
        case BCLIBCFFI_INTEGRATION_TSITOURAS:
            eng->eng.integrate_func = BCLIBC_IntegrateCallable(std::ref(eng->integ.emplace<BCLIBC_TsitourasIntegrator>()));
            break;
        default:
            // an unknown value leaves the engine unchanged
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_set_method", "unknown method");
        }
        eng->method = method;
        eng->rtol = kDefaultTolerance;
        eng->atol = kDefaultTolerance;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_get_method(const BCLIBCFFI_Engine *eng)
    {
        return eng != nullptr ? eng->method : static_cast<int32_t>(BCLIBCFFI_INTEGRATION_NONE);
    }

    // ============================================================================
    // Engine state
    // ============================================================================
    int32_t BCLIBCFFI_engine_set_config(BCLIBCFFI_Engine *eng, const BCLIBCFFI_Config *cfg, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || cfg == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_set_config");
        // No validation here: the operations validate the gravity constant.
        eng->eng.config = BCLIBC_Config(cfg->cStepMultiplier, cfg->cZeroFindingAccuracy, cfg->cMinimumVelocity,
                                        cfg->cMaximumDrop, cfg->cMaxIterations, cfg->cGravityConstant,
                                        cfg->cMinimumAltitude);
        eng->eng.gravity_vector = BCLIBC_V3dT(0.0, cfg->cGravityConstant, 0.0);
        eng->has_config = true;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_get_config(const BCLIBCFFI_Engine *eng, BCLIBCFFI_Config *out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_get_config");
        if (!eng->has_config)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_LOGIC, "engine_get_config", "no config set (call set_config first)");
        const BCLIBC_Config &c = eng->eng.config;
        out->cStepMultiplier = c.cStepMultiplier;
        out->cZeroFindingAccuracy = c.cZeroFindingAccuracy;
        out->cMinimumVelocity = c.cMinimumVelocity;
        out->cMaximumDrop = c.cMaximumDrop;
        out->cMaxIterations = c.cMaxIterations;
        out->reserved = 0;
        out->cGravityConstant = c.cGravityConstant;
        out->cMinimumAltitude = c.cMinimumAltitude;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_set_shot(BCLIBCFFI_Engine *eng, const BCLIBCFFI_Shot *shot, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || shot == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_set_shot");
        // The input contract, checked before the core is called (the core would read the arrays unchecked); a violation
        // leaves the previous shot, and the aim it holds, untouched.
        if (shot->drag_table_size < 2)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_set_shot",
                                         "the drag table needs at least 2 points (drag_table_size < 2)");
        if (shot->mach_data == nullptr || shot->cd_data == nullptr)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_set_shot",
                                         "mach_data and cd_data must not be NULL");
        if (shot->wind_count < 0)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_set_shot", "wind_count must not be negative");
        if (shot->wind_count > 0 && shot->winds == nullptr)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_set_shot",
                                         "winds must not be NULL when wind_count > 0");

        // calc_step: > 0 is used as it is; <= 0 or NaN is resolved here, once, with the method and the config that are
        // current now (the method NONE takes the RK4 default).
        double calc_step = shot->calc_step;
        if (!(calc_step > 0.0))
        {
            if (!eng->has_config)
                return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_LOGIC, "engine_set_shot",
                                             "a calc_step <= 0 or NaN needs set_config first (the method default times cStepMultiplier)");
            calc_step = default_step(eng->method) * eng->eng.config.cStepMultiplier;
        }

        // BCLIBCFFI_Wind -> BCLIBC_Wind; the copy lives for the to_shot_props() call (the core copies it again into the shot).
        std::vector<BCLIBC_Wind> winds;
        winds.reserve(static_cast<std::size_t>(shot->wind_count));
        for (int32_t i = 0; i < shot->wind_count; ++i)
            winds.emplace_back(shot->winds[i].velocity_fps, shot->winds[i].direction_from_rad, shot->winds[i].until_distance_ft,
                               shot->winds[i].max_distance_ft);

        BCLIBC_Shot s;
        s.bc = shot->bc;
        s.weight_grain = shot->weight_grain;
        s.diameter_inch = shot->diameter_inch;
        s.length_inch = shot->length_inch;
        s.muzzle_velocity_fps = shot->muzzle_velocity_fps;
        s.stability_coefficient = 0.0; // the core computes the Miller coefficient itself
        s.sight_height_ft = shot->sight_height_ft;
        s.twist_inch = shot->twist_inch;
        s.temp_c = shot->temp_c;
        s.pressure_hpa = shot->pressure_hpa;
        s.altitude_ft = shot->altitude_ft;
        s.humidity = shot->humidity;
        s.mach_data = shot->mach_data;
        s.cd_data = shot->cd_data;
        s.drag_table_size = shot->drag_table_size;
        s.winds = winds.empty() ? nullptr : winds.data();
        s.wind_count = shot->wind_count;
        s.look_angle_rad = shot->look_angle_rad;
        s.barrel_elevation_rad = shot->barrel_elevation_rad;
        s.barrel_azimuth_rad = shot->barrel_azimuth_rad;
        s.cant_angle_rad = shot->cant_angle_rad;
        s.latitude_deg = shot->latitude_deg;
        s.azimuth_deg = shot->azimuth_deg;
        s.calc_step = calc_step;

        auto props = s.to_shot_props();
        if (has_error(props))
            return fail_core(err, props.error()); // the previous shot is kept
        eng->eng.shot = std::move(props.value());
        eng->has_shot = true;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_set_tolerances(BCLIBCFFI_Engine *eng, double rtol, double atol, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_set_tolerances");
        // rtol first, then atol, each validated by the core: an invalid rtol leaves both unchanged, an invalid atol leaves
        // the rtol that was already set. The copy in the engine follows what the core accepted.
        const auto apply = [&](auto &integrator) -> int32_t
        {
            const auto r = integrator.set_relative_tolerance(rtol);
            if (has_error(r))
                return fail_core(err, r.error());
            eng->rtol = rtol;
            const auto a = integrator.set_absolute_tolerance(atol);
            if (has_error(a))
                return fail_core(err, a.error());
            eng->atol = atol;
            return ok(err);
        };
        if (auto *p = std::get_if<BCLIBC_CashKarpIntegrator>(&eng->integ))
            return apply(*p);
        if (auto *p = std::get_if<BCLIBC_DormandPrinceIntegrator>(&eng->integ))
            return apply(*p);
        if (auto *p = std::get_if<BCLIBC_TsitourasIntegrator>(&eng->integ))
            return apply(*p);
        return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_set_tolerances",
                                     "the method has no tolerances (adaptive methods only)");
    }

    int32_t BCLIBCFFI_engine_get_tolerances(const BCLIBCFFI_Engine *eng, double *rtol, double *atol, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || rtol == nullptr || atol == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_get_tolerances");
        if (!is_adaptive(eng->method))
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_get_tolerances",
                                         "the method has no tolerances (adaptive methods only)");
        *rtol = eng->rtol;
        *atol = eng->atol;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_get_step_stats(const BCLIBCFFI_Engine *eng, BCLIBCFFI_StepStats *out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_get_step_stats");
        int accepted = 0, rejected = 0;
        if (const auto *p = std::get_if<BCLIBC_CashKarpIntegrator>(&eng->integ))
            p->get_stats(accepted, rejected);
        else if (const auto *p2 = std::get_if<BCLIBC_DormandPrinceIntegrator>(&eng->integ))
            p2->get_stats(accepted, rejected);
        else if (const auto *p3 = std::get_if<BCLIBC_TsitourasIntegrator>(&eng->integ))
            p3->get_stats(accepted, rejected);
        out->integration_step_count = eng->eng.integration_step_count;
        out->accepted = accepted;
        out->rejected = rejected;
        out->reserved = 0;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_trajectory_data_from_base(const BCLIBCFFI_Engine *eng, const BCLIBCFFI_BaseTrajData *raw,
                                                       int32_t flag, BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || raw == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_trajectory_data_from_base");
        if (!eng->has_shot)
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_trajectory_data_from_base");
        const auto r = BCLIBC_TrajectoryData::from_base(eng->eng.shot, from_c(*raw), to_core_flag(flag));
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(r.value(), *out);
        return ok(err);
    }

    // ============================================================================
    // Engine operations: the core engine method of the same name (`range_for_angle` is the core's
    // `range_for_angle_checked`). Each tests, in this order: a NULL argument, a config and a shot (set), then the core
    // runs and validates the gravity constant itself. The out-parameters are written only on success.
    // ============================================================================
    int32_t BCLIBCFFI_engine_integrate(BCLIBCFFI_Engine *eng, double range_limit_ft, double range_step_ft, double time_step,
                                       int32_t filter_flags, BCLIBCFFI_TrajSeq *dense, const BCLIBCFFI_TrajectoryData **out_records,
                                       int32_t *out_count, int32_t *out_reason, BCLIBCFFI_Error *err)
    {
        // First set to NULL / 0 / 0, so that a failure leaves them defined (also for a NULL engine).
        if (out_records != nullptr)
            *out_records = nullptr;
        if (out_count != nullptr)
            *out_count = 0;
        if (out_reason != nullptr)
            *out_reason = 0;
        if (eng == nullptr || out_records == nullptr || out_count == nullptr || out_reason == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_integrate");
        // The rows of the previous integrate end here, whether this one succeeds or fails (the buffers are kept, not freed).
        eng->records.clear();
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_integrate");
        BCLIBC_TerminationReason reason = BCLIBC_TerminationReason::NO_TERMINATE;
        const auto res = eng->eng.integrate_filtered(range_limit_ft, range_step_ft, time_step,
                                                     to_core_flag(filter_flags), eng->records, reason,
                                                     dense != nullptr ? &dense->seq : nullptr);
        if (has_error(res))
            return fail_core(err, res.error());
        const std::size_t n = eng->records.size();
        if (n > eng->records_c_capacity)
        {
            // grow with slack; no exceptions in this build, so an allocation failure is the nothrow form's NULL
            std::size_t cap = eng->records_c_capacity * 2;
            if (cap < n)
                cap = n;
            BCLIBCFFI_TrajectoryData *rows = new (std::nothrow) BCLIBCFFI_TrajectoryData[cap];
            if (rows == nullptr)
                return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_RUNTIME, "engine_integrate", "out of memory");
            delete[] eng->records_c;
            eng->records_c = rows;
            eng->records_c_capacity = cap;
        }
        for (std::size_t i = 0; i < n; ++i)
            to_c(eng->records[i], eng->records_c[i]);
        *out_records = n != 0 ? eng->records_c : nullptr;
        *out_count = static_cast<int32_t>(n);
        *out_reason = static_cast<int32_t>(reason);
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_integrate_at(BCLIBCFFI_Engine *eng, int32_t key, double target_value, BCLIBCFFI_BaseTrajData *raw_out,
                                          BCLIBCFFI_TrajectoryData *full_out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || raw_out == nullptr || full_out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_integrate_at");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_integrate_at");
        // an argument of the core call, checked after the state like the gravity: NULL, state, then validation
        if (key < BCLIBCFFI_INTERP_KEY_TIME || key > BCLIBCFFI_INTERP_KEY_VEL_Z)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "engine_integrate_at", "unknown key");
        BCLIBC_BaseTrajData raw;
        BCLIBC_TrajectoryData full;
        const auto res = eng->eng.integrate_at(static_cast<BCLIBC_BaseTrajData_InterpKey>(key), target_value, raw, full);
        if (has_error(res))
            return fail_core(err, res.error());
        to_c(raw, *raw_out);
        to_c(full, *full_out);
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_find_apex(BCLIBCFFI_Engine *eng, BCLIBCFFI_BaseTrajData *apex_out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || apex_out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_find_apex");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_find_apex");
        BCLIBC_BaseTrajData apex;
        const auto res = eng->eng.find_apex(apex);
        if (has_error(res))
            return fail_core(err, res.error());
        to_c(apex, *apex_out);
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_error_at_distance(BCLIBCFFI_Engine *eng, double angle_rad, double target_x_ft, double target_y_ft,
                                               double *out_error_ft, BCLIBCFFI_BaseTrajData *hit_out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out_error_ft == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_error_at_distance");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_error_at_distance");
        BCLIBC_BaseTrajData hit;
        const auto res = eng->eng.error_at_distance(angle_rad, target_x_ft, target_y_ft, hit_out != nullptr ? &hit : nullptr);
        if (has_error(res))
            return fail_core(err, res.error());
        *out_error_ft = res.value();
        if (hit_out != nullptr)
            to_c(hit, *hit_out);
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_init_zero_calculation(BCLIBCFFI_Engine *eng, double distance_ft, double apex_is_max_range_rad,
                                                   double allowed_zero_error_ft, BCLIBCFFI_ZeroInit *out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_init_zero_calculation");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_init_zero_calculation");
        BCLIBC_ZeroInitialData data;
        const auto res = eng->eng.init_zero_calculation(distance_ft, apex_is_max_range_rad, allowed_zero_error_ft, data);
        if (has_error(res))
            return fail_core(err, res.error());
        out->status = data.status == BCLIBC_ZeroInitialStatus::DONE ? BCLIBCFFI_ZERO_INIT_DONE : BCLIBCFFI_ZERO_INIT_CONTINUE;
        out->reserved = 0;
        out->look_angle_rad = data.look_angle_rad;
        out->slant_range_ft = data.slant_range_ft;
        out->target_x_ft = data.target_x_ft;
        out->target_y_ft = data.target_y_ft;
        out->start_height_ft = data.start_height_ft;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_find_max_range(BCLIBCFFI_Engine *eng, double low_angle_deg, double high_angle_deg,
                                            double apex_is_max_range_rad, BCLIBCFFI_MaxRangeResult *out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_find_max_range");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_find_max_range");
        const auto res = eng->eng.find_max_range(low_angle_deg, high_angle_deg, apex_is_max_range_rad);
        if (has_error(res))
            return fail_core(err, res.error());
        out->max_range_ft = res.value().max_range_ft;
        out->angle_at_max_rad = res.value().angle_at_max_rad;
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_zero_angle_with_fallback(BCLIBCFFI_Engine *eng, double distance_ft, double apex_is_max_range_rad,
                                                      double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out_angle_rad == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_zero_angle_with_fallback");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_zero_angle_with_fallback");
        const auto res = eng->eng.zero_angle_with_fallback(distance_ft, apex_is_max_range_rad, allowed_zero_error_ft);
        if (has_error(res))
            return fail_core(err, res.error());
        *out_angle_rad = res.value();
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_zero_angle(BCLIBCFFI_Engine *eng, double distance_ft, double apex_is_max_range_rad,
                                        double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out_angle_rad == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_zero_angle");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_zero_angle");
        const auto res = eng->eng.zero_angle(distance_ft, apex_is_max_range_rad, allowed_zero_error_ft);
        if (has_error(res))
            return fail_core(err, res.error());
        *out_angle_rad = res.value();
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_find_zero_angle(BCLIBCFFI_Engine *eng, double distance_ft, int32_t lofted, double apex_is_max_range_rad,
                                             double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out_angle_rad == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_find_zero_angle");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_find_zero_angle");
        const auto res = eng->eng.find_zero_angle(distance_ft, lofted != 0 ? 1 : 0, apex_is_max_range_rad, allowed_zero_error_ft);
        if (has_error(res))
            return fail_core(err, res.error());
        *out_angle_rad = res.value();
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_zero_point_with_fallback(BCLIBCFFI_Engine *eng, double distance_ft, double apex_is_max_range_rad,
                                                      double allowed_zero_error_ft, BCLIBCFFI_ZeroPointResult *out,
                                                      BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_zero_point_with_fallback");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_zero_point_with_fallback");
        const auto res = eng->eng.zero_point_with_fallback(distance_ft, apex_is_max_range_rad, allowed_zero_error_ft);
        if (has_error(res))
            return fail_core(err, res.error());
        to_c(res.value(), *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_find_zero_point(BCLIBCFFI_Engine *eng, double distance_ft, int32_t lofted, double apex_is_max_range_rad,
                                             double allowed_zero_error_ft, BCLIBCFFI_ZeroPointResult *out, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_find_zero_point");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_find_zero_point");
        const auto res = eng->eng.find_zero_point(distance_ft, lofted != 0 ? 1 : 0, apex_is_max_range_rad, allowed_zero_error_ft);
        if (has_error(res))
            return fail_core(err, res.error());
        to_c(res.value(), *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_engine_range_for_angle(BCLIBCFFI_Engine *eng, double angle_rad, double *out_slant_range_ft, BCLIBCFFI_Error *err)
    {
        if (eng == nullptr || out_slant_range_ft == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "engine_range_for_angle");
        if (!ready(eng))
            return BCLIBCFFI_FAIL_NOT_READY(err, "engine_range_for_angle");
        const auto res = eng->eng.range_for_angle_checked(angle_rad);
        if (has_error(res))
            return fail_core(err, res.error());
        *out_slant_range_ft = res.value();
        return ok(err);
    }
    // ============================================================================
    // Dense trajectory: one call of the core's BCLIBC_BaseTrajSeq member per function; the span forms call the
    // core's span free functions (BCLIBC_span_*) on the caller's steps in place (X6: nothing is copied or allocated).
    // Order of the checks: a NULL argument, then a negative `count`, then an unknown key, then the core.
    // ============================================================================
    int32_t BCLIBCFFI_traj_seq_create(BCLIBCFFI_TrajSeq **out, BCLIBCFFI_Error *err)
    {
        if (out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "traj_seq_create");
        *out = nullptr;
        BCLIBCFFI_TrajSeq *s = new (std::nothrow) BCLIBCFFI_TrajSeq();
        if (s == nullptr)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_RUNTIME, "traj_seq_create", "out of memory");
        *out = s;
        return ok(err);
    }

    void BCLIBCFFI_traj_seq_destroy(BCLIBCFFI_TrajSeq *seq)
    {
        delete seq;
    }

    int32_t BCLIBCFFI_traj_seq_append(BCLIBCFFI_TrajSeq *seq, const BCLIBCFFI_BaseTrajData *p, BCLIBCFFI_Error *err)
    {
        if (seq == nullptr || p == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "traj_seq_append");
        seq->seq.append(from_c(*p)); // a growing vector: an allocation failure may terminate (header)
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_seq_length(const BCLIBCFFI_TrajSeq *seq)
    {
        return seq != nullptr ? static_cast<int32_t>(seq->seq.get_length()) : 0;
    }

    const BCLIBCFFI_BaseTrajData *BCLIBCFFI_traj_seq_data(const BCLIBCFFI_TrajSeq *seq, int32_t *out_count)
    {
        const int32_t n = BCLIBCFFI_traj_seq_length(seq);
        if (out_count != nullptr)
            *out_count = n;
        // the pointer of an empty sequence is unspecified (header); NULL here
        return n > 0 ? steps_c(seq->seq.data()) : nullptr;
    }

    int32_t BCLIBCFFI_traj_seq_get(const BCLIBCFFI_TrajSeq *seq, int32_t idx, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (seq == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "traj_seq_get");
        const auto r = seq->seq[static_cast<ssize_t>(idx)];
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(r.value().get(), *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_seq_get_at(const BCLIBCFFI_TrajSeq *seq, int32_t key, double value, double start_from_time,
                                      BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (seq == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "traj_seq_get_at");
        if (!valid_step_key(key))
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "traj_seq_get_at", "unknown key");
        BCLIBC_BaseTrajData o;
        const auto r = seq->seq.get_at(static_cast<BCLIBC_BaseTrajData_InterpKey>(key), value, start_from_time, o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_seq_get_at_slant_height(const BCLIBCFFI_TrajSeq *seq, double look_angle_rad, double value,
                                                   BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (seq == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "traj_seq_get_at_slant_height");
        BCLIBC_BaseTrajData o;
        const auto r = seq->seq.get_at_slant_height(look_angle_rad, value, o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_seq_interpolate_at(const BCLIBCFFI_TrajSeq *seq, int32_t idx, int32_t key, double value,
                                              BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (seq == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "traj_seq_interpolate_at");
        if (!valid_step_key(key))
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "traj_seq_interpolate_at", "unknown key");
        BCLIBC_BaseTrajData o;
        // idx goes to the core as passed: it normalises a negative index once, and its OUT_OF_BOUNDS payload is that index
        const auto r = seq->seq.interpolate_at(static_cast<ssize_t>(idx), static_cast<BCLIBC_BaseTrajData_InterpKey>(key), value, o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_get_at(const BCLIBCFFI_BaseTrajData *steps, int32_t count, int32_t key, double value,
                                  double start_from_time, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        // a negative count is not a length: the NULL-argument wording (header)
        if (steps == nullptr || out == nullptr || count < 0)
            return BCLIBCFFI_FAIL_NULL(err, "traj_get_at");
        if (!valid_step_key(key))
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "traj_get_at", "unknown key");
        BCLIBC_BaseTrajData o;
        const auto r = BCLIBC_span_get_at(steps_core(steps), static_cast<ssize_t>(count), static_cast<BCLIBC_BaseTrajData_InterpKey>(key),
                                          value, start_from_time, o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_get_at_slant_height(const BCLIBCFFI_BaseTrajData *steps, int32_t count, double look_angle_rad, double value,
                                               BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (steps == nullptr || out == nullptr || count < 0)
            return BCLIBCFFI_FAIL_NULL(err, "traj_get_at_slant_height");
        BCLIBC_BaseTrajData o;
        const auto r = BCLIBC_span_get_at_slant_height(steps_core(steps), static_cast<ssize_t>(count), look_angle_rad, value, o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_traj_interpolate_at(const BCLIBCFFI_BaseTrajData *steps, int32_t count, int32_t idx, int32_t key, double value,
                                          BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (steps == nullptr || out == nullptr || count < 0)
            return BCLIBCFFI_FAIL_NULL(err, "traj_interpolate_at");
        if (!valid_step_key(key))
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "traj_interpolate_at", "unknown key");
        BCLIBC_BaseTrajData o;
        const auto r = BCLIBC_span_interpolate_at(steps_core(steps), static_cast<ssize_t>(count), static_cast<ssize_t>(idx),
                                                  static_cast<BCLIBC_BaseTrajData_InterpKey>(key), value, o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    // ============================================================================
    // Stateless helpers. The scalar ones return a value and take no error; `get_version` is the git describe of the build.
    // ============================================================================
    double BCLIBCFFI_get_correction(double distance_ft, double offset_ft)
    {
        return BCLIBC_getCorrection(distance_ft, offset_ft);
    }

    double BCLIBCFFI_calculate_energy(double bullet_weight_grain, double velocity_fps)
    {
        return BCLIBC_calculateEnergy(bullet_weight_grain, velocity_fps);
    }

    double BCLIBCFFI_calculate_ogw(double bullet_weight_grain, double velocity_fps)
    {
        return BCLIBC_calculateOgw(bullet_weight_grain, velocity_fps);
    }

    double BCLIBCFFI_hermite(double x, double xk, double xk1, double yk, double yk1, double mk, double mk1)
    {
        return BCLIBC_hermite(x, xk, xk1, yk, yk1, mk, mk1);
    }

    double BCLIBCFFI_interpolate_3pt(double x, double x0, double x1, double x2, double y0, double y1, double y2)
    {
        return BCLIBC_interpolate3pt(x, x0, x1, x2, y0, y1, y2);
    }

    int32_t BCLIBCFFI_interpolate_2pt(double x, double x0, double y0, double x1, double y1, double *out, BCLIBCFFI_Error *err)
    {
        if (out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "interpolate_2pt");
        double r = 0.0;
        // the core reports a status only: DOMAIN with no payload, the output untouched
        if (BCLIBC_interpolate2pt(x, x0, y0, x1, y1, r) != BCLIBC_InterpStatus::SUCCESS)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_DOMAIN, "interpolate_2pt", "zero division (x0 == x1)");
        *out = r;
        return ok(err);
    }

    int32_t BCLIBCFFI_base_traj_interpolate(int32_t key, double value, const BCLIBCFFI_BaseTrajData *p0, const BCLIBCFFI_BaseTrajData *p1,
                                            const BCLIBCFFI_BaseTrajData *p2, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err)
    {
        if (p0 == nullptr || p1 == nullptr || p2 == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "base_traj_interpolate");
        if (!valid_step_key(key))
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "base_traj_interpolate", "unknown key");
        BCLIBC_BaseTrajData o;
        const auto r = BCLIBC_BaseTrajData::interpolate(static_cast<BCLIBC_BaseTrajData_InterpKey>(key), value, from_c(*p0),
                                                        from_c(*p1), from_c(*p2), o);
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(o, *out);
        return ok(err);
    }

    int32_t BCLIBCFFI_interpolate_trajectory_data(int32_t key, double value, const BCLIBCFFI_TrajectoryData *t0,
                                                  const BCLIBCFFI_TrajectoryData *t1, const BCLIBCFFI_TrajectoryData *t2, int32_t flag,
                                                  int32_t method, BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err)
    {
        if (t0 == nullptr || t1 == nullptr || t2 == nullptr || out == nullptr)
            return BCLIBCFFI_FAIL_NULL(err, "interpolate_trajectory_data");
        // 0..15: the key 15 (FLAG) is a valid value that the core cannot interpolate and answers with its own LOGIC text
        if (key < BCLIBCFFI_TRAJ_KEY_TIME || key > BCLIBCFFI_TRAJ_KEY_FLAG)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "interpolate_trajectory_data", "unknown key");
        if (method != BCLIBCFFI_INTERP_PCHIP && method != BCLIBCFFI_INTERP_LINEAR)
            return BCLIBCFFI_FAIL_REASON(err, BCLIBCFFI_ERR_INVALID_ARGUMENT, "interpolate_trajectory_data", "unknown method");
        BCLIBC_TrajectoryData a, b, c;
        from_c(*t0, a);
        from_c(*t1, b);
        from_c(*t2, c);
        const auto r = BCLIBC_TrajectoryData::interpolate(static_cast<BCLIBC_TrajectoryData_InterpKey>(key), value, a, b, c,
                                                          to_core_flag(flag), static_cast<BCLIBC_InterpMethod>(method));
        if (has_error(r))
            return fail_core(err, r.error());
        to_c(r.value(), *out);
        return ok(err);
    }
}
