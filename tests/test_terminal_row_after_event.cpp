// test_terminal_row_after_event.cpp -- the terminal row of an incomplete flight is a row of its own, also when an event row lies
// on the last instant.
//
// A flight that ends at a limit (maximum drop 0 against a line of sight at the muzzle height, a minimum velocity) leaves the
// trajectory as [start row, event rows..., terminal row]. Since #67 the last accepted step of an adaptive engine ends AT the
// ZERO_DOWN crossing of such a shot and the crossing is reported at u = 1 of that step, i.e. at exactly the terminal time; finalize()
// appended the terminal row only when the terminal time was later than the last row, and the terminal row (flag 0) was lost:
//   before #67:  [start, terminal 0 @ 3247.35 m]            after #67:  [start, ZERO_DOWN @ 3247.35 m]
// The Python spec keeps both rows (its event row is at the root, the terminal row at the end of the step; they are never merged:
// the SciPy engine, which ends at the event, gives ZERO_DOWN t=34.27360141744479 and a terminal row t=34.27360141744734).
// js-ballistics' HitResult.samples keeps RANGE and flag-less rows only, so without the terminal row the incomplete trajectory
// lost its end point (test_incomplete_shots.py::test_end_points_are_included, 13 failures with the adaptive engines).
//
// Shot: the 5.56 mm SS109 of the Python tests (bc 0.151 G7, 62 gr, 900 m/s, sight height 0, no twist: the defaults of the Python test shot), 46.2771485569329 deg,
// range 5281.061059442218 m, cMinimumVelocity 0, cMinimumAltitude 0, cMaximumDrop 0, filter flags ALL / ZERO_DOWN / RANGE / NONE.

#include "bclibc.hpp"
#include "ffi_shot_calls.hpp"

#include "bclibc/traj_filter.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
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

static const double kPi = 3.14159265358979323846;
static const int32_t kEventBits = BCLIBCFFI_TRAJ_FLAG_ZERO | BCLIBCFFI_TRAJ_FLAG_MACH | BCLIBCFFI_TRAJ_FLAG_APEX | BCLIBCFFI_TRAJ_FLAG_MRT;
static const bool kPrint = std::getenv("BCLIBC_PRINT_ROWS") != nullptr;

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

static sc::Shot make_shot(int32_t method)
{
    for (int i = 0; i < kG7Size; ++i)
    {
        g_mach[i] = kG7[i].mach;
        g_cd[i] = kG7[i].cd;
    }
    sc::Shot s;
    std::memset(&s, 0, sizeof s);
    s.bc = 0.151;
    s.weight_grain = 62.0;
    s.diameter_inch = 5.56 / 25.4;
    s.length_inch = 21.0 / 25.4;
    s.muzzle_velocity_fps = 900.0 / 0.3048;
    s.sight_height_ft = 0.0;
    s.twist_inch = 0.0;
    s.temp_c = 15.0;
    s.pressure_hpa = 1013.25;
    s.humidity = 0.0;
    s.mach_data = g_mach;
    s.cd_data = g_cd;
    s.drag_table_size = kG7Size;
    s.look_angle_rad = 0.0;
    s.barrel_elevation_rad = 46.2771485569329 * kPi / 180.0;
    s.latitude_deg = std::nan("");
    s.azimuth_deg = std::nan("");
    s.config.cStepMultiplier = 1.0;
    s.config.cZeroFindingAccuracy = 5e-6;
    s.config.cMinimumVelocity = 0.0;
    s.config.cMaximumDrop = 0.0;
    s.config.cMaxIterations = 40;
    s.config.cGravityConstant = -9.80665 / 0.3048;
    s.config.cMinimumAltitude = 0.0;
    s.method = static_cast<BCLIBCFFI_IntegrationMethod>(method);
    return s;
}

struct Row
{
    int32_t flag;
    double time, x, height;
};

static bool run(int32_t method, bool adaptive, int32_t flags, std::vector<Row> &out, int32_t &reason)
{
    const sc::Shot shot = make_shot(method);
    sc::TrajectoryRequest req;
    std::memset(&req, 0, sizeof req);
    req.range_limit_ft = 5281.061059442218 / 0.3048;
    req.range_step_ft = req.range_limit_ft; // trajectory_step == range, as the Python calculator
    req.time_step = 0.0;
    req.filter_flags = flags;
    BCLIBCFFI_TrajectoryData *rows = nullptr;
    int32_t n = 0, n_dense = 0;
    reason = -1;
    sc::DenseStep *dense = nullptr;
    BCLIBCFFI_Error err;
    std::memset(&err, 0, sizeof err);
    int32_t rc;
    if (adaptive)
        rc = sc::integrate_adaptive_shot(&shot, method, 1e-8, 1e-8, &req, 0, &rows, &n, &dense, &n_dense, &reason, nullptr, &err);
    else
        rc = sc::integrate_dense_shot(&shot, &req, 0, &rows, &n, &dense, &n_dense, &reason, &err);
    if (rc != BCLIBCFFI_OK)
    {
        std::fprintf(stderr, "  rc %d: %s\n", (int)rc, err.message);
        return false;
    }
    for (int i = 0; i < n; ++i)
        out.push_back({rows[i].flag, rows[i].time, rows[i].distance_ft, rows[i].height_ft});
    sc::free_trajectory(rows);
    sc::free_base_trajectory(dense);
    return true;
}

static const struct
{
    const char *name;
    int32_t id;
    bool adaptive;
} kMethods[] = {{"euler", BCLIBCFFI_INTEGRATION_EULER, false},
                {"rk4", BCLIBCFFI_INTEGRATION_RK4, false},
                {"verlet", BCLIBCFFI_INTEGRATION_VELOCITY_VERLET, false},
                {"cash_karp", BCLIBCFFI_INTEGRATION_CASH_KARP, true},
                {"dormand_prince", BCLIBCFFI_INTEGRATION_DORMAND_PRINCE, true},
                {"tsitouras", BCLIBCFFI_INTEGRATION_TSITOURAS, true}};

static void test_shot()
{
    const int32_t flag_sets[] = {BCLIBCFFI_TRAJ_FLAG_ALL, BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN, BCLIBCFFI_TRAJ_FLAG_RANGE, BCLIBCFFI_TRAJ_FLAG_NONE};
    for (const int32_t flags : flag_sets)
    {
        size_t euler_rows = 0;
        for (const auto &m : kMethods)
        {
            std::vector<Row> rows;
            int32_t reason = -1;
            if (!run(m.id, m.adaptive, flags, rows, reason))
            {
                CHECK(false);
                continue;
            }
            if (kPrint)
            {
                std::printf("%-15s flags %2d: %zu rows, reason %d:", m.name, (int)flags, rows.size(), (int)reason);
                for (const Row &r : rows)
                    std::printf(" [%d %.17g %.3f %.3g]", (int)r.flag, r.time, r.x, r.height);
                std::printf("\n");
            }
            CHECK(reason == BCLIBCFFI_TERM_MAXIMUM_DROP_REACHED || reason == BCLIBCFFI_TERM_MINIMUM_ALTITUDE_REACHED);
            if (rows.size() < 2)
            {
                CHECK(rows.size() >= 2);
                continue;
            }
            if (m.id == BCLIBCFFI_INTEGRATION_EULER)
                euler_rows = rows.size();
            // the end point: the last row is the terminal row (a row without an event flag), after every other row in time
            const Row &last = rows.back();
            CHECK((last.flag & kEventBits) == 0);
            for (size_t i = 1; i < rows.size(); ++i)
                CHECK(rows[i].time >= rows[i - 1].time);
            // the flight ends on the limit: the end point lies within a step of the crossing (3246.7 .. 3247.4 m)
            CHECK(std::fabs(last.x * 0.3048 - 3247.0) < 1.0);
            // the same rows as the fixed-step methods: start, the events the flags ask for, one terminal row (the number of the
            // events is the same for every method)
            CHECK(rows.size() == euler_rows);
            // a ZERO_DOWN request has exactly one such row, before or at the terminal row
            int zero_down = 0;
            for (const Row &r : rows)
                zero_down += (r.flag & BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN) ? 1 : 0;
            CHECK(zero_down == ((flags & BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN) ? 1 : 0));
            if (flags == BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN || flags == BCLIBCFFI_TRAJ_FLAG_RANGE || flags == BCLIBCFFI_TRAJ_FLAG_NONE)
                CHECK(rows.size() == (flags == BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN ? 3u : 2u));
        }
    }
}

// ---- the filter alone: an event row at exactly the terminal time -----------------------------------------------------------
static bclibc::BCLIBC_ShotProps make_filter_props()
{
    bclibc::BCLIBC_Curve curve = {bclibc::BCLIBC_CurvePoint(0.0, 0.0, 0.0, 0.0)};
    bclibc::BCLIBC_MachList mach_list = {0.0, 2.0};
    return bclibc::BCLIBC_ShotProps(
        1.0, 0.0, 0.0, 0.0, 0.0, 0.0,
        0.1, 0.0, 0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 0.0,
        curve, mach_list,
        bclibc::BCLIBC_Atmosphere::from_conditions(15.0, 1013.25, 0.0),
        bclibc::BCLIBC_Coriolis::from_lat_az(std::numeric_limits<double>::quiet_NaN(), 0.0, std::numeric_limits<double>::quiet_NaN()),
        bclibc::BCLIBC_WindSock(),
        bclibc::BCLIBC_TRAJ_FLAG_NONE);
}

// The last step goes from height 0.5 ft to -1e-15 ft over 0.1 s: its ZERO_DOWN root lies 2e-15 of the step before its end, at the
// terminal time to the last bit of the double.
static void test_filter_event_at_terminal_time(bclibc::BCLIBC_TrajFlag flags, double range_step, bool expect_event, size_t want_rows)
{
    using namespace bclibc;
    std::vector<BCLIBC_TrajectoryData> records;
    BCLIBC_TerminationReason reason = BCLIBC_TerminationReason::MAXIMUM_DROP_REACHED;
    const BCLIBC_ShotProps props = make_filter_props();
    BCLIBC_TrajectoryDataFilter filter(records, props, flags, reason, 1.0e6, range_step, 0.0);
    BCLIBC_BaseTrajDataHandlerCompositor handler(&filter);

    const double t0 = 34.0, t1 = 34.0 + 0.1;
    const BCLIBC_BaseTrajData first(0.0, 0.0, 0.0, 0.0, 100.0, 0.0, 0.0, 1100.0);
    const BCLIBC_BaseTrajData start(t0, 3000.0, 0.5, 0.0, 100.0, -5.0, 0.0, 1100.0);
    const BCLIBC_BaseTrajData end(t1, 3010.0, -1e-15, 0.0, 100.0, -5.0, 0.0, 1100.0);
    handler.handle(first);
    handler.handle_step(start, end);
    const auto fin = filter.finalize();
    CHECK(!has_error(fin));

    if (kPrint)
    {
        std::printf("filter flags %d range_step %g:", (int)flags, range_step);
        for (const auto &r : records)
            std::printf(" [%d %.17g %.3f %.3g]", (int)r.flag, r.time, r.distance_ft, r.height_ft);
        std::printf("\n");
    }
    CHECK(records.size() == want_rows);
    if (records.empty())
        return;
    const auto &last = records.back();
    CHECK(last.time == t1);
    CHECK((static_cast<int>(last.flag) & kEventBits) == 0);
    int events = 0;
    for (const auto &r : records)
        events += (static_cast<int>(r.flag) & BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN) ? 1 : 0;
    CHECK(events == (expect_event ? 1 : 0));
    if (expect_event)
    {
        // the event row is the one before the terminal row, at the same instant
        CHECK(records.size() >= 2);
        const auto &ev = records[records.size() - 2];
        CHECK(static_cast<int>(ev.flag) == BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN);
        CHECK(ev.time == t1);
    }
}

// A scheduled row on the last instant is the terminal row: no second one follows it.
static void test_filter_range_row_at_terminal_time()
{
    using namespace bclibc;
    std::vector<BCLIBC_TrajectoryData> records;
    BCLIBC_TerminationReason reason = BCLIBC_TerminationReason::MAXIMUM_DROP_REACHED;
    const BCLIBC_ShotProps props = make_filter_props();
    BCLIBC_TrajectoryDataFilter filter(records, props, BCLIBC_TRAJ_FLAG_NONE, reason, 1.0e6, 3010.0, 0.0);
    BCLIBC_BaseTrajDataHandlerCompositor handler(&filter);
    const BCLIBC_BaseTrajData first(0.0, 0.0, 0.0, 0.0, 100.0, 0.0, 0.0, 1100.0);
    const BCLIBC_BaseTrajData start(34.0, 3000.0, 0.5, 0.0, 100.0, -5.0, 0.0, 1100.0);
    const BCLIBC_BaseTrajData end(34.0 + 0.1, 3010.0, -0.5, 0.0, 100.0, -5.0, 0.0, 1100.0);
    handler.handle(first);
    handler.handle_step(start, end);
    CHECK(!has_error(filter.finalize()));
    // start row, the RANGE row at x = 3010 (the end of the step), nothing after it
    CHECK(records.size() == 2);
    CHECK(records.back().flag == BCLIBC_TRAJ_FLAG_RANGE);
}

int main()
{
    using namespace bclibc;
    test_filter_event_at_terminal_time(BCLIBC_TRAJ_FLAG_ZERO_DOWN, 0.0, true, 3);
    test_filter_event_at_terminal_time(BCLIBC_TRAJ_FLAG_ZERO, 0.0, true, 3);
    test_filter_event_at_terminal_time(BCLIBC_TRAJ_FLAG_NONE, 0.0, false, 2);
    test_filter_range_row_at_terminal_time();
    test_shot();
    if (failures != 0)
    {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("test_terminal_row_after_event: OK\n");
    return 0;
}
