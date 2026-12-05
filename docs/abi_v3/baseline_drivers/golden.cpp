// ABI v3 phase 0: FIX goldens through the old (v2) C ABI of bclibc 57bc92f.
// usage: golden <outdir> ; writes text files (%.17g) into <outdir>.
// Every output struct is zeroed first; every status code and error message is printed.
#include "bclibc/ffi/bclibc_ffi.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static const double kFt = 3.28084;
struct Pt { double mach, cd; };
static const Pt kG7[] = {
#include "g7_table.inc"
};
// A coarse G1-like table (fixed constants; only reproducibility matters here).
static const Pt kG1[] = {{0.0, 0.2629}, {0.5, 0.2558}, {0.7, 0.2487}, {0.8, 0.2583}, {0.9, 0.2851}, {0.95, 0.3217},
                         {1.0, 0.4805}, {1.05, 0.5933}, {1.1, 0.6318}, {1.2, 0.6440}, {1.5, 0.6064}, {2.0, 0.5279},
                         {2.5, 0.4663}, {3.0, 0.4116}, {4.0, 0.3446}, {5.0, 0.2851}};
static const Pt kMin2[] = {{0.0, 0.30}, {5.0, 0.30}};
static const Pt kG7s[] = {{0.0, 0.1198}, {0.5, 0.1197}, {0.8, 0.1202}, {0.9, 0.1235}, {1.0, 0.3803}, {1.1, 0.3902},
                          {1.2, 0.3814}, {1.5, 0.3392}, {2.0, 0.2905}, {3.0, 0.2276}, {4.0, 0.1822}};

struct Drag { std::vector<double> m, c; };
static Drag mk(const Pt *p, int n) { Drag d; for (int i = 0; i < n; ++i) { d.m.push_back(p[i].mach); d.c.push_back(p[i].cd); } return d; }
#define MK(a) mk(a, (int)(sizeof a / sizeof a[0]))
static Drag gG7, gG1, gMin2, gG7s;

static BCLIBCFFI_Wind wnd(double mps, double dir, double until) {
    BCLIBCFFI_Wind w; w.velocity_fps = mps * kFt; w.direction_from_rad = dir * M_PI / 180; w.until_distance_ft = until * kFt; w.max_distance_ft = 1e8; return w; }
static BCLIBCFFI_Wind kTail[] = {wnd(5, 180, 3000)};
static BCLIBCFFI_Wind kMulti[] = {wnd(3, 45, 200), wnd(6, 100, 600), wnd(2, 270, 3000)};
static BCLIBCFFI_Wind kCross[] = {wnd(8, 90, 3000)};

struct Profile { const char *name; };
static const int kNProf = 9;
static const char *kProfName[kNProf] = {"g7_308", "g1_338", "g1_224", "min2_308", "vacuum_308", "wind_tail_308", "wind_multi_hot_coriolis", "pistol_g1", "g7_308_cross"};

static BCLIBCFFI_Shot make(int p, int method, double look_deg, double cant_deg) {
    BCLIBCFFI_Shot s; std::memset(&s, 0, sizeof s);
    s.bc = 0.243; s.weight_grain = 175; s.diameter_inch = 0.308; s.length_inch = 1.26;
    s.muzzle_velocity_fps = 2700; s.sight_height_ft = 0.15; s.twist_inch = 10;
    s.temp_c = 15; s.pressure_hpa = 1013.25; s.humidity = 0;
    s.mach_data = gG7.m.data(); s.cd_data = gG7.c.data(); s.drag_table_size = (int)gG7.m.size();
    s.latitude_deg = std::nan(""); s.azimuth_deg = std::nan("");
    switch (p) {
    case 1: s.bc = 0.45; s.weight_grain = 300; s.diameter_inch = 0.338; s.length_inch = 1.7; s.sight_height_ft = 0.1667; s.twist_inch = 9.5;
            s.mach_data = gG1.m.data(); s.cd_data = gG1.c.data(); s.drag_table_size = (int)gG1.m.size(); break;
    case 2: s.bc = 0.25; s.weight_grain = 55; s.diameter_inch = 0.224; s.length_inch = 0.75; s.muzzle_velocity_fps = 3200; s.twist_inch = 7;
            s.mach_data = gG1.m.data(); s.cd_data = gG1.c.data(); s.drag_table_size = (int)gG1.m.size(); break;
    case 3: s.bc = 0.3; s.muzzle_velocity_fps = 2500; s.mach_data = gMin2.m.data(); s.cd_data = gMin2.c.data(); s.drag_table_size = 2; break;
    case 4: s.pressure_hpa = 0; break;
    case 5: s.winds = kTail; s.wind_count = 1; break;
    case 6: s.temp_c = 30; s.altitude_ft = 3000; s.humidity = 0.5; s.pressure_hpa = 900; s.latitude_deg = 45; s.azimuth_deg = 90;
            s.winds = kMulti; s.wind_count = 3; s.twist_inch = 12; break;
    case 7: s.bc = 0.15; s.weight_grain = 230; s.diameter_inch = 0.452; s.length_inch = 0.68; s.muzzle_velocity_fps = 850; s.sight_height_ft = 0.1; s.twist_inch = 16;
            s.mach_data = gG1.m.data(); s.cd_data = gG1.c.data(); s.drag_table_size = (int)gG1.m.size(); break;
    case 8: s.winds = kCross; s.wind_count = 1; s.mach_data = gG7s.m.data(); s.cd_data = gG7s.c.data(); s.drag_table_size = (int)gG7s.m.size(); s.bc = 0.3; break;
    default: break; }
    s.look_angle_rad = look_deg * M_PI / 180; s.cant_angle_rad = cant_deg * M_PI / 180;
    s.config = {1.0, 5e-6, 50.0, -15000.0, 40, -32.17405, -1500.0};
    s.method = (BCLIBCFFI_IntegrationMethod)method;
    return s;
}

static FILE *F_traj, *F_zero, *F_range, *F_intat, *F_dense, *F_help;
static bool g_skip_lofted = false;
static bool adaptive(int m) { return m >= 3; }
static const double kTol = 1e-6;
static const char *kKey[] = {"time", "mach", "px", "py", "pz", "vx", "vy", "vz"};

static void Err(FILE *f, const char *tag, int rc, const BCLIBCFFI_Error &e) {
    std::fprintf(f, "%s rc=%d", tag, rc);
    if (rc != 0) std::fprintf(f, " msg=[%s] f0=%.17g f1=%.17g f2=%.17g i0=%d", e.message, e.f64_0, e.f64_1, e.f64_2, (int)e.i32_0);
    std::fprintf(f, "\n");
}
static void D(FILE *f, const char *tag, const char *k, double v) { std::fprintf(f, "%s %s %.17g\n", tag, k, v); }
static void Td(FILE *f, const char *tag, const BCLIBCFFI_TrajectoryData &t) {
    std::fprintf(f, "%s td %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %d\n", tag,
        t.time, t.distance_ft, t.velocity_fps, t.mach, t.height_ft, t.slant_height_ft, t.drop_angle_rad, t.windage_ft, t.windage_angle_rad,
        t.slant_distance_ft, t.angle_rad, t.density_ratio, t.drag, t.energy_ft_lb, t.ogw_lb, (int)t.flag);
}
static void Bd(FILE *f, const char *tag, const BCLIBCFFI_BaseTrajData &b) {
    std::fprintf(f, "%s bd %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", tag, b.time, b.px, b.py, b.pz, b.vx, b.vy, b.vz, b.mach);
}
static uint64_t fnv(const void *p, size_t n) {
    uint64_t h = 1469598103934665603ull; const unsigned char *c = (const unsigned char *)p;
    for (size_t i = 0; i < n; ++i) { h ^= c[i]; h *= 1099511628211ull; } return h;
}
static double keyval(const BCLIBCFFI_BaseTrajData &b, int k) {
    switch (k) { case 0: return b.time; case 1: return b.mach; case 2: return b.px; case 3: return b.py; case 4: return b.pz;
                 case 5: return b.vx; case 6: return b.vy; default: return b.vz; }
}

// ---- trajectory + dense ----
static void do_traj_dense(const char *tag, const BCLIBCFFI_Shot &shot, int m, bool text_dense, double look_deg) {
    char t[160];
    struct Rq { const char *nm; BCLIBCFFI_TrajectoryRequest r; };
    const Rq rqs[] = {
        {"rng", {1500.0, 300.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE | BCLIBCFFI_TRAJ_FLAG_ZERO | BCLIBCFFI_TRAJ_FLAG_APEX | BCLIBCFFI_TRAJ_FLAG_MACH}},
        {"time", {3000.0, 300.0, 0.25, BCLIBCFFI_TRAJ_FLAG_RANGE | BCLIBCFFI_TRAJ_FLAG_MRT}},
        {"short", {90.0, 10.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE}},
    };
    BCLIBCFFI_Shot s = shot; s.barrel_elevation_rad = shot.look_angle_rad + 0.02; s.barrel_azimuth_rad = 0.0;
    for (const Rq &q : rqs) {
        BCLIBCFFI_Error e; std::memset(&e, 0, sizeof e);
        BCLIBCFFI_TrajectoryData *recs = nullptr; BCLIBCFFI_DenseStep *dense = nullptr; int32_t n = 0, dn = 0, reason = -1;
        BCLIBCFFI_StepStats st{-1, -1};
        int rc = adaptive(m) ? BCLIBCFFI_integrate_adaptive_shot(&s, m, kTol, kTol, &q.r, 1, &recs, &n, &dense, &dn, &reason, &st, &e)
                             : BCLIBCFFI_integrate_dense_shot_stats(&s, &q.r, 1, &recs, &n, &dense, &dn, &reason, &st, &e);
        std::snprintf(t, sizeof t, "%s %s", tag, q.nm); Err(F_traj, t, rc, e);
        if (rc == 0) {
            std::fprintf(F_traj, "%s n=%d dn=%d reason=%d acc=%d rej=%d densehash=%016llx\n", t, (int)n, (int)dn, (int)reason, (int)st.accepted, (int)st.rejected,
                         (unsigned long long)fnv(dense, (size_t)dn * sizeof(BCLIBCFFI_DenseStep)));
            for (int i = 0; i < n; ++i) Td(F_traj, t, recs[i]);
            if (text_dense && q.nm[0] == 'r') for (int i = 0; i < dn; ++i) Bd(F_dense, t, dense[i]);
            // plain (non-dense) path as well
            BCLIBCFFI_TrajectoryData *r2 = nullptr; int32_t n2 = 0, reason2 = -1; BCLIBCFFI_StepStats st2{-1, -1}; BCLIBCFFI_Error e2; std::memset(&e2, 0, sizeof e2);
            int rc2 = adaptive(m) ? BCLIBCFFI_integrate_adaptive_shot(&s, m, kTol, kTol, &q.r, 0, &r2, &n2, nullptr, nullptr, &reason2, &st2, &e2)
                                  : BCLIBCFFI_integrate_shot(&s, &q.r, &r2, &n2, &reason2, &e2);
            std::fprintf(F_traj, "%s plain rc=%d n=%d reason=%d same=%d\n", t, rc2, (int)n2, (int)reason2, (int)(rc2 == 0 && n2 == n && std::memcmp(r2, recs, sizeof(BCLIBCFFI_TrajectoryData) * n) == 0));
            if (r2) BCLIBCFFI_free_trajectory(r2);
        }
        // dense queries only for the first request
        if (rc == 0 && q.nm[0] == 'r' && dn >= 5) {
            const int ks[] = {1, dn / 3, dn / 2, dn - 2};
            for (int k = 0; k < 4; ++k) {
                int i = ks[k]; if (i < 1) i = 1; if (i > dn - 2) i = dn - 2;
                for (int key = 0; key < 8; ++key) {
                    double v0 = keyval(dense[i], key), v1 = keyval(dense[i + 1], key);
                    const double vals[] = {v0, 0.5 * (v0 + v1), v0 + (v1 - v0) / 3.0, v1};
                    for (int vi = 0; vi < 4; ++vi) {
                        BCLIBCFFI_DenseStep o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                        int rr = BCLIBCFFI_dense_get_at(dense, dn, key, vals[vi], 0.0, &o, &e);
                        std::snprintf(t, sizeof t, "%s get_at i=%d key=%s v%d", tag, i, kKey[key], vi); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
                    }
                }
                BCLIBCFFI_TrajectoryData td; std::memset(&td, 0, sizeof td); std::memset(&e, 0, sizeof e);
                int rr = BCLIBCFFI_trajectory_data_from_step_shot(&s, &dense[i], BCLIBCFFI_TRAJ_FLAG_RANGE, &td, &e);
                std::snprintf(t, sizeof t, "%s from_step i=%d", tag, i); Err(F_dense, t, rr, e); if (rr == 0) Td(F_dense, t, td);
            }
            // outside the stream, start_from_time, time key
            const double outv[] = {-1.0, dense[dn - 1].time + 10.0, 0.0, dense[dn / 2].time};
            for (int vi = 0; vi < 4; ++vi) {
                BCLIBCFFI_DenseStep o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                int rr = BCLIBCFFI_dense_get_at(dense, dn, 0, outv[vi], 0.0, &o, &e);
                std::snprintf(t, sizeof t, "%s get_at time out%d", tag, vi); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
            }
            for (int vi = 0; vi < 3; ++vi) {
                BCLIBCFFI_DenseStep o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                double target = dense[dn / 2].px;
                int rr = BCLIBCFFI_dense_get_at(dense, dn, 2, target * (0.9 + 0.1 * vi), dense[dn / 4].time * vi, &o, &e);
                std::snprintf(t, sizeof t, "%s get_at px start_from_time%d", tag, vi); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
            }
            // slant height: values relative to the line of sight
            double la = look_deg * M_PI / 180;
            const double sh[] = {-2.0, -0.5, 0.0, 0.3, 1.0, 5.0};
            for (int vi = 0; vi < 6; ++vi) {
                BCLIBCFFI_DenseStep o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                int rr = BCLIBCFFI_dense_get_at_slant_height(dense, dn, la, sh[vi], &o, &e);
                std::snprintf(t, sizeof t, "%s slant v%d", tag, vi); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
            }
            // base_traj_interpolate / interpolate_at over the same stream
            for (int k = 0; k < 4; ++k) {
                int i = ks[k]; if (i < 1) i = 1; if (i > dn - 2) i = dn - 2;
                for (int key = 0; key < 8; ++key) {
                    double v = 0.5 * (keyval(dense[i], key) + keyval(dense[i + 1], key));
                    BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                    int rr = BCLIBCFFI_base_traj_interpolate(key, v, &dense[i - 1], &dense[i], &dense[i + 1], &o, &e);
                    std::snprintf(t, sizeof t, "%s btinterp i=%d key=%s", tag, i, kKey[key]); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
                    std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                    rr = BCLIBCFFI_base_traj_interpolate_at(dense, dn, i, key, v, &o, &e);
                    std::snprintf(t, sizeof t, "%s btinterp_at i=%d key=%s", tag, i, kKey[key]); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
                    std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                    rr = BCLIBCFFI_base_traj_interpolate_at(dense, dn, i - dn, key, v, &o, &e);
                    std::snprintf(t, sizeof t, "%s btinterp_at_neg i=%d key=%s", tag, i - dn, kKey[key]); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
                }
            }
            for (int64_t idx : {(int64_t)0, (int64_t)dn - 1, (int64_t)dn, (int64_t)-dn - 1}) {
                BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                int rr = BCLIBCFFI_base_traj_interpolate_at(dense, dn, idx, 0, dense[dn / 2].time, &o, &e);
                std::snprintf(t, sizeof t, "%s btinterp_at_oob idx=%lld", tag, (long long)idx); Err(F_dense, t, rr, e); if (rr == 0) Bd(F_dense, t, o);
            }
            // interpolate_trajectory_data over the filter rows (all keys, both methods)
            if (n >= 3) for (int key = 0; key < 16; ++key) for (int meth = 0; meth < 2; ++meth) {
                double v = 0.5 * (((const double *)&recs[0])[key == 15 ? 0 : key] + ((const double *)&recs[1])[key == 15 ? 0 : key]);
                if (key == 15) v = 0.0;
                // field order of the record equals key order for keys 0..14
                BCLIBCFFI_TrajectoryData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
                int rr = BCLIBCFFI_interpolate_trajectory_data(key, v, &recs[0], &recs[1], &recs[2], 8, meth, &o, &e);
                std::snprintf(t, sizeof t, "%s itd key=%d meth=%d", tag, key, meth); Err(F_help, t, rr, e); if (rr == 0) Td(F_help, t, o);
            }
        }
        if (recs) BCLIBCFFI_free_trajectory(recs);
        if (dense) BCLIBCFFI_free_base_trajectory(dense);
    }
}

// ---- zero ----
static void do_zero(const char *tag, const BCLIBCFFI_Shot &shot, int m) {
    char t[160]; BCLIBCFFI_StepStats st{0, 0}; BCLIBCFFI_Error e;
    const double dists[] = {5, 100, 300, 800};
    for (double d : dists) {
        if (g_skip_lofted && d > 300) continue; // vacuum: the fallback root search at long range has no bounded cost
        double dft = d * kFt;
        for (int lofted = 0; lofted < 2; ++lofted) {
            if (lofted && (d > 300 || g_skip_lofted)) continue; // lofted in vacuum has no bounded cost (hours with Euler)
            double ang = 0; std::memset(&e, 0, sizeof e);
            int rc = adaptive(m) ? BCLIBCFFI_find_zero_angle_lofted_adaptive_shot(&shot, m, kTol, kTol, dft, lofted, &ang, &st, &e) : BCLIBCFFI_find_zero_angle_lofted_shot(&shot, dft, lofted, &ang, &e);
            std::snprintf(t, sizeof t, "%s d%g lof%d zeroangle", tag, d, lofted); Err(F_zero, t, rc, e); if (rc == 0) D(F_zero, t, "angle", ang);
            BCLIBCFFI_ZeroPointResult zp; std::memset(&zp, 0, sizeof zp); std::memset(&e, 0, sizeof e);
            rc = adaptive(m) ? BCLIBCFFI_find_zero_point_lofted_adaptive_shot(&shot, m, kTol, kTol, dft, lofted, &zp, &st, &e) : BCLIBCFFI_find_zero_point_lofted_shot(&shot, dft, lofted, &zp, &e);
            std::snprintf(t, sizeof t, "%s d%g lof%d zeropoint", tag, d, lofted); Err(F_zero, t, rc, e); if (rc == 0) { D(F_zero, t, "angle", zp.angle_rad); Td(F_zero, t, zp.point); }
        }
        double ang = 0; std::memset(&e, 0, sizeof e);
        int rc = adaptive(m) ? BCLIBCFFI_find_zero_angle_newton_adaptive_shot(&shot, m, kTol, kTol, dft, &ang, &st, &e) : BCLIBCFFI_find_zero_angle_newton_shot(&shot, dft, &ang, &e);
        std::snprintf(t, sizeof t, "%s d%g newton", tag, d); Err(F_zero, t, rc, e); if (rc == 0) D(F_zero, t, "angle", ang);
        ang = 0; std::memset(&e, 0, sizeof e);
        rc = adaptive(m) ? BCLIBCFFI_find_zero_angle_adaptive_shot(&shot, m, kTol, kTol, dft, &ang, &st, &e) : BCLIBCFFI_find_zero_angle_shot(&shot, dft, &ang, &e);
        std::snprintf(t, sizeof t, "%s d%g zeroangle_default", tag, d); Err(F_zero, t, rc, e); if (rc == 0) D(F_zero, t, "angle", ang);
        BCLIBCFFI_ZeroPointResult zp; std::memset(&zp, 0, sizeof zp); std::memset(&e, 0, sizeof e);
        rc = adaptive(m) ? BCLIBCFFI_find_zero_point_adaptive_shot(&shot, m, kTol, kTol, dft, &zp, &st, &e) : BCLIBCFFI_find_zero_point_shot(&shot, dft, &zp, &e);
        std::snprintf(t, sizeof t, "%s d%g zeropoint_default", tag, d); Err(F_zero, t, rc, e); if (rc == 0) { D(F_zero, t, "angle", zp.angle_rad); Td(F_zero, t, zp.point); }
        BCLIBCFFI_ZeroInit zi; std::memset(&zi, 0, sizeof zi); std::memset(&e, 0, sizeof e);
        rc = adaptive(m) ? BCLIBCFFI_zero_init_adaptive_shot(&shot, m, kTol, kTol, dft, &zi, &st, &e) : BCLIBCFFI_zero_init_shot(&shot, dft, &zi, &e);
        std::snprintf(t, sizeof t, "%s d%g zeroinit", tag, d); Err(F_zero, t, rc, e);
        if (rc == 0) std::fprintf(F_zero, "%s %d %.17g %.17g %.17g %.17g %.17g\n", t, zi.status, zi.look_angle_rad, zi.slant_range_ft, zi.target_x_ft, zi.target_y_ft, zi.start_height_ft);
        std::fprintf(F_zero, "%s stats acc=%d rej=%d\n", tag, (int)st.accepted, (int)st.rejected);
    }
}

// ---- max range, apex, error_at_distance, range_for_angle ----
static void do_range(const char *tag, const BCLIBCFFI_Shot &shot, int m, double look_deg) {
    char t[160]; BCLIBCFFI_StepStats st{0, 0}; BCLIBCFFI_Error e;
    for (int br = 0; br < 2; ++br) {
        BCLIBCFFI_MaxRangeResult mr; std::memset(&mr, 0, sizeof mr); std::memset(&e, 0, sizeof e);
        double lo = br ? 10 : 0, hi = br ? 60 : 90;
        int rc = adaptive(m) ? BCLIBCFFI_find_max_range_adaptive_shot(&shot, m, kTol, kTol, lo, hi, &mr, &st, &e) : BCLIBCFFI_find_max_range_shot(&shot, lo, hi, &mr, &e);
        std::snprintf(t, sizeof t, "%s br%d maxrange", tag, br); Err(F_range, t, rc, e);
        if (rc == 0) { D(F_range, t, "range_ft", mr.max_range_ft); D(F_range, t, "angle_rad", mr.angle_at_max_rad); }
    }
    BCLIBCFFI_Shot s2 = shot; s2.barrel_elevation_rad = look_deg * M_PI / 180 + 0.1; s2.barrel_azimuth_rad = 0.0;
    BCLIBCFFI_TrajectoryData ap; std::memset(&ap, 0, sizeof ap); std::memset(&e, 0, sizeof e);
    int rc = adaptive(m) ? BCLIBCFFI_find_apex_adaptive_shot(&s2, m, kTol, kTol, &ap, &st, &e) : BCLIBCFFI_find_apex_shot(&s2, &ap, &e);
    std::snprintf(t, sizeof t, "%s apex", tag); Err(F_range, t, rc, e); if (rc == 0) Td(F_range, t, ap);
    std::fprintf(F_range, "%s apex stats acc=%d rej=%d\n", tag, (int)st.accepted, (int)st.rejected);
    for (double d : {50.0, 300.0}) for (double a : {0.003, 0.05, 0.4, 1.2}) {
        BCLIBCFFI_Shot s3 = shot; s3.config.cMinimumVelocity = 0; s3.config.cMaximumDrop = -60000; s3.config.cMinimumAltitude = -60000;
        double f = 0; BCLIBCFFI_BaseTrajData hit; std::memset(&hit, 0, sizeof hit); std::memset(&e, 0, sizeof e);
        double la = look_deg * M_PI / 180, tx = d * kFt * std::cos(la), ty = d * kFt * std::sin(la);
        rc = adaptive(m) ? BCLIBCFFI_error_at_distance_adaptive_shot(&s3, m, kTol, kTol, a + la, tx, ty, &f, &hit, &st, &e) : BCLIBCFFI_error_at_distance_shot(&s3, a + la, tx, ty, &f, &hit, &e);
        std::snprintf(t, sizeof t, "%s d%g a%g errat", tag, d, a); Err(F_range, t, rc, e);
        if (rc == 0) { D(F_range, t, "f", f); Bd(F_range, t, hit); }
    }
    for (double a : {0.01, 0.3, 0.8, 1.4}) {
        double r = 0; std::memset(&e, 0, sizeof e); double la = look_deg * M_PI / 180;
        rc = adaptive(m) ? BCLIBCFFI_range_for_angle_adaptive_shot(&shot, m, kTol, kTol, a + la, &r, &st, &e) : BCLIBCFFI_range_for_angle_shot(&shot, a + la, &r, &e);
        std::snprintf(t, sizeof t, "%s a%g rangefor", tag, a); Err(F_range, t, rc, e); if (rc == 0) D(F_range, t, "range_ft", r);
    }
}

// ---- integrate_at, all keys ----
static void do_intat(const char *tag, const BCLIBCFFI_Shot &shot, int m) {
    char t[160]; BCLIBCFFI_StepStats st{0, 0}; BCLIBCFFI_Error e;
    BCLIBCFFI_Shot s = shot; s.barrel_elevation_rad = shot.look_angle_rad + 0.02; s.barrel_azimuth_rad = 0.0;
    // key, target values
    const double tv[8][3] = {{0.0, 0.5, 1.5}, {1, 0.0, 0.0}, {2, 0.0, 0.0}, {3, 0.0, 0.0}, {4, 0.0, 0.0}, {5, 0.0, 0.0}, {6, 0.0, 0.0}, {7, 0.0, 0.0}};
    (void)tv;
    const double vals[8][3] = {
        {0.0, 0.5, 1.5},      // time
        {1116.4499224539381, 1.2, 900.0}, // mach (BaseTrajData.mach is the speed of sound, fps)
        {300.0, 1500.0, 6000.0}, // px
        {0.5, 3.0, -2.0},     // py (ft)
        {0.05, 0.4, -0.3},    // pz
        {2000.0, 1500.0, 700.0}, // vx
        {10.0, 0.0, -30.0},   // vy
        {0.5, 1.0, -0.5}};    // vz
    for (int key = 0; key < 8; ++key) for (int vi = 0; vi < 3; ++vi) {
        BCLIBCFFI_Interception ic; std::memset(&ic, 0, sizeof ic); std::memset(&e, 0, sizeof e);
        int rc = adaptive(m) ? BCLIBCFFI_integrate_at_adaptive_shot(&s, m, kTol, kTol, key, vals[key][vi], &ic, &st, &e) : BCLIBCFFI_integrate_at_shot(&s, key, vals[key][vi], &ic, &e);
        std::snprintf(t, sizeof t, "%s key=%s v=%g", tag, kKey[key], vals[key][vi]); Err(F_intat, t, rc, e);
        if (rc == 0) { Bd(F_intat, t, ic.raw_data); Td(F_intat, t, ic.full_data); }
        if (adaptive(m)) std::fprintf(F_intat, "%s stats acc=%d rej=%d\n", t, (int)st.accepted, (int)st.rejected);
    }
}

static void helpers_global() {
    char t[160]; BCLIBCFFI_Error e;
    // utilities
    for (double w : {55.0, 175.0, 300.0}) for (double v : {0.0, 100.0, 1000.0, 2700.0, 3200.0}) {
        std::snprintf(t, sizeof t, "w=%g v=%g", w, v);
        D(F_help, t, "energy", BCLIBCFFI_calculate_energy(w, v)); D(F_help, t, "ogw", BCLIBCFFI_calculate_ogw(w, v));
    }
    for (double d : {0.0, 1.0, 100.0, 900.0, 3000.0}) for (double o : {-3.0, -0.1, 0.0, 0.5, 12.0}) {
        std::snprintf(t, sizeof t, "d=%g o=%g", d, o); D(F_help, t, "correction", BCLIBCFFI_get_correction(d, o));
    }
    // hermite
    const double hx[] = {0.0, 0.25, 0.5, 0.75, 1.0, -0.5, 1.5};
    for (double x : hx) for (double m0 : {-2.0, 0.0, 1.0, 7.5}) for (double m1 : {-1.0, 0.0, 3.0}) {
        std::snprintf(t, sizeof t, "hermite x=%g m0=%g m1=%g", x, m0, m1); D(F_help, t, "v", BCLIBCFFI_hermite(x, 0.0, 1.0, 2.0, -1.0, m0, m1)); }
    D(F_help, "hermite degenerate", "v", BCLIBCFFI_hermite(0.5, 1.0, 1.0, 2.0, 3.0, 1.0, 1.0));
    // 3pt (monotone, non-monotone, equal x)
    struct T3 { double x0, x1, x2, y0, y1, y2; };
    const T3 cases[] = {{0, 1, 2, 0, 1, 4}, {0, 1, 2, 0, 1, 0}, {0, 1, 2, 3, 2, 1}, {-1, 0.5, 3, 5, 1, 9}, {0, 1, 2, 1, 1, 1}, {0, 0, 2, 0, 1, 4}, {0, 1, 1, 0, 1, 4}, {1e-9, 2e-9, 4e-9, 1, 2, 5}, {0, 1, 2, 0, 0, 1}};
    int ci = 0;
    for (const T3 &c : cases) { for (double x : {-0.5, 0.0, 0.3, 0.5, 1.0, 1.7, 2.0, 2.5}) { std::snprintf(t, sizeof t, "i3 case%d x=%g", ci, x); D(F_help, t, "v", BCLIBCFFI_interpolate_3pt(x, c.x0, c.x1, c.x2, c.y0, c.y1, c.y2)); } ++ci; }
    // 2pt
    for (double x : {-1.0, 0.0, 0.5, 1.0, 3.0}) {
        double o = -777; std::memset(&e, 0, sizeof e); int rc = BCLIBCFFI_interpolate_2pt(x, 0.0, 1.0, 1.0, 3.0, &o, &e);
        std::snprintf(t, sizeof t, "i2 x=%g", x); Err(F_help, t, rc, e); D(F_help, t, "v", o);
        o = -777; std::memset(&e, 0, sizeof e); rc = BCLIBCFFI_interpolate_2pt(x, 1.0, 1.0, 1.0, 3.0, &o, &e);
        std::snprintf(t, sizeof t, "i2 same x=%g", x); Err(F_help, t, rc, e); D(F_help, t, "v", o);
    }
    // base_traj_interpolate on synthetic points (monotone, non-monotone key, equal keys, no bracket)
    BCLIBCFFI_BaseTrajData p[3]; std::memset(p, 0, sizeof p);
    for (int i = 0; i < 3; ++i) { p[i].time = 0.1 * i; p[i].px = 270 * i + 3 * i * i; p[i].py = 2.0 * i - 1.5 * i * i; p[i].pz = 0.01 * i; p[i].vx = 2700 - 30 * i; p[i].vy = 20 - 25 * i; p[i].vz = 0.1 * i; p[i].mach = 2.4 - 0.03 * i; }
    const double sv[] = {0.0, 0.03, 0.1, 0.15, 0.2, 0.25, -0.1};
    for (int key = 0; key < 8; ++key) for (double s : sv) {
        double v = (key == 0 ? s : (keyval(p[0], key) + s * (keyval(p[2], key) - keyval(p[0], key)) / 0.2));
        BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
        int rc = BCLIBCFFI_base_traj_interpolate(key, v, &p[0], &p[1], &p[2], &o, &e);
        std::snprintf(t, sizeof t, "bti key=%s s=%g", kKey[key], s); Err(F_help, t, rc, e); if (rc == 0) Bd(F_help, t, o);
    }
    { BCLIBCFFI_BaseTrajData q[3] = {p[0], p[1], p[1]}; BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
      int rc = BCLIBCFFI_base_traj_interpolate(0, 0.05, &q[0], &q[1], &q[2], &o, &e); Err(F_help, "bti equal keys", rc, e); if (rc == 0) Bd(F_help, "bti equal keys", o); }
    { BCLIBCFFI_BaseTrajData q[3] = {p[0], p[1], p[2]}; q[1].px = 700; q[2].px = 400; BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
      int rc = BCLIBCFFI_base_traj_interpolate(2, 550, &q[0], &q[1], &q[2], &o, &e); Err(F_help, "bti nonmonotone px", rc, e); if (rc == 0) Bd(F_help, "bti nonmonotone px", o); }
    { BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
      int rc = BCLIBCFFI_base_traj_interpolate(99, 0.05, &p[0], &p[1], &p[2], &o, &e); Err(F_help, "bti badkey", rc, e); }
    { BCLIBCFFI_BaseTrajData o; std::memset(&o, 0, sizeof o); std::memset(&e, 0, sizeof e);
      int rc = BCLIBCFFI_base_traj_interpolate(0, 0.05, nullptr, &p[1], &p[2], &o, &e); Err(F_help, "bti null", rc, e); }
    // buf append: 100 points, growth, content hash
    { BCLIBCFFI_BaseTrajBuf b; std::memset(&b, 0, sizeof b); int last_cap = -1;
      for (int i = 0; i < 100; ++i) { BCLIBCFFI_BaseTrajData it = p[i % 3]; it.time = i * 0.01; std::memset(&e, 0, sizeof e); int rc = BCLIBCFFI_base_traj_buf_append(&b, &it, &e);
        if (rc != 0 || b.capacity != last_cap) std::fprintf(F_help, "buf i=%d rc=%d count=%d cap=%d\n", i, rc, (int)b.count, (int)b.capacity); last_cap = b.capacity; }
      std::fprintf(F_help, "buf final count=%d cap=%d hash=%016llx\n", (int)b.count, (int)b.capacity, (unsigned long long)fnv(b.data, (size_t)b.count * sizeof(BCLIBCFFI_BaseTrajData)));
      BCLIBCFFI_base_traj_buf_free(&b); std::fprintf(F_help, "buf freed count=%d cap=%d data=%d\n", (int)b.count, (int)b.capacity, (int)(b.data != nullptr)); }
}

int main(int argc, char **argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: golden <outdir>\n"); return 2; }
    std::string dir = argv[1];
    gG7 = MK(kG7); gG1 = MK(kG1); gMin2 = MK(kMin2); gG7s = MK(kG7s);
    auto open = [&](const char *n) { FILE *f = std::fopen((dir + "/" + n).c_str(), "w"); if (!f) { std::perror(n); std::exit(1); } return f; };
    F_traj = open("traj.txt"); F_zero = open("zero.txt"); F_range = open("range.txt"); F_intat = open("integrate_at.txt"); F_dense = open("dense.txt"); F_help = open("helpers.txt");
    helpers_global();
    const double looks[] = {0, 5, -5, 10, -10};
    const double cants_l0[] = {10, 45, 60};
    for (int p = 0; p < kNProf; ++p) for (int m = 0; m < 6; ++m) {
        struct C { double look, cant; };
        std::vector<C> cs;
        for (double l : looks) cs.push_back({l, 0.0});
        for (double c : cants_l0) { cs.push_back({0.0, c}); cs.push_back({5.0, c}); }
        for (const C &c : cs) {
            BCLIBCFFI_Shot shot = make(p, m, c.look, c.cant);
            char tag[128]; std::snprintf(tag, sizeof tag, "%s m%d L%g C%g", kProfName[p], m, c.look, c.cant);
            bool text_dense = (c.look == 0.0 && c.cant == 0.0);
            g_skip_lofted = (p == 4);
            do_traj_dense(tag, shot, m, text_dense, c.look);
            do_range(tag, shot, m, c.look);
            do_intat(tag, shot, m);
            // zeros are the slow part: all looks at cant 0 and one cant per profile
            do_zero(tag, shot, m);
        }
        std::fflush(F_traj); std::fflush(F_zero);
        std::fprintf(stderr, "done %s m%d\n", kProfName[p], m);
    }
    std::fclose(F_traj); std::fclose(F_zero); std::fclose(F_range); std::fclose(F_intat); std::fclose(F_dense); std::fclose(F_help);
    return 0;
}
