// test_raw_mach.cpp -- the `mach` field of a raw trajectory point is the local SPEED OF SOUND (fps), as in bclibc.
//
// bclibc's BCLIBC_BaseTrajData::mach (documented "Mach number", but the integrators store the speed of sound in ft/s, see
// src/rk4.cpp, and the convergence fixture's `raw.mach` is "speed of sound ... raw ft/s") is linear in time over a step
// (hermite_step.hpp). tiny_bclibc stored the *wind-relative* Mach number there and interpolated it by backing a "speed of
// sound" out of ground speed / that ratio, which with a wind is not the speed of sound: integrate_at on a shot in a wind
// returned a raw mach that was wrong by up to 1.1 % (the ratio of the air-relative to the ground speed), and a
// different number from bclibc's for any shot. The same field drove the Mach-crossing row, which therefore was found on
// the wind-relative speed (bclibc: the ground speed against the speed of sound).
// Checked here, with a head and a tail wind and at altitude (so the speed of sound is not a constant over the flight):
//   1. integrate_at's raw.mach equals bclibc's and the speed of sound of the atmosphere at the point's altitude,
//   2. the Mach-crossing row lies where bclibc puts it.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bclibc.hpp"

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
    constexpr bool kSingle = sizeof(real_t) == sizeof(float);
    // Both engines interpolate the same adaptive step linearly: double agrees to rounding; float carries the error of ~100
    // float Tsitouras steps in the position (the step endpoints), 1e-4 relative as the other identity checks.
    constexpr double kMachRelTol = kSingle ? 1e-4 : 1e-9;
    // The linear interpolation of the speed of sound over a step against the atmosphere formula at the interpolated altitude.
    // Measured 5.7e-7 at most, except at x = 4000 ft in the head wind (1.65e-5): the shot is back at its launch altitude
    // there, where the atmosphere model has a kink (the speed of sound is constant below the base altitude), inside a wide step.
    // A wrong (wind-relative) value is off by ~1e-3..1, so 2e-5 still separates them; the exact check is the one against bclibc.
    constexpr double kSoundRelTol = kSingle ? 2e-4 : 2e-5;
    constexpr double kAltitudeFt = 5000.0; // the speed of sound changes along the flight (lapse rate)
    constexpr double kElevationRad = 0.03;

    double g_mach[kG7TableSize], g_cd[kG7TableSize];
    real_t g_tmach[kG7TableSize], g_tcd[kG7TableSize];

    void init_arrays()
    {
        for (int i = 0; i < kG7TableSize; ++i)
        {
            g_mach[i] = kG7Table[i].mach;
            g_cd[i] = kG7Table[i].cd;
            g_tmach[i] = static_cast<real_t>(kG7Table[i].mach);
            g_tcd[i] = static_cast<real_t>(kG7Table[i].cd);
        }
    }

    // wind_dir 0 = from behind the shooter (tail wind), pi = head wind
    void init_bc(bclibc::BCLIBC_BaseEngine &eng, double wind_fps, double wind_dir)
    {
        init_arrays();
        static bclibc::BCLIBC_Wind wind;
        wind = bclibc::BCLIBC_Wind(wind_fps, wind_dir, 1e9, 1e9);
        bclibc::BCLIBC_Shot shot;
        shot.bc = G7_BASIC::BC;
        shot.weight_grain = G7_BASIC::WEIGHT_GR;
        shot.diameter_inch = G7_BASIC::DIAMETER_IN;
        shot.length_inch = G7_BASIC::LENGTH_IN;
        shot.muzzle_velocity_fps = G7_BASIC::MV_FPS;
        shot.stability_coefficient = 0.0;
        shot.sight_height_ft = 0.1;
        shot.twist_inch = G7_BASIC::TWIST_IN;
        shot.temp_c = G7_BASIC::TEMP_C;
        shot.pressure_hpa = G7_BASIC::PRESSURE_HPA;
        shot.altitude_ft = kAltitudeFt;
        shot.humidity = G7_BASIC::HUMIDITY;
        shot.mach_data = g_mach;
        shot.cd_data = g_cd;
        shot.drag_table_size = kG7TableSize;
        shot.winds = wind_fps != 0.0 ? &wind : nullptr;
        shot.wind_count = wind_fps != 0.0 ? 1 : 0;
        shot.look_angle_rad = 0.0;
        shot.barrel_elevation_rad = kElevationRad;
        shot.barrel_azimuth_rad = G7_BASIC::BARREL_AZ_RAD;
        shot.cant_angle_rad = G7_BASIC::CANT_ANGLE_RAD;
        shot.latitude_deg = G7_BASIC::LAT_DEG;
        shot.azimuth_deg = G7_BASIC::AZ_DEG;
        shot.calc_step = kCalcStep;
        auto r = shot.to_shot_props();
        if (bclibc::has_error(r))
        {
            std::printf("bclibc to_shot_props failed\n");
            std::exit(2);
        }
        eng.shot = r.value();
        eng.integrate_func = bclibc::BCLIBC_integrateTsitouras;
        eng.config = bclibc::BCLIBC_Config(kDefaultConfig.cStepMultiplier, kDefaultConfig.cZeroFindingAccuracy,
                                           kDefaultConfig.cMinimumVelocity, kDefaultConfig.cMaximumDrop,
                                           kDefaultConfig.cMaxIterations, kDefaultConfig.cGravityConstant,
                                           kDefaultConfig.cMinimumAltitude);
        eng.gravity_vector = bclibc::BCLIBC_V3dT(0.0, eng.config.cGravityConstant, 0.0);
    }

    int init_tiny(TINY_BCLIBC_ShotProps *out, TINY_BCLIBC_CurvePoint *curve, TINY_BCLIBC_Wind *wind, double wind_fps,
                  double wind_dir)
    {
        init_arrays();
        TINY_BCLIBC_Config cfg = TINY_BCLIBC_Config_default();
        cfg.cZeroFindingAccuracy = kDefaultConfig.cZeroFindingAccuracy;
        cfg.cMinimumVelocity = kDefaultConfig.cMinimumVelocity;
        cfg.cMaximumDrop = kDefaultConfig.cMaximumDrop;
        cfg.cMaxIterations = kDefaultConfig.cMaxIterations;
        cfg.cGravityConstant = kDefaultConfig.cGravityConstant;
        cfg.cMinimumAltitude = kDefaultConfig.cMinimumAltitude;
        wind->velocity_fps = wind_fps;
        wind->direction_from_rad = wind_dir;
        wind->until_distance_ft = 1e9;
        wind->max_distance_ft = 1e9;
        TINY_BCLIBC_Shot shot;
        std::memset(&shot, 0, sizeof(shot));
        shot.bc = G7_BASIC::BC;
        shot.weight_grain = G7_BASIC::WEIGHT_GR;
        shot.diameter_inch = G7_BASIC::DIAMETER_IN;
        shot.length_inch = G7_BASIC::LENGTH_IN;
        shot.muzzle_velocity_fps = G7_BASIC::MV_FPS;
        shot.sight_height_ft = 0.1;
        shot.twist_inch = G7_BASIC::TWIST_IN;
        shot.temp_c = G7_BASIC::TEMP_C;
        shot.pressure_hpa = G7_BASIC::PRESSURE_HPA;
        shot.altitude_ft = kAltitudeFt;
        shot.humidity = G7_BASIC::HUMIDITY;
        shot.mach_data = g_tmach;
        shot.cd_data = g_tcd;
        shot.drag_table_size = kG7TableSize;
        shot.winds = wind_fps != 0.0 ? wind : nullptr;
        shot.wind_count = wind_fps != 0.0 ? 1 : 0;
        shot.look_angle_rad = 0.0;
        shot.barrel_elevation_rad = kElevationRad;
        shot.barrel_azimuth_rad = G7_BASIC::BARREL_AZ_RAD;
        shot.cant_angle_rad = G7_BASIC::CANT_ANGLE_RAD;
        shot.latitude_deg = G7_BASIC::LAT_DEG;
        shot.azimuth_deg = G7_BASIC::AZ_DEG;
        shot.config = cfg;
        const int rc = tiny_bclibc_build_shot_props(&shot, curve, out);
        if (rc == TINY_BCLIBC_OK)
            out->calc_step = kCalcStep;
        return rc;
    }

    void test_raw_mach(const char *name, double wind_fps, double wind_dir)
    {
        std::printf("== raw mach, %s (wind %.1f fps from %.2f rad) ==\n", name, wind_fps, wind_dir);
        bclibc::BCLIBC_BaseEngine bc;
        init_bc(bc, wind_fps, wind_dir);
        TINY_BCLIBC_CurvePoint curve[kG7TableSize];
        TINY_BCLIBC_Wind wind;
        TINY_BCLIBC_ShotProps props;
        CHECK(init_tiny(&props, curve, &wind, wind_fps, wind_dir) == TINY_BCLIBC_OK, "build");

        const double xs[] = {300.0, 984.25, 1500.0, 2625.0, 4000.0};
        for (double x : xs)
        {
            bclibc::BCLIBC_BaseTrajData bc_raw;
            bclibc::BCLIBC_TrajectoryData bc_full;
            auto bcr = bc.integrate_at(bclibc::BCLIBC_BaseTrajData_InterpKey::POS_X, x, bc_raw, bc_full);
            CHECK(!bclibc::has_error(bcr), "bclibc integrate_at x=%g", x);
            TINY_BCLIBC_BaseTrajData raw;
            TINY_BCLIBC_TrajectoryData full;
            const int rc = tiny_bclibc_integrate_at(&props, TINY_BCLIBC_KEY_POS_X, (real_t)x, &raw, &full);
            CHECK(rc == TINY_BCLIBC_OK, "tiny integrate_at x=%g rc=%d", x, rc);
            if (bclibc::has_error(bcr) || rc != TINY_BCLIBC_OK)
                continue;

            // the speed of sound of the atmosphere at the point's altitude (what bclibc's from_base uses for the row)
            real_t rho, sound;
            TINY_BCLIBC_Atmosphere_update_density_mach(&props.atmo, props.alt0 + raw.py, &rho, &sound);
            const double dm_bc = std::fabs(raw.mach - bc_raw.mach) / bc_raw.mach;
            const double dm_atm = std::fabs(raw.mach - sound) / sound;
            std::printf("  x=%7.2f ft: tiny raw.mach %.6f, bclibc %.6f (rel %.2e), atmosphere %.6f (rel %.2e)\n", x,
                        (double)raw.mach, bc_raw.mach, dm_bc, (double)sound, dm_atm);
            CHECK(raw.mach > 900.0 && raw.mach < 1300.0, "raw.mach %g is not a speed of sound in fps", (double)raw.mach);
            CHECK(dm_bc < kMachRelTol, "raw.mach %.9g vs bclibc %.9g (rel %.3e)", (double)raw.mach, bc_raw.mach, dm_bc);
            CHECK(dm_atm < kSoundRelTol, "raw.mach %.9g vs atmosphere %.9g (rel %.3e)", (double)raw.mach, (double)sound, dm_atm);
            // the row is the ground speed over that speed of sound, in both
            const double row_bc = bc_full.mach;
            CHECK(std::fabs(full.mach - row_bc) < (kSingle ? 1e-3 : 1e-6), "row mach %.9g vs bclibc %.9g", (double)full.mach, row_bc);
        }
    }

    // The Mach-crossing row: the first point where the ground speed falls below the speed of sound (bclibc: traj_filter.cpp).
    void test_mach_row(const char *name, double wind_fps, double wind_dir)
    {
        std::printf("== Mach-crossing row, %s ==\n", name);
        bclibc::BCLIBC_BaseEngine bc;
        init_bc(bc, wind_fps, wind_dir);
        std::vector<bclibc::BCLIBC_TrajectoryData> recs;
        bclibc::BCLIBC_TerminationReason reason = bclibc::BCLIBC_TerminationReason::NO_TERMINATE;
        bc.integrate_filtered(6000.0, 6000.0, 0.0, bclibc::BCLIBC_TRAJ_FLAG_MACH, recs, reason, nullptr);
        const bclibc::BCLIBC_TrajectoryData *bc_row = nullptr;
        for (const auto &r : recs)
            if (r.flag & bclibc::BCLIBC_TRAJ_FLAG_MACH)
                bc_row = &r;
        CHECK(bc_row != nullptr, "bclibc found no Mach row");

        TINY_BCLIBC_CurvePoint curve[kG7TableSize];
        TINY_BCLIBC_Wind wind;
        TINY_BCLIBC_ShotProps props;
        CHECK(init_tiny(&props, curve, &wind, wind_fps, wind_dir) == TINY_BCLIBC_OK, "build");
        TINY_BCLIBC_TrajectoryRequest req;
        req.range_limit_ft = 6000.0;
        req.range_step_ft = 6000.0;
        req.time_step = 0.0;
        req.filter_flags = TINY_BCLIBC_TRAJ_FLAG_MACH;
        int32_t written = 0, total = 0, rsn = 0;
        tiny_bclibc_integrate(&props, &req, nullptr, 0, &written, &total, &rsn);
        std::vector<TINY_BCLIBC_TrajectoryData> rows((size_t)total + 1);
        tiny_bclibc_integrate(&props, &req, rows.data(), total, &written, &total, &rsn);
        const TINY_BCLIBC_TrajectoryData *tb_row = nullptr;
        for (int32_t i = 0; i < written; ++i)
            if (rows[(size_t)i].flag & TINY_BCLIBC_TRAJ_FLAG_MACH)
                tb_row = &rows[(size_t)i];
        CHECK(tb_row != nullptr, "tiny found no Mach row");
        if (!bc_row || !tb_row)
            return;
        std::printf("  tiny: x %.4f ft t %.6f s mach %.6f; bclibc: x %.4f ft t %.6f s mach %.6f\n", (double)tb_row->distance_ft,
                    (double)tb_row->time, (double)tb_row->mach, bc_row->distance_ft, bc_row->time, bc_row->mach);
        CHECK(std::fabs(tb_row->distance_ft - bc_row->distance_ft) < (kSingle ? 0.5 : 1e-3), "distance");
        CHECK(std::fabs(tb_row->time - bc_row->time) < (kSingle ? 1e-3 : 1e-6), "time");
        // the ground speed over the speed of sound is 1 where the crossing is found
        CHECK(std::fabs(tb_row->mach - 1.0) < (kSingle ? 1e-3 : 1e-5), "row mach %g at the crossing", (double)tb_row->mach);
    }
} // namespace

int main()
{
    test_raw_mach("no wind", 0.0, 0.0);
    test_raw_mach("tail wind", 60.0, 0.0);
    test_raw_mach("head wind", 60.0, 3.141592653589793);
    test_raw_mach("cross + tail wind", 40.0, 0.7);
    test_mach_row("no wind", 0.0, 0.0);
    test_mach_row("tail wind", 60.0, 0.0);
    test_mach_row("head wind", 60.0, 3.141592653589793);
    if (g_failures)
    {
        std::printf("%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("raw mach: all checks passed\n");
    return 0;
}
