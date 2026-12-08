// ABI v3 phase 4 tests: the stateless helpers (plan 1.5 "Stateless helpers"; roadmap phase 4). Written BEFORE the
// implementation of the four functions that are new in v3 (`interpolate_2pt`, `base_traj_interpolate`,
// `interpolate_trajectory_data` with the v3 status codes; the five scalar helpers are the v2 ones until phase 5 moves them).
//
//   - every helper against the core function it wraps, bit for bit, on grids that include the edge values (NaN, Inf, -0,
//     denormals);
//   - the phase 0 goldens recorded at 57bc92f (tests/ffi_p4_golden.inc);
//   - the status codes, payloads, messages and NULL / err == NULL / outputs-untouched rules of the three fallible helpers.
//
// The four names that collide with v2 (get_layout, base_traj_interpolate, interpolate_2pt, interpolate_trajectory_data) are
// spelled with their FINAL names here: the header's COEXISTENCE macros map them onto BCLIBCFFI_v3_* (while v2 exists the
// library exports the prefixed names). In the messages the final name is used, never the prefixed one.
//
// No template of the standard library is instantiated over an ABI type whose name exists in both headers.
#include <chrono>
#include <limits>

#include "ffi_v3_harness.hpp"

#include "bclibc/interp.hpp"

#include "ffi_p4_golden.inc"

namespace v3t
{
    using CoreKey = bclibc::BCLIBC_BaseTrajData_InterpKey;
    static const char *const kKeys[8] = {"time", "mach", "px", "py", "pz", "vx", "vy", "vz"};

    static bool same_or_nan(double a, double b) { return (a != a && b != b) || same_bits(a, b); }
    static CoreKey ckey(i32 k) { return static_cast<CoreKey>(k); }
    static bclibc::BCLIBC_BaseTrajData to_core(const Base &b)
    {
        return bclibc::BCLIBC_BaseTrajData(b.time, b.px, b.py, b.pz, b.vx, b.vy, b.vz, b.mach);
    }
    static Base mk(double t, double px, double py, double pz, double vx, double vy, double vz, double mach)
    {
        Base b;
        b.time = t;
        b.px = px;
        b.py = py;
        b.pz = pz;
        b.vx = vx;
        b.vy = vy;
        b.vz = vz;
        b.mach = mach;
        return b;
    }
    static double field(const Base &b, i32 key)
    {
        const double f[8] = {b.time, b.mach, b.px, b.py, b.pz, b.vx, b.vy, b.vz};
        return f[key];
    }

    // a deterministic stream of doubles (no <random>: the sequence is the same on every standard library)
    struct Lcg
    {
        unsigned long long s;
        explicit Lcg(unsigned long long seed) : s(seed) {}
        double next() // in [-1, 1)
        {
            s = s * 6364136223846793005ull + 1442695040888963407ull;
            return static_cast<double>(static_cast<long long>(s >> 11)) / 4503599627370496.0 - 1.0;
        }
    };

    // ------------------------------------------------------------------------------------------------------------
    // scalar helpers: against the core, bit for bit
    // ------------------------------------------------------------------------------------------------------------
    static void case_scalars()
    {
        const double vals[] = {0.0, -0.0, 1.0, -1.0, 0.5, 100.0, 2700.0, 175.5, 1e-300, 1e300, 4.9e-324, 1e-9, NAN_, inf_(), -inf_()};
        const int nv = static_cast<int>(sizeof vals / sizeof vals[0]);
        long n = 0, bad = 0;
        for (int i = 0; i < nv; ++i)
            for (int j = 0; j < nv; ++j)
            {
                ++n;
                const double c = bclibc::BCLIBC_getCorrection(vals[i], vals[j]);
                const double e = bclibc::BCLIBC_calculateEnergy(vals[i], vals[j]);
                const double o = bclibc::BCLIBC_calculateOgw(vals[i], vals[j]);
                if (!same_or_nan(BCLIBCFFI_get_correction(vals[i], vals[j]), c) || !same_or_nan(BCLIBCFFI_calculate_energy(vals[i], vals[j]), e) ||
                    !same_or_nan(BCLIBCFFI_calculate_ogw(vals[i], vals[j]), o))
                    ++bad;
            }
        V3_CHECK_CTX(bad == 0, "%ld of %ld get_correction / calculate_energy / calculate_ogw calls differ from the core", bad, n);

        // hermite and the 3-point interpolation on random finite inputs and on the edge values
        Lcg g(12345);
        n = bad = 0;
        for (int k = 0; k < 4000; ++k)
        {
            double a[7];
            for (int i = 0; i < 7; ++i)
                a[i] = g.next() * (k % 5 == 0 ? 1e6 : 10.0);
            if (k % 7 == 0)
                a[2] = a[1]; // a zero-width segment
            ++n;
            if (!same_or_nan(BCLIBCFFI_hermite(a[0], a[1], a[2], a[3], a[4], a[5], a[6]), bclibc::BCLIBC_hermite(a[0], a[1], a[2], a[3], a[4], a[5], a[6])))
                ++bad;
            double b[3] = {a[1], a[2], a[3]};
            if (b[0] > b[1]) std::swap(b[0], b[1]);
            if (b[1] > b[2]) std::swap(b[1], b[2]);
            if (b[0] > b[1]) std::swap(b[0], b[1]);
            ++n;
            if (!same_or_nan(BCLIBCFFI_interpolate_3pt(a[0], b[0], b[1], b[2], a[4], a[5], a[6]), bclibc::BCLIBC_interpolate3pt(a[0], b[0], b[1], b[2], a[4], a[5], a[6])))
                ++bad;
        }
        for (int i = 0; i < nv; ++i)
            for (int j = 0; j < nv; ++j)
            {
                ++n;
                if (!same_or_nan(BCLIBCFFI_hermite(vals[i], 0.0, 1.0, vals[j], 1.0, vals[i], vals[j]), bclibc::BCLIBC_hermite(vals[i], 0.0, 1.0, vals[j], 1.0, vals[i], vals[j])))
                    ++bad;
                ++n;
                if (!same_or_nan(BCLIBCFFI_interpolate_3pt(vals[i], 0.0, 1.0, 2.0, vals[j], 1.0, vals[i]), bclibc::BCLIBC_interpolate3pt(vals[i], 0.0, 1.0, 2.0, vals[j], 1.0, vals[i])))
                    ++bad;
            }
        V3_CHECK_CTX(bad == 0, "%ld of %ld hermite / interpolate_3pt calls differ from the core", bad, n);
    }

    // ------------------------------------------------------------------------------------------------------------
    // goldens of 57bc92f
    // ------------------------------------------------------------------------------------------------------------
    static void case_golden_scalars()
    {
        for (const GoldEW &g : kGoldEnergy)
        {
            V3_CHECK_CTX(same_or_nan(BCLIBCFFI_calculate_energy(g.w, g.v), g.energy), "energy(%g, %g) = %.17g, golden %.17g", g.w, g.v, BCLIBCFFI_calculate_energy(g.w, g.v), g.energy);
            V3_CHECK_CTX(same_or_nan(BCLIBCFFI_calculate_ogw(g.w, g.v), g.ogw), "ogw(%g, %g) = %.17g, golden %.17g", g.w, g.v, BCLIBCFFI_calculate_ogw(g.w, g.v), g.ogw);
        }
        for (const GoldCorr &g : kGoldCorrection)
            V3_CHECK_CTX(same_or_nan(BCLIBCFFI_get_correction(g.d, g.o), g.v), "get_correction(%g, %g) = %.17g, golden %.17g", g.d, g.o, BCLIBCFFI_get_correction(g.d, g.o), g.v);
        for (const GoldHermite &g : kGoldHermite)
        {
            const double v = g.degenerate ? BCLIBCFFI_hermite(0.5, 1.0, 1.0, 2.0, 3.0, 1.0, 1.0) : BCLIBCFFI_hermite(g.x, 0.0, 1.0, 2.0, -1.0, g.m0, g.m1);
            V3_CHECK_CTX(same_or_nan(v, g.v), "hermite x=%g m0=%g m1=%g = %.17g, golden %.17g", g.x, g.m0, g.m1, v, g.v);
        }
        struct T3
        {
            double x0, x1, x2, y0, y1, y2;
        };
        const T3 cases[] = {{0, 1, 2, 0, 1, 4}, {0, 1, 2, 0, 1, 0}, {0, 1, 2, 3, 2, 1}, {-1, 0.5, 3, 5, 1, 9}, {0, 1, 2, 1, 1, 1}, {0, 0, 2, 0, 1, 4}, {0, 1, 1, 0, 1, 4}, {1e-9, 2e-9, 4e-9, 1, 2, 5}, {0, 1, 2, 0, 0, 1}};
        for (const GoldI3 &g : kGoldI3)
        {
            const T3 &c = cases[g.c];
            const double v = BCLIBCFFI_interpolate_3pt(g.x, c.x0, c.x1, c.x2, c.y0, c.y1, c.y2);
            V3_CHECK_CTX(same_or_nan(v, g.v), "interpolate_3pt case %d x=%g = %.17g, golden %.17g", g.c, g.x, v, g.v);
        }
    }

    static void case_interpolate_2pt()
    {
        // the golden values: interpolate_2pt(x, 0, 1, 1, 3) is 1 + 2x; the zero-width segment is an error for every x
        for (const GoldI2 &g : kGoldI2)
        {
            double o = -777.0;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_interpolate_2pt(g.x, 0.0, 1.0, 1.0, 3.0, &o, &er) == BCLIBCFFI_OK);
            V3_CHECK_CTX(same_bits(o, g.v), "interpolate_2pt(%g) = %.17g, golden %.17g", g.x, o, g.v);
            Err z = zero_err();
            V3_CHECK_CTX(std::memcmp(&er, &z, sizeof er) == 0, "the error struct is not cleared on success");
            // equal key values: DOMAIN, the output untouched (v2 returned the generic code 5 here)
            o = -777.0;
            er = junk_err();
            const i32 rc = BCLIBCFFI_interpolate_2pt(g.x, 1.0, 1.0, 1.0, 3.0, &o, &er);
            Out out;
            fill_from_abi(out, rc, &er); // checks code == rc, the message, the zero payload members and the zero tail
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_DOMAIN, "equal x0 and x1: rc %d, expected DOMAIN (%d)", (int)rc, (int)BCLIBCFFI_ERR_DOMAIN);
            V3_CHECK(o == -777.0);
            V3_CHECK_CTX(er.f64_0 == 0.0 && er.f64_1 == 0.0 && er.f64_2 == 0.0, "interpolate_2pt has no payload (f64 %g %g %g)", er.f64_0, er.f64_1, er.f64_2);
            V3_CHECK(er.message[0] != '\0');
        }
        // against the core function: every grid point, bit for bit, status included
        const double vals[] = {0.0, -0.0, 1.0, -2.5, 3.0e-12, 1e10, NAN_, inf_()};
        const int nv = static_cast<int>(sizeof vals / sizeof vals[0]);
        long n = 0, bad = 0;
        for (int a = 0; a < nv; ++a)
            for (int b = 0; b < nv; ++b)
                for (int c = 0; c < nv; ++c)
                {
                    const double x = vals[a], x0 = vals[b], x1 = vals[c], y0 = 0.3, y1 = -7.0;
                    double want = -5.0;
                    const bool ok = bclibc::BCLIBC_interpolate2pt(x, x0, y0, x1, y1, want) == bclibc::BCLIBC_InterpStatus::SUCCESS;
                    double got = -5.0;
                    Err er = junk_err();
                    const i32 rc = BCLIBCFFI_interpolate_2pt(x, x0, y0, x1, y1, &got, &er);
                    ++n;
                    if ((rc == BCLIBCFFI_OK) != ok || rc != (ok ? BCLIBCFFI_OK : BCLIBCFFI_ERR_DOMAIN) || !same_or_nan(got, ok ? want : -5.0) || er.code != rc)
                        ++bad;
                }
        V3_CHECK_CTX(bad == 0, "%ld of %ld interpolate_2pt calls differ from the core", bad, n);
        // NULL out, err == NULL
        {
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_interpolate_2pt(0.5, 0.0, 1.0, 1.0, 3.0, nullptr, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc && std::string(er.message) == "BCLIBCFFI_interpolate_2pt: NULL argument", "NULL out: rc %d \"%s\"", (int)rc, er.message);
            V3_CHECK(BCLIBCFFI_interpolate_2pt(0.5, 0.0, 1.0, 1.0, 3.0, nullptr, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            double o = -1.0;
            V3_CHECK(BCLIBCFFI_interpolate_2pt(0.5, 0.0, 1.0, 1.0, 3.0, &o, nullptr) == BCLIBCFFI_OK && o == 2.0);
            o = -1.0;
            V3_CHECK(BCLIBCFFI_interpolate_2pt(0.5, 1.0, 1.0, 1.0, 3.0, &o, nullptr) == BCLIBCFFI_ERR_DOMAIN && o == -1.0);
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // base_traj_interpolate
    // ------------------------------------------------------------------------------------------------------------
    static Out abi_bti(i32 key, double v, const Base *p0, const Base *p1, const Base *p2)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_base_traj_interpolate(key, v, p0, p1, p2, &c.v, &er);
        Out o;
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
            push_base(o.d, c.v);
        else
            V3_CHECK_CTX(c.untouched(), "base_traj_interpolate wrote its output on status %d", (int)rc);
        return o;
    }
    static Out core_bti(i32 key, double v, const Base &p0, const Base &p1, const Base &p2)
    {
        Out o;
        bclibc::BCLIBC_BaseTrajData r;
        std::memset(&r, 0, sizeof r);
        const auto res = bclibc::BCLIBC_BaseTrajData::interpolate(ckey(key), v, to_core(p0), to_core(p1), to_core(p2), r);
        if (bclibc::has_error(res))
            fill_from_core(o, res.error());
        else
            push_base(o.d, r);
        return o;
    }

    static void bti_grid(const Base *p, const char *tag)
    {
        for (i32 key = 0; key < 8; ++key)
        {
            const double a = field(p[0], key), b = field(p[1], key), c = field(p[2], key);
            const double lo = a < c ? a : c, hi = a < c ? c : a;
            const double vals[] = {a, b, c, 0.5 * (a + b), 0.5 * (b + c), a + (b - a) * 0.3, b + (c - b) * 0.7, lo - (hi - lo) * 0.5 - 1.0, hi + (hi - lo) * 0.5 + 1.0, 0.5 * (a + c)};
            for (size_t vi = 0; vi < sizeof vals / sizeof vals[0]; ++vi)
                compare(abi_bti(key, vals[vi], &p[0], &p[1], &p[2]), core_bti(key, vals[vi], p[0], p[1], p[2]), fmt("base_traj_interpolate %s key %s v%zu", tag, kKeys[key], vi));
        }
    }

    static void case_base_traj_interpolate()
    {
        // 1. the synthetic points of the baseline driver (golden.cpp helpers_global) and its 57bc92f answers
        Base p[3];
        for (int i = 0; i < 3; ++i)
            p[i] = mk(0.1 * i, 270 * i + 3 * i * i, 2.0 * i - 1.5 * i * i, 0.01 * i, 2700 - 30 * i, 20 - 25 * i, 0.1 * i, 2.4 - 0.03 * i);
        const double sv[] = {0.0, 0.03, 0.1, 0.15, 0.2, 0.25, -0.1};
        size_t gi = 0;
        for (i32 key = 0; key < 8; ++key)
            for (double s : sv)
            {
                const double v = key == 0 ? s : field(p[0], key) + s * (field(p[2], key) - field(p[0], key)) / 0.2;
                const GoldBti &g = kGoldBti[gi++];
                V3_CHECK_CTX(g.key == key, "golden order: %s", g.id);
                const Out a = abi_bti(key, v, &p[0], &p[1], &p[2]);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && g.rc == 0, "%s: rc %d (golden %d)", g.id, (int)a.rc, g.rc);
                for (int f = 0; f < 8 && a.rc == BCLIBCFFI_OK; ++f)
                    V3_CHECK_CTX(same_bits(a.d[static_cast<size_t>(f)], g.d[f]), "%s field %d: %.17g, golden %.17g", g.id, f, a.d[static_cast<size_t>(f)], g.d[f]);
            }
        {
            // equal key values: DOMAIN with the first two key values, the core's text (the golden at 57bc92f says the same)
            const Base q[3] = {p[0], p[1], p[1]};
            const GoldBti &g = kGoldBti[gi++];
            V3_CHECK(std::string(g.id) == "bti equal keys");
            const Out a = abi_bti(0, 0.05, &q[0], &q[1], &q[2]);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_DOMAIN && a.rc == g.rc && a.msg == g.msg && a.ef[0] == g.f0 && a.ef[1] == g.f1 && a.ef[2] == 0.0, "equal keys: rc %d \"%s\" payload %g %g", (int)a.rc, a.msg.c_str(), a.ef[0], a.ef[1]);
            compare(a, core_bti(0, 0.05, q[0], q[1], q[2]), "equal keys vs the core");
            // a duplicate that is not among the first two still is DOMAIN, the payload stays (x0, x1)
            const Base r[3] = {p[0], p[1], p[0]};
            const Out b = abi_bti(0, 0.05, &r[0], &r[1], &r[2]);
            V3_CHECK(b.rc == BCLIBCFFI_ERR_DOMAIN && b.ef[0] == p[0].time && b.ef[1] == p[1].time);
        }
        {
            Base q[3] = {p[0], p[1], p[2]};
            q[1].px = 700;
            q[2].px = 400;
            const GoldBti &g = kGoldBti[gi++];
            V3_CHECK(std::string(g.id) == "bti nonmonotone px");
            const Out a = abi_bti(2, 550.0, &q[0], &q[1], &q[2]);
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            for (int f = 0; f < 8 && a.rc == BCLIBCFFI_OK; ++f)
                V3_CHECK_CTX(same_bits(a.d[static_cast<size_t>(f)], g.d[f]), "nonmonotone px field %d: %.17g, golden %.17g", f, a.d[static_cast<size_t>(f)], g.d[f]);
        }
        // the golden for the unknown key and the NULL point is a v2 answer (code 7 INVALID_ARGUMENT, v2 texts): the code is kept,
        // the texts are the ABI's "BCLIBCFFI_<function>: <reason>"
        V3_CHECK(kGoldBti[gi].rc == 7 && kGoldBti[gi + 1].rc == 7);

        // 2. against the core on three kinds of data: a smooth flight (cubic), the synthetic points, a non-monotone key
        {
            Base c3[3];
            for (int i = 0; i < 3; ++i)
            {
                const double t = 0.1 * i;
                c3[i] = mk(t, 2700.0 * t - 4000.0 * t * t + 9000.0 * t * t * t, 3.0 + 20.0 * t - 16.0 * t * t + 40.0 * t * t * t, 0.5 * t * t * t - 2.0 * t * t + 0.7 * t,
                           2700.0 - 8000.0 * t + 27000.0 * t * t, 20.0 - 32.0 * t + 120.0 * t * t, 1.5 * t * t - 4.0 * t + 0.7, 1116.0 - 20.0 * t);
            }
            bti_grid(c3, "cubic");
            bti_grid(p, "synthetic");
            Base nm[3] = {p[0], p[1], p[2]};
            nm[1].py = 9.0;
            nm[2].py = -4.0;
            bti_grid(nm, "non-monotone py");
            // a decreasing key along the stream (the velocity of a decelerating shot)
            Base dec[3];
            for (int i = 0; i < 3; ++i)
                dec[i] = mk(0.1 * i, 270.0 * i, 0.0, 0.0, 2700.0 - 100.0 * i * i, -3.0 * i, 0.0, 1116.0);
            bti_grid(dec, "decreasing vx");
        }
        // 3. the Hermite convention (commit 58c3172): on cubic data inside a step the result is the cubic, not a 3-point PCHIP
        {
            const double t0 = 0.0, t1 = 0.1, t2 = 0.2;
            Base c3[3];
            const double ts[3] = {t0, t1, t2};
            for (int i = 0; i < 3; ++i)
            {
                const double t = ts[i];
                c3[i] = mk(t, 2700.0 * t - 4000.0 * t * t + 9000.0 * t * t * t, 0.0, 0.0, 2700.0 - 8000.0 * t + 27000.0 * t * t, 0.0, 0.0, 1116.0 - 20.0 * t);
            }
            for (double t : {0.034, 0.0711, 0.1234, 0.1999})
            {
                const Out a = abi_bti(BCLIBCFFI_INTERP_KEY_TIME, t, &c3[0], &c3[1], &c3[2]);
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                const double x = 2700.0 * t - 4000.0 * t * t + 9000.0 * t * t * t, v = 2700.0 - 8000.0 * t + 27000.0 * t * t;
                V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && std::fabs(a.d[1] - x) <= 1e-9 * x && std::fabs(a.d[4] - v) <= 1e-9 * v, "t=%g: px %.12g (cubic %.12g) vx %.12g (derivative %.12g)", t, a.d[1], x, a.d[4], v);
            }
            // no bracketing step: the 3-point PCHIP of the three points, field by field
            for (double t : {-1.0, 0.5, 7.0})
            {
                const Out a = abi_bti(BCLIBCFFI_INTERP_KEY_TIME, t, &c3[0], &c3[1], &c3[2]);
                V3_CHECK(a.rc == BCLIBCFFI_OK && a.d[0] == t);
                const double ex = BCLIBCFFI_interpolate_3pt(t, t0, t1, t2, c3[0].px, c3[1].px, c3[2].px);
                V3_CHECK_CTX(std::fabs(a.d[1] - ex) <= 1e-12 * (std::fabs(ex) + 1.0), "fallback t=%g: px %.15g, interpolate_3pt %.15g", t, a.d[1], ex);
            }
        }
        // 4. unknown keys, NULL pointers, err == NULL (the NULL argument comes before the key)
        for (i32 key : {-1, 8, 15, 99, -2147483647 - 1, 2147483647})
        {
            const Out a = abi_bti(key, 0.05, &p[0], &p[1], &p[2]);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && a.msg == "BCLIBCFFI_base_traj_interpolate: unknown key", "key %d: rc %d \"%s\"", (int)key, (int)a.rc, a.msg.c_str());
        }
        {
            const Base *ps[4] = {&p[0], &p[1], &p[2], nullptr};
            for (int which = 0; which < 4; ++which)
            {
                const Base *q[3] = {ps[0], ps[1], ps[2]};
                Canary<Base> c;
                Base *outp = &c.v;
                if (which < 3)
                    q[which] = nullptr;
                else
                    outp = nullptr;
                Err er = junk_err();
                const i32 rc = BCLIBCFFI_base_traj_interpolate(99, 0.05, q[0], q[1], q[2], outp, &er);
                V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_base_traj_interpolate: NULL argument" && er.code == rc && c.untouched(), "NULL argument %d (with an unknown key): rc %d \"%s\"", which, (int)rc, er.message);
                V3_CHECK(BCLIBCFFI_base_traj_interpolate(0, 0.05, q[0], q[1], q[2], outp, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            }
            Canary<Base> c;
            V3_CHECK(BCLIBCFFI_base_traj_interpolate(0, 0.05, &p[0], &p[1], &p[2], &c.v, nullptr) == BCLIBCFFI_OK);
            const Base q[3] = {p[0], p[1], p[1]};
            Canary<Base> c2;
            V3_CHECK(BCLIBCFFI_base_traj_interpolate(0, 0.05, &q[0], &q[1], &q[2], &c2.v, nullptr) == BCLIBCFFI_ERR_DOMAIN && c2.untouched());
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // interpolate_trajectory_data
    // ------------------------------------------------------------------------------------------------------------
    static bclibc::BCLIBC_TrajectoryData to_core_row(const Traj &t)
    {
        bclibc::BCLIBC_TrajectoryData r;
        std::memset(&r, 0, sizeof r);
        std::memcpy(&r, &t, 15 * sizeof(double));
        r.flag = static_cast<bclibc::BCLIBC_TrajFlag>(t.flag);
        return r;
    }
    static Traj make_row(int i, int variant)
    {
        Traj t;
        std::memset(&t, 0, sizeof t);
        double *d = reinterpret_cast<double *>(&t);
        for (int k = 0; k < 15; ++k)
        {
            const double base = 1.0 + 0.37 * k;
            switch (variant)
            {
            case 0: d[k] = base + (k + 1) * 0.5 * i + 0.1 * i * i * (k % 3); break;      // increasing, curved
            case 1: d[k] = base - (k + 1) * 0.25 * i + 0.05 * i * i * (k % 4); break;    // decreasing
            case 2: d[k] = (k == 11 || k == 6) ? 1.0 : base + 2.0 * i; break;            // two constant columns (zero-width segments)
            default: d[k] = base * (i == 1 ? 3.0 : 1.0) + 0.01 * i; break;               // non-monotone
            }
        }
        t.flag = 8;
        return t;
    }
    static Out abi_itd(i32 key, double v, const Traj *t0, const Traj *t1, const Traj *t2, i32 flag, i32 method)
    {
        Canary<Traj> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_interpolate_trajectory_data(key, v, t0, t1, t2, flag, method, &c.v, &er);
        Out o;
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            push_traj(o.d, o.n, c.v);
            V3_CHECK_CTX(c.v.reserved == 0, "the reserved member of the result is %d, not 0", (int)c.v.reserved);
            V3_CHECK_CTX(c.v.flag == (flag & 63), "the result flag is %d, the argument was %d (the valid bits are 0..5: the result is the argument & 63)", (int)c.v.flag, (int)flag);
        }
        else
            V3_CHECK_CTX(c.untouched(), "interpolate_trajectory_data wrote its output on status %d", (int)rc);
        return o;
    }
    static Out core_itd(i32 key, double v, const Traj &t0, const Traj &t1, const Traj &t2, i32 flag, i32 method)
    {
        Out o;
        const auto r = bclibc::BCLIBC_TrajectoryData::interpolate(static_cast<bclibc::BCLIBC_TrajectoryData_InterpKey>(key), v, to_core_row(t0), to_core_row(t1), to_core_row(t2),
                                                                  static_cast<bclibc::BCLIBC_TrajFlag>(flag & 63), static_cast<bclibc::BCLIBC_InterpMethod>(method));
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
            push_traj(o.d, o.n, r.value());
        return o;
    }

    static void case_interpolate_trajectory_data()
    {
        long grid = 0;
        for (int variant = 0; variant < 4; ++variant)
        {
            const Traj rows[3] = {make_row(0, variant), make_row(1, variant), make_row(2, variant)};
            const double *d0 = reinterpret_cast<const double *>(&rows[0]);
            const double *d1 = reinterpret_cast<const double *>(&rows[1]);
            const double *d2 = reinterpret_cast<const double *>(&rows[2]);
            for (i32 key = 0; key < 16; ++key)
                for (i32 method = 0; method < 2; ++method)
                {
                    const int kk = key == 15 ? 0 : key;
                    const double a = d0[kk], b = d1[kk], c = d2[kk];
                    const double vals[] = {a, b, c, 0.5 * (a + b), 0.5 * (b + c), a + (b - a) * 0.3, b + (c - b) * 0.7, c + 10.0, a - 10.0, key == 15 ? 0.0 : 0.5 * (a + c)};
                    for (double v : vals)
                        for (i32 flag : {0, 8, 31})
                        {
                            ++grid;
                            compare(abi_itd(key, v, &rows[0], &rows[1], &rows[2], flag, method), core_itd(key, v, rows[0], rows[1], rows[2], flag, method),
                                    fmt("interpolate_trajectory_data variant %d key %d method %d v %g flag %d", variant, (int)key, (int)method, v, (int)flag));
                        }
                }
        }
        std::printf("    interpolate_trajectory_data: %ld grid points compared with the core\n", grid);

        const Traj rows[3] = {make_row(0, 0), make_row(1, 0), make_row(2, 0)};
        const double *d0 = reinterpret_cast<const double *>(&rows[0]);
        const double *d1 = reinterpret_cast<const double *>(&rows[1]);
        // the codes: FLAG (15) is a valid key value that the core cannot interpolate (LOGIC, the core's text); out of range keys
        // and methods are INVALID_ARGUMENT with the ABI's text; the zero-width LINEAR segment is DOMAIN with (x0, x1)
        {
            const Out a = abi_itd(BCLIBCFFI_TRAJ_KEY_FLAG, 0.0, &rows[0], &rows[1], &rows[2], 8, BCLIBCFFI_INTERP_PCHIP);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_LOGIC && a.msg == "Cannot interpolate by unsupported key", "key FLAG: rc %d \"%s\"", (int)a.rc, a.msg.c_str());
            for (i32 key : {-1, 16, 99, -2147483647 - 1, 2147483647})
            {
                const Out b = abi_itd(key, 1.0, &rows[0], &rows[1], &rows[2], 8, 0);
                V3_CHECK_CTX(b.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && b.msg == "BCLIBCFFI_interpolate_trajectory_data: unknown key", "key %d: rc %d \"%s\"", (int)key, (int)b.rc, b.msg.c_str());
            }
            for (i32 method : {2, -1, 99, -2147483647 - 1, 2147483647})
            {
                const Out b = abi_itd(BCLIBCFFI_TRAJ_KEY_DISTANCE, 1.0, &rows[0], &rows[1], &rows[2], 8, method);
                V3_CHECK_CTX(b.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && b.msg == "BCLIBCFFI_interpolate_trajectory_data: unknown method", "method %d: rc %d \"%s\"", (int)method, (int)b.rc, b.msg.c_str());
            }
            const Traj flat[3] = {make_row(0, 2), make_row(1, 2), make_row(2, 2)};
            const Out z = abi_itd(BCLIBCFFI_TRAJ_KEY_DENSITY_RATIO, 1.0, &flat[0], &flat[1], &flat[2], 8, BCLIBCFFI_INTERP_LINEAR);
            V3_CHECK_CTX(z.rc == BCLIBCFFI_ERR_DOMAIN && z.ef[0] == 1.0 && z.ef[1] == 1.0 && z.ef[2] == 0.0, "zero width: rc %d payload %g %g", (int)z.rc, z.ef[0], z.ef[1]);
            V3_CHECK(z.msg == "Linear interpolation failed: zero division");
            (void)d0;
            (void)d1;
        }
        // Flag values outside 0..63 (M7): the unknown bits are ignored (header), the result flag is `flag & 63`, the rest of the
        // row is the core's answer for the masked flag (never the undefined conversion of an out-of-range enum)
        {
            const i32 odd[] = {64, 65, 72, 127, 128, 192, 255, 256, 4096, -1, -64, 0x7fffffff, static_cast<i32>(0x80000000u), 0x40000008, static_cast<i32>(0xFFFFFFC0u)};
            for (int method = 0; method < 2; ++method)
                for (i32 f : odd)
                {
                    const Out a = abi_itd(BCLIBCFFI_TRAJ_KEY_DISTANCE, 1.2, &rows[0], &rows[1], &rows[2], f, method);
                    compare(a, core_itd(BCLIBCFFI_TRAJ_KEY_DISTANCE, 1.2, rows[0], rows[1], rows[2], f & 63, method), fmt("flag %d (masked %d) method %d", (int)f, (int)(f & 63), method));
                    compare(a, abi_itd(BCLIBCFFI_TRAJ_KEY_DISTANCE, 1.2, &rows[0], &rows[1], &rows[2], f & 63, method), fmt("flag %d vs its masked value", (int)f));
                    V3_CHECK_CTX(a.rc == BCLIBCFFI_OK, "flag %d: rc %d", (int)f, (int)a.rc);
                }
        }
        // both an unknown key and an unknown method: the key is reported (it is tested first), the method's text is not
        {
            for (i32 key : {-1, 16, 99})
                for (i32 method : {2, -1, 99})
                {
                    const Out b = abi_itd(key, 1.0, &rows[0], &rows[1], &rows[2], 8, method);
                    V3_CHECK_CTX(b.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && b.msg == "BCLIBCFFI_interpolate_trajectory_data: unknown key", "key %d method %d: rc %d \"%s\"", (int)key, (int)method, (int)b.rc, b.msg.c_str());
                }
            // the key FLAG (valid value) with an unknown method: the method is the error (the key check passes)
            const Out c2 = abi_itd(BCLIBCFFI_TRAJ_KEY_FLAG, 1.0, &rows[0], &rows[1], &rows[2], 8, 7);
            V3_CHECK_CTX(c2.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && c2.msg == "BCLIBCFFI_interpolate_trajectory_data: unknown method", "key FLAG method 7: rc %d \"%s\"", (int)c2.rc, c2.msg.c_str());
        }
        // NULL pointers (before the key and the method), err == NULL
        {
            const Traj *ts[3] = {&rows[0], &rows[1], &rows[2]};
            for (int which = 0; which < 4; ++which)
            {
                const Traj *q[3] = {ts[0], ts[1], ts[2]};
                Canary<Traj> c;
                Traj *outp = &c.v;
                if (which < 3)
                    q[which] = nullptr;
                else
                    outp = nullptr;
                Err er = junk_err();
                const i32 rc = BCLIBCFFI_interpolate_trajectory_data(99, 1.0, q[0], q[1], q[2], 8, 7, outp, &er);
                V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc && std::string(er.message) == "BCLIBCFFI_interpolate_trajectory_data: NULL argument" && c.untouched(), "NULL argument %d: rc %d \"%s\"", which, (int)rc, er.message);
                V3_CHECK(BCLIBCFFI_interpolate_trajectory_data(1, 1.0, q[0], q[1], q[2], 8, 0, outp, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            }
            Canary<Traj> c;
            V3_CHECK(BCLIBCFFI_interpolate_trajectory_data(1, 1.5, &rows[0], &rows[1], &rows[2], 8, 0, &c.v, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_interpolate_trajectory_data(15, 1.5, &rows[0], &rows[1], &rows[2], 8, 0, &c.v, nullptr) == BCLIBCFFI_ERR_LOGIC);
        }
        // the success clears a reused Error; a failure leaves the interception members alone
        {
            Canary<Traj> c;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_interpolate_trajectory_data(1, 1.5, &rows[0], &rows[1], &rows[2], 8, 0, &c.v, &er) == BCLIBCFFI_OK);
            Err z = zero_err();
            V3_CHECK(std::memcmp(&er, &z, sizeof er) == 0);
            er = junk_err();
            Err j = junk_err();
            V3_CHECK(BCLIBCFFI_interpolate_trajectory_data(15, 1.5, &rows[0], &rows[1], &rows[2], 8, 0, &c.v, &er) == BCLIBCFFI_ERR_LOGIC);
            V3_CHECK(std::memcmp(&er.raw_data, &j.raw_data, sizeof er.raw_data) == 0 && std::memcmp(&er.full_data, &j.full_data, sizeof er.full_data) == 0);
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // main
    // ------------------------------------------------------------------------------------------------------------
    static const char *g_only = nullptr;
    static double secs(const std::chrono::steady_clock::time_point &t0)
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
#define V3_RUN(name, fn)                                                                                          \
    if (!::v3t::g_only || std::strstr(name, ::v3t::g_only))                                                       \
    do                                                                                                            \
    {                                                                                                             \
        const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();                        \
        const int before = ::v3t::g_failures;                                                                     \
        fn();                                                                                                     \
        std::printf("  %-30s %7.1f s  %s\n", name, ::v3t::secs(t0), ::v3t::g_failures == before ? "ok" : "FAILED");       \
        std::fflush(stdout);                                                                                      \
    } while (0)
} // namespace v3t

int main(int argc, char **argv)
{
    if (argc > 1)
        v3t::g_only = argv[1];
    V3_RUN("scalar helpers vs the core", v3t::case_scalars);
    V3_RUN("scalar helper goldens", v3t::case_golden_scalars);
    V3_RUN("interpolate_2pt", v3t::case_interpolate_2pt);
    V3_RUN("base_traj_interpolate", v3t::case_base_traj_interpolate);
    V3_RUN("interpolate_trajectory_data", v3t::case_interpolate_trajectory_data);
    return v3t::finish("test_ffi_helpers");
}
