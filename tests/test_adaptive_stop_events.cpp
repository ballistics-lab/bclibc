// test_adaptive_stop_events.cpp -- the adaptive (embedded RK45) engines end a flight AT the event that stops it.
//
// A shot that stops on a minimum velocity, a minimum altitude or a maximum drop used to end at the END of the accepted step
// that crossed the limit. An adaptive step is wide (up to 64 x calc_step, about 0.16 s at the default step), so the terminal
// row lay up to 60 ft past the limit and, with a time-step request, rows between the event and the step end were emitted.
// The Python SciPy engine (adaptive RK45 with terminal events) ends at the event; the fixed-step engines end within one
// small step of it. The adaptive loop now locates the event on the dense output of the step and ends the step there.
//
// Shots are those of tests/convergence (steep_down_45: 45 deg downhill, default minimum altitude -1500 ft; min_velocity_stop:
// .308 G7, cMinimumVelocity 1200 fps). References (numbers measured, not re-recorded from this core):
//   steep_down_45:     SciPy engine t=1.06215 s, height -1500.00 ft, 1505.1 fps;  RK4 (x0.25 step) 1.0625 s, -1500.41 ft
//   min_velocity_stop: SciPy engine t=1.58849 s, 1200.00 fps
// The fixed-step methods must end exactly where they did (their last row is asserted against the previous values).

#include "bclibc.hpp"
#include "ffi_shot_calls.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                                                                  \
    do                                                                                               \
    {                                                                                                \
        if (!(cond))                                                                                 \
        {                                                                                            \
            std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
            ++failures;                                                                              \
        }                                                                                            \
    } while (0)

static const double kFtPerM = 1.0 / 0.3048;
static const double kPi = 3.14159265358979323846;

// .308 175 gr, bc 0.25 G7, 800 m/s
struct G7Point
{
    double mach, cd;
};
static const G7Point kG7[] = {
#include "g7_table.inc"
};
static const int kG7Size = static_cast<int>(sizeof kG7 / sizeof kG7[0]);
static double g_mach[sizeof kG7 / sizeof kG7[0]];
static double g_cd[sizeof kG7 / sizeof kG7[0]];

static sc::Shot make_shot(int32_t method, double look_deg, double elevation_deg)
{
    for (int i = 0; i < kG7Size; ++i)
    {
        g_mach[i] = kG7[i].mach;
        g_cd[i] = kG7[i].cd;
    }
    sc::Shot s;
    std::memset(&s, 0, sizeof s);
    s.bc = 0.25;
    s.weight_grain = 175.0;
    s.diameter_inch = 0.308;
    s.length_inch = 1.24;
    s.muzzle_velocity_fps = 800.0 * kFtPerM;
    s.sight_height_ft = 2.0 / 12.0;
    s.twist_inch = 11.0;
    s.temp_c = 15.0;
    s.pressure_hpa = 1013.25;
    s.humidity = 0.0;
    s.mach_data = g_mach;
    s.cd_data = g_cd;
    s.drag_table_size = kG7Size;
    s.look_angle_rad = look_deg * kPi / 180.0;
    s.barrel_elevation_rad = elevation_deg * kPi / 180.0;
    s.latitude_deg = std::nan("");
    s.azimuth_deg = std::nan("");
    s.config.cStepMultiplier = 1.0;
    s.config.cZeroFindingAccuracy = 5e-6;
    s.config.cMinimumVelocity = 50.0;
    s.config.cMaximumDrop = -15000.0;
    s.config.cMaxIterations = 40;
    s.config.cGravityConstant = -9.80665 / 0.3048;
    s.config.cMinimumAltitude = -1500.0;
    s.method = static_cast<BCLIBCFFI_IntegrationMethod>(method);
    return s;
}

struct Row
{
    int32_t flag;
    double time, x, height, velocity;
};

static bool run(const sc::Shot &shot, bool adaptive, double rtol, double limit_m, double dist_step_m, double time_step,
                std::vector<Row> &out, int32_t &reason)
{
    sc::TrajectoryRequest req;
    std::memset(&req, 0, sizeof req);
    req.range_limit_ft = limit_m * kFtPerM;
    req.range_step_ft = dist_step_m * kFtPerM;
    req.time_step = time_step;
    req.filter_flags = BCLIBCFFI_TRAJ_FLAG_RANGE;
    BCLIBCFFI_TrajectoryData *rows = nullptr;
    int32_t n = 0, n_dense = 0;
    reason = -1;
    sc::DenseStep *dense = nullptr;
    BCLIBCFFI_Error err;
    std::memset(&err, 0, sizeof err);
    int32_t rc;
    if (adaptive)
        rc = sc::integrate_adaptive_shot(&shot, shot.method, rtol, rtol, &req, 0, &rows, &n, &dense, &n_dense, &reason,
                                         nullptr, &err);
    else
        rc = sc::integrate_dense_shot(&shot, &req, 0, &rows, &n, &dense, &n_dense, &reason, &err);
    if (rc != BCLIBCFFI_OK)
    {
        std::fprintf(stderr, "  rc %d: %s\n", (int)rc, err.message);
        return false;
    }
    for (int i = 0; i < n; ++i)
        out.push_back({rows[i].flag, rows[i].time, rows[i].distance_ft, rows[i].height_ft, rows[i].velocity_fps});
    sc::free_trajectory(rows);
    sc::free_base_trajectory(dense);
    return true;
}

static const struct
{
    const char *name;
    int32_t id;
} kAdaptive[] = {{"cash_karp", BCLIBCFFI_INTEGRATION_CASH_KARP},
                 {"dormand_prince", BCLIBCFFI_INTEGRATION_DORMAND_PRINCE},
                 {"tsitouras", BCLIBCFFI_INTEGRATION_TSITOURAS}};

static const bool kPrint = std::getenv("BCLIBC_PRINT_ROWS") != nullptr;

// ---- adaptive: the last row lies on the limit, no row lies beyond it ------------------------------------------------
// limit_kind: 'v' minimum velocity (fps), 'h' height (ft, minimum altitude or maximum drop)
static void expect_on_limit(const char *what, const sc::Shot &shot, int32_t method, double rtol, double time_step, char kind,
                            double limit, double band, int32_t want_reason, double ref_time)
{
    std::vector<Row> rows;
    int32_t reason = -1;
    CHECK(run(shot, true, rtol, 1500.0, 100.0, time_step, rows, reason));
    if (rows.empty())
    {
        CHECK(!rows.empty());
        return;
    }
    const Row &last = rows.back();
    const double at = kind == 'v' ? last.velocity : last.height;
    if (kPrint)
        std::printf("%-34s rtol %.0e ts %.2f: n=%zu reason=%d t=%.5f h=%.3f v=%.3f\n", what, rtol, time_step, rows.size(),
                    (int)reason, last.time, last.height, last.velocity);
    bool ok = reason == want_reason && std::fabs(at - limit) <= band;
    // no row beyond the limit (1e-6: the interpolation noise of a row on the limit itself)
    for (const Row &r : rows)
        ok = ok && (kind == 'v' ? r.velocity >= limit - 1e-6 : r.height >= limit - 1e-6);
    // the row times are strictly increasing
    for (size_t i = 1; i < rows.size(); ++i)
        ok = ok && rows[i].time > rows[i - 1].time;
    if (ref_time > 0.0)
        ok = ok && std::fabs(last.time - ref_time) <= 2e-3;
    if (!ok)
    {
        std::fprintf(stderr, "  %s: reason %d (want %d), %zu rows, last t=%.5f h=%.3f v=%.3f (limit %.3f band %.3f)\n", what,
                     (int)reason, (int)want_reason, rows.size(), last.time, last.height, last.velocity, limit, band);
    }
    CHECK(ok);
}

// ---- fixed step: the last row is the step end, as before ------------------------------------------------------------
static void expect_fixed(const char *what, const sc::Shot &shot, double want_time, double want_height, double want_velocity)
{
    std::vector<Row> rows;
    int32_t reason = -1;
    CHECK(run(shot, false, 0.0, 1500.0, 100.0, 0.0, rows, reason));
    if (rows.empty())
    {
        CHECK(!rows.empty());
        return;
    }
    const Row &last = rows.back();
    if (kPrint)
        std::printf("%-34s fixed: n=%zu reason=%d t=%.10f h=%.10f v=%.10f\n", what, rows.size(), (int)reason, last.time,
                    last.height, last.velocity);
    const bool ok = (std::fabs(last.time - want_time) <= 1e-9 && std::fabs(last.height - want_height) <= 1e-6 &&
                                        std::fabs(last.velocity - want_velocity) <= 1e-6);
    if (!ok)
        std::fprintf(stderr, "  %s (fixed): t=%.10f h=%.10f v=%.10f, want %.10f %.10f %.10f\n", what, last.time, last.height,
                     last.velocity, want_time, want_height, want_velocity);
    CHECK(ok);
}

int main()
{
    const double kSteepElev = -45.0 + 0.079;
    const double kLevelElev = 0.165;

    // -- fixed-step engines: unchanged ----------------------------------------------------------------------------
    // (time, height, velocity of the last row, measured on the core before the change)
    expect_fixed("steep_down_45 rk4", make_shot(BCLIBCFFI_INTEGRATION_RK4, -45.0, kSteepElev), 1.0625, -1500.5175380458, 1505.1244275720);
    expect_fixed("steep_down_45 euler", make_shot(BCLIBCFFI_INTEGRATION_EULER, -45.0, kSteepElev), 1.0625547749, -1500.3104624828, 1504.7353065611);
    expect_fixed("steep_down_45 verlet", make_shot(BCLIBCFFI_INTEGRATION_VELOCITY_VERLET, -45.0, kSteepElev), 1.0630000000, -1500.9361192895, 1504.5244704402);
    {
        sc::Shot s = make_shot(BCLIBCFFI_INTEGRATION_RK4, 0.0, kLevelElev);
        s.config.cMinimumVelocity = 1200.0;
        expect_fixed("min_velocity_stop rk4", s, 1.59, -23.9312861484, 1199.4941013224);
        s.method = BCLIBCFFI_INTEGRATION_EULER;
        expect_fixed("min_velocity_stop euler", s, 1.5883332618, -23.8829496065, 1199.9910547561);
        s.method = BCLIBCFFI_INTEGRATION_VELOCITY_VERLET;
        expect_fixed("min_velocity_stop verlet", s, 1.589, -23.8973701809, 1199.7521745167);
    }

    // -- adaptive engines ------------------------------------------------------------------------------------------
    const double rtols[] = {1e-6, 1e-8};
    for (const auto &m : kAdaptive)
    {
        for (const double rtol : rtols)
        {
            for (const double ts : {0.0, 0.02})
            {
                char what[80];
                // minimum altitude (the downward leg of a steep downhill shot): SciPy ends at 1.06215 s, -1500.00 ft
                std::snprintf(what, sizeof what, "steep_down_45 %s", m.name);
                expect_on_limit(what, make_shot(m.id, -45.0, kSteepElev), m.id, rtol, ts, 'h', -1500.0, 0.1,
                                BCLIBCFFI_TERM_MINIMUM_ALTITUDE_REACHED, 1.06215);

                // minimum velocity 1200 fps: SciPy ends at 1.58849 s, 1200.00 fps
                std::snprintf(what, sizeof what, "min_velocity_stop %s", m.name);
                sc::Shot v = make_shot(m.id, 0.0, kLevelElev);
                v.config.cMinimumVelocity = 1200.0;
                expect_on_limit(what, v, m.id, rtol, ts, 'v', 1200.0, 0.1, BCLIBCFFI_TERM_MINIMUM_VELOCITY_REACHED, 1.58849);

                // maximum drop: 3 ft below the start height (the limit also carries the sight height of the shot)
                std::snprintf(what, sizeof what, "max_drop %s", m.name);
                sc::Shot d = make_shot(m.id, 0.0, kLevelElev);
                d.config.cMaximumDrop = -3.0;
                expect_on_limit(what, d, m.id, rtol, ts, 'h', -3.0 - 2.0 / 12.0, 0.1, BCLIBCFFI_TERM_MAXIMUM_DROP_REACHED, 0.0);
            }
        }
    }

    if (failures)
    {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::puts("bclibc_test_adaptive_stop_events: all checks passed");
    return EXIT_SUCCESS;
}
