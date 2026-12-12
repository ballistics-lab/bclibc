// cant=0 baseline dump through the C ABI. Usage: baseline > out.txt
#include <initializer_list>
#include "bclibc/ffi/bclibc_ffi.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
static const double kFt = 3.28084;
struct G7Point { double mach, cd; };
static const G7Point kG7[] = {
#include "g7_table.inc"
};
static const int kN = (int)(sizeof kG7 / sizeof kG7[0]);
static double g_mach[sizeof kG7 / sizeof kG7[0]], g_cd[sizeof kG7 / sizeof kG7[0]];
static BCLIBCFFI_Wind wnd(double mps, double dir, double until) {
    BCLIBCFFI_Wind w; w.velocity_fps = mps*kFt; w.direction_from_rad = dir*M_PI/180; w.until_distance_ft = until*kFt; w.max_distance_ft = 1e8; return w; }
static BCLIBCFFI_Wind kTail[] = {wnd(5,180,3000)}, kCross[] = {wnd(5,90,3000)}, kMulti[] = {wnd(3,45,200), wnd(6,100,600), wnd(2,270,3000)};
static int g_cant_deg_mode = 0;
static double g_cant = 0.0;
static BCLIBCFFI_Shot make(int variant, int method, double look_deg) {
    for (int i = 0; i < kN; ++i) { g_mach[i] = kG7[i].mach; g_cd[i] = kG7[i].cd; }
    BCLIBCFFI_Shot s; std::memset(&s, 0, sizeof s);
    s.bc = 0.31; s.weight_grain = 175; s.diameter_inch = 0.308; s.length_inch = 1.24;
    s.muzzle_velocity_fps = 800*kFt; s.sight_height_ft = 0.05*kFt; s.twist_inch = 11;
    s.temp_c = 15; s.pressure_hpa = 1013.25; s.humidity = 0;
    s.mach_data = g_mach; s.cd_data = g_cd; s.drag_table_size = kN;
    s.latitude_deg = std::nan(""); s.azimuth_deg = std::nan("");
    switch (variant) {
    case 1: s.winds = kTail; s.wind_count = 1; break;
    case 2: s.winds = kCross; s.wind_count = 1; break;
    case 3: s.bc = 0.45; s.weight_grain = 300; s.diameter_inch = 0.338; s.length_inch = 1.7; s.muzzle_velocity_fps = 2700; s.sight_height_ft = 0.1667; break;
    case 4: s.temp_c = 30; s.altitude_ft = 3000; s.humidity = 0.5; s.pressure_hpa = 900; s.latitude_deg = 45; s.azimuth_deg = 90; s.winds = kMulti; s.wind_count = 3; break;
    case 5: s.muzzle_velocity_fps = 3000; s.sight_height_ft = 0.2; s.bc = 0.25; break;
    default: break; }
    s.look_angle_rad = look_deg*M_PI/180; s.cant_angle_rad = g_cant;
    s.config.cStepMultiplier = 1.0; s.config.cZeroFindingAccuracy = 5e-6; s.config.cMinimumVelocity = 50;
    s.config.cMaximumDrop = -15000; s.config.cMaxIterations = 40; s.config.cGravityConstant = -32.17405; s.config.cMinimumAltitude = -1500;
    s.method = (BCLIBCFFI_IntegrationMethod)method;
    return s;
}
static long g_vals = 0;
static void D(const char *k, double v) { std::printf("%s %.17g\n", k, v); ++g_vals; }
static void DErr(const char *tag, int rc, const BCLIBCFFI_Error &e) {
    std::printf("%s rc=%d", tag, rc);
    if (rc != 0) std::printf(" msg=[%s] f0=%.17g f1=%.17g f2=%.17g i0=%d", e.message, e.f64_0, e.f64_1, e.f64_2, (int)e.i32_0);
    std::printf("\n"); ++g_vals;
}
static void DPt(const char *tag, const BCLIBCFFI_TrajectoryData &t) {
    std::printf("%s pt %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %d\n", tag,
        t.time,t.distance_ft,t.velocity_fps,t.mach,t.height_ft,t.slant_height_ft,t.drop_angle_rad,t.windage_ft,t.windage_angle_rad,t.slant_distance_ft,t.angle_rad,t.density_ratio,t.drag,t.energy_ft_lb,t.ogw_lb,(int)t.flag);
    g_vals += 16;
}
static bool adaptive(int m) { return m >= 3; }
static const double kTol = 1e-6;
int main(int argc, char **argv) {
    if (argc > 1) { g_cant = std::atof(argv[1]) * M_PI / 180.0; }
    const int methods[] = {0,1,2,3,4,5};
    const double looks[] = {0, 5, -5};
    const double dists[] = {0.05, 0.2, 0.6, 50, 100, 300, 1000};
    for (int variant = 0; variant < 6; ++variant)
    for (int mi = 0; mi < 6; ++mi)
    for (double look : looks) {
        // restrict to keep the runtime reasonable: variants 3..5 only on methods 0,3
        if (variant >= 3 && !(mi == 0 || mi == 4)) continue;
        const int m = methods[mi];
        BCLIBCFFI_Shot shot = make(variant, m, look);
        char tag[96];
        BCLIBCFFI_StepStats st{0,0};
        for (double d : dists) {
            for (int lofted = 0; lofted < 2; ++lofted) {
                // lofted at the long distance with large looks is slow; keep them but only d<=300 for lofted on look!=0
                if (lofted && d > 300 && look != 0) continue;
                BCLIBCFFI_Error e; std::memset(&e,0,sizeof e);
                double ang = 0;
                int rc = adaptive(m) ? BCLIBCFFI_find_zero_angle_lofted_adaptive_shot(&shot, m, kTol, kTol, d*kFt, lofted, &ang, &st, &e)
                                     : BCLIBCFFI_find_zero_angle_lofted_shot(&shot, d*kFt, lofted, &ang, &e);
                std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g lof%d zeroangle", variant, m, look, d, lofted);
                DErr(tag, rc, e); if (rc == 0) D(tag, ang);
                BCLIBCFFI_ZeroPointResult zp; std::memset(&zp,0,sizeof zp); std::memset(&e,0,sizeof e);
                rc = adaptive(m) ? BCLIBCFFI_find_zero_point_lofted_adaptive_shot(&shot, m, kTol, kTol, d*kFt, lofted, &zp, &st, &e)
                                 : BCLIBCFFI_find_zero_point_lofted_shot(&shot, d*kFt, lofted, &zp, &e);
                std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g lof%d zeropoint", variant, m, look, d, lofted);
                DErr(tag, rc, e); if (rc == 0) { D(tag, zp.angle_rad); DPt(tag, zp.point); }
            }
            // default find_zero_point_shot / find_zero_angle_shot (newton + fallback) and newton-only
            { BCLIBCFFI_Error e; std::memset(&e,0,sizeof e); double ang=0; int rc;
              if (adaptive(m)) rc = BCLIBCFFI_find_zero_angle_newton_adaptive_shot(&shot, m, kTol, kTol, d*kFt, &ang, &st, &e);
              else rc = BCLIBCFFI_find_zero_angle_newton_shot(&shot, d*kFt, &ang, &e);
              std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g newton", variant, m, look, d); DErr(tag, rc, e); if (rc==0) D(tag, ang);
              std::memset(&e,0,sizeof e); ang=0;
              rc = adaptive(m) ? BCLIBCFFI_find_zero_angle_adaptive_shot(&shot, m, kTol, kTol, d*kFt, &ang, &st, &e) : BCLIBCFFI_find_zero_angle_shot(&shot, d*kFt, &ang, &e);
              std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g zeroangle_default", variant, m, look, d); DErr(tag, rc, e); if (rc==0) D(tag, ang);
              BCLIBCFFI_ZeroPointResult zp; std::memset(&zp,0,sizeof zp); std::memset(&e,0,sizeof e);
              rc = adaptive(m) ? BCLIBCFFI_find_zero_point_adaptive_shot(&shot, m, kTol, kTol, d*kFt, &zp, &st, &e) : BCLIBCFFI_find_zero_point_shot(&shot, d*kFt, &zp, &e);
              std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g zeropoint_default", variant, m, look, d); DErr(tag, rc, e); if (rc==0) { D(tag, zp.angle_rad); DPt(tag, zp.point); }
              // error_at_distance / range_for_angle at fixed angles
              for (double a : {0.003, 0.05, 0.4, 1.2}) {
                  BCLIBCFFI_Shot s2 = shot; s2.config.cMinimumVelocity = 0; s2.config.cMaximumDrop = -60000; s2.config.cMinimumAltitude = -60000;
                  double f = 0; BCLIBCFFI_BaseTrajData hit; std::memset(&hit,0,sizeof hit); std::memset(&e,0,sizeof e);
                  double la = look*M_PI/180;
                  double tx = d*kFt*std::cos(la), ty = d*kFt*std::sin(la);
                  rc = adaptive(m) ? BCLIBCFFI_error_at_distance_adaptive_shot(&s2, m, kTol, kTol, a+la, tx, ty, &f, &hit, &st, &e) : BCLIBCFFI_error_at_distance_shot(&s2, a+la, tx, ty, &f, &hit, &e);
                  std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g a%g errat", variant, m, look, d, a); DErr(tag, rc, e);
                  if (rc==0) { D(tag, f); std::printf("%s hit %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", tag, hit.time,hit.px,hit.py,hit.pz,hit.vx,hit.vy,hit.vz,hit.mach); g_vals += 8; }
              }
              if (d == 100) for (double a : {0.01, 0.3, 0.8, 1.4}) {
                  double r = 0; std::memset(&e,0,sizeof e);
                  double la = look*M_PI/180;
                  rc = adaptive(m) ? BCLIBCFFI_range_for_angle_adaptive_shot(&shot, m, kTol, kTol, a+la, &r, &st, &e) : BCLIBCFFI_range_for_angle_shot(&shot, a+la, &r, &e);
                  std::snprintf(tag, sizeof tag, "v%d m%d L%g a%g rangefor", variant, m, look, a); DErr(tag, rc, e); if (rc==0) D(tag, r);
              }
              BCLIBCFFI_ZeroInit zi; std::memset(&zi,0,sizeof zi); std::memset(&e,0,sizeof e);
              rc = adaptive(m) ? BCLIBCFFI_zero_init_adaptive_shot(&shot, m, kTol, kTol, d*kFt, &zi, &st, &e) : BCLIBCFFI_zero_init_shot(&shot, d*kFt, &zi, &e);
              std::snprintf(tag, sizeof tag, "v%d m%d L%g d%g zeroinit", variant, m, look, d); DErr(tag, rc, e);
              if (rc==0) std::printf("%s %d %.17g %.17g %.17g %.17g %.17g\n", tag, zi.status, zi.look_angle_rad, zi.slant_range_ft, zi.target_x_ft, zi.target_y_ft, zi.start_height_ft);
            }
        }
        // max range, three brackets
        for (int br = 0; br < 2; ++br) {
            BCLIBCFFI_MaxRangeResult mr; std::memset(&mr,0,sizeof mr); BCLIBCFFI_Error e; std::memset(&e,0,sizeof e);
            double lo = br ? 10 : 0, hi = br ? 60 : 90;
            int rc = adaptive(m) ? BCLIBCFFI_find_max_range_adaptive_shot(&shot, m, kTol, kTol, lo, hi, &mr, &st, &e) : BCLIBCFFI_find_max_range_shot(&shot, lo, hi, &mr, &e);
            std::snprintf(tag, sizeof tag, "v%d m%d L%g br%d maxrange", variant, m, look, br); DErr(tag, rc, e);
            if (rc==0) { D(tag, mr.max_range_ft); D(tag, mr.angle_at_max_rad); }
        }
        // apex and integrate with an explicit elevation
        {
            BCLIBCFFI_Shot s2 = shot; s2.barrel_elevation_rad = look*M_PI/180 + 0.1; s2.barrel_azimuth_rad = 0.0;
            BCLIBCFFI_TrajectoryData ap; std::memset(&ap,0,sizeof ap); BCLIBCFFI_Error e; std::memset(&e,0,sizeof e);
            int rc = adaptive(m) ? BCLIBCFFI_find_apex_adaptive_shot(&s2, m, kTol, kTol, &ap, &st, &e) : BCLIBCFFI_find_apex_shot(&s2, &ap, &e);
            std::snprintf(tag, sizeof tag, "v%d m%d L%g apex", variant, m, look); DErr(tag, rc, e); if (rc==0) DPt(tag, ap);
            for (int vv = 0; vv < 2; ++vv) {
                BCLIBCFFI_Shot s3 = s2; s3.barrel_elevation_rad = look*M_PI/180 + (vv ? 0.0123 : 0.04);
                BCLIBCFFI_TrajectoryRequest rq; rq.range_limit_ft = 1000*kFt; rq.range_step_ft = 100*kFt; rq.time_step = 0.0;
                rq.filter_flags = BCLIBCFFI_TRAJ_FLAG_RANGE | BCLIBCFFI_TRAJ_FLAG_ZERO_UP | BCLIBCFFI_TRAJ_FLAG_APEX | BCLIBCFFI_TRAJ_FLAG_MACH;
                BCLIBCFFI_TrajectoryData *recs = nullptr; int32_t n = 0, reason = 0; std::memset(&e,0,sizeof e);
                rc = adaptive(m) ? BCLIBCFFI_integrate_adaptive_shot(&s3, m, kTol, kTol, &rq, 0, &recs, &n, nullptr, nullptr, &reason, &st, &e)
                                 : BCLIBCFFI_integrate_shot(&s3, &rq, &recs, &n, &reason, &e);
                std::snprintf(tag, sizeof tag, "v%d m%d L%g integ%d", variant, m, look, vv); DErr(tag, rc, e);
                if (rc == 0) { std::printf("%s n=%d reason=%d\n", tag, (int)n, (int)reason); for (int i = 0; i < n; ++i) DPt(tag, recs[i]); BCLIBCFFI_free_trajectory(recs); }
            }
        }
    }
    std::fprintf(stderr, "values dumped: %ld\n", g_vals);
    return 0;
}
