// test_degenerate_limits.cpp -- degenerate stop limits (cMinimumVelocity = 0, cMinimumAltitude 0 / very negative,
// cMaximumDrop 0) of the search and integrate entries, tiny against bclibc (same settings).
//
// Regression of py-ballisticcalc PR #405: Calculator(cMinimumVelocity=0) + a slow shot (G1 bc 0.1, 50 m/s = 164 fps),
// horizontal find_max_range must give a real range (194 m = 637 ft), tiny returned 0 after the adaptive stop events
// (#64: the flight ended at the event, and with a velocity limit of 0 ...).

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
    constexpr double kRangeTolFt = 0.05;
    constexpr bool kSingle = sizeof(real_t) == sizeof(float);
    constexpr double kRelTol = kSingle ? 1e-3 : 0.0;
    double g_mach[kG7TableSize], g_cd[kG7TableSize];
    real_t g_tmach[kG7TableSize], g_tcd[kG7TableSize];

    struct Case
    {
        const char *name;
        double bc, mv_fps, sight_ft, elevation;
        double min_vel, max_drop, min_alt;
    };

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

    void init_bc(bclibc::BCLIBC_BaseEngine &eng, const Case &c)
    {
        init_arrays();
        bclibc::BCLIBC_Shot shot;
        shot.bc = c.bc;
        shot.weight_grain = G7_BASIC::WEIGHT_GR;
        shot.diameter_inch = G7_BASIC::DIAMETER_IN;
        shot.length_inch = G7_BASIC::LENGTH_IN;
        shot.muzzle_velocity_fps = c.mv_fps;
        shot.stability_coefficient = 0.0;
        shot.sight_height_ft = c.sight_ft;
        shot.twist_inch = G7_BASIC::TWIST_IN;
        shot.temp_c = G7_BASIC::TEMP_C;
        shot.pressure_hpa = G7_BASIC::PRESSURE_HPA;
        shot.altitude_ft = G7_BASIC::ALT_FT;
        shot.humidity = G7_BASIC::HUMIDITY;
        shot.mach_data = g_mach;
        shot.cd_data = g_cd;
        shot.drag_table_size = kG7TableSize;
        shot.winds = nullptr;
        shot.wind_count = 0;
        shot.look_angle_rad = 0.0;
        shot.barrel_elevation_rad = c.elevation;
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
        eng.config = bclibc::BCLIBC_Config(kDefaultConfig.cStepMultiplier, kDefaultConfig.cZeroFindingAccuracy, c.min_vel,
                                           c.max_drop, kDefaultConfig.cMaxIterations, kDefaultConfig.cGravityConstant,
                                           c.min_alt);
        eng.gravity_vector = bclibc::BCLIBC_V3dT(0.0, eng.config.cGravityConstant, 0.0);
    }

    int tiny_props(TINY_BCLIBC_ShotProps *out, TINY_BCLIBC_CurvePoint *curve, const Case &c)
    {
        init_arrays();
        TINY_BCLIBC_Config cfg = TINY_BCLIBC_Config_default();
        cfg.cZeroFindingAccuracy = kDefaultConfig.cZeroFindingAccuracy;
        cfg.cMinimumVelocity = c.min_vel;
        cfg.cMaximumDrop = c.max_drop;
        cfg.cMaxIterations = kDefaultConfig.cMaxIterations;
        cfg.cGravityConstant = kDefaultConfig.cGravityConstant;
        cfg.cMinimumAltitude = c.min_alt;
        TINY_BCLIBC_Shot shot;
        std::memset(&shot, 0, sizeof(shot));
        shot.bc = c.bc;
        shot.weight_grain = G7_BASIC::WEIGHT_GR;
        shot.diameter_inch = G7_BASIC::DIAMETER_IN;
        shot.length_inch = G7_BASIC::LENGTH_IN;
        shot.muzzle_velocity_fps = c.mv_fps;
        shot.sight_height_ft = c.sight_ft;
        shot.twist_inch = G7_BASIC::TWIST_IN;
        shot.temp_c = G7_BASIC::TEMP_C;
        shot.pressure_hpa = G7_BASIC::PRESSURE_HPA;
        shot.altitude_ft = G7_BASIC::ALT_FT;
        shot.humidity = G7_BASIC::HUMIDITY;
        shot.mach_data = g_tmach;
        shot.cd_data = g_tcd;
        shot.drag_table_size = kG7TableSize;
        shot.look_angle_rad = 0.0;
        shot.barrel_elevation_rad = c.elevation;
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

    void run_case(const Case &c)
    {
        std::printf("case %s (bc %.2f mv %.0f fps, min vel %g, max drop %g, min alt %g)\n", c.name, c.bc, c.mv_fps, c.min_vel,
                    c.max_drop, c.min_alt);
        TINY_BCLIBC_CurvePoint curve[kG7TableSize];
        TINY_BCLIBC_ShotProps props;
        CHECK(tiny_props(&props, curve, c) == TINY_BCLIBC_OK, "build");

        // find_max_range
        {
            bclibc::BCLIBC_BaseEngine bc;
            init_bc(bc, c);
            auto bcr = bc.find_max_range(0.0, 90.0, 1.5707963267948966 * 0.99);
            real_t range = -1, angle = -1;
            const int rc = tiny_bclibc_find_max_range(&props, 0.0, 90.0, &range, &angle);
            const bool bc_ok = !bclibc::has_error(bcr);
            std::printf("  max_range: tiny rc=%d %.3f ft (%.5f rad), bclibc %s %.3f ft (%.5f rad)\n", rc, (double)range,
                        (double)angle, bc_ok ? "ok" : "ERR", bc_ok ? bcr.value().max_range_ft : -1.0,
                        bc_ok ? bcr.value().angle_at_max_rad : -1.0);
            CHECK(bc_ok == (rc == TINY_BCLIBC_OK), "max_range: tiny rc=%d, bclibc ok=%d", rc, (int)bc_ok);
            if (bc_ok && rc == TINY_BCLIBC_OK)
            {
                const double ref = bcr.value().max_range_ft;
                CHECK(std::fabs(range - ref) < kRangeTolFt + kRelTol * ref, "max_range %g vs bclibc %g", (double)range, ref);
            }
        }
        // find_apex
        {
            Case ca = c;
            ca.elevation = 0.02; // an apex needs a rising shot
            bclibc::BCLIBC_BaseEngine bc;
            init_bc(bc, ca);
            TINY_BCLIBC_CurvePoint curve_a[kG7TableSize];
            TINY_BCLIBC_ShotProps props_a;
            CHECK(tiny_props(&props_a, curve_a, ca) == TINY_BCLIBC_OK, "build apex");
            bclibc::BCLIBC_BaseTrajData bc_apex;
            const bool bc_ok = !bclibc::has_error(bc.find_apex(bc_apex));
            TINY_BCLIBC_TrajectoryData apex;
            const int rc = tiny_bclibc_find_apex(&props_a, &apex);
            std::printf("  apex: tiny rc=%d x %.3f ft, bclibc %s x %.3f ft\n", rc, rc == TINY_BCLIBC_OK ? (double)apex.distance_ft : -1.0,
                        bc_ok ? "ok" : "ERR", bc_ok ? bc_apex.px : -1.0);
            CHECK(bc_ok == (rc == TINY_BCLIBC_OK), "apex: tiny rc=%d, bclibc ok=%d", rc, (int)bc_ok);
            if (bc_ok && rc == TINY_BCLIBC_OK)
                CHECK(std::fabs(apex.distance_ft - bc_apex.px) < 0.05 + kRelTol * bc_apex.px, "apex distance %g vs %g",
                      (double)apex.distance_ft, bc_apex.px);
        }
        // find_zero_angle (a point well inside the range)
        {
            const double dist = 0.5 * c.mv_fps; // ft, inside the range of every case
            bclibc::BCLIBC_BaseEngine bc;
            init_bc(bc, c);
            auto bz = bc.find_zero_angle(dist, 0, 1.5707963267948966 * 0.99, 0.01);
            real_t a = 0;
            const int rc = tiny_bclibc_find_zero_angle(&props, dist, &a);
            const bool bc_ok = !bclibc::has_error(bz);
            std::printf("  zero %.0f ft: tiny rc=%d %.6f rad, bclibc %s %.6f rad\n", dist, rc, (double)a, bc_ok ? "ok" : "ERR",
                        bc_ok ? bz.value() : -1.0);
            CHECK(bc_ok == (rc == TINY_BCLIBC_OK), "zero: tiny rc=%d, bclibc ok=%d", rc, (int)bc_ok);
            if (bc_ok && rc == TINY_BCLIBC_OK)
                CHECK(std::fabs(a - bz.value()) < (kSingle ? 1e-3 : 1e-5), "zero angle %g vs %g", (double)a, bz.value());
        }
    }

    // integrate with the ZERO_DOWN filter (what py's _first_zero_down asks for), the limits of a max-range search
    // (max drop 0, min velocity 0) as well as the case's own: the rows, the termination reason and the crossing agree.
    void run_zero_down(const Case &c0, double elevation, double max_drop, double min_vel)
    {
        Case c = c0;
        c.elevation = elevation;
        c.max_drop = max_drop;
        c.min_vel = min_vel;
        bclibc::BCLIBC_BaseEngine bc;
        init_bc(bc, c);
        std::vector<bclibc::BCLIBC_TrajectoryData> recs;
        bclibc::BCLIBC_TerminationReason breason = bclibc::BCLIBC_TerminationReason::NO_TERMINATE;
        bc.integrate_filtered(9e9, 9e9, 0.0, bclibc::BCLIBC_TRAJ_FLAG_ZERO_DOWN, recs, breason, nullptr);
        double bc_x = -1.0; // distance of the ZERO_DOWN row
        bool bc_has = false;
        for (const auto &r : recs)
            if (r.flag & bclibc::BCLIBC_TRAJ_FLAG_ZERO_DOWN)
            {
                bc_has = true;
                bc_x = r.distance_ft;
            }

        TINY_BCLIBC_CurvePoint curve[kG7TableSize];
        TINY_BCLIBC_ShotProps props;
        CHECK(tiny_props(&props, curve, c) == TINY_BCLIBC_OK, "build");
        TINY_BCLIBC_TrajectoryRequest req;
        req.range_limit_ft = 9e9;
        req.range_step_ft = 9e9;
        req.time_step = 0.0;
        req.filter_flags = TINY_BCLIBC_TRAJ_FLAG_ZERO_DOWN;
        int32_t written = 0, total = 0, reason = 0;
        tiny_bclibc_integrate(&props, &req, nullptr, 0, &written, &total, &reason);
        std::vector<TINY_BCLIBC_TrajectoryData> buf(static_cast<size_t>(total > 0 ? total : 1));
        if (total > 0)
            tiny_bclibc_integrate(&props, &req, buf.data(), total, &written, &total, &reason);
        bool t_has = false;
        double t_x = -1.0;
        for (int32_t i = 0; i < written; ++i)
            if (buf[i].flag & TINY_BCLIBC_TRAJ_FLAG_ZERO_DOWN)
            {
                t_has = true;
                t_x = (double)buf[i].distance_ft;
            }
        std::printf("  [%s] zero_down el %.4f drop %g minv %g: tiny rows %d (zd %d) x %.3f reason %d | bclibc rows %zu (zd %d) x %.3f reason %d\n",
                    c.name, elevation, max_drop, min_vel, (int)written, (int)t_has, t_x, (int)reason, recs.size(), (int)bc_has, bc_x,
                    (int)breason);
        // a rising shot from the muzzle height comes back down through it, whatever the limits (the drop limit 0 included)
        if (elevation > 0.0 && c.min_alt < 0.0 && c.sight_ft == 0.0)
            CHECK(bc_has && t_has, "[%s] el %g: no ZERO_DOWN row (bclibc %d, tiny %d)", c.name, elevation, (int)bc_has, (int)t_has);
        CHECK(t_has == bc_has, "[%s] ZERO_DOWN row: tiny %d bclibc %d", c.name, (int)t_has, (int)bc_has);
        CHECK(std::fabs(t_x - bc_x) < 0.05 + kRelTol * std::fabs(bc_x), "[%s] ZERO_DOWN row distance %g vs %g", c.name, t_x, bc_x);

        // The terminal row. bclibc's finalize() appends it to the rows of a flight that did not reach the range limit, also when the
        // ZERO_DOWN row lies on the last instant (a flight that ends AT the crossing: max drop 0 against a sight line at the muzzle
        // height; the row was lost when the event row was at exactly the terminal time). tiny_bclibc adds no terminal row: it hands the
        // terminal state out through tiny_bclibc_integrate_stream's out_final_raw, so its rows are bclibc's without the last one,
        // and that state lies at the time of bclibc's terminal row.
        if (breason != bclibc::BCLIBC_TerminationReason::TARGET_RANGE_REACHED && recs.size() >= 2)
        {
            const auto &bc_last = recs.back();
            CHECK((bc_last.flag & (bclibc::BCLIBC_TRAJ_FLAG_ZERO | bclibc::BCLIBC_TRAJ_FLAG_MACH | bclibc::BCLIBC_TRAJ_FLAG_APEX)) == 0,
                  "[%s] el %g: the last bclibc row is an event row (flag %d), no terminal row", c.name, elevation, (int)bc_last.flag);
            CHECK(static_cast<size_t>(written) == recs.size(), "[%s] el %g: tiny rows %d, bclibc rows %zu", c.name,
                  elevation, (int)written, recs.size());
            TINY_BCLIBC_BaseTrajData fin;
            std::memset(&fin, 0, sizeof fin);
            int32_t stream_total = 0, stream_reason = 0;
            tiny_bclibc_integrate_stream(&props, &req, [](const TINY_BCLIBC_TrajectoryData *, void *) -> int32_t { return 0; }, nullptr,
                                         &stream_total, &stream_reason, &fin);
            // (a horizontal shot starts on the limit it ends at: single precision takes another first step than bclibc there)
            if (elevation > 0.0)
                CHECK(std::fabs((double)fin.time - bc_last.time) < 1e-6 + kRelTol * bc_last.time, "[%s] el %g: terminal time tiny %g bclibc %g",
                      c.name, elevation, (double)fin.time, bc_last.time);
            if (written > 0)
                CHECK(buf[written - 1].flag == 0, "[%s] el %g: the last tiny row (flag %d) is not a terminal row", c.name, elevation, (int)buf[written - 1].flag);
            if (t_has && written > 0)
                CHECK((double)fin.time >= (double)buf[written - 1].time, "[%s] el %g: terminal state before the last row", c.name, elevation);
        }
    }

    // The search of py-ballisticcalc's BaseIntegrationEngine._find_max_range, driven through the integrate entry: a golden
    // section on the elevation, each probe the ZERO_DOWN row of a flight with the limits of that search (max drop 0, min
    // velocity 0). With the line of sight at the muzzle (sight height 0) the crossing coincides with the max-drop limit:
    // the step that ends the flight there ends 1e-15 of its length past the crossing (the root at u = 1 - 1e-15 was
    // dropped), so every probe had no crossing and the "maximum range" was 0.
    double py_style_max_range(const Case &c0)
    {
        TINY_BCLIBC_CurvePoint curve[kG7TableSize];
        auto probe = [&](double elevation) {
            Case c = c0;
            c.elevation = elevation;
            c.max_drop = 0.0;
            c.min_vel = 0.0;
            TINY_BCLIBC_ShotProps props;
            if (tiny_props(&props, curve, c) != TINY_BCLIBC_OK)
                return 0.0;
            TINY_BCLIBC_TrajectoryRequest req;
            req.range_limit_ft = 9e9;
            req.range_step_ft = 9e9;
            req.time_step = 0.0;
            req.filter_flags = TINY_BCLIBC_TRAJ_FLAG_ZERO_DOWN;
            int32_t written = 0, total = 0, reason = 0;
            tiny_bclibc_integrate(&props, &req, nullptr, 0, &written, &total, &reason);
            std::vector<TINY_BCLIBC_TrajectoryData> buf(static_cast<size_t>(total > 0 ? total : 1));
            if (total > 0)
                tiny_bclibc_integrate(&props, &req, buf.data(), total, &written, &total, &reason);
            for (int32_t i = 0; i < written; ++i)
                if (buf[i].flag & TINY_BCLIBC_TRAJ_FLAG_ZERO_DOWN)
                    return (double)buf[i].distance_ft;
            return 0.0;
        };
        const double inv_phi = 0.6180339887498949, inv_phi_sq = 0.38196601125010515;
        double a = 0.0, b = 1.5707963267948966, h = b - a;
        double cc = a + inv_phi_sq * h, d = a + inv_phi * h;
        double yc = probe(cc), yd = probe(d);
        for (int i = 0; i < 100 && h >= 1e-5; ++i)
        {
            if (yc > yd)
            {
                b = d; d = cc; yd = yc; h = b - a; cc = a + inv_phi_sq * h; yc = probe(cc);
            }
            else
            {
                a = cc; cc = d; yc = yd; h = b - a; d = a + inv_phi * h; yd = probe(d);
            }
        }
        return probe(0.5 * (a + b));
    }

    void run_py_style(const Case &c)
    {
        bclibc::BCLIBC_BaseEngine bc;
        init_bc(bc, c);
        auto bcr = bc.find_max_range(0.0, 90.0, 1.5707963267948966 * 0.99);
        const double got = py_style_max_range(c);
        const double ref = bclibc::has_error(bcr) ? -1.0 : bcr.value().max_range_ft;
        std::printf("  [%s] max range through integrate (py's search): %.3f ft, bclibc %.3f ft\n", c.name, got, ref);
        CHECK(ref > 0.0 && std::fabs(got - ref) < 0.5 + 1e-3 * ref, "[%s] max range through integrate %g vs bclibc %g", c.name,
              got, ref);
    }

    // find_apex needs a shot that climbs: bclibc (and py's ValueError) refuse an elevation <= 0 with an invalid-argument
    // error; tiny answered OK with a row at the muzzle (distance 0).
    void run_apex_elevation()
    {
        std::printf("apex of a shot that does not climb\n");
        const double els[] = {0.0, -0.001, -0.3, 1e-9, 0.02};
        for (const double el : els)
        {
            Case c = {"apex elevation", G7_BASIC::BC, G7_BASIC::MV_FPS, 0.1, el, 50.0, kDefaultConfig.cMaximumDrop,
                      kDefaultConfig.cMinimumAltitude};
            bclibc::BCLIBC_BaseEngine bc;
            init_bc(bc, c);
            bclibc::BCLIBC_BaseTrajData bc_apex;
            auto bres = bc.find_apex(bc_apex);
            const bool bc_ok = !bclibc::has_error(bres);
            TINY_BCLIBC_CurvePoint curve[kG7TableSize];
            TINY_BCLIBC_ShotProps props;
            CHECK(tiny_props(&props, curve, c) == TINY_BCLIBC_OK, "build");
            TINY_BCLIBC_TrajectoryData apex;
            const int rc = tiny_bclibc_find_apex(&props, &apex);
            std::printf("  elevation %g: tiny rc=%d, bclibc %s\n", el, rc, bc_ok ? "ok" : "ERR");
            CHECK(bc_ok == (rc == TINY_BCLIBC_OK), "elevation %g: tiny rc=%d, bclibc ok=%d", el, rc, (int)bc_ok);
            if (el <= 0.0)
            {
                CHECK(!bc_ok, "bclibc must refuse elevation %g", el);
                CHECK(rc == TINY_BCLIBC_ERR_INVALID_ARG, "elevation %g: rc=%d, want INVALID_ARG", el, rc);
            }
            else
                CHECK(rc == TINY_BCLIBC_OK, "elevation %g: rc=%d", el, rc);
        }
    }
} // namespace

int main()
{
    // slow shot of py's create_slow_shot: G1 bc 0.1, 50 m/s (G7 table here, the shape is what matters)
    const double kSlow = 164.0420;
    const double D = kDefaultConfig.cMaximumDrop, A = kDefaultConfig.cMinimumAltitude;
    const Case cases[] = {
        {"slow default", 0.1, kSlow, 0.0, 0.0, 50.0, D, A},
        {"slow min vel 0", 0.1, kSlow, 0.0, 0.0, 0.0, D, A},
        {"slow min vel 0, sight 0.1", 0.1, kSlow, 0.1, 0.0, 0.0, D, A},
        {"fast min vel 0", G7_BASIC::BC, G7_BASIC::MV_FPS, 0.1, 0.0, 0.0, D, A},
        {"slow min alt 0", 0.1, kSlow, 0.0, 0.0, 0.0, D, 0.0},
        {"slow min alt -1e9", 0.1, kSlow, 0.0, 0.0, 0.0, D, -1e9},
        {"slow max drop 0", 0.1, kSlow, 0.0, 0.0, 0.0, 0.0, A},
        {"fast max drop 0", G7_BASIC::BC, G7_BASIC::MV_FPS, 0.1, 0.01, 50.0, 0.0, A},
        {"fast min alt 0", G7_BASIC::BC, G7_BASIC::MV_FPS, 0.1, 0.01, 50.0, D, 0.0},
        {"fast all zero", G7_BASIC::BC, G7_BASIC::MV_FPS, 0.1, 0.01, 0.0, 0.0, 0.0},
    };
    for (const Case &c : cases)
        run_case(c);
    run_apex_elevation();
    std::printf("max range searched through integrate\n");
    for (const Case &c : cases)
        run_py_style(c);
    std::printf("zero-down integrations\n");
    for (const Case &c : cases)
        for (const double el : {0.0, 0.01, 0.2, 0.7665, 1.2})
        {
            run_zero_down(c, el, c.max_drop, c.min_vel);
            run_zero_down(c, el, 0.0, 0.0); // the limits of the max-range search
        }
    std::printf("%s\n", g_failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_failures == 0 ? 0 : 1;
}
