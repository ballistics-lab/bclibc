// Shared harness of the ABI v3 engine tests (test_ffi_engine.cpp, test_ffi_errors.cpp). Roadmap phase 3, plan 4.3.
//
// Two paths run the same inputs and are compared BIT FOR BIT:
//   - the ABI path: BCLIBCFFI_engine_create, set_method, set_config, set_shot, then the operation;
//   - the direct-core path (`Ora`): a BCLIBC_BaseEngine filled by hand exactly as the old Cython exts did it
//     (bind.pyx: BCLIBC_Shot -> to_shot_props(), `_init_trajectory`: config, gravity vector; the subclass `__cinit__`:
//     integrate_func = BCLIBC_integrateXXX or std::ref(integrator); engines.pyx: the tolerance push), then the core
//     method, with the two zero-search constants the exts passed (0.0003 and 1e-2).
// Both are reduced to one `Out` (status, error text and payload, result doubles, integration_step_count) and compared.
//
// Nothing here uses the ABI implementation's own helpers: the code of the status mapping, the step defaults and the shot
// conversion is written again, on purpose. Portable C++17 only (no VLA, no GNU extensions, no POSIX headers).
#ifndef BCLIBC_TESTS_FFI_V3_HARNESS_HPP
#define BCLIBC_TESTS_FFI_V3_HARNESS_HPP

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#ifndef BCLIBCFFI_TEST_HEADER
#define BCLIBCFFI_TEST_HEADER "bclibc/ffi/bclibc_ffi.h"
#endif
#include BCLIBCFFI_TEST_HEADER

#include "bclibc/base_types.hpp"
#include "bclibc/cash_karp.hpp"
#include "bclibc/dormand_prince.hpp"
#include "bclibc/engine.hpp"
#include "bclibc/euler.hpp"
#include "bclibc/exceptions.hpp"
#include "bclibc/rk4.hpp"
#include "bclibc/traj_data.hpp"
#include "bclibc/tsitouras.hpp"
#include "bclibc/velocity_verlet.hpp"

namespace v3t
{
    using Eng = BCLIBCFFI_Engine;
    using Err = BCLIBCFFI_Error;
    using Base = BCLIBCFFI_BaseTrajData;
    using Traj = BCLIBCFFI_TrajectoryData;
    using Shot = BCLIBCFFI_Shot;
    using Cfg = BCLIBCFFI_Config;
    using i32 = std::int32_t;

    // ------------------------------------------------------------------------------------------------------------
    // Check counting (a failed check prints and counts; the run goes on)
    // ------------------------------------------------------------------------------------------------------------
    inline int g_failures = 0;
    inline long g_checks = 0;

#define V3_CHECK(cond)                                                                                  \
    do                                                                                                  \
    {                                                                                                   \
        ++::v3t::g_checks;                                                                              \
        if (!(cond))                                                                                    \
        {                                                                                               \
            std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                      \
            ++::v3t::g_failures;                                                                        \
        }                                                                                               \
    } while (0)

    // A check with a caller-formatted context line (printf style) printed only when it fails.
#define V3_CHECK_CTX(cond, ...)                                                                         \
    do                                                                                                  \
    {                                                                                                   \
        ++::v3t::g_checks;                                                                              \
        if (!(cond))                                                                                    \
        {                                                                                               \
            std::fprintf(stderr, "FAILED %s:%d: %s\n   ", __FILE__, __LINE__, #cond);                   \
            std::fprintf(stderr, __VA_ARGS__);                                                          \
            std::fprintf(stderr, "\n");                                                                 \
            ++::v3t::g_failures;                                                                        \
        }                                                                                               \
    } while (0)

    inline std::string fmt(const char *f, ...)
    {
        // Small printf helper (labels only). vsnprintf is C99/MSVC 2015+.
        char buf[512];
        va_list ap;
        va_start(ap, f);
        std::vsnprintf(buf, sizeof buf, f, ap);
        va_end(ap);
        return std::string(buf);
    }

    inline size_t bounded_len(const char *s, size_t cap)
    {
        size_t i = 0;
        while (i < cap && s[i] != '\0')
            ++i;
        return i;
    }

    inline bool same_bits(double a, double b) { return std::memcmp(&a, &b, sizeof(double)) == 0; }

    inline double nan_() { return std::numeric_limits<double>::quiet_NaN(); }
    inline double inf_() { return std::numeric_limits<double>::infinity(); }

    // ------------------------------------------------------------------------------------------------------------
    // Constants of the exts
    // ------------------------------------------------------------------------------------------------------------
    constexpr double kApexIsMaxRangeRad = 0.0003; // the exts' _APEX_IS_MAX_RANGE_RADIANS
    constexpr double kAllowedZeroErrorFt = 1e-2;  // the exts' _ALLOWED_ZERO_ERROR_FEET
    constexpr double kFt = 3.28084;               // feet per metre (test inputs only)
    constexpr double kPi = 3.14159265358979323846;
    inline double rad(double deg) { return deg * kPi / 180.0; }

    constexpr i32 kAllMethods[] = {BCLIBCFFI_INTEGRATION_RK4,           BCLIBCFFI_INTEGRATION_EULER,
                                   BCLIBCFFI_INTEGRATION_VELOCITY_VERLET, BCLIBCFFI_INTEGRATION_CASH_KARP,
                                   BCLIBCFFI_INTEGRATION_DORMAND_PRINCE,  BCLIBCFFI_INTEGRATION_TSITOURAS};
    constexpr int kNumMethods = 6;
    inline const char *method_name(i32 m)
    {
        switch (m)
        {
        case BCLIBCFFI_INTEGRATION_NONE: return "none";
        case BCLIBCFFI_INTEGRATION_RK4: return "rk4";
        case BCLIBCFFI_INTEGRATION_EULER: return "euler";
        case BCLIBCFFI_INTEGRATION_VELOCITY_VERLET: return "verlet";
        case BCLIBCFFI_INTEGRATION_CASH_KARP: return "cash_karp";
        case BCLIBCFFI_INTEGRATION_DORMAND_PRINCE: return "dopri";
        case BCLIBCFFI_INTEGRATION_TSITOURAS: return "tsit5";
        default: return "?";
        }
    }
    inline bool is_adaptive(i32 m) { return m >= BCLIBCFFI_INTEGRATION_CASH_KARP && m <= BCLIBCFFI_INTEGRATION_TSITOURAS; }

    // The method default of Shot.calc_step (header, `Shot.calc_step`), times the config's cStepMultiplier. With the method
    // NONE the RK4 default applies.
    inline double base_step(i32 m)
    {
        switch (m)
        {
        case BCLIBCFFI_INTEGRATION_VELOCITY_VERLET: return 0.001;
        case BCLIBCFFI_INTEGRATION_EULER: return 0.5;
        default: return 0.0025;
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // Shots
    // ------------------------------------------------------------------------------------------------------------
    struct DragPoint
    {
        double mach, cd;
    };
    inline const std::vector<DragPoint> &g7_table()
    {
        static const DragPoint t[] = {
#include "g7_table.inc"
        };
        static const std::vector<DragPoint> v(t, t + sizeof t / sizeof t[0]);
        return v;
    }
    inline const std::vector<DragPoint> &g1_table()
    {
        static const DragPoint t[] = {{0.0, 0.2629}, {0.5, 0.2558}, {0.7, 0.2487}, {0.8, 0.2583}, {0.9, 0.2851},
                                      {0.95, 0.3217}, {1.0, 0.4805}, {1.05, 0.5933}, {1.1, 0.6318}, {1.2, 0.6440},
                                      {1.5, 0.6064}, {2.0, 0.5279}, {2.5, 0.4663}, {3.0, 0.4116}, {4.0, 0.3446},
                                      {5.0, 0.2851}};
        static const std::vector<DragPoint> v(t, t + sizeof t / sizeof t[0]);
        return v;
    }

    inline BCLIBCFFI_Wind make_wind(double mps, double dir_deg, double until_m)
    {
        BCLIBCFFI_Wind w;
        std::memset(&w, 0, sizeof w);
        w.velocity_fps = mps * kFt;
        w.direction_from_rad = rad(dir_deg);
        w.until_distance_ft = until_m * kFt;
        w.max_distance_ft = 1e8;
        return w;
    }

    inline Cfg default_config()
    {
        Cfg c;
        std::memset(&c, 0, sizeof c);
        c.cStepMultiplier = 1.0;
        c.cZeroFindingAccuracy = 5e-6;
        c.cMinimumVelocity = 50.0;
        c.cMaximumDrop = -15000.0;
        c.cMaxIterations = 40;
        c.cGravityConstant = -9.80665 / 0.3048;
        c.cMinimumAltitude = -1500.0;
        return c;
    }

    // A shot plus the storage its pointers refer to. Copies rebind the pointers.
    struct ShotSpec
    {
        std::string name;
        std::vector<double> mach, cd;
        std::vector<BCLIBCFFI_Wind> winds;
        Shot s;
        Cfg cfg;
        bool heavy = true; // short enough for the searches that run 30 to 100 integrations

        ShotSpec()
        {
            std::memset(&s, 0, sizeof s);
            cfg = default_config();
        }
        ShotSpec(const ShotSpec &o) { assign(o); }
        ShotSpec &operator=(const ShotSpec &o)
        {
            assign(o);
            return *this;
        }

        void set_table(const std::vector<DragPoint> &t)
        {
            mach.clear();
            cd.clear();
            for (size_t i = 0; i < t.size(); ++i)
            {
                mach.push_back(t[i].mach);
                cd.push_back(t[i].cd);
            }
            s.drag_table_size = static_cast<i32>(t.size());
        }
        void set_winds(const std::vector<BCLIBCFFI_Wind> &w)
        {
            winds = w;
            s.wind_count = static_cast<i32>(w.size());
        }
        // Pointers of `s` onto this object's storage (call after changing the vectors).
        const Shot &shot() const
        {
            Shot &m = const_cast<Shot &>(s);
            m.mach_data = mach.empty() ? nullptr : mach.data();
            m.cd_data = cd.empty() ? nullptr : cd.data();
            m.winds = winds.empty() ? nullptr : winds.data();
            return s;
        }

    private:
        void assign(const ShotSpec &o)
        {
            name = o.name;
            mach = o.mach;
            cd = o.cd;
            winds = o.winds;
            s = o.s;
            cfg = o.cfg;
            heavy = o.heavy;
        }
    };

    // The base shot: 175 gr .308 G7-like, 2700 fps, sight height 0.15 ft, twist 10 in, ICAO-ish air, level, no wind, no cant,
    // no Coriolis, 0.02 rad of elevation.
    inline ShotSpec base_shot(const char *name)
    {
        ShotSpec p;
        p.name = name;
        p.set_table(g7_table());
        Shot &s = p.s;
        s.bc = 0.243;
        s.weight_grain = 175.0;
        s.diameter_inch = 0.308;
        s.length_inch = 1.26;
        s.muzzle_velocity_fps = 2700.0;
        s.sight_height_ft = 0.15;
        s.twist_inch = 10.0;
        s.temp_c = 15.0;
        s.pressure_hpa = 1013.25;
        s.altitude_ft = 0.0;
        s.humidity = 0.0;
        s.look_angle_rad = 0.0;
        s.barrel_elevation_rad = 0.02;
        s.barrel_azimuth_rad = 0.0;
        s.cant_angle_rad = 0.0;
        s.latitude_deg = nan_();
        s.azimuth_deg = nan_();
        s.calc_step = 0.0; // the method default
        return p;
    }

    // ------------------------------------------------------------------------------------------------------------
    // The result of one call on either path
    // ------------------------------------------------------------------------------------------------------------
    struct Out
    {
        i32 rc = 0;           // the status returned (core path: the code of the error kind)
        i32 code = 0;         // err.code (equals rc on the ABI path)
        std::string msg;      // the error message
        double ef[3] = {0, 0, 0};
        i32 ei = 0;
        std::vector<double> perr; // interception payload: raw (8) + full (15) doubles
        std::vector<std::int64_t> nerr;
        std::vector<double> d;       // result doubles
        std::vector<std::int64_t> n; // result integers
        i32 steps = -1;              // integration_step_count after the call
    };

    template <class T>
    inline void push_base(std::vector<double> &d, const T &b)
    {
        d.push_back(b.time);
        d.push_back(b.px);
        d.push_back(b.py);
        d.push_back(b.pz);
        d.push_back(b.vx);
        d.push_back(b.vy);
        d.push_back(b.vz);
        d.push_back(b.mach);
    }
    template <class T>
    inline void push_traj(std::vector<double> &d, std::vector<std::int64_t> &n, const T &t)
    {
        d.push_back(t.time);
        d.push_back(t.distance_ft);
        d.push_back(t.velocity_fps);
        d.push_back(t.mach);
        d.push_back(t.height_ft);
        d.push_back(t.slant_height_ft);
        d.push_back(t.drop_angle_rad);
        d.push_back(t.windage_ft);
        d.push_back(t.windage_angle_rad);
        d.push_back(t.slant_distance_ft);
        d.push_back(t.angle_rad);
        d.push_back(t.density_ratio);
        d.push_back(t.drag);
        d.push_back(t.energy_ft_lb);
        d.push_back(t.ogw_lb);
        n.push_back(static_cast<std::int64_t>(t.flag));
    }

    // The status of each core error kind: the plan's table (1.3), written again here, without a default label.
    inline i32 core_code(const bclibc::BCLIBC_Error &e)
    {
        using K = bclibc::BCLIBC_Error::Kind;
        switch (e.kind())
        {
        case K::Logic: return BCLIBCFFI_ERR_LOGIC;
        case K::Domain: return BCLIBCFFI_ERR_DOMAIN;
        case K::Runtime: return BCLIBCFFI_ERR_RUNTIME;
        case K::OutOfRange: return BCLIBCFFI_ERR_OUT_OF_BOUNDS;
        case K::InvalidArgument: return BCLIBCFFI_ERR_INVALID_ARGUMENT;
        case K::SolverZeroFinding: return BCLIBCFFI_ERR_ZERO_FINDING;
        case K::SolverOutOfRange: return BCLIBCFFI_ERR_OUT_OF_RANGE;
        case K::SolverInterception: return BCLIBCFFI_ERR_INTERCEPTION;
        case K::SolverRuntime: return BCLIBCFFI_ERR_SOLVER_RUNTIME;
        }
        return -1;
    }

    // The error message as the ABI must carry it: what(), cut to 511 bytes.
    inline std::string core_message(const bclibc::BCLIBC_Error &e)
    {
        std::string s(e.what());
        if (s.size() > 511)
            s.resize(511);
        return s;
    }

    inline void fill_from_core(Out &o, const bclibc::BCLIBC_Error &e)
    {
        using namespace bclibc;
        o.rc = o.code = core_code(e);
        o.msg = core_message(e);
        if (const auto *p = e.payload<BCLIBC_SolverOutOfRangeError>())
        {
            o.ef[0] = p->requested_distance_ft;
            o.ef[1] = p->max_range_ft;
            o.ef[2] = p->look_angle_rad;
        }
        else if (const auto *p2 = e.payload<BCLIBC_SolverZeroFindingError>())
        {
            o.ef[0] = p2->zero_finding_error;
            o.ef[1] = p2->last_barrel_elevation_rad;
            o.ei = p2->iterations_count;
        }
        else if (const auto *p3 = e.payload<BCLIBC_OutOfRangeError>())
        {
            o.ef[0] = p3->requested;
            o.ef[1] = p3->minimum;
            o.ef[2] = p3->maximum;
        }
        else if (const auto *p4 = e.payload<BCLIBC_DomainError>())
        {
            o.ef[0] = p4->lhs;
            o.ef[1] = p4->rhs;
        }
        else if (const auto *p5 = e.payload<BCLIBC_SolverInterceptionError>())
        {
            push_base(o.perr, p5->raw_data);
            push_traj(o.perr, o.nerr, p5->full_data);
        }
    }

    inline void fill_from_abi(Out &o, i32 rc, const Err *err)
    {
        o.rc = rc;
        if (!err)
            return;
        // Contract of every fallible function (header, Error and status notes): err->code is the status returned; on
        // success the error is cleared (code, message, f64_*, i32_0); on failure the fields a code does not use are 0.
        V3_CHECK(err->code == rc);
        if (rc == BCLIBCFFI_OK)
        {
            V3_CHECK(err->message[0] == '\0' && err->f64_0 == 0.0 && err->f64_1 == 0.0 && err->f64_2 == 0.0 && err->i32_0 == 0);
        }
        else
        {
            V3_CHECK(bounded_len(err->message, sizeof err->message) < sizeof err->message);
            V3_CHECK(err->message[0] != '\0');
            // the bytes after the terminator are zero (header: the message is NUL-terminated, the tail zeroed)
            {
                const size_t n = bounded_len(err->message, sizeof err->message);
                bool tail_zero = true;
                for (size_t i = n; i < sizeof err->message; ++i)
                    tail_zero = tail_zero && err->message[i] == 0;
                V3_CHECK_CTX(tail_zero, "status %d: message bytes after the NUL are not all zero", (int)rc);
            }
            const bool uses_f0 = rc == BCLIBCFFI_ERR_OUT_OF_RANGE || rc == BCLIBCFFI_ERR_ZERO_FINDING ||
                                 rc == BCLIBCFFI_ERR_DOMAIN || rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS;
            const bool uses_f2 = rc == BCLIBCFFI_ERR_OUT_OF_RANGE || rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS;
            if (!uses_f0)
                V3_CHECK(err->f64_0 == 0.0 && err->f64_1 == 0.0);
            if (!uses_f2)
                V3_CHECK(err->f64_2 == 0.0);
            if (rc != BCLIBCFFI_ERR_ZERO_FINDING)
                V3_CHECK(err->i32_0 == 0);
        }
        o.code = err->code;
        o.msg = std::string(err->message, bounded_len(err->message, sizeof err->message));
        o.ef[0] = err->f64_0;
        o.ef[1] = err->f64_1;
        o.ef[2] = err->f64_2;
        o.ei = err->i32_0;
        if (rc == BCLIBCFFI_ERR_INTERCEPTION)
        {
            push_base(o.perr, err->raw_data);
            push_traj(o.perr, o.nerr, err->full_data);
        }
    }

    inline Err junk_err()
    {
        Err e;
        std::memset(&e, 0xA5, sizeof e);
        return e;
    }
    inline Err zero_err()
    {
        Err e;
        std::memset(&e, 0, sizeof e);
        return e;
    }

    // Prints the first difference of two outcomes; true if equal bit for bit.
    inline bool compare(const Out &a, const Out &b, const std::string &label)
    {
        ++g_checks;
        const char *why = nullptr;
        size_t at = 0;
        if (a.rc != b.rc)
            why = "status";
        else if (a.code != b.code)
            why = "err.code";
        else if (a.msg != b.msg)
            why = "message";
        else if (a.ei != b.ei)
            why = "i32_0";
        else if (a.steps != b.steps)
            why = "integration_step_count";
        else if (a.d.size() != b.d.size())
            why = "result size";
        else if (a.n != b.n)
            why = "result ints";
        else if (a.perr.size() != b.perr.size())
            why = "interception payload size";
        else if (a.nerr != b.nerr)
            why = "interception flag";
        if (!why)
        {
            for (int i = 0; i < 3; ++i)
                if (!same_bits(a.ef[i], b.ef[i]))
                {
                    why = "payload f64";
                    at = static_cast<size_t>(i);
                    break;
                }
        }
        if (!why)
            for (size_t i = 0; i < a.d.size(); ++i)
                if (!same_bits(a.d[i], b.d[i]))
                {
                    why = "result double";
                    at = i;
                    break;
                }
        if (!why)
            for (size_t i = 0; i < a.perr.size(); ++i)
                if (!same_bits(a.perr[i], b.perr[i]))
                {
                    why = "interception double";
                    at = i;
                    break;
                }
        if (!why)
            return true;
        ++g_failures;
        std::fprintf(stderr, "MISMATCH [%s]: %s (index %zu)\n  abi: rc %d code %d steps %d msg \"%s\"\n  core: rc %d code %d steps %d msg \"%s\"\n",
                     label.c_str(), why, at, (int)a.rc, (int)a.code, (int)a.steps, a.msg.c_str(), (int)b.rc, (int)b.code,
                     (int)b.steps, b.msg.c_str());
        if (std::string(why) == "result double" && at < a.d.size() && at < b.d.size())
            std::fprintf(stderr, "  abi %.17g vs core %.17g\n", a.d[at], b.d[at]);
        return false;
    }

    // ------------------------------------------------------------------------------------------------------------
    // The core path ("Ora"): what the old exts did, by hand
    // ------------------------------------------------------------------------------------------------------------
    struct Ora
    {
        bclibc::BCLIBC_BaseEngine eng;
        bclibc::BCLIBC_CashKarpIntegrator ck;
        bclibc::BCLIBC_DormandPrinceIntegrator dp;
        bclibc::BCLIBC_TsitourasIntegrator ts;
        i32 method = BCLIBCFFI_INTEGRATION_NONE;
        bool has_config = false;
        Cfg cfg;

        Ora()
        {
            eng.integration_step_count = 0;
            std::memset(&cfg, 0, sizeof cfg);
        }
        Ora(const Ora &) = delete;
        Ora &operator=(const Ora &) = delete;

        // The subclass __cinit__ of the exts. An adaptive method gets a fresh integrator (1e-6 / 1e-6).
        void set_method(i32 m)
        {
            using namespace bclibc;
            method = m;
            switch (m)
            {
            case BCLIBCFFI_INTEGRATION_RK4: eng.integrate_func = BCLIBC_IntegrateCallable(BCLIBC_integrateRK4); break;
            case BCLIBCFFI_INTEGRATION_EULER: eng.integrate_func = BCLIBC_IntegrateCallable(BCLIBC_integrateEULER); break;
            case BCLIBCFFI_INTEGRATION_VELOCITY_VERLET:
                eng.integrate_func = BCLIBC_IntegrateCallable(BCLIBC_integrateVELOCITY_VERLET);
                break;
            case BCLIBCFFI_INTEGRATION_CASH_KARP:
                ck = BCLIBC_CashKarpIntegrator();
                eng.integrate_func = BCLIBC_IntegrateCallable(std::ref(ck));
                break;
            case BCLIBCFFI_INTEGRATION_DORMAND_PRINCE:
                dp = BCLIBC_DormandPrinceIntegrator();
                eng.integrate_func = BCLIBC_IntegrateCallable(std::ref(dp));
                break;
            case BCLIBCFFI_INTEGRATION_TSITOURAS:
                ts = BCLIBC_TsitourasIntegrator();
                eng.integrate_func = BCLIBC_IntegrateCallable(std::ref(ts));
                break;
            default: eng.integrate_func = BCLIBC_IntegrateCallable(); break;
            }
        }

        // _init_trajectory: config and gravity vector.
        void set_config(const Cfg &c)
        {
            cfg = c;
            has_config = true;
            eng.config = bclibc::BCLIBC_Config(c.cStepMultiplier, c.cZeroFindingAccuracy, c.cMinimumVelocity, c.cMaximumDrop,
                                               c.cMaxIterations, c.cGravityConstant, c.cMinimumAltitude);
            eng.gravity_vector = bclibc::BCLIBC_V3dT(0.0, c.cGravityConstant, 0.0);
        }

        // _init_trajectory: the shot through BCLIBC_Shot::to_shot_props(). The core error, if any, is returned.
        bool set_shot(const Shot &s, Out *fail = nullptr)
        {
            using namespace bclibc;
            std::vector<BCLIBC_Wind> w;
            for (i32 i = 0; i < s.wind_count; ++i)
                w.push_back(BCLIBC_Wind(s.winds[i].velocity_fps, s.winds[i].direction_from_rad, s.winds[i].until_distance_ft,
                                        s.winds[i].max_distance_ft));
            BCLIBC_Shot sh;
            sh.bc = s.bc;
            sh.weight_grain = s.weight_grain;
            sh.diameter_inch = s.diameter_inch;
            sh.length_inch = s.length_inch;
            sh.muzzle_velocity_fps = s.muzzle_velocity_fps;
            sh.stability_coefficient = 0.0;
            sh.mach_data = s.mach_data;
            sh.cd_data = s.cd_data;
            sh.drag_table_size = s.drag_table_size;
            sh.sight_height_ft = s.sight_height_ft;
            sh.twist_inch = s.twist_inch;
            sh.temp_c = s.temp_c;
            sh.pressure_hpa = s.pressure_hpa;
            sh.altitude_ft = s.altitude_ft;
            sh.humidity = s.humidity;
            sh.winds = w.empty() ? nullptr : w.data();
            sh.wind_count = static_cast<int>(w.size());
            sh.look_angle_rad = s.look_angle_rad;
            sh.barrel_elevation_rad = s.barrel_elevation_rad;
            sh.barrel_azimuth_rad = s.barrel_azimuth_rad;
            sh.cant_angle_rad = s.cant_angle_rad;
            sh.latitude_deg = s.latitude_deg;
            sh.azimuth_deg = s.azimuth_deg;
            // The exts passed calc_step = DEFAULT_TIME_STEP * cStepMultiplier; the ABI takes a positive calc_step as it is.
            sh.calc_step = (s.calc_step > 0.0) ? s.calc_step : base_step(method) * cfg.cStepMultiplier;
            const auto r = sh.to_shot_props();
            if (bclibc::has_error(r))
            {
                if (fail)
                    fill_from_core(*fail, r.error());
                return false;
            }
            eng.shot = r.value();
            return true;
        }

        // engines.pyx: the tolerance push of an adaptive engine.
        Out set_tolerances(double rtol, double atol)
        {
            Out o;
            bclibc::BCLIBC_Result<std::monostate> r = std::monostate{};
            switch (method)
            {
            case BCLIBCFFI_INTEGRATION_CASH_KARP:
                r = ck.set_relative_tolerance(rtol);
                if (!bclibc::has_error(r))
                    r = ck.set_absolute_tolerance(atol);
                break;
            case BCLIBCFFI_INTEGRATION_DORMAND_PRINCE:
                r = dp.set_relative_tolerance(rtol);
                if (!bclibc::has_error(r))
                    r = dp.set_absolute_tolerance(atol);
                break;
            case BCLIBCFFI_INTEGRATION_TSITOURAS:
                r = ts.set_relative_tolerance(rtol);
                if (!bclibc::has_error(r))
                    r = ts.set_absolute_tolerance(atol);
                break;
            default: break;
            }
            if (bclibc::has_error(r))
                fill_from_core(o, r.error());
            return o;
        }

        void stats(i32 &accepted, i32 &rejected) const
        {
            int a = 0, r = 0;
            switch (method)
            {
            case BCLIBCFFI_INTEGRATION_CASH_KARP: ck.get_stats(a, r); break;
            case BCLIBCFFI_INTEGRATION_DORMAND_PRINCE: dp.get_stats(a, r); break;
            case BCLIBCFFI_INTEGRATION_TSITOURAS: ts.get_stats(a, r); break;
            default: break;
            }
            accepted = a;
            rejected = r;
        }
    };

    // ------------------------------------------------------------------------------------------------------------
    // The ABI path ("Abi")
    // ------------------------------------------------------------------------------------------------------------
    struct Abi
    {
        Eng *e = nullptr;
        Abi()
        {
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_create(&e, &er);
            V3_CHECK(rc == BCLIBCFFI_OK && e != nullptr);
        }
        ~Abi() { BCLIBCFFI_engine_destroy(e); }
        Abi(const Abi &) = delete;
        Abi &operator=(const Abi &) = delete;
    };

    inline i32 abi_steps(const Eng *e)
    {
        BCLIBCFFI_StepStats st;
        std::memset(&st, 0xCD, sizeof st);
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_get_step_stats(e, &st, &er);
        return rc == BCLIBCFFI_OK ? st.integration_step_count : -1;
    }

    // Pattern the out-parameters are filled with before a call; a failed call must not change them.
    template <class T>
    struct Canary
    {
        T v;
        Canary() { std::memset(&v, 0xCD, sizeof v); }
        bool untouched() const
        {
            T w;
            std::memset(&w, 0xCD, sizeof w);
            return std::memcmp(&v, &w, sizeof v) == 0;
        }
    };

    // One engine on each path, set up the same way.
    struct Pair
    {
        ShotSpec spec;
        i32 method;
        Abi abi;
        std::unique_ptr<Ora> ora;

        Pair(const ShotSpec &sp, i32 m, bool with_shot = true) : spec(sp), method(m), ora(new Ora())
        {
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(abi.e, m, &er) == BCLIBCFFI_OK);
            ora->set_method(m);
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(abi.e, &spec.cfg, &er) == BCLIBCFFI_OK);
            ora->set_config(spec.cfg);
            if (with_shot)
                reshot();
        }
        // set_shot on both (the exts did it before every call).
        void reshot()
        {
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_set_shot(abi.e, &spec.shot(), &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_OK, "set_shot of %s: rc %d: %s", spec.name.c_str(), (int)rc, er.message);
            V3_CHECK(ora->set_shot(spec.shot()));
        }
        void tolerances(double rtol, double atol)
        {
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_set_tolerances(abi.e, rtol, atol, &er);
            Out o = ora->set_tolerances(rtol, atol);
            V3_CHECK(rc == o.rc);
        }
        std::string tag(const char *op) const { return spec.name + "/" + method_name(method) + "/" + op; }
    };

    // ------------------------------------------------------------------------------------------------------------
    // The 12 operations, on both paths. Each returns an Out; `canary` checks that a failing ABI call left its
    // out-parameters alone.
    // ------------------------------------------------------------------------------------------------------------

    // ---- integrate ----
    inline Out abi_integrate(Abi &a, double range, double rstep, double tstep, i32 flags, bool *outs_ok = nullptr)
    {
        Out o;
        const Traj *recs = reinterpret_cast<const Traj *>(&o);
        i32 count = -7, reason = -9;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_integrate(a.e, range, rstep, tstep, flags, nullptr, &recs, &count, &reason, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            o.n.push_back(count);
            o.n.push_back(reason);
            if (count == 0)
                V3_CHECK(recs == nullptr);
            for (i32 i = 0; i < count; ++i)
                push_traj(o.d, o.n, recs[i]);
        }
        else if (outs_ok)
            *outs_ok = (recs == nullptr && count == 0 && reason == 0);
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_integrate(Ora &c, double range, double rstep, double tstep, i32 flags)
    {
        Out o;
        std::vector<bclibc::BCLIBC_TrajectoryData> recs;
        bclibc::BCLIBC_TerminationReason reason = bclibc::BCLIBC_TerminationReason::NO_TERMINATE;
        const auto r = c.eng.integrate_filtered(range, rstep, tstep, static_cast<bclibc::BCLIBC_TrajFlag>(flags), recs, reason,
                                                nullptr);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            o.n.push_back(static_cast<std::int64_t>(recs.size()));
            o.n.push_back(static_cast<std::int64_t>(reason));
            for (size_t i = 0; i < recs.size(); ++i)
                push_traj(o.d, o.n, recs[i]);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- integrate_at ----
    inline Out abi_integrate_at(Abi &a, i32 key, double target, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<Base> raw;
        Canary<Traj> full;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_integrate_at(a.e, key, target, &raw.v, &full.v, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            push_base(o.d, raw.v);
            push_traj(o.d, o.n, full.v);
        }
        else if (outs_ok)
            *outs_ok = raw.untouched() && full.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_integrate_at(Ora &c, i32 key, double target)
    {
        Out o;
        bclibc::BCLIBC_BaseTrajData raw;
        bclibc::BCLIBC_TrajectoryData full;
        const auto r = c.eng.integrate_at(static_cast<bclibc::BCLIBC_BaseTrajData_InterpKey>(key), target, raw, full);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            push_base(o.d, raw);
            push_traj(o.d, o.n, full);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- find_apex ----
    inline Out abi_find_apex(Abi &a, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<Base> apex;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_find_apex(a.e, &apex.v, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
            push_base(o.d, apex.v);
        else if (outs_ok)
            *outs_ok = apex.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_find_apex(Ora &c)
    {
        Out o;
        bclibc::BCLIBC_BaseTrajData apex;
        const auto r = c.eng.find_apex(apex);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
            push_base(o.d, apex);
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- error_at_distance ----
    inline Out abi_error_at_distance(Abi &a, double angle, double tx, double ty, bool want_hit, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<double> val;
        Canary<Base> hit;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_error_at_distance(a.e, angle, tx, ty, &val.v, want_hit ? &hit.v : nullptr, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            o.d.push_back(val.v);
            if (want_hit)
                push_base(o.d, hit.v);
        }
        else if (outs_ok)
            *outs_ok = val.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_error_at_distance(Ora &c, double angle, double tx, double ty, bool want_hit)
    {
        Out o;
        bclibc::BCLIBC_BaseTrajData hit;
        const auto r = c.eng.error_at_distance(angle, tx, ty, want_hit ? &hit : nullptr);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            o.d.push_back(r.value());
            if (want_hit)
                push_base(o.d, hit);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- init_zero_calculation ----
    inline Out abi_init_zero(Abi &a, double distance, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<BCLIBCFFI_ZeroInit> z;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_init_zero_calculation(a.e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &z.v, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            o.n.push_back(z.v.status);
            o.d.push_back(z.v.look_angle_rad);
            o.d.push_back(z.v.slant_range_ft);
            o.d.push_back(z.v.target_x_ft);
            o.d.push_back(z.v.target_y_ft);
            o.d.push_back(z.v.start_height_ft);
        }
        else if (outs_ok)
            *outs_ok = z.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_init_zero(Ora &c, double distance)
    {
        Out o;
        bclibc::BCLIBC_ZeroInitialData z;
        std::memset(&z, 0, sizeof z);
        const auto r = c.eng.init_zero_calculation(distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, z);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            o.n.push_back(static_cast<std::int64_t>(z.status));
            o.d.push_back(z.look_angle_rad);
            o.d.push_back(z.slant_range_ft);
            o.d.push_back(z.target_x_ft);
            o.d.push_back(z.target_y_ft);
            o.d.push_back(z.start_height_ft);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- find_max_range ----
    inline Out abi_find_max_range(Abi &a, double lo_deg, double hi_deg, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<BCLIBCFFI_MaxRangeResult> m;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_find_max_range(a.e, lo_deg, hi_deg, kApexIsMaxRangeRad, &m.v, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            o.d.push_back(m.v.max_range_ft);
            o.d.push_back(m.v.angle_at_max_rad);
        }
        else if (outs_ok)
            *outs_ok = m.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_find_max_range(Ora &c, double lo_deg, double hi_deg)
    {
        Out o;
        const auto r = c.eng.find_max_range(lo_deg, hi_deg, kApexIsMaxRangeRad);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            o.d.push_back(r.value().max_range_ft);
            o.d.push_back(r.value().angle_at_max_rad);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- the four angle searches: 0 zero_angle_with_fallback, 1 zero_angle (Newton), 2 find_zero_angle low, 3 lofted ----
    enum AngleOp
    {
        kZeroAngleFallback = 0,
        kZeroAngleNewton = 1,
        kFindZeroAngleLow = 2,
        kFindZeroAngleLofted = 3
    };
    inline const char *angle_op_name(int op)
    {
        static const char *names[] = {"zero_angle_with_fallback", "zero_angle", "find_zero_angle(low)", "find_zero_angle(lofted)"};
        return names[op];
    }
    inline Out abi_angle_op(Abi &a, int op, double distance, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<double> ang;
        Err er = junk_err();
        i32 rc = BCLIBCFFI_ERR_RUNTIME;
        switch (op)
        {
        case kZeroAngleFallback:
            rc = BCLIBCFFI_engine_zero_angle_with_fallback(a.e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &ang.v, &er);
            break;
        case kZeroAngleNewton:
            rc = BCLIBCFFI_engine_zero_angle(a.e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &ang.v, &er);
            break;
        case kFindZeroAngleLow:
            rc = BCLIBCFFI_engine_find_zero_angle(a.e, distance, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &ang.v, &er);
            break;
        default:
            rc = BCLIBCFFI_engine_find_zero_angle(a.e, distance, 1, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &ang.v, &er);
            break;
        }
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
            o.d.push_back(ang.v);
        else if (outs_ok)
            *outs_ok = ang.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_angle_op(Ora &c, int op, double distance)
    {
        Out o;
        bclibc::BCLIBC_Result<double> r = 0.0;
        switch (op)
        {
        case kZeroAngleFallback: r = c.eng.zero_angle_with_fallback(distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt); break;
        case kZeroAngleNewton: r = c.eng.zero_angle(distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt); break;
        case kFindZeroAngleLow: r = c.eng.find_zero_angle(distance, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt); break;
        default: r = c.eng.find_zero_angle(distance, 1, kApexIsMaxRangeRad, kAllowedZeroErrorFt); break;
        }
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
            o.d.push_back(r.value());
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- the three point searches: 0 zero_point_with_fallback, 1 find_zero_point low, 2 find_zero_point lofted ----
    inline const char *point_op_name(int op)
    {
        static const char *names[] = {"zero_point_with_fallback", "find_zero_point(low)", "find_zero_point(lofted)"};
        return names[op];
    }
    inline Out abi_point_op(Abi &a, int op, double distance, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<BCLIBCFFI_ZeroPointResult> z;
        Err er = junk_err();
        i32 rc;
        if (op == 0)
            rc = BCLIBCFFI_engine_zero_point_with_fallback(a.e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &z.v, &er);
        else
            rc = BCLIBCFFI_engine_find_zero_point(a.e, distance, op == 2 ? 1 : 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &z.v,
                                                  &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            o.n.push_back(z.v.has_point);
            o.d.push_back(z.v.angle_rad);
            if (z.v.has_point == 1)
                push_traj(o.d, o.n, z.v.point);
        }
        else if (outs_ok)
            *outs_ok = z.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_point_op(Ora &c, int op, double distance)
    {
        Out o;
        bclibc::BCLIBC_Result<bclibc::BCLIBC_ZeroPointResult> r = bclibc::BCLIBC_ZeroPointResult();
        if (op == 0)
            r = c.eng.zero_point_with_fallback(distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt);
        else
            r = c.eng.find_zero_point(distance, op == 2 ? 1 : 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            o.n.push_back(r.value().has_point ? 1 : 0);
            o.d.push_back(r.value().angle_rad);
            if (r.value().has_point)
                push_traj(o.d, o.n, r.value().point);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- range_for_angle (the checked form) ----
    inline Out abi_range_for_angle(Abi &a, double angle, bool *outs_ok = nullptr)
    {
        Out o;
        Canary<double> v;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_range_for_angle(a.e, angle, &v.v, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
            o.d.push_back(v.v);
        else if (outs_ok)
            *outs_ok = v.untouched();
        o.steps = abi_steps(a.e);
        return o;
    }
    inline Out ora_range_for_angle(Ora &c, double angle)
    {
        Out o;
        const auto r = c.eng.range_for_angle_checked(angle);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
            o.d.push_back(r.value());
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // ---- trajectory_data_from_base ----
    inline Out abi_from_base(const Abi &a, const Base &raw, i32 flag)
    {
        Out o;
        Canary<Traj> t;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_trajectory_data_from_base(a.e, &raw, flag, &t.v, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
            push_traj(o.d, o.n, t.v);
        o.steps = 0;
        return o;
    }
    inline Out ora_from_base(const Ora &c, const Base &raw, i32 flag)
    {
        Out o;
        bclibc::BCLIBC_BaseTrajData b(raw.time, raw.px, raw.py, raw.pz, raw.vx, raw.vy, raw.vz, raw.mach);
        const auto r = bclibc::BCLIBC_TrajectoryData::from_base(c.eng.shot, b, static_cast<bclibc::BCLIBC_TrajFlag>(flag));
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
            push_traj(o.d, o.n, r.value());
        o.steps = 0;
        return o;
    }

    // ------------------------------------------------------------------------------------------------------------
    // Small helpers for the tests
    // ------------------------------------------------------------------------------------------------------------
    inline double target_x(double slant_ft, double look) { return slant_ft * std::cos(look); }
    inline double target_y(double slant_ft, double look) { return slant_ft * std::sin(look); }

    inline bool has_text(const std::string &s, const char *needle) { return s.find(needle) != std::string::npos; }

    inline int finish(const char *name)
    {
        if (g_failures != 0)
        {
            std::fprintf(stderr, "%s: %d of %ld checks FAILED\n", name, g_failures, g_checks);
            return 1;
        }
        std::printf("%s: OK (%ld checks)\n", name, g_checks);
        return 0;
    }
} // namespace v3t

#endif // BCLIBC_TESTS_FFI_V3_HARNESS_HPP
