// test_adaptive_endings.cpp -- two properties of the adaptive (embedded RK45) engines that the fixed-step engines have
// trivially because their step is tiny:
//
//  1. A wind-segment boundary is a step in the ODE; the step must not straddle it. Dormand-Prince and Tsitouras clamp dt at
//     the boundary; Cash-Karp did not, and carried the wind of the segment the step STARTED in across the whole step (a
//     0.9 ft crosswind error after the first boundary of a 1000 m shot, which does not shrink with the tolerance as fast as
//     the step does). The Python spec test (tests/test_dormand_prince.py::test_wind_transition_has_no_stale_fsal_derivative)
//     bounds the windage of such a shot by 0.5 inch against a fine-step RK4; the same bound is checked here for all three.
//
//  2. No time row lies beyond the range limit. A wide adaptive step that crosses the range limit holds the row at the limit
//     AND, when the time step is smaller than the part of the step past the limit, time rows after it. The Python SciPy
//     engine cuts its time schedule at the time of the range-limit crossing; so must the filter. The number of rows must
//     equal that of RK4 (the pure-Python reference), as in test_time_rows_before_range_end.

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

static const double kMachG7[] = {0.0, 0.8, 1.2, 3.0};
static const double kCdG7[] = {0.12, 0.13, 0.38, 0.30};
static const double kFtPerM = 1.0 / 0.3048;

struct Case
{
    const char *name;
    double bc, weight_gr, diameter_in, length_in, mv_mps, elevation_deg;
};

static sc::Shot make_shot(const Case &c, int32_t method, double step_multiplier, const BCLIBCFFI_Wind *winds, int wind_count)
{
    sc::Shot s;
    std::memset(&s, 0, sizeof s);
    s.bc = c.bc;
    s.weight_grain = c.weight_gr;
    s.diameter_inch = c.diameter_in;
    s.length_inch = c.length_in;
    s.muzzle_velocity_fps = c.mv_mps * kFtPerM;
    s.sight_height_ft = 0.1;
    s.twist_inch = 10.0;
    s.temp_c = 15.0;
    s.pressure_hpa = 1013.25;
    s.humidity = 0.0;
    s.mach_data = kMachG7;
    s.cd_data = kCdG7;
    s.drag_table_size = 4;
    s.barrel_elevation_rad = c.elevation_deg * M_PI / 180.0;
    s.latitude_deg = std::nan("");
    s.azimuth_deg = std::nan("");
    s.winds = winds;
    s.wind_count = wind_count;
    s.config.cStepMultiplier = step_multiplier;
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
    double time, x, windage;
};

static bool run(const sc::Shot &shot, bool adaptive, double limit_m, double dist_step_m, double time_step, std::vector<Row> &out)
{
    sc::TrajectoryRequest req;
    std::memset(&req, 0, sizeof req);
    req.range_limit_ft = limit_m * kFtPerM;
    req.range_step_ft = dist_step_m * kFtPerM;
    req.time_step = time_step;
    req.filter_flags = BCLIBCFFI_TRAJ_FLAG_RANGE;
    BCLIBCFFI_TrajectoryData *rows = nullptr;
    int32_t n = 0, reason = -1, n_dense = 0;
    sc::DenseStep *dense = nullptr;
    BCLIBCFFI_Error err;
    std::memset(&err, 0, sizeof err);
    int32_t rc;
    if (adaptive)
        rc = sc::integrate_adaptive_shot(&shot, shot.method, 1e-6, 1e-6, &req, 0, &rows, &n, &dense, &n_dense, &reason,
                                         nullptr, &err);
    else
        rc = sc::integrate_dense_shot(&shot, &req, 0, &rows, &n, &dense, &n_dense, &reason, &err);
    if (rc != BCLIBCFFI_OK)
    {
        std::fprintf(stderr, "  rc %d: %s\n", (int)rc, err.message);
        return false;
    }
    for (int i = 0; i < n; ++i)
        out.push_back({rows[i].flag, rows[i].time, rows[i].distance_ft, rows[i].windage_ft});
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

// ---- 1. wind boundary ------------------------------------------------------------------------------------------------
static void test_wind_boundary()
{
    const Case rifle = {"rifle", 0.22, 175.0, 0.308, 1.24, 800.0, 0.05};
    // calm to 40 m, then 12 m/s across (the shot of the Python spec test), to 2000 m
    BCLIBCFFI_Wind winds[2];
    winds[0] = {0.0, M_PI / 2, 40.0 * kFtPerM, 0.0};
    winds[1] = {12.0 * kFtPerM, M_PI / 2, 2000.0 * kFtPerM, 0.0};
    std::vector<Row> ref;
    CHECK(run(make_shot(rifle, BCLIBCFFI_INTEGRATION_RK4, 0.1, winds, 2), false, 1000.0, 50.0, 0.0, ref));
    const double kTolFt = 0.5 / 12.0; // 0.5 inch
    for (const auto &m : kAdaptive)
    {
        std::vector<Row> got;
        CHECK(run(make_shot(rifle, m.id, 1.0, winds, 2), true, 1000.0, 50.0, 0.0, got));
        CHECK(got.size() == ref.size());
        double worst = 0.0;
        for (size_t i = 0; i < got.size() && i < ref.size(); ++i)
            worst = std::fmax(worst, std::fabs(got[i].windage - ref[i].windage));
        std::fprintf(stderr, "  wind boundary %-14s max |windage - rk4(0.1)| = %.4f ft (bound %.4f)\n", m.name, worst, kTolFt);
        if (!(worst <= kTolFt))
            std::fprintf(stderr, "FAILED wind boundary %s\n", m.name);
        CHECK(worst <= kTolFt);
    }
}

// ---- 2. no time row beyond the range limit --------------------------------------------------------------------------
static void test_time_rows_end_at_range_limit(const Case &c, double limit_m, double dist_step_m, double time_step)
{
    std::vector<Row> ref;
    CHECK(run(make_shot(c, BCLIBCFFI_INTEGRATION_RK4, 1.0, nullptr, 0), false, limit_m, dist_step_m, time_step, ref));
    for (const auto &m : kAdaptive)
    {
        std::vector<Row> got;
        CHECK(run(make_shot(c, m.id, 1.0, nullptr, 0), true, limit_m, dist_step_m, time_step, got));
        double past = 0.0;
        for (const Row &r : got)
            past = std::fmax(past, r.x - limit_m * kFtPerM);
        std::fprintf(stderr, "  time rows %-10s %-14s rows %zu (rk4 %zu), last row past the limit by %.3f ft\n", c.name,
                     m.name, got.size(), ref.size(), past);
        CHECK(got.size() == ref.size());
        CHECK(past <= 1e-6);
    }
}

int main()
{
    test_wind_boundary();
    // 10 m limit, 0.002 s schedule: the limit is crossed by a step of ~30 ft, and the rows of the following steps (the limit is
    // not tested before the third step) must not appear either
    test_time_rows_end_at_range_limit({"close10m", 0.25, 175.0, 0.308, 1.24, 800.0, 0.05}, 10.0, 5.0, 0.002);
    // a .308 to 1500 m with the 0.05 s schedule
    test_time_rows_end_at_range_limit({"rifle", 0.25, 175.0, 0.308, 1.24, 800.0, 0.3}, 1500.0, 500.0, 0.05);
    if (failures)
    {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::puts("bclibc_test_adaptive_endings: all checks passed");
    return EXIT_SUCCESS;
}
