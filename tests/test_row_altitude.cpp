// test_row_altitude.cpp -- the atmosphere of a trajectory row (density_ratio, and the mach derived from the local speed of
// sound) is the one at the ABSOLUTE altitude alt0 + height, as in the Python spec and in the integrators; not at the height
// above the muzzle. BCLIBC_TrajectoryData::from_base used to ask the atmosphere for `height` alone, so at a launch altitude of
// 3000 m the rows carried the density of the model's zero-altitude extrapolation (1.027 at the muzzle where the spec says
// 0.7576) and a wrong mach.
//
// A 3000 m / 701 hPa / -10 C / 30 % humidity atmosphere (the convergence-fixture shot high_altitude_cold) and a steep shot
// that climbs thousands of feet: for every row
//   * density_ratio equals the ISA closed form (written here from physical constants) built from the base density ratio and
//     the height above the muzzle: base * (T/T0)^(g/(L R) - 1), T = T0 - L * height; relative 1e-6
//   * velocity / mach equals the speed of sound sqrt(1.4 R T) of that same T (relative 5e-4, the ISA tolerance of
//     test_core_atmosphere.cpp)
//   * the first row (height 0, within 30 ft: the stored base values) equals the Python spec number from
//     tests/convergence/convergence.json, high_altitude_cold/euler/integrate:range, density_ratio 0.7576016005416042
// through the C ABI, for the fixed-step engines and the three adaptive ones.

#include "bclibc/base_types.hpp"
#include "ffi_shot_calls.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(cond)                                                                    \
    do                                                                                 \
    {                                                                                  \
        if (!(cond))                                                                   \
        {                                                                              \
            std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                                \
        }                                                                              \
    } while (0)

static const double kFtPerM = 1.0 / 0.3048;
static const double kSpecDensity = 0.7576016005416042; // python spec, shot high_altitude_cold, row 0
static const double kT0 = -10.0;
static const double kMach[] = {0.0, 0.8, 1.2, 3.0};
static const double kCd[] = {0.26, 0.30, 0.55, 0.45};

static double ref_density(double base, double h_ft)
{
    const double L = 6.5e-3, g = 9.80665, R = 287.05287;
    const double T0 = kT0 + 273.15, T = T0 - L * h_ft / kFtPerM;
    return base * std::pow(T / T0, g / (L * R) - 1.0);
}

static double ref_sound_fps(double h_ft)
{
    const double L = 6.5e-3, R = 287.05287;
    return std::sqrt(1.4 * R * (kT0 + 273.15 - L * h_ft / kFtPerM)) * kFtPerM;
}

static sc::Shot make_shot(int32_t method)
{
    sc::Shot s;
    std::memset(&s, 0, sizeof s);
    s.bc = 0.243;
    s.weight_grain = 175.0;
    s.diameter_inch = 0.308;
    s.length_inch = 1.24;
    s.muzzle_velocity_fps = 2000.0;
    s.twist_inch = 11.0;
    s.temp_c = kT0;
    s.pressure_hpa = 701.0;
    s.altitude_ft = 3000.0 * kFtPerM;
    s.humidity = 0.3;
    s.mach_data = kMach;
    s.cd_data = kCd;
    s.drag_table_size = 4;
    s.barrel_elevation_rad = 60.0 * M_PI / 180.0; // climbs well over 1000 ft
    s.latitude_deg = std::nan("");
    s.azimuth_deg = std::nan("");
    s.config.cStepMultiplier = 1.0;
    s.config.cZeroFindingAccuracy = 5e-6;
    s.config.cMinimumVelocity = 50.0;
    s.config.cMaximumDrop = -15000.0;
    s.config.cMaxIterations = 40;
    s.config.cGravityConstant = -9.80665 * kFtPerM;
    s.config.cMinimumAltitude = -1500.0;
    s.method = static_cast<BCLIBCFFI_IntegrationMethod>(method);
    return s;
}

static void run(const char *name, int32_t method, bool adaptive)
{
    sc::Shot s = make_shot(method);
    sc::TrajectoryRequest req{3000.0, 250.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE};
    BCLIBCFFI_TrajectoryData *recs = nullptr;
    int32_t n = 0, reason = 0, dn = 0;
    BCLIBCFFI_Error err;
    std::memset(&err, 0, sizeof err);
    const int32_t rc = adaptive
        ? sc::integrate_adaptive_shot(&s, method, 1e-9, 1e-9, &req, 0, &recs, &n, nullptr, &dn, &reason, nullptr, &err)
        : sc::integrate_shot(&s, &req, &recs, &n, &reason, &err);
    CHECK(rc == BCLIBCFFI_OK);
    if (rc != BCLIBCFFI_OK) { std::fprintf(stderr, "  %s: rc %d %s\n", name, (int)rc, err.message); return; }
    CHECK(n >= 8);

    CHECK(std::fabs(recs[0].density_ratio - kSpecDensity) < 1e-9 * kSpecDensity);
    const double base = recs[0].density_ratio;
    int high = 0;
    double worst_d = 0.0, worst_m = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const BCLIBCFFI_TrajectoryData &r = recs[i];
        const double dd = std::fabs(r.density_ratio / ref_density(base, r.height_ft) - 1.0);
        const double dm = std::fabs(r.velocity_fps / r.mach / ref_sound_fps(r.height_ft) - 1.0);
        worst_d = std::fmax(worst_d, dd);
        worst_m = std::fmax(worst_m, dm);
        if (r.height_ft > 100.0) ++high;
    }
    if (worst_d >= 1e-6 || worst_m >= 5e-4)
        std::fprintf(stderr, "  %s: density rel err %.3e, mach rel err %.3e\n", name, worst_d, worst_m);
    CHECK(worst_d < 1e-6);
    CHECK(worst_m < 5e-4);
    CHECK(high >= 4); // the rows really are far above the muzzle
    sc::free_trajectory(recs);
}

int main()
{
    run("euler", BCLIBCFFI_INTEGRATION_EULER, false);
    run("rk4", BCLIBCFFI_INTEGRATION_RK4, false);
    run("verlet", BCLIBCFFI_INTEGRATION_VELOCITY_VERLET, false);
    run("cash_karp", BCLIBCFFI_INTEGRATION_CASH_KARP, true);
    run("dormand_prince", BCLIBCFFI_INTEGRATION_DORMAND_PRINCE, true);
    run("tsitouras", BCLIBCFFI_INTEGRATION_TSITOURAS, true);
    if (failures) { std::fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    std::puts("test_row_altitude: OK");
    return 0;
}
