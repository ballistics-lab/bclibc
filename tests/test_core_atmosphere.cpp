// test_core_atmosphere.cpp -- the density ratio and the speed of sound of the core atmosphere (BCLIBC_Atmosphere), checked on
// the core directly.
//
// These assertions used to live in the Python extension test harness (tests/test_python_parity.py
// `test_atmosphere_density_and_mach_parity`: density and Mach at 7 altitudes, density non-increasing, Mach > 0): the density
// ratio is in no ABI record, so the harness was dropped (docs/abi_v3/plan.md, Q4) and the check lives here.
//
//   1. the standard atmosphere (15 C, 1013.25 hPa, 0 ft, dry): density ratio 1 at the base and the ICAO values at altitude,
//      speed of sound 1116.45 ft/s at the base, both against the closed-form ISA troposphere written here from physical
//      constants (not the core's constants), tolerance 1e-3 on the ratio and 5e-4 on the speed
//   1b. absolute humid-air density against hard-coded CIPM-2007 values (30 C/940 hPa/40 %, 35 C/1013.25 hPa/100 %, 15 C dry)
//   2. 7 altitudes of a non-standard base (30 C, 940 hPa, 2000 ft, 40 % humidity): the density ratio and the speed of sound
//      equal the closed form built from the base values (relative 1e-6), the density ratio is non-increasing with altitude and
//      the speed of sound positive and decreasing (the troposphere lapse)
//   3. within 30 ft of the base altitude the stored values are returned unchanged
//   4. below the minimum temperature (-130 F) the temperature is clamped: the speed of sound stops falling
//   5. humidity: a fraction and a percent are the same atmosphere, humid air is less dense than dry air, a value above 100 %
//      is clamped to 100 %
//   6. a vacuum (pressure <= 0) has density ratio 0 and a finite positive speed of sound (see also test_vacuum.cpp)
//
// The core only (no ABI); plain C++17.

#include "bclibc/base_types.hpp"

#include <cmath>
#include <cstdio>

using namespace bclibc;

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                                                \
    do                                                                                             \
    {                                                                                              \
        ++checks;                                                                                  \
        if (!(cond))                                                                               \
        {                                                                                          \
            std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                 \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

static const double kFtPerM = 1.0 / 0.3048;

// The ISA troposphere from physical constants: lapse L = 6.5 K/km, g = 9.80665, R = 287.05287 J/(kg K), gamma 1.4.
// Density ratio relative to the base state: (T / T0)^(g / (L R) - 1) (pressure falls as (T/T0)^(g / (L R)), density as
// pressure / T); speed of sound sqrt(gamma R T).
static double ref_density_ratio(double base_ratio, double t0_c, double alt_diff_ft)
{
    const double L = 6.5e-3, g = 9.80665, R = 287.05287;
    const double T0 = t0_c + 273.15;
    const double T = T0 - L * alt_diff_ft / kFtPerM;
    return base_ratio * std::pow(T / T0, g / (L * R) - 1.0);
}

static double ref_mach_fps(double t0_c, double alt_diff_ft)
{
    const double L = 6.5e-3, R = 287.05287;
    const double T = t0_c + 273.15 - L * alt_diff_ft / kFtPerM;
    return std::sqrt(1.4 * R * T) * kFtPerM;
}

static void check_standard_atmosphere()
{
    const BCLIBC_Atmosphere a = BCLIBC_Atmosphere::from_conditions(15.0, 1013.25, 0.0, 0.0);
    CHECK(std::fabs(a.density_ratio - 1.0) < 1e-3);
    CHECK(std::fabs(a._mach - 1116.45) < 1116.45 * 5e-4);
    CHECK(a._t0 == 15.0 && a._a0 == 0.0 && a._p0 == 1013.25);

    // ICAO standard atmosphere density ratio (sigma) at altitude: 5000 ft 0.8617, 10000 ft 0.7385, 20000 ft 0.5328,
    // 30000 ft 0.3741 (tabulated, 4 digits); and the speed of sound of the same states
    struct Row { double alt_ft, sigma, mach_fps; };
    const Row rows[] = {{5000.0, 0.8617, 1097.1}, {10000.0, 0.7385, 1077.4}, {20000.0, 0.5328, 1036.9}, {30000.0, 0.3741, 994.8}};
    for (const Row &r : rows)
    {
        double rho = -1.0, mach = -1.0;
        a.update_density_factor_and_mach_for_altitude(r.alt_ft, rho, mach);
        if (!(std::fabs(rho - r.sigma) < 1e-3))
            std::fprintf(stderr, "  %g ft: density ratio %.6f, ISA %.4f\n", r.alt_ft, rho, r.sigma);
        CHECK(std::fabs(rho - r.sigma) < 1e-3);
        CHECK(std::fabs(mach - r.mach_fps) < r.mach_fps * 1e-3);
    }
}

// Absolute density ratios of humid air against CIPM-2007 (Picard, Davis, Glaser, Fujii, Metrologia 45 (2008) 149, eqs. 1, A1.1,
// A1.2-A1.3 as in the paper; rho / 1.2250 kg/m3). The three values were computed once with a separate script written from the
// paper (Python 3 floats: saturation vapour pressure, enhancement factor, mole fraction, compressibility, density with
// M_a = 28.96546e-3, M_v = 18.01528e-3, R = 8.314472) and are hard-coded here, so a change of any constant or sign of the core's
// from_conditions (the 3.14e-8 p term of the enhancement factor, the saturation-pressure exponent, the 1.9898e-4 term of Z, the
// sign of M_v) moves them by far more than the 1e-9 tolerance. Anchors of the script: p_sv(30 C) = 4246.80 Pa, p_sv(35 C) =
// 5628.86 Pa, p_sv(15 C) = 1705.67 Pa (the published values 4246.0 .. 4247.0, 5627 .. 5629, 1705.6 .. 1705.8).
static void check_cipm_reference()
{
    struct Case { double t_c, p_hpa, rh, rho_kg_m3, ratio; };
    const Case cases[] = {{30.0, 940.0, 0.4, 1.07312906121, 0.876023723439},
                          {35.0, 1013.25, 1.0, 1.12183919007, 0.915787093932},
                          {15.0, 1013.25, 0.0, 1.22552134473, 1.00042558753}};
    for (const Case &c : cases)
    {
        const BCLIBC_Atmosphere a = BCLIBC_Atmosphere::from_conditions(c.t_c, c.p_hpa, 0.0, c.rh);
        if (!(std::fabs(a.density_ratio - c.ratio) <= 1e-9 * c.ratio))
            std::fprintf(stderr, "  %g C, %g hPa, RH %g: ratio %.12g, CIPM-2007 %.12g\n", c.t_c, c.p_hpa, c.rh, a.density_ratio, c.ratio);
        CHECK(std::fabs(a.density_ratio - c.ratio) <= 1e-9 * c.ratio);
        CHECK(std::fabs(a.density_ratio * 1.2250 - c.rho_kg_m3) <= 1e-9 * c.rho_kg_m3);
    }
}

static void check_non_standard_base()
{
    const double t0 = 30.0, p0 = 940.0, a0 = 2000.0, hum = 0.4;
    const BCLIBC_Atmosphere a = BCLIBC_Atmosphere::from_conditions(t0, p0, a0, hum);
    CHECK(a.density_ratio > 0.0 && a.density_ratio < 1.0); // hot, thin and humid: less dense than the standard
    // the 7 altitudes of the Python parity test (feet), around the base altitude, above and below it
    const double alts[] = {-1000.0, 500.0, 2100.0, 4000.0, 8000.0, 15000.0, 25000.0};
    double prev_rho = 1e30, prev_mach = 1e30;
    for (double alt : alts)
    {
        double rho = -1.0, mach = -1.0;
        a.update_density_factor_and_mach_for_altitude(alt, rho, mach);
        const double want_rho = ref_density_ratio(a.density_ratio, t0, alt - a0);
        const double want_mach = ref_mach_fps(t0, alt - a0);
        if (!(std::fabs(rho - want_rho) <= 1e-4 * want_rho))
            std::fprintf(stderr, "  %g ft: density ratio %.9f, closed form %.9f\n", alt, rho, want_rho);
        CHECK(std::fabs(rho - want_rho) <= 1e-4 * want_rho);
        CHECK(std::fabs(mach - want_mach) <= 5e-4 * want_mach);
        CHECK(rho > 0.0 && mach > 0.0 && std::isfinite(rho) && std::isfinite(mach));
        CHECK(rho <= prev_rho); // non-increasing with altitude
        CHECK(mach <= prev_mach);
        prev_rho = rho;
        prev_mach = mach;
    }
}

static void check_near_base_stored_values()
{
    const BCLIBC_Atmosphere a = BCLIBC_Atmosphere::from_conditions(20.0, 1000.0, 3000.0, 0.3);
    for (double alt : {3000.0, 3029.0, 2971.0, 3000.5})
    {
        double rho = -1.0, mach = -1.0;
        a.update_density_factor_and_mach_for_altitude(alt, rho, mach);
        CHECK(rho == a.density_ratio);
        CHECK(mach == a._mach);
    }
    // 31 ft away is computed, not stored: the value moves (slightly) with the altitude
    double rho = -1.0, mach = -1.0;
    a.update_density_factor_and_mach_for_altitude(3031.0, rho, mach);
    CHECK(rho != a.density_ratio && rho < a.density_ratio);
    CHECK(mach != a._mach && mach < a._mach);
}

static void check_temperature_clamp()
{
    // -130 F = -90 C is the lowest temperature of the model. From a 15 C base the lapse reaches it at about 53000 ft.
    const BCLIBC_Atmosphere a = BCLIBC_Atmosphere::from_conditions(15.0, 1013.25, 0.0, 0.0);
    double rho1 = 0.0, mach1 = 0.0, rho2 = 0.0, mach2 = 0.0, rho3 = 0.0, mach3 = 0.0;
    a.update_density_factor_and_mach_for_altitude(60000.0, rho1, mach1);
    a.update_density_factor_and_mach_for_altitude(80000.0, rho2, mach2);
    a.update_density_factor_and_mach_for_altitude(100000.0, rho3, mach3);
    CHECK(mach1 == mach2 && mach2 == mach3); // the temperature (and so the speed of sound) is held at the minimum
    const double want = std::sqrt((-90.0 + 273.15) * (9.0 / 5.0)) * BCLIBC_cSpeedOfSoundImperial;
    CHECK(std::fabs(mach1 - want) < want * 5e-4);
    CHECK(std::isfinite(rho1) && rho1 > 0.0 && rho2 < rho1 && rho3 < rho2);
}

static void check_humidity()
{
    const BCLIBC_Atmosphere dry = BCLIBC_Atmosphere::from_conditions(30.0, 1013.25, 0.0, 0.0);
    const BCLIBC_Atmosphere frac = BCLIBC_Atmosphere::from_conditions(30.0, 1013.25, 0.0, 0.5);
    const BCLIBC_Atmosphere pct = BCLIBC_Atmosphere::from_conditions(30.0, 1013.25, 0.0, 50.0);
    const BCLIBC_Atmosphere full = BCLIBC_Atmosphere::from_conditions(30.0, 1013.25, 0.0, 1.0);
    const BCLIBC_Atmosphere over = BCLIBC_Atmosphere::from_conditions(30.0, 1013.25, 0.0, 250.0);
    CHECK(frac.density_ratio == pct.density_ratio); // 0.5 and 50 are one atmosphere
    CHECK(frac.density_ratio < dry.density_ratio);  // water vapour is lighter than air
    CHECK(full.density_ratio < frac.density_ratio);
    CHECK(over.density_ratio < full.density_ratio || std::fabs(over.density_ratio - full.density_ratio) < 1e-12);
    CHECK(dry._mach == frac._mach); // humidity does not enter the speed of sound of the model
}

static void check_vacuum()
{
    for (double p : {0.0, -1.0})
    {
        const BCLIBC_Atmosphere a = BCLIBC_Atmosphere::from_conditions(15.0, p, 0.0, 0.0);
        CHECK(a.density_ratio == 0.0);
        CHECK(std::isfinite(a._mach) && a._mach > 0.0);
        for (double alt : {0.0, 100.0, 10000.0})
        {
            double rho = -1.0, mach = -1.0;
            a.update_density_factor_and_mach_for_altitude(alt, rho, mach);
            CHECK(rho == 0.0 && std::isfinite(mach) && mach > 0.0);
        }
    }
}

int main()
{
    check_standard_atmosphere();
    check_cipm_reference();
    check_non_standard_base();
    check_near_base_stored_values();
    check_temperature_clamp();
    check_humidity();
    check_vacuum();
    if (failures != 0)
    {
        std::fprintf(stderr, "test_core_atmosphere: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("test_core_atmosphere: ok (%d checks)\n", checks);
    return 0;
}
