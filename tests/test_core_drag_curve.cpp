// test_core_drag_curve.cpp -- the per-Mach drag coefficient of the core (BCLIBC_ShotProps::drag_by_mach) and the drag-table
// invariant of a built shot, checked on the core directly.
//
// These assertions used to live in the Python extension test harness (`_test_engine.pyx`, tests/test_python_parity.py
// `test_drag_curve_parity` and tests/test_memory_leak.py): they read ShotProps members that the opaque ABI v3 engine does not
// expose, so the harness was dropped (docs/abi_v3/plan.md, Q4) and they live here, where the core is reachable.
//
//   1. at every knot of the table: drag_by_mach(mach_i) == cd_i * 2.08551e-04 / bc  (relative 1e-12)
//   2. 300 deterministic pseudo-random points inside each table: equal (relative 1e-9) to an independent evaluation of the
//      shape-preserving piecewise cubic Hermite (Fritsch-Carlson, the SciPy PchipInterpolator rule, evaluated here in the
//      Hermite basis, not the core's Horner coefficients); and no overshoot: between two knots the value stays inside the
//      knots' range (the shape-preserving property), the curve is continuous across a knot
//   3. outside the table the value is finite (the end segment's cubic is used, no clamp, no error)
//   4. mach_list.size() == curve.size() + 1 after the shot is built (default-constructed props: 0 and 0), for tables of 2, 3,
//      15, 16 (the switch of the core's linear / binary segment search) and the 84 points of G7
//      (one table hits the 3 * |secant| clamp of the end slope, both ends)
//   5. a table that breaks the invariant (a mach list one longer than it should be, an empty one) is an error, not a read
//      past the curve
//
// The core only (no ABI); plain C++17.

#include "bclibc/base_types.hpp"
#include "bclibc/exceptions.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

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

struct G7Point
{
    double mach, cd;
};

static const G7Point kG7[] = {
#include "g7_table.inc"
};

static const double kDragScale = 2.08551e-04; // the constant of drag_by_mach

// ---- a deterministic generator (no <random>: the same sequence on every standard library) ---------------------------
static std::uint64_t g_state = 0x9E3779B97F4A7C15ULL;
static double next_unit()
{
    g_state = g_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>(g_state >> 11) / 9007199254740992.0; // [0, 1)
}

// ---- the independent reference: PCHIP slopes (Fritsch-Carlson, SciPy's rule) and a Hermite-basis evaluation ----------
static std::vector<double> ref_slopes(const std::vector<double> &x, const std::vector<double> &y)
{
    const std::size_t n = x.size();
    std::vector<double> h(n - 1), d(n - 1), m(n);
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        h[i] = x[i + 1] - x[i];
        d[i] = (y[i + 1] - y[i]) / h[i];
    }
    if (n == 2)
    {
        m[0] = m[1] = d[0];
        return m;
    }
    for (std::size_t i = 1; i + 1 < n; ++i)
    {
        if (d[i - 1] * d[i] <= 0.0)
            m[i] = 0.0;
        else
        {
            const double w1 = 2.0 * h[i] + h[i - 1];
            const double w2 = h[i] + 2.0 * h[i - 1];
            m[i] = (w1 + w2) / (w1 / d[i - 1] + w2 / d[i]);
        }
    }
    // three-point end formula, then the shape-preserving clamps
    auto edge = [&](double h0, double h1, double d0, double d1) {
        double s = ((2.0 * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
        if ((s > 0) != (d0 > 0) || s == 0.0)
            return 0.0;
        if ((d0 > 0) != (d1 > 0) && std::fabs(s) > 3.0 * std::fabs(d0))
            return 3.0 * d0;
        return s;
    };
    m[0] = edge(h[0], h[1], d[0], d[1]);
    m[n - 1] = edge(h[n - 2], h[n - 3], d[n - 2], d[n - 3]);
    return m;
}

static double ref_eval(const std::vector<double> &x, const std::vector<double> &y, const std::vector<double> &m, double q)
{
    const std::size_t n = x.size();
    std::size_t i = 0;
    while (i + 2 < n && q >= x[i + 1])
        ++i;
    const double h = x[i + 1] - x[i];
    const double t = (q - x[i]) / h;
    const double t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * y[i] + (t3 - 2 * t2 + t) * h * m[i] + (-2 * t3 + 3 * t2) * y[i + 1] + (t3 - t2) * h * m[i + 1];
}

static BCLIBC_ShotProps build_props(const std::vector<double> &mach, const std::vector<double> &cd, double bc)
{
    BCLIBC_Shot s{};
    s.bc = bc;
    s.weight_grain = 175.0;
    s.diameter_inch = 0.308;
    s.length_inch = 1.2;
    s.muzzle_velocity_fps = 2700.0;
    s.sight_height_ft = 0.15;
    s.twist_inch = 10.0;
    s.temp_c = 15.0;
    s.pressure_hpa = 1013.25;
    s.latitude_deg = std::nan("");
    s.azimuth_deg = std::nan("");
    s.calc_step = 0.0025;
    s.mach_data = mach.data();
    s.cd_data = cd.data();
    s.drag_table_size = static_cast<int>(mach.size());
    auto r = s.to_shot_props();
    CHECK(!has_error(r));
    return has_error(r) ? BCLIBC_ShotProps{} : r.value();
}

static void check_table(const char *name, const std::vector<double> &mach, const std::vector<double> &cd, double bc)
{
    std::fprintf(stderr, "drag curve: %s (%zu points, bc %g)\n", name, mach.size(), bc);
    const BCLIBC_ShotProps sp = build_props(mach, cd, bc);
    const std::size_t n = mach.size();

    // 4. the invariant of a built shot
    CHECK(sp.mach_list.size() == n);
    CHECK(sp.curve.size() == n - 1);
    CHECK(sp.mach_list.size() == sp.curve.size() + 1);

    // 1. knots
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto r = sp.drag_by_mach(mach[i]);
        CHECK(!has_error(r));
        if (has_error(r))
            continue;
        const double want = cd[i] * kDragScale / bc;
        if (!(std::fabs(r.value() - want) <= 1e-12 * std::fabs(want)))
            std::fprintf(stderr, "  knot %zu mach %g: %.17g, want %.17g\n", i, mach[i], r.value(), want);
        CHECK(std::fabs(r.value() - want) <= 1e-12 * std::fabs(want));
    }

    // 2. random interior points against the independent evaluation, and the no-overshoot property
    const std::vector<double> m = ref_slopes(mach, cd);
    for (int k = 0; k < 300; ++k)
    {
        const double q = mach.front() + next_unit() * (mach.back() - mach.front());
        const auto r = sp.drag_by_mach(q);
        CHECK(!has_error(r));
        if (has_error(r))
            continue;
        const double want = ref_eval(mach, cd, m, q) * kDragScale / bc;
        const double got = r.value();
        if (!(std::fabs(got - want) <= 1e-9 * std::fabs(want) + 1e-15))
            std::fprintf(stderr, "  mach %.12g: %.17g, reference %.17g\n", q, got, want);
        CHECK(std::fabs(got - want) <= 1e-9 * std::fabs(want) + 1e-15);

        // between the two knots that bracket q the value stays inside their range (PCHIP does not overshoot)
        std::size_t i = 0;
        while (i + 2 < n && q >= mach[i + 1])
            ++i;
        const double lo = std::min(cd[i], cd[i + 1]) * kDragScale / bc;
        const double hi = std::max(cd[i], cd[i + 1]) * kDragScale / bc;
        const double slack = 1e-12 * hi;
        CHECK(got >= lo - slack && got <= hi + slack);
    }

    // continuity across every interior knot (both sides of it, one ulp-scale apart)
    for (std::size_t i = 1; i + 1 < n; ++i)
    {
        const double e = 1e-9 * (mach[i + 1] - mach[i - 1]);
        const auto a = sp.drag_by_mach(mach[i] - e);
        const auto b = sp.drag_by_mach(mach[i] + e);
        CHECK(!has_error(a) && !has_error(b));
        if (!has_error(a) && !has_error(b))
            CHECK(std::fabs(a.value() - b.value()) <= 1e-6 * std::fabs(a.value()) + 1e-12);
    }

    // 3. outside the table: finite, no error
    for (double q : {mach.front() - 0.5, mach.front() - 1e-9, mach.back() + 1e-9, mach.back() + 5.0})
    {
        const auto r = sp.drag_by_mach(q);
        CHECK(!has_error(r));
        CHECK(!has_error(r) && std::isfinite(r.value()));
    }
}

int main()
{
    // default-constructed props hold no table: 0 and 0, and the drag is an error (not a read of nothing)
    {
        const BCLIBC_ShotProps empty{};
        CHECK(empty.mach_list.size() == 0 && empty.curve.size() == 0);
        const auto r = empty.drag_by_mach(1.0);
        CHECK(has_error(r));
    }

    // G7, 84 points (the binary-search path of the core, > 15 points)
    std::vector<double> g7m, g7c;
    for (const G7Point &p : kG7)
    {
        g7m.push_back(p.mach);
        g7c.push_back(p.cd);
    }
    check_table("G7", g7m, g7c, 0.243);

    // a G1-like table of 16 points (the first size on the binary-search side) and 15 (the last on the linear side)
    for (std::size_t n : {std::size_t(15), std::size_t(16)})
    {
        std::vector<double> m(n), c(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            m[i] = 0.2 * static_cast<double>(i);
            // a transonic hump: rises to Mach 1.2, falls after (not monotone: exercises the zero-slope knots)
            const double x = m[i];
            c[i] = 0.25 + 0.35 * std::exp(-((x - 1.2) * (x - 1.2)) / 0.3) - 0.02 * x;
        }
        check_table(n == 15 ? "hump, 15 points" : "hump, 16 points", m, c, 0.5);
    }

    // the minimum table: 2 points (a line), and 3 points
    check_table("2 points", {0.0, 3.0}, {0.30, 0.35}, 0.4);
    check_table("3 points", {0.0, 1.0, 3.0}, {0.30, 0.40, 0.35}, 0.4);
    // the end-slope clamp: the three-point end formula gives 0.065 against a secant of 0.01 with the next secant of the opposite
    // sign, more than three times the first secant, so the end slope is held at 3 * secant (at both ends of this table)
    check_table("end-slope clamp", {0.0, 1.0, 2.0, 3.0, 4.0}, {0.30, 0.31, 0.21, 0.31, 0.30}, 0.4);
    // unequal spacing and a flat part
    check_table("flat part", {0.0, 0.5, 1.0, 1.5, 4.0}, {0.2, 0.2, 0.2, 0.3, 0.3}, 1.1);

    // 5. a broken invariant is an error: the mach list one longer than the curve + 1, and a short one
    {
        std::vector<double> m = {0.0, 1.0, 3.0}, c = {0.30, 0.40, 0.35};
        BCLIBC_ShotProps sp = build_props(m, c, 0.4);
        CHECK(!has_error(sp.drag_by_mach(1.5)));
        sp.mach_list.push_back(5.0); // 4 points, 2 segments
        CHECK(has_error(sp.drag_by_mach(1.5)));
        sp.mach_list.resize(1); // 1 point
        CHECK(has_error(sp.drag_by_mach(1.5)));
        sp.mach_list.clear();
        sp.curve.clear();
        CHECK(has_error(sp.drag_by_mach(1.5)));
    }

    // a table of fewer than 2 points does not build a shot
    {
        const double m1[1] = {1.0}, c1[1] = {0.3};
        BCLIBC_Shot s{};
        s.bc = 0.4;
        s.mach_data = m1;
        s.cd_data = c1;
        s.drag_table_size = 1;
        s.latitude_deg = std::nan("");
        s.azimuth_deg = std::nan("");
        CHECK(has_error(s.to_shot_props()));
    }

    if (failures != 0)
    {
        std::fprintf(stderr, "test_core_drag_curve: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("test_core_drag_curve: ok (%d checks)\n", checks);
    return 0;
}
