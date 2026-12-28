// test_fixture_stop_rows.cpp -- tiny_bclibc_integrate ends a flight that stopped on a limit with the terminal row, as the spec.
//
// The two `integrate` cases of tests/convergence/convergence.json (tsitouras) whose flight stops on a limit before the range limit:
//   steep_down_45      (minimum altitude -1500 ft, 45 deg downhill): 6 rows, the last (flag 0) at t=1.0625 s, height -1500.41 ft
//   min_velocity_stop  (minimum velocity 1200 fps):                  10 rows, the last (flag 0) at t=1.58875 s, 1199.93 fps
// The numbers are the fixture's (written by the Python spec, RK4 at a quarter of the step), compared with its `adaptive` tolerance
// (time rel 1e-3, length abs 5e-3 rel 1e-3, velocity abs 1e-2 rel 1e-3). tiny_bclibc used to return one row fewer (5 and 9): the
// terminal state was only available as out_final_raw. The two-call sizing protocol (out_total) and the stream agree with the rows.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C"
{
#include "tiny_bclibc/engine.h"
}

#include "fixture.hpp"

static int g_failures = 0;
#define CHECK(cond, ...)                                                  \
    do                                                                    \
    {                                                                     \
        if (!(cond))                                                      \
        {                                                                 \
            std::printf("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond); \
            std::printf(__VA_ARGS__);                                     \
            std::printf("\n");                                            \
            ++g_failures;                                                 \
        }                                                                 \
    } while (0)

namespace
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kFtPerM = 1.0 / 0.3048;
    constexpr bool kSingle = sizeof(real_t) == sizeof(float);

    struct Ref
    {
        int flag;
        double time, distance_ft, height_ft, velocity_fps;
    };

    int build(TINY_BCLIBC_ShotProps *props, TINY_BCLIBC_CurvePoint *curve, double look_deg, double elevation_deg, double min_vel)
    {
        static real_t mach[kG7TableSize], cd[kG7TableSize];
        for (int i = 0; i < kG7TableSize; ++i)
        {
            mach[i] = static_cast<real_t>(kG7Table[i].mach);
            cd[i] = static_cast<real_t>(kG7Table[i].cd);
        }
        TINY_BCLIBC_Config cfg = TINY_BCLIBC_Config_default();
        cfg.cMinimumVelocity = min_vel;
        cfg.cMaximumDrop = -15000.0;
        cfg.cMinimumAltitude = -1500.0;
        cfg.cMaxIterations = 40;
        cfg.cZeroFindingAccuracy = 5e-6;
        cfg.cGravityConstant = -9.80665 * kFtPerM;
        TINY_BCLIBC_Shot shot;
        std::memset(&shot, 0, sizeof shot);
        shot.bc = 0.25;
        shot.weight_grain = 175.0;
        shot.diameter_inch = 0.308;
        shot.length_inch = 1.24;
        shot.muzzle_velocity_fps = 800.0 * kFtPerM;
        shot.sight_height_ft = 2.0 / 12.0;
        shot.twist_inch = 11.0;
        shot.temp_c = 15.0;
        shot.pressure_hpa = 1013.25;
        shot.altitude_ft = 0.0;
        shot.humidity = 0.0;
        shot.mach_data = mach;
        shot.cd_data = cd;
        shot.drag_table_size = kG7TableSize;
        shot.look_angle_rad = look_deg * kPi / 180.0;
        shot.barrel_elevation_rad = elevation_deg * kPi / 180.0;
        shot.latitude_deg = G7_BASIC::LAT_DEG;
        shot.azimuth_deg = G7_BASIC::AZ_DEG;
        shot.config = cfg;
        const int rc = tiny_bclibc_build_shot_props(&shot, curve, props);
        if (rc == TINY_BCLIBC_OK)
            props->calc_step = kCalcStep;
        return rc;
    }

    void run(const char *name, double look_deg, double elevation_deg, double min_vel, double range_m, const Ref *ref, size_t n_ref)
    {
        TINY_BCLIBC_CurvePoint curve[kG7TableSize];
        TINY_BCLIBC_ShotProps props;
        CHECK(build(&props, curve, look_deg, elevation_deg, min_vel) == TINY_BCLIBC_OK, "%s: build", name);
        TINY_BCLIBC_TrajectoryRequest req;
        req.range_limit_ft = range_m * kFtPerM;
        req.range_step_ft = 100.0 * kFtPerM;
        req.time_step = 0.0;
        req.filter_flags = TINY_BCLIBC_TRAJ_FLAG_RANGE;
        int32_t written = 0, total = 0, reason = 0;
        // the sizing call, then the call that fills
        tiny_bclibc_integrate(&props, &req, nullptr, 0, &written, &total, &reason);
        CHECK(static_cast<size_t>(total) == n_ref, "%s: out_total %d, the fixture has %zu rows", name, (int)total, n_ref);
        std::vector<TINY_BCLIBC_TrajectoryData> rows(static_cast<size_t>(total > 0 ? total : 1));
        tiny_bclibc_integrate(&props, &req, rows.data(), total, &written, &total, &reason);
        CHECK(static_cast<size_t>(written) == n_ref, "%s: %d rows, the fixture has %zu", name, (int)written, n_ref);
        // a buffer one row short is reported as too small and still counts every row
        if (n_ref >= 2)
        {
            int32_t w2 = 0, t2 = 0, r2 = 0;
            const int rc = tiny_bclibc_integrate(&props, &req, rows.data(), total - 1, &w2, &t2, &r2);
            CHECK(rc == TINY_BCLIBC_ERR_BUF_TOO_SMALL && t2 == total && w2 == total - 1, "%s: short buffer rc %d written %d total %d", name, rc, (int)w2, (int)t2);
        }
        for (size_t i = 0; i < n_ref && i < static_cast<size_t>(written); ++i)
        {
            const TINY_BCLIBC_TrajectoryData &r = rows[i];
            const Ref &e = ref[i];
            CHECK(r.flag == e.flag, "%s row %zu: flag %d, fixture %d", name, i, (int)r.flag, e.flag);
            const double tt = 1e-6 + 1e-3 * std::fabs(e.time) + (kSingle ? 1e-4 : 0.0);
            const double tl = 5e-3 + 1e-3 * std::fabs(e.distance_ft) + (kSingle ? 1e-2 : 0.0);
            const double tv = 1e-2 + 1e-3 * std::fabs(e.velocity_fps) + (kSingle ? 1e-1 : 0.0);
            CHECK(std::fabs(r.time - e.time) <= tt, "%s row %zu: time %.9g, fixture %.9g", name, i, (double)r.time, e.time);
            CHECK(std::fabs(r.distance_ft - e.distance_ft) <= tl, "%s row %zu: distance %.6g, fixture %.6g", name, i, (double)r.distance_ft, e.distance_ft);
            CHECK(std::fabs(r.height_ft - e.height_ft) <= 5e-3 + 1e-3 * std::fabs(e.height_ft) + (kSingle ? 1e-2 : 0.0), "%s row %zu: height %.6g, fixture %.6g", name, i, (double)r.height_ft, e.height_ft);
            CHECK(std::fabs(r.velocity_fps - e.velocity_fps) <= tv, "%s row %zu: velocity %.6g, fixture %.6g", name, i, (double)r.velocity_fps, e.velocity_fps);
        }
        // the stream hands out the same rows, and out_final_raw is the state of the terminal row
        std::vector<TINY_BCLIBC_TrajectoryData> sr;
        TINY_BCLIBC_BaseTrajData fin;
        std::memset(&fin, 0, sizeof fin);
        int32_t stotal = 0, sreason = 0;
        tiny_bclibc_integrate_stream(&props, &req,
                                     [](const TINY_BCLIBC_TrajectoryData *row, void *ctx) -> int32_t
                                     { static_cast<std::vector<TINY_BCLIBC_TrajectoryData> *>(ctx)->push_back(*row); return 0; },
                                     &sr, &stotal, &sreason, &fin);
        CHECK(sr.size() == static_cast<size_t>(written) && stotal == total && sreason == reason, "%s: stream %zu rows, integrate %d", name, sr.size(), (int)written);
        if (!sr.empty())
            CHECK(sr.back().time == fin.time && sr.back().flag == 0, "%s: the last streamed row is not the terminal state", name);
    }
} // namespace

int main()
{
    // steep_down_45: look -45 deg, barrel = look + 0.079 deg
    const Ref steep[] = {
        {8, 0.0, 0.0, -0.16666666666666666, 2624.6719160104985},
        {8, 0.18657617625319206, 328.0839895013124, -327.88705554572573, 2353.5170075389915},
        {8, 0.39572142272096494, 656.1679790026247, -656.8656078492211, 2097.055698457524},
        {8, 0.6318558537263985, 984.2519685039373, -987.43687630685, 1854.8604476224045},
        {8, 0.9009590405672774, 1312.3359580052495, -1320.05770195253, 1624.4855204926105},
        {0, 1.0624999999999911, 1489.1810680976498, -1500.4146980485964, 1504.912977146353},
    };
    run("steep_down_45", -45.0, -45.0 + 0.079, 50.0, 600.0, steep, sizeof steep / sizeof steep[0]);
    // min_velocity_stop: level, barrel 0.165 deg, minimum velocity 1200 fps
    const Ref minv[] = {
        {8, 0.0, 0.0, -0.16666666666666666, 2624.671916010498},
        {8, 0.12993780566879062, 328.0839895013124, 0.5134158449788461, 2429.1044180365216},
        {8, 0.27052897237041984, 656.1679790026247, 0.6050914254753034, 2242.053139065317},
        {8, 0.42305578587177467, 984.2519685039373, 0.005991550527613877, 2063.847926603152},
        {8, 0.5890124276090023, 1312.3359580052495, -1.408538589105613, 1893.7188646266234},
        {8, 0.7702425076563248, 1640.4199475065618, -3.791963926727789, 1730.5722581504222},
        {8, 0.9690403602406725, 1968.5039370078741, -7.336100130961764, 1573.8351914201173},
        {8, 1.1882473584154647, 2296.5879265091867, -12.28437832295203, 1423.5171542368707},
        {8, 1.4313034473687793, 2624.671916010499, -18.94988837860038, 1280.5946405470906},
        {0, 1.5887500000000734, 2819.7662391093795, -23.889406524402528, 1199.9293882189816},
    };
    run("min_velocity_stop", 0.0, 0.165, 1200.0, 1500.0, minv, sizeof minv / sizeof minv[0]);
    std::printf("%s\n", g_failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_failures == 0 ? 0 : 1;
}
