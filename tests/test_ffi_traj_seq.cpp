// ABI v3 phase 4 tests: the dense trajectory (`traj_seq_*`), the span free functions (`traj_*`) and `engine_integrate` with a
// sequence (plan 1.5 "Dense trajectory", 4.3 `test_ffi_traj_seq.cpp`; roadmap phase 4). Written BEFORE the implementation: it
// compiles against the frozen header and fails to link only on the phase 4 symbols.
//
// What is checked (suites, argument 1: all | cases | dense | golden; argument 2 filters the case names):
//   cases   the contract of every function of the section (status codes, payloads, NULL, err == NULL, outputs untouched on
//           failure, the error struct on success), start_from_time as the amended header says, negative indices, the Hermite
//           cases (inside a step, at a step end, no bracketing step), the "no dense copy" of the span forms (X6);
//   dense   `engine_integrate` with a sequence against the core's `integrate_filtered(..., &dense)` bit for bit for the 6
//           methods on 3 shots; a second integrate APPENDS; a failing integrate may leave a partial stream; the handle, the
//           span and the core member forms of get_at / get_at_slant_height / interpolate_at / get on every stream bit-equal;
//   golden  the dense streams and the answers of the dense queries against the phase 0 goldens recorded at 57bc92f
//           (tests/ffi_p4_golden.inc, made by tests/golden/make_ffi_p4_golden.py).
//
// Portability: C++17, no POSIX header. No template of the standard library is instantiated over a type whose name exists in
// both the v2 and the v3 header (BCLIBCFFI_BaseTrajData, ...): the step buffers here are plain arrays. The global operator new
// is replaced (an allocation counter) to pin that the span forms copy nothing; on Linux the peak resident set of a 1.5 million
// step sequence is checked as well (a malloc that does not go through operator new, an mmap, a std::vector copy are all seen
// there).
//
// WARNING (replacing the global operator new / delete): this is valid only because the ABI layer (src/ffi/*) is compiled
// into THIS executable (the test links the static library, so the library's `new` binds to the replacement and the counter
// sees the library's allocations). Relinked against the shared library on Windows (a DLL has its own operator new / the
// replacement in the .exe is not seen by the DLL, and the DLL's delete of a block allocated by the .exe's new would mismatch)
// the counter would count nothing and the delete would be a cross-heap free: do not link this test against the DLL.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "ffi_v3_harness.hpp"

// ---- allocation counter (single threaded) --------------------------------------------------------------------------
namespace
{
    long g_alloc_count = 0;
    bool g_alloc_on = false;
} // namespace

void *operator new(std::size_t n)
{
    if (g_alloc_on)
        ++g_alloc_count;
    void *p = std::malloc(n != 0 ? n : 1);
    if (p == nullptr)
        std::abort();
    return p;
}
void *operator new[](std::size_t n)
{
    if (g_alloc_on)
        ++g_alloc_count;
    void *p = std::malloc(n != 0 ? n : 1);
    if (p == nullptr)
        std::abort();
    return p;
}
// The nothrow forms too: the library allocates its handles with `new (std::nothrow)`. libstdc++'s default nothrow form calls the
// replaced operator above, but under AddressSanitizer the runtime's own nothrow form is used (an ASan allocation) and the replaced
// delete below (free) then reports an alloc-dealloc mismatch.
void *operator new(std::size_t n, const std::nothrow_t &) noexcept
{
    if (g_alloc_on)
        ++g_alloc_count;
    return std::malloc(n != 0 ? n : 1);
}
void *operator new[](std::size_t n, const std::nothrow_t &) noexcept
{
    if (g_alloc_on)
        ++g_alloc_count;
    return std::malloc(n != 0 ? n : 1);
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }

#include "ffi_p4_golden.inc"

namespace v3t
{
    using Seq = BCLIBCFFI_TrajSeq;
    using Core = bclibc::BCLIBC_BaseTrajSeq;
    using CoreStep = bclibc::BCLIBC_BaseTrajData;
    using CoreKey = bclibc::BCLIBC_BaseTrajData_InterpKey;

    // ------------------------------------------------------------------------------------------------------------
    // Small tools
    // ------------------------------------------------------------------------------------------------------------
    struct AllocCount
    {
        AllocCount()
        {
            g_alloc_count = 0;
            g_alloc_on = true;
        }
        ~AllocCount() { g_alloc_on = false; }
        long count() const { return g_alloc_count; }
    };

    // A plain array of steps (no standard template over the ABI type).
    struct Steps
    {
        Base *p = nullptr;
        i32 n = 0;
        Steps() {}
        Steps(const Base *src, i32 count) : n(count)
        {
            if (count > 0)
            {
                p = new Base[static_cast<size_t>(count)];
                std::memcpy(p, src, sizeof(Base) * static_cast<size_t>(count));
            }
        }
        ~Steps() { delete[] p; }
        Steps(const Steps &) = delete;
        Steps &operator=(const Steps &) = delete;
    };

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
    static CoreStep to_core(const Base &b) { return CoreStep(b.time, b.px, b.py, b.pz, b.vx, b.vy, b.vz, b.mach); }
    static double field(const Base &b, i32 key)
    {
        switch (key)
        {
        case BCLIBCFFI_INTERP_KEY_TIME: return b.time;
        case BCLIBCFFI_INTERP_KEY_MACH: return b.mach;
        case BCLIBCFFI_INTERP_KEY_POS_X: return b.px;
        case BCLIBCFFI_INTERP_KEY_POS_Y: return b.py;
        case BCLIBCFFI_INTERP_KEY_POS_Z: return b.pz;
        case BCLIBCFFI_INTERP_KEY_VEL_X: return b.vx;
        case BCLIBCFFI_INTERP_KEY_VEL_Y: return b.vy;
        default: return b.vz;
        }
    }
    static const char *const kKeyName[8] = {"time", "mach", "px", "py", "pz", "vx", "vy", "vz"};
    static bool same_step(const Base &a, const Base &b) { return std::memcmp(&a, &b, sizeof(Base)) == 0; }
    // result double i of an Out, NaN when the call failed (so a failed call cannot index past an empty vector in a check)
    static double dv(const Out &o, size_t i) { return i < o.d.size() ? o.d[i] : nan_(); }
    static Base g_dummy_steps[1]; // a non-NULL steps pointer for a count of 0
    static const Base *nz(const Base *p) { return p != nullptr ? p : g_dummy_steps; }

    struct SeqH
    {
        Seq *s = nullptr;
        SeqH()
        {
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_create(&s, &er) == BCLIBCFFI_OK && s != nullptr);
        }
        ~SeqH() { BCLIBCFFI_traj_seq_destroy(s); }
        SeqH(const SeqH &) = delete;
        SeqH &operator=(const SeqH &) = delete;
        void append(const Base &b)
        {
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_append(s, &b, &er) == BCLIBCFFI_OK);
        }
        i32 length() const { return BCLIBCFFI_traj_seq_length(s); }
        Steps copy() const
        {
            i32 n = -1;
            const Base *p = BCLIBCFFI_traj_seq_data(s, &n);
            return Steps(p, n);
        }
    };

    // The core mirror of a step array: the member forms of BaseTrajSeq are the oracle.
    struct CoreSeq
    {
        Core s;
        CoreSeq(const Base *p, i32 n)
        {
            for (i32 i = 0; i < n; ++i)
                s.append(to_core(p[i]));
        }
    };

    // t = i, px = 10 i, mach = 0.6 + 0.01 i, vx = 10, everything else 0 (the old exts' make_linear_seq).
    static void fill_liclose_to(SeqH &q, int n)
    {
        for (int i = 0; i < n; ++i)
            q.append(mk(i, 10.0 * i, 0.0, 0.0, 10.0, 0.0, 0.0, 0.6 + 0.01 * i));
    }

    // A cubic flight: every position a cubic of t, every velocity its exact derivative, Mach linear. The cubic Hermite of a
    // step reproduces it exactly; the 3-point PCHIP does not.
    struct Cubic
    {
        static double x(double t) { return 2700.0 * t - 4000.0 * t * t + 9000.0 * t * t * t; }
        static double dx(double t) { return 2700.0 - 8000.0 * t + 27000.0 * t * t; }
        static double y(double t) { return 3.0 + 20.0 * t - 16.0 * t * t + 40.0 * t * t * t; }
        static double dy(double t) { return 20.0 - 32.0 * t + 120.0 * t * t; }
        static double z(double t) { return 0.5 * t * t * t - 2.0 * t * t + 0.7 * t; }
        static double dz(double t) { return 1.5 * t * t - 4.0 * t + 0.7; }
        static double mach(double t) { return 1116.0 - 20.0 * t; }
        static Base at(double t) { return mk(t, x(t), y(t), z(t), dx(t), dy(t), dz(t), mach(t)); }
    };
    static void fill_cubic(SeqH &q, int n, double dt)
    {
        for (int i = 0; i < n; ++i)
            q.append(Cubic::at(dt * i));
    }

    // ---- one call on each path, reduced to an Out --------------------------------------------------------------------
    static Out fin(i32 rc, const Err &er, const Canary<Base> &c)
    {
        Out o;
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
            push_base(o.d, c.v);
        else
            V3_CHECK_CTX(c.untouched(), "status %d: the out-parameter was written on a failure", (int)rc);
        return o;
    }
    static Out core_out(const bclibc::BCLIBC_Result<std::monostate> &r, const CoreStep &o)
    {
        Out x;
        if (bclibc::has_error(r))
            fill_from_core(x, r.error());
        else
            push_base(x.d, o);
        return x;
    }

    static Out h_get(const Seq *s, i32 idx)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_seq_get(s, idx, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out c_get(const Core &q, i32 idx)
    {
        Out o;
        const auto r = q[static_cast<ssize_t>(idx)];
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
            push_base(o.d, r.value().get());
        return o;
    }
    static Out h_get_at(const Seq *s, i32 key, double v, double sft)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_seq_get_at(s, key, v, sft, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out s_get_at(const Base *p, i32 n, i32 key, double v, double sft)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_get_at(p, n, key, v, sft, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out c_get_at(const Core &q, i32 key, double v, double sft)
    {
        CoreStep o;
        std::memset(&o, 0, sizeof o);
        const auto r = q.get_at(static_cast<CoreKey>(key), v, sft, o);
        return core_out(r, o);
    }
    static Out h_slant(const Seq *s, double look, double v)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_seq_get_at_slant_height(s, look, v, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out s_slant(const Base *p, i32 n, double look, double v)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_get_at_slant_height(p, n, look, v, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out c_slant(const Core &q, double look, double v)
    {
        CoreStep o;
        std::memset(&o, 0, sizeof o);
        return core_out(q.get_at_slant_height(look, v, o), o);
    }
    static Out h_interp(const Seq *s, i32 idx, i32 key, double v)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_seq_interpolate_at(s, idx, key, v, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out s_interp(const Base *p, i32 n, i32 idx, i32 key, double v)
    {
        Canary<Base> c;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_traj_interpolate_at(p, n, idx, key, v, &c.v, &er);
        return fin(rc, er, c);
    }
    static Out c_interp(const Core &q, i32 idx, i32 key, double v)
    {
        CoreStep o;
        std::memset(&o, 0, sizeof o);
        return core_out(q.interpolate_at(static_cast<ssize_t>(idx), static_cast<CoreKey>(key), v, o), o);
    }

    // handle, span and core member must agree bit for bit (status, message, payload, result)
    struct Three
    {
        Out h, s, c;
    };
    static void check3(const Three &t, const std::string &label)
    {
        compare(t.h, t.c, label + " [handle vs core member]");
        compare(t.s, t.c, label + " [span vs core member]");
    }

    // ---- the golden/matrix query sets over one stream ---------------------------------------------------------------
    static void matrix_queries(const Seq *seq, const std::string &tag)
    {
        i32 n = 0;
        const Base *data = BCLIBCFFI_traj_seq_data(seq, &n);
        V3_CHECK(n >= 5 && data != nullptr);
        if (n < 5)
            return;
        const Steps span(data, n); // a separate copy: the span forms read the caller's memory, not the handle's
        const CoreSeq core(data, n);
        const i32 ks[4] = {1, n / 3, n / 2, n - 2};
        const double sfts[3] = {0.0, data[n / 4].time, 1.0e9};
        for (int ki = 0; ki < 4; ++ki)
        {
            const i32 i = ks[ki] < 1 ? 1 : (ks[ki] > n - 2 ? n - 2 : ks[ki]);
            for (i32 key = 0; key < 8; ++key)
            {
                const double v0 = field(data[i], key), v1 = field(data[i + 1], key);
                const double vals[4] = {v0, 0.5 * (v0 + v1), v0 + (v1 - v0) / 3.0, v1};
                for (int vi = 0; vi < 4; ++vi)
                    for (int si = 0; si < 3; ++si)
                    {
                        Three t{h_get_at(seq, key, vals[vi], sfts[si]), s_get_at(span.p, n, key, vals[vi], sfts[si]),
                                c_get_at(core.s, key, vals[vi], sfts[si])};
                        check3(t, fmt("%s get_at i=%d %s v%d sft%d", tag.c_str(), (int)i, kKeyName[key], vi, si));
                    }
                // the ends of the range and just outside it (1e-9 tolerance)
                const double lo = field(data[0], key), hi = field(data[n - 1], key);
                const double outs[6] = {lo - 1.0e-3, hi + 1.0, lo - 1.0, 0.5 * (lo + hi), hi + 5.0e-10, lo - 5.0e-10};
                for (int oi = 0; oi < 6; ++oi)
                {
                    Three t{h_get_at(seq, key, outs[oi], 0.0), s_get_at(span.p, n, key, outs[oi], 0.0), c_get_at(core.s, key, outs[oi], 0.0)};
                    check3(t, fmt("%s get_at out%d %s", tag.c_str(), oi, kKeyName[key]));
                }
                // interpolate_at: the step and its neighbours, a boundary value, a value outside the three steps
                const i32 idxs[11] = {-n - 1, -n, -(n - 1), -2, -1, 0, 1, n / 2, n - 2, n - 1, n};
                for (int ii = 0; ii < 11; ++ii)
                {
                    const i32 id = idxs[ii];
                    const i32 norm = id < 0 ? id + n : id;
                    const double a = (norm >= 0 && norm < n) ? field(data[norm], key) : v0;
                    const double b = (norm + 1 >= 0 && norm + 1 < n) ? field(data[norm + 1], key) : v1;
                    const double vs[3] = {0.5 * (a + b), a, b + 10.0 * (b - a)};
                    for (int vv = 0; vv < 3; ++vv)
                    {
                        Three t{h_interp(seq, id, key, vs[vv]), s_interp(span.p, n, id, key, vs[vv]), c_interp(core.s, id, key, vs[vv])};
                        check3(t, fmt("%s interpolate_at idx=%d %s v%d", tag.c_str(), (int)id, kKeyName[key], vv));
                    }
                }
            }
        }
        // get_at: the time key with a start_from_time (ignored), values at the stream ends
        const double looks[4] = {0.0, rad(5.0), -0.17, kPi / 2.0};
        for (int li = 0; li < 4; ++li)
        {
            const double ca = std::cos(looks[li]), sa = std::sin(looks[li]);
            double sl[4];
            for (int ki = 0; ki < 4; ++ki)
            {
                const i32 i = ks[ki] < 1 ? 1 : (ks[ki] > n - 2 ? n - 2 : ks[ki]);
                sl[ki] = data[i].py * ca - data[i].px * sa;
            }
            const double vals[8] = {sl[0], sl[1], sl[2], sl[3], 0.5 * (sl[1] + sl[2]), sl[0] + 0.25 * (sl[3] - sl[0]), -100.0, 100.0};
            for (int vi = 0; vi < 8; ++vi)
            {
                Three t{h_slant(seq, looks[li], vals[vi]), s_slant(span.p, n, looks[li], vals[vi]), c_slant(core.s, looks[li], vals[vi])};
                check3(t, fmt("%s slant look%d v%d", tag.c_str(), li, vi));
            }
        }
        const i32 gi[7] = {-n - 1, -n, -1, 0, 1, n - 1, n};
        for (int g = 0; g < 7; ++g)
            compare(h_get(seq, gi[g]), c_get(core.s, gi[g]), fmt("%s get idx=%d", tag.c_str(), (int)gi[g]));
    }

    // ------------------------------------------------------------------------------------------------------------
    // Shots
    // ------------------------------------------------------------------------------------------------------------
    static ShotSpec prof_level()
    {
        return base_shot("level");
    }
    static ShotSpec prof_wind()
    {
        ShotSpec p = base_shot("wind-coriolis-downhill");
        Shot &s = p.s;
        s.look_angle_rad = rad(-3.0);
        s.barrel_elevation_rad = rad(-3.0) + 0.02;
        s.temp_c = 30.0;
        s.pressure_hpa = 900.0;
        s.altitude_ft = 3000.0;
        s.humidity = 0.5;
        s.latitude_deg = 45.0;
        s.azimuth_deg = 90.0;
        s.twist_inch = 12.0;
        std::vector<BCLIBCFFI_Wind> w;
        w.push_back(make_wind(3.0, 45.0, 60.0));
        w.push_back(make_wind(6.0, 100.0, 200.0));
        p.set_winds(w);
        return p;
    }
    static ShotSpec prof_vacuum()
    {
        ShotSpec p = base_shot("vacuum");
        p.s.pressure_hpa = 0.0;
        p.s.barrel_elevation_rad = 0.05;
        return p;
    }

    static const double kRange = 1000.0;
    static const double kRStep = 100.0;

    // ABI integrate into `dense` (nullable), reduced to an Out of the records; the reason in n[1].
    static Out abi_integrate_dense(Abi &a, Seq *dense, double range, double rstep, double tstep, i32 flags)
    {
        Out o;
        const Traj *recs = nullptr;
        i32 count = -7, reason = -9;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_integrate(a.e, range, rstep, tstep, flags, dense, &recs, &count, &reason, &er);
        fill_from_abi(o, rc, &er);
        if (rc == BCLIBCFFI_OK)
        {
            o.n.push_back(count);
            o.n.push_back(reason);
            for (i32 i = 0; i < count; ++i)
                push_traj(o.d, o.n, recs[i]);
        }
        o.steps = abi_steps(a.e);
        return o;
    }
    static Out core_integrate_dense(Ora &c, Core *dense, double range, double rstep, double tstep, i32 flags)
    {
        Out o;
        std::vector<bclibc::BCLIBC_TrajectoryData> recs;
        bclibc::BCLIBC_TerminationReason reason = bclibc::BCLIBC_TerminationReason::NO_TERMINATE;
        const auto r = c.eng.integrate_filtered(range, rstep, tstep, static_cast<bclibc::BCLIBC_TrajFlag>(flags), recs, reason, dense);
        if (bclibc::has_error(r))
            fill_from_core(o, r.error());
        else
        {
            o.n.push_back(static_cast<std::int64_t>(recs.size()));
            o.n.push_back(static_cast<std::int64_t>(reason));
            for (size_t i = 0; i < recs.size(); ++i)
                push_traj(o.d, o.n, recs[i]);
        }
        o.steps = c.eng.integration_step_count;
        return o;
    }

    // The sequence's stream against the core's dense, bit for bit.
    static void compare_streams(const Seq *seq, const Core &dense, const std::string &label)
    {
        i32 n = -1;
        const Base *p = BCLIBCFFI_traj_seq_data(seq, &n);
        V3_CHECK_CTX(n == static_cast<i32>(dense.get_length()), "%s: %d steps against the core's %d", label.c_str(), (int)n, (int)dense.get_length());
        V3_CHECK(BCLIBCFFI_traj_seq_length(seq) == n);
        if (n != static_cast<i32>(dense.get_length()))
            return;
        bool all = true;
        for (i32 i = 0; i < n; ++i)
        {
            const auto item = dense[static_cast<ssize_t>(i)];
            if (bclibc::has_error(item))
            {
                all = false;
                break;
            }
            const CoreStep &c = item.value().get();
            all = all && same_bits(p[i].time, c.time) && same_bits(p[i].px, c.px) && same_bits(p[i].py, c.py) && same_bits(p[i].pz, c.pz) &&
                  same_bits(p[i].vx, c.vx) && same_bits(p[i].vy, c.vy) && same_bits(p[i].vz, c.vz) && same_bits(p[i].mach, c.mach);
            if (!all)
            {
                std::fprintf(stderr, "stream differs at step %d [%s]\n", (int)i, label.c_str());
                break;
            }
        }
        V3_CHECK_CTX(all, "stream of %s differs from the core's dense", label.c_str());
    }

    // ============================================================================================================
    // dense: engine_integrate with a TrajSeq
    // ============================================================================================================
    static void suite_dense()
    {
        const ShotSpec profs[3] = {prof_level(), prof_wind(), prof_vacuum()};
        for (int pi = 0; pi < 3; ++pi)
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                Pair p(profs[pi], kAllMethods[mi]);
                const std::string tag = p.tag("dense");
                SeqH q;
                Core core_dense;
                const i32 flags = BCLIBCFFI_TRAJ_FLAG_RANGE | BCLIBCFFI_TRAJ_FLAG_APEX;
                const Out a = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, flags);
                const Out c = core_integrate_dense(*p.ora, &core_dense, kRange, kRStep, 0.0, flags);
                compare(a, c, tag + " records, reason, step count (dense)");
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                compare_streams(q.s, core_dense, tag + " first");
                const i32 n1 = q.length();
                V3_CHECK_CTX(n1 >= 5, "%s: %d dense steps", tag.c_str(), (int)n1);
                // the dense argument changes nothing else: the same call without it is bit-equal on the records
                Pair p2(profs[pi], kAllMethods[mi]);
                const Out plain = abi_integrate_dense(p2.abi, nullptr, kRange, kRStep, 0.0, flags);
                compare(plain, a, tag + " records with and without dense");

                // a second integrate APPENDS (the stream of the first stays where it was)
                const Steps first = q.copy();
                const Out a2 = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, flags);
                const Out c2 = core_integrate_dense(*p.ora, &core_dense, kRange, kRStep, 0.0, flags);
                compare(a2, c2, tag + " second integrate");
                V3_CHECK_CTX(q.length() == 2 * n1, "%s: second integrate gives %d steps, expected %d (appended)", tag.c_str(), (int)q.length(), (int)(2 * n1));
                compare_streams(q.s, core_dense, tag + " appended");
                i32 n2 = 0;
                const Base *now = BCLIBCFFI_traj_seq_data(q.s, &n2);
                bool kept = n2 >= n1;
                for (i32 i = 0; kept && i < n1; ++i)
                    kept = same_step(now[i], first.p[i]);
                V3_CHECK_CTX(kept, "%s: the first stream changed by the second integrate", tag.c_str());

                // the three forms of the queries on this stream
                matrix_queries(q.s, tag);
            }
    }

    // A failing integrate may leave a partial stream; one that fails before integrating leaves the sequence alone.
    static void case_dense_failures()
    {
        // NaN pressure: the first state is finite, the second is not (SOLVER_RUNTIME after a step has been emitted)
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            ShotSpec sp = base_shot("nan-pressure");
            sp.s.pressure_hpa = nan_();
            Pair p(sp, kAllMethods[mi]);
            SeqH q;
            Core core_dense;
            const Out a = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            const Out c = core_integrate_dense(*p.ora, &core_dense, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            compare(a, c, p.tag("failing integrate"));
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME, "%s: rc %d", p.tag("nan").c_str(), (int)a.rc);
            // whatever the core left in its dense, the sequence holds the same (a partial stream is allowed, not required to be empty)
            compare_streams(q.s, core_dense, p.tag("partial stream"));
            V3_CHECK_CTX(core_dense.get_length() > 0, "%s: the failing case leaves no partial stream; pick another input", p.tag("nan").c_str());
            // records pointer, count and reason were reset first
            Traj sentinel;
            const Traj *recs = &sentinel;
            i32 count = 5, reason = 5;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_integrate(p.abi.e, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, q.s, &recs, &count, &reason, &er);
            V3_CHECK(rc == BCLIBCFFI_ERR_SOLVER_RUNTIME && recs == nullptr && count == 0 && reason == 0);
            // the engine and the sequence stay usable: a good shot integrates into the same sequence afterwards
            const i32 before = q.length();
            V3_CHECK(before > 0);
            p.spec.s.pressure_hpa = 1013.25;
            p.reshot();
            const Out ok = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(ok.rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(q.length() > before, "%s: a good integrate after a failed one did not append", p.tag("recover").c_str());
        }
        // failures before any integration leave a prefilled sequence untouched
        {
            Pair p(prof_level(), BCLIBCFFI_INTEGRATION_RK4);
            SeqH q;
            fill_liclose_to(q, 3);
            const Steps before = q.copy();
            // method NONE: LOGIC
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, BCLIBCFFI_INTEGRATION_NONE, &er) == BCLIBCFFI_OK);
            Out o = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(o.rc == BCLIBCFFI_ERR_LOGIC);
            // gravity: INVALID_ARGUMENT
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_method(p.abi.e, BCLIBCFFI_INTEGRATION_RK4, &er) == BCLIBCFFI_OK);
            Cfg bad = p.spec.cfg;
            bad.cGravityConstant = 9.8;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_set_config(p.abi.e, &bad, &er) == BCLIBCFFI_OK);
            o = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(o.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            // no shot, no config
            Abi bare;
            o = abi_integrate_dense(bare, q.s, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(o.rc == BCLIBCFFI_ERR_LOGIC);
            const Steps after = q.copy();
            bool same = after.n == before.n;
            for (i32 i = 0; same && i < after.n; ++i)
                same = same_step(after.p[i], before.p[i]);
            V3_CHECK_CTX(same, "a failure before the integration changed the sequence (%d steps)", (int)after.n);
        }
        // a sequence that already holds steps: the integration appends after them
        {
            Pair p(prof_level(), BCLIBCFFI_INTEGRATION_RK4);
            SeqH q;
            fill_liclose_to(q, 3);
            const Out a = abi_integrate_dense(p.abi, q.s, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            Core core_dense;
            for (int i = 0; i < 3; ++i)
                core_dense.append(CoreStep(i, 10.0 * i, 0.0, 0.0, 10.0, 0.0, 0.0, 0.6 + 0.01 * i));
            core_integrate_dense(*p.ora, &core_dense, kRange, kRStep, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            compare_streams(q.s, core_dense, "prefilled sequence");
        }
    }

    // ============================================================================================================
    // cases
    // ============================================================================================================
    static void case_basic()
    {
        SeqH q;
        V3_CHECK(q.length() == 0);
        i32 n = 77;
        const Base *p = BCLIBCFFI_traj_seq_data(q.s, &n);
        V3_CHECK(n == 0);
        (void)p; // the pointer of an empty sequence is unspecified (NULL or a valid empty buffer)
        // get on an empty sequence: OUT_OF_BOUNDS, the core's payload (requested, 0, 0)
        for (i32 idx : {0, 1, -1, 5})
        {
            Canary<Base> c;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_traj_seq_get(q.s, idx, &c.v, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && er.code == rc && er.f64_0 == static_cast<double>(idx) && er.f64_1 == 0.0 && er.f64_2 == 0.0,
                         "empty get(%d): rc %d f %g %g %g", (int)idx, (int)rc, er.f64_0, er.f64_1, er.f64_2);
            V3_CHECK(c.untouched());
            V3_CHECK(std::string(er.message) == "Index out of bounds");
        }

        {
            // success clears a reused Error (create and append)
            Base z = mk(0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0);
            Err er = junk_err();
            SeqH tmp;
            V3_CHECK(BCLIBCFFI_traj_seq_append(tmp.s, &z, &er) == BCLIBCFFI_OK);
            const Err zero = zero_err();
            V3_CHECK_CTX(std::memcmp(&er, &zero, sizeof er) == 0, "append success left the error struct dirty");
            BCLIBCFFI_TrajSeq *made = nullptr;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_create(&made, &er) == BCLIBCFFI_OK && std::memcmp(&er, &zero, sizeof er) == 0);
            BCLIBCFFI_traj_seq_destroy(made);
        }
        // append copies the step; growth keeps the content
        Base b = mk(0.0, 1.0, 2.0, 3.0, 10.0, 20.0, 30.0, 0.8);
        q.append(b);
        b.time = 99.0; // the caller's struct is not referenced afterwards
        b.px = -1.0;
        V3_CHECK(q.length() == 1);
        {
            Canary<Base> c;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_get(q.s, 0, &c.v, &er) == BCLIBCFFI_OK);
            V3_CHECK(same_step(c.v, mk(0.0, 1.0, 2.0, 3.0, 10.0, 20.0, 30.0, 0.8)));
            // success clears the whole error struct (A16)
            V3_CHECK(er.code == 0 && er.message[0] == '\0' && er.f64_0 == 0.0 && er.reserved0 == 0 && er.reserved1 == 0 && er.raw_data.time == 0.0 && er.full_data.time == 0.0);
        }
        for (int i = 1; i < 5000; ++i)
            q.append(mk(i, 10.0 * i, 0.0, 0.0, 10.0, 0.0, 0.0, 0.6 + 0.0001 * i));
        V3_CHECK(q.length() == 5000);
        {
            i32 cnt = 0;
            const Base *d = BCLIBCFFI_traj_seq_data(q.s, &cnt);
            V3_CHECK(cnt == 5000 && d != nullptr);
            bool ok = cnt == 5000;
            for (i32 i = 0; ok && i < cnt; ++i)
                ok = i == 0 ? same_step(d[0], mk(0.0, 1.0, 2.0, 3.0, 10.0, 20.0, 30.0, 0.8)) : same_step(d[i], mk(i, 10.0 * i, 0.0, 0.0, 10.0, 0.0, 0.0, 0.6 + 0.0001 * i));
            V3_CHECK_CTX(ok, "the content of the sequence after growth");
            // stable between appends: the same pointer and the same bytes on every call, and `get` reads the same step
            i32 c2 = 0, c3 = 0;
            const Base *d2 = BCLIBCFFI_traj_seq_data(q.s, &c2);
            const Base *d3 = BCLIBCFFI_traj_seq_data(q.s, &c3);
            V3_CHECK(d2 == d && d3 == d && c2 == 5000 && c3 == 5000);
            for (i32 i : {0, 1, 2499, 4999})
            {
                Canary<Base> c;
                Err er = junk_err();
                V3_CHECK(BCLIBCFFI_traj_seq_get(q.s, i, &c.v, &er) == BCLIBCFFI_OK && same_step(c.v, d[i]));
            }
            // the buffer is contiguous: step i + 1 is sizeof(BaseTrajData) after step i
            V3_CHECK(reinterpret_cast<const char *>(&d[1]) - reinterpret_cast<const char *>(&d[0]) == 64);
        }
        // negative indices count from the end; outside the data OUT_OF_BOUNDS (idx as passed, 0, count - 1)
        const i32 N = 5000;
        for (i32 idx : {-1, -2, -N})
        {
            Canary<Base> c;
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_get(q.s, idx, &c.v, &er) == BCLIBCFFI_OK);
            V3_CHECK(c.v.time == static_cast<double>(N + idx));
        }
        for (i32 idx : {N, N + 1, -N - 1, -N - 100, 2147483647, -2147483647 - 1})
        {
            Canary<Base> c;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_traj_seq_get(q.s, idx, &c.v, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && er.f64_0 == static_cast<double>(idx) && er.f64_1 == 0.0 && er.f64_2 == static_cast<double>(N - 1),
                         "get(%d): rc %d payload %g %g %g", (int)idx, (int)rc, er.f64_0, er.f64_1, er.f64_2);
            V3_CHECK(c.untouched());
            V3_CHECK(std::string(er.message) == "Index out of bounds");
        }
        // destroy(NULL) and the NULL-safe getters
        BCLIBCFFI_traj_seq_destroy(nullptr);
        V3_CHECK(BCLIBCFFI_traj_seq_length(nullptr) == 0);
        i32 cnt = 33;
        V3_CHECK(BCLIBCFFI_traj_seq_data(nullptr, &cnt) == nullptr && cnt == 0);
        // two sequences are independent
        SeqH a, c;
        fill_liclose_to(a, 4);
        V3_CHECK(a.length() == 4 && c.length() == 0);
    }

    // The status codes, payloads and messages of get_at / get_at_slant_height / interpolate_at, on hand-made data.
    static void case_status_codes()
    {
        // ---- fewer than 3 steps ----
        for (int n = 0; n <= 2; ++n)
        {
            SeqH q;
            fill_liclose_to(q, n);
            const Steps sp = q.copy();
            const CoreSeq core(sp.p, sp.n);
            for (int form = 0; form < 2; ++form)
            {
                Out a = form == 0 ? h_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, 0.5, 0.0) : s_get_at(nz(sp.p), n, BCLIBCFFI_INTERP_KEY_TIME, 0.5, 0.0);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_DOMAIN && a.ef[0] == 0.0 && a.ef[1] == 0.0 && a.ef[2] == 0.0, "get_at n=%d form %d: rc %d payload %g %g", n, form, (int)a.rc, a.ef[0], a.ef[1]);
                compare(a, c_get_at(core.s, BCLIBCFFI_INTERP_KEY_TIME, 0.5, 0.0), fmt("get_at n=%d form %d", n, form));
                Out s = form == 0 ? h_slant(q.s, 0.1, 1.0) : s_slant(nz(sp.p), n, 0.1, 1.0);
                V3_CHECK_CTX(s.rc == BCLIBCFFI_ERR_DOMAIN && s.ef[0] == static_cast<double>(n) && s.ef[1] == 3.0 && s.ef[2] == 0.0, "slant n=%d form %d: rc %d payload %g %g", n, form, (int)s.rc, s.ef[0], s.ef[1]);
                compare(s, c_slant(core.s, 0.1, 1.0), fmt("slant n=%d form %d", n, form));
                // interpolate_at: the index is outside 1..n-2 whatever it is
                Out i = form == 0 ? h_interp(q.s, 1, BCLIBCFFI_INTERP_KEY_TIME, 0.5) : s_interp(nz(sp.p), n, 1, BCLIBCFFI_INTERP_KEY_TIME, 0.5);
                V3_CHECK_CTX(i.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && i.ef[0] == 1.0 && i.ef[1] == 1.0 && i.ef[2] == static_cast<double>(n - 2), "interpolate_at n=%d form %d: rc %d payload %g %g %g", n, form, (int)i.rc, i.ef[0], i.ef[1], i.ef[2]);
                compare(i, c_interp(core.s, 1, BCLIBCFFI_INTERP_KEY_TIME, 0.5), fmt("interpolate_at n=%d form %d", n, form));
            }
        }

        SeqH q;
        fill_liclose_to(q, 5); // t 0..4, px 0..40, mach 0.6..0.64, vx 10 (all other fields 0)
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);

        // ---- get_at: OUT_OF_BOUNDS (requested, minimum, maximum), 1e-9 tolerance ----
        struct Oob
        {
            i32 key;
            double v, lo, hi;
        };
        const Oob oobs[] = {
            {BCLIBCFFI_INTERP_KEY_POS_X, 40.0 + 2.0e-9, 0.0, 40.0},  {BCLIBCFFI_INTERP_KEY_POS_X, -2.0e-9, 0.0, 40.0},
            {BCLIBCFFI_INTERP_KEY_POS_X, 40.0 + 1.0e6, 0.0, 40.0},   {BCLIBCFFI_INTERP_KEY_POS_X, -1.0e6, 0.0, 40.0},
            {BCLIBCFFI_INTERP_KEY_TIME, 4.0 + 1.0e-3, 0.0, 4.0},     {BCLIBCFFI_INTERP_KEY_TIME, -1.0, 0.0, 4.0},
            {BCLIBCFFI_INTERP_KEY_MACH, 0.7, 0.6, 0.64},             {BCLIBCFFI_INTERP_KEY_MACH, 0.5, 0.6, 0.64},
        };
        for (const Oob &o : oobs)
            for (int form = 0; form < 2; ++form)
            {
                const Out a = form == 0 ? h_get_at(q.s, o.key, o.v, 0.0) : s_get_at(sp.p, sp.n, o.key, o.v, 0.0);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && a.ef[0] == o.v && a.ef[1] == o.lo && a.ef[2] == o.hi,
                             "get_at key %d value %.17g form %d: rc %d payload %.17g %.17g %.17g", (int)o.key, o.v, form, (int)a.rc, a.ef[0], a.ef[1], a.ef[2]);
                V3_CHECK(a.msg == "key_value is outside the trajectory's range");
                compare(a, c_get_at(core.s, o.key, o.v, 0.0), "get_at out of bounds");
            }
        // inside the 1e-9 tolerance it is not an error
        for (double v : {40.0 + 5.0e-10, -5.0e-10, 40.0 + 1.0e-9 * 0.5})
        {
            const Out a = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, v, 0.0);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK, "get_at %.17g: rc %d", v, (int)a.rc);
            compare(a, c_get_at(core.s, BCLIBCFFI_INTERP_KEY_POS_X, v, 0.0), "get_at within tolerance");
            compare(s_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_POS_X, v, 0.0), a, "get_at within tolerance (span)");
        }
        // a DECREASING key: minimum and maximum are the smaller and the larger end value, not the first and the last
        {
            SeqH d;
            for (int i = 0; i < 5; ++i)
                d.append(mk(i, 10.0 * i, 0.0, 0.0, 100.0 - 10.0 * i, 0.0, 0.0, 0.6));
            const Out a = h_get_at(d.s, BCLIBCFFI_INTERP_KEY_VEL_X, 101.0, 0.0);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && a.ef[0] == 101.0 && a.ef[1] == 60.0 && a.ef[2] == 100.0, "decreasing key: rc %d payload %g %g %g", (int)a.rc, a.ef[0], a.ef[1], a.ef[2]);
            const Out b = h_get_at(d.s, BCLIBCFFI_INTERP_KEY_VEL_X, 59.0, 0.0);
            V3_CHECK(b.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && b.ef[0] == 59.0 && b.ef[1] == 60.0 && b.ef[2] == 100.0);
            const Steps ds = d.copy();
            const CoreSeq dc(ds.p, ds.n);
            compare(a, c_get_at(dc.s, BCLIBCFFI_INTERP_KEY_VEL_X, 101.0, 0.0), "decreasing key out of bounds");
            // a value inside works on a decreasing key and is the exact step at a step
            const Out e = h_get_at(d.s, BCLIBCFFI_INTERP_KEY_VEL_X, 80.0, 0.0);
            V3_CHECK(e.rc == BCLIBCFFI_OK && same_bits(dv(e, 0), 2.0) && same_bits(dv(e, 1), 20.0));
        }
        // ---- the order the header names: fewer than 3 steps before the range check ----
        {
            SeqH two;
            fill_liclose_to(two, 2);
            const Out a = h_get_at(two.s, BCLIBCFFI_INTERP_KEY_POS_X, 1.0e9, 0.0);
            V3_CHECK(a.rc == BCLIBCFFI_ERR_DOMAIN);
        }

        // ---- unknown keys ----
        for (i32 key : {-1, 8, 15, 100, -2147483647 - 1, 2147483647})
        {
            Canary<Base> c;
            Err er = junk_err();
            i32 rc = BCLIBCFFI_traj_seq_get_at(q.s, key, 1.0, 0.0, &c.v, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_seq_get_at: unknown key" && c.untouched(), "get_at key %d: rc %d \"%s\"", (int)key, (int)rc, er.message);
            er = junk_err();
            Canary<Base> c2;
            rc = BCLIBCFFI_traj_get_at(sp.p, sp.n, key, 1.0, 0.0, &c2.v, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_get_at: unknown key" && c2.untouched(), "span get_at key %d: rc %d \"%s\"", (int)key, (int)rc, er.message);
            er = junk_err();
            Canary<Base> c3;
            rc = BCLIBCFFI_traj_seq_interpolate_at(q.s, 1, key, 1.0, &c3.v, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_seq_interpolate_at: unknown key" && c3.untouched(), "interpolate_at key %d: rc %d \"%s\"", (int)key, (int)rc, er.message);
            er = junk_err();
            Canary<Base> c4;
            rc = BCLIBCFFI_traj_interpolate_at(sp.p, sp.n, 1, key, 1.0, &c4.v, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_interpolate_at: unknown key" && c4.untouched(), "span interpolate_at key %d: rc %d \"%s\"", (int)key, (int)rc, er.message);
        }

        // ---- slant height: equal slant values in the bracket, and extrapolation ----
        {
            SeqH s2;
            // look 0: slant = py. py = 1, 1, 2, 3, 4 : the bracket of 1.5 has equal slant values at its first two steps
            const double pys[5] = {1.0, 1.0, 2.0, 3.0, 4.0};
            for (int i = 0; i < 5; ++i)
                s2.append(mk(i, 10.0 * i, pys[i], 0.0, 10.0, 1.0, 0.0, 0.6));
            const Steps ss = s2.copy();
            const CoreSeq sc(ss.p, ss.n);
            // value 1.0 -> bisect center is 1 (first step whose slant >= 1 is idx 0, clamped to 1): (p0, p1, p2) = slants (1, 1, 2)
            for (int form = 0; form < 2; ++form)
            {
                const Out a = form == 0 ? h_slant(s2.s, 0.0, 1.0) : s_slant(ss.p, ss.n, 0.0, 1.0);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_DOMAIN && a.ef[0] == 1.0 && a.ef[1] == 1.0 && a.ef[2] == 0.0, "slant equal values: rc %d payload %g %g %g", (int)a.rc, a.ef[0], a.ef[1], a.ef[2]);
                compare(a, c_slant(sc.s, 0.0, 1.0), "slant equal values");
            }
            // extrapolation through the end bracket: OK, not OUT_OF_BOUNDS (look 90 degrees: slant = -px, falling along the stream)
            for (double v : {100.0, -100.0})
            {
                const Out a = h_slant(q.s, kPi / 2.0, v);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_OK, "slant %g: rc %d (extrapolation is not an error)", v, (int)a.rc);
                compare(a, c_slant(core.s, kPi / 2.0, v), "slant extrapolation");
                compare(s_slant(sp.p, sp.n, kPi / 2.0, v), a, "slant extrapolation (span)");
            }
            // equal slant values everywhere (look 0, py == 0): DOMAIN with the first two slants
            {
                const Out a = h_slant(q.s, 0.0, 1.0);
                V3_CHECK(a.rc == BCLIBCFFI_ERR_DOMAIN && a.ef[0] == 0.0 && a.ef[1] == 0.0);
            }
            // py == 0 and look 90 degrees: slant = -px (the old exts test)
            const Out r = h_slant(q.s, kPi / 2.0, -15.0);
            V3_CHECK(r.rc == BCLIBCFFI_OK);
            V3_CHECK(std::fabs(dv(r, 1) - 15.0) < 1e-9 * 15.0);
            V3_CHECK(std::fabs(dv(r, 0) - 1.5) < 1e-9);
        }

        // ---- interpolate_at: OUT_OF_BOUNDS and DOMAIN payloads; negative idx are normalised first ----
        {
            const i32 n = 5;
            struct Case
            {
                i32 idx;
                double norm;
            };
            const Case cs[] = {{0, 0.0}, {4, 4.0}, {5, 5.0}, {100, 100.0}, {-1, 4.0}, {-5, 0.0}, {-6, -1.0}, {-100, -95.0}};
            for (const Case &c : cs)
                for (int form = 0; form < 2; ++form)
                {
                    const Out a = form == 0 ? h_interp(q.s, c.idx, BCLIBCFFI_INTERP_KEY_TIME, 1.5) : s_interp(sp.p, sp.n, c.idx, BCLIBCFFI_INTERP_KEY_TIME, 1.5);
                    V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && a.ef[0] == c.norm && a.ef[1] == 1.0 && a.ef[2] == static_cast<double>(n - 2),
                                 "interpolate_at idx %d: rc %d payload %g %g %g (expected %g, 1, %d)", (int)c.idx, (int)a.rc, a.ef[0], a.ef[1], a.ef[2], c.norm, (int)(n - 2));
                    V3_CHECK(a.msg == "Index outside valid interpolation range [1, n-2]");
                    compare(a, c_interp(core.s, c.idx, BCLIBCFFI_INTERP_KEY_TIME, 1.5), "interpolate_at out of bounds");
                }
            // the valid indices, positive and negative: -4 is 1, -3 is 2, -2 is 3
            for (i32 idx : {1, 2, 3, -4, -3, -2})
            {
                const i32 norm = idx < 0 ? idx + n : idx;
                const Out a = h_interp(q.s, idx, BCLIBCFFI_INTERP_KEY_TIME, norm + 0.25);
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                V3_CHECK_CTX(std::fabs(dv(a, 0) - (norm + 0.25)) < 1e-12 && std::fabs(dv(a, 1) - 10.0 * (norm + 0.25)) < 1e-9, "interpolate_at idx %d: time %.17g px %.17g", (int)idx, dv(a, 0), dv(a, 1));
                compare(a, c_interp(core.s, idx, BCLIBCFFI_INTERP_KEY_TIME, norm + 0.25), "interpolate_at valid");
                compare(s_interp(sp.p, sp.n, idx, BCLIBCFFI_INTERP_KEY_TIME, norm + 0.25), a, "interpolate_at valid (span)");
            }
            // DOMAIN: equal key values among the three steps; the payload is always the first two key values
            struct Dup
            {
                double k0, k1, k2;
            };
            const Dup ds[] = {{1.0, 1.0, 2.0}, {1.0, 2.0, 2.0}, {1.0, 2.0, 1.0}, {3.0, 3.0, 3.0}};
            for (const Dup &d : ds)
            {
                SeqH q3;
                q3.append(mk(0.0, d.k0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.6));
                q3.append(mk(1.0, d.k1, 0.0, 0.0, 1.0, 0.0, 0.0, 0.6));
                q3.append(mk(2.0, d.k2, 0.0, 0.0, 1.0, 0.0, 0.0, 0.6));
                const Steps s3 = q3.copy();
                const CoreSeq c3(s3.p, s3.n);
                for (int form = 0; form < 2; ++form)
                {
                    const Out a = form == 0 ? h_interp(q3.s, 1, BCLIBCFFI_INTERP_KEY_POS_X, 1.5) : s_interp(s3.p, s3.n, 1, BCLIBCFFI_INTERP_KEY_POS_X, 1.5);
                    V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_DOMAIN && a.ef[0] == d.k0 && a.ef[1] == d.k1 && a.ef[2] == 0.0, "duplicates %g %g %g: rc %d payload %g %g", d.k0, d.k1, d.k2, (int)a.rc, a.ef[0], a.ef[1]);
                    compare(a, c_interp(c3.s, 1, BCLIBCFFI_INTERP_KEY_POS_X, 1.5), "interpolate_at duplicate keys");
                }
            }
        }
    }

    // start_from_time exactly as the amended header says (A1): it does not restrict the search
    static void case_start_from_time()
    {
        SeqH q;
        fill_liclose_to(q, 5); // t 0..4, px 0..40
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        const i32 X = BCLIBCFFI_INTERP_KEY_POS_X;
        // (a) px = 15 with start_from_time = 2.0 is found at t = 1.5, BEFORE the start time (the old exts test)
        for (double sft : {2.0, 0.0, -1.0, 3.5})
        {
            const Out a = h_get_at(q.s, X, 15.0, sft);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && std::fabs(dv(a, 0) - 1.5) < 1e-12 && std::fabs(dv(a, 1) - 15.0) < 1e-12, "px 15 sft %g: rc %d time %.17g", sft, (int)a.rc, a.rc == 0 ? dv(a, 0) : 0.0);
            compare(a, c_get_at(core.s, X, 15.0, sft), fmt("px 15 sft %g", sft));
            compare(s_get_at(sp.p, sp.n, X, 15.0, sft), a, fmt("px 15 sft %g (span)", sft));
        }
        // (b) an exact match at a step that is EARLIER than the start time still answers with that step
        {
            const Out a = h_get_at(q.s, X, 10.0, 3.0);
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(same_bits(dv(a, 0), 1.0) && same_bits(dv(a, 1), 10.0), "px 10, sft 3.0: time %.17g (an earlier step expected)", dv(a, 0));
            compare(a, c_get_at(core.s, X, 10.0, 3.0), "px 10 sft 3");
        }
        // (c) a start time past the last step: the last step is the one tested for an exact match
        for (double sft : {4.0, 100.0})
        {
            const Out a = h_get_at(q.s, X, 40.0, sft);
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(same_bits(dv(a, 0), 4.0) && same_bits(dv(a, 1), 40.0), "px 40, sft %g: time %.17g px %.17g", sft, dv(a, 0), dv(a, 1));
            compare(a, c_get_at(core.s, X, 40.0, sft), "px 40 past the end");
        }
        // (d) the first step with time >= start_from_time is the exact-match candidate (1e-9 tolerance): bit-equal to that step
        for (double v : {30.0, 30.0 + 5.0e-10, 30.0 - 5.0e-10})
        {
            const Out a = h_get_at(q.s, X, v, 2.5); // first step with t >= 2.5 is t = 3, px 30
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(same_bits(dv(a, 0), 3.0) && same_bits(dv(a, 1), 30.0), "px %.17g sft 2.5: time %.17g", v, dv(a, 0));
            compare(a, c_get_at(core.s, X, v, 2.5), "exact candidate at the start step");
        }
        // (e) the key TIME ignores start_from_time (also beyond the data)
        for (double sft : {0.0, 2.0, 100.0, -5.0})
        {
            const Out a = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, 1.5, sft);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && std::fabs(dv(a, 1) - 15.0) < 1e-12 && same_bits(dv(a, 0), 1.5), "time 1.5 sft %g: rc %d", sft, (int)a.rc);
            compare(a, c_get_at(core.s, BCLIBCFFI_INTERP_KEY_TIME, 1.5, sft), fmt("time 1.5 sft %g", sft));
        }
        // (f) the range check runs on the whole sequence whatever the start time: a value outside is OUT_OF_BOUNDS
        {
            const Out a = h_get_at(q.s, X, 5.0, 3.5); // inside the range, before the start time
            V3_CHECK(a.rc == BCLIBCFFI_OK && std::fabs(dv(a, 0) - 0.5) < 1e-12);
            const Out b = h_get_at(q.s, X, 50.0, 3.5);
            V3_CHECK(b.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS && b.ef[0] == 50.0 && b.ef[1] == 0.0 && b.ef[2] == 40.0);
        }
        // (g) old exts epsilon cases
        {
            const Out a = h_get_at(q.s, X, std::nextafter(40.0, 1.0e300), 0.0);
            V3_CHECK(a.rc == BCLIBCFFI_OK && std::fabs(dv(a, 1) - 40.0) < 1e-6 * 40.0 && std::fabs(dv(a, 0) - 4.0) < 1e-6 * 4.0);
            const Out b = h_get_at(q.s, X, std::nextafter(0.0, -1.0), 0.0);
            V3_CHECK(b.rc == BCLIBCFFI_OK && std::fabs(dv(b, 1)) < 1e-6 && std::fabs(dv(b, 0)) < 1e-6);
            compare(a, c_get_at(core.s, X, std::nextafter(40.0, 1.0e300), 0.0), "epsilon past the last point");
            compare(b, c_get_at(core.s, X, std::nextafter(0.0, -1.0), 0.0), "epsilon before the first point");
        }
    }

    // The Hermite convention of the step (commit 58c3172): a value inside a step, at a step end, with no bracketing step.
    static void case_hermite()
    {
        SeqH q;
        fill_cubic(q, 7, 0.1);
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        const double tol_rel = 1e-9;

        auto close_to = [&](double a, double b, double scale) { return std::fabs(a - b) <= tol_rel * (scale > 1.0 ? scale : 1.0); };

        // ---- inside a step, key TIME: the cubic is reproduced (3-point PCHIP would be off by far more) ----
        for (double t : {0.234, 0.01, 0.0999, 0.31, 0.45, 0.5999})
        {
            for (int form = 0; form < 3; ++form)
            {
                Out a;
                if (form == 0)
                    a = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, t, 0.0);
                else if (form == 1)
                    a = s_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_TIME, t, 0.0);
                else
                {
                    // interpolate_at at a neighbouring index, by the sequence and by the span
                    const i32 idx = static_cast<i32>(t / 0.1) < 1 ? 1 : (static_cast<i32>(t / 0.1) > 5 ? 5 : static_cast<i32>(t / 0.1));
                    a = h_interp(q.s, idx, BCLIBCFFI_INTERP_KEY_TIME, t);
                }
                V3_CHECK_CTX(a.rc == BCLIBCFFI_OK, "hermite time %g form %d: rc %d", t, form, (int)a.rc);
                if (a.rc != BCLIBCFFI_OK)
                    continue;
                V3_CHECK_CTX(same_bits(dv(a, 0), t), "time %g form %d: key field %.17g", t, form, dv(a, 0));
                V3_CHECK_CTX(close_to(dv(a, 1), Cubic::x(t), Cubic::x(t)) && close_to(dv(a, 2), Cubic::y(t), Cubic::y(t)) && close_to(dv(a, 3), Cubic::z(t), 1.0),
                             "time %g form %d: position %.12g %.12g %.12g, cubic %.12g %.12g %.12g", t, form, dv(a, 1), dv(a, 2), dv(a, 3), Cubic::x(t), Cubic::y(t), Cubic::z(t));
                V3_CHECK_CTX(close_to(dv(a, 4), Cubic::dx(t), Cubic::dx(t)) && close_to(dv(a, 5), Cubic::dy(t), Cubic::dy(t)) && close_to(dv(a, 6), Cubic::dz(t), 1.0),
                             "time %g form %d: velocity %.12g %.12g %.12g, derivative %.12g %.12g %.12g", t, form, dv(a, 4), dv(a, 5), dv(a, 6), Cubic::dx(t), Cubic::dy(t), Cubic::dz(t));
                V3_CHECK_CTX(close_to(dv(a, 7), Cubic::mach(t), Cubic::mach(t)), "time %g form %d: mach %.12g, linear %.12g", t, form, dv(a, 7), Cubic::mach(t));
            }
            compare(h_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, t, 0.0), c_get_at(core.s, BCLIBCFFI_INTERP_KEY_TIME, t, 0.0), fmt("hermite time %g", t));
        }
        // ---- inside a step, key POS_X and MACH: the key value is located on the polynomial ----
        for (double t : {0.234, 0.0123, 0.4567})
        {
            const double vx = Cubic::x(t);
            for (int form = 0; form < 2; ++form)
            {
                const Out a = form == 0 ? h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, vx, 0.0) : s_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_POS_X, vx, 0.0);
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                V3_CHECK_CTX(close_to(dv(a, 0), t, 1.0) && close_to(dv(a, 2), Cubic::y(t), Cubic::y(t)) && close_to(dv(a, 4), Cubic::dx(t), Cubic::dx(t)), "key px = x(%g): time %.15g py %.12g vx %.12g", t, dv(a, 0), dv(a, 2), dv(a, 4));
                V3_CHECK(same_bits(dv(a, 1), vx));
            }
            const double vm = Cubic::mach(t);
            const Out m = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_MACH, vm, 0.0);
            V3_CHECK(m.rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(close_to(dv(m, 0), t, 1.0) && close_to(dv(m, 1), Cubic::x(t), Cubic::x(t)), "key mach: time %.15g px %.12g", dv(m, 0), dv(m, 1));
            compare(h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, vx, 0.0), c_get_at(core.s, BCLIBCFFI_INTERP_KEY_POS_X, vx, 0.0), "hermite px");
        }
        // ---- slant height: the cubic of the step ----
        for (double look : {0.0, 0.1, -0.2})
        {
            const double ca = std::cos(look), sa = std::sin(look);
            for (double t : {0.234, 0.0777})
            {
                const double sv = Cubic::y(t) * ca - Cubic::x(t) * sa;
                const Out a = h_slant(q.s, look, sv);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_OK, "slant look %g t %g: rc %d", look, t, (int)a.rc);
                if (a.rc == BCLIBCFFI_OK)
                    V3_CHECK_CTX(close_to(dv(a, 0), t, 1.0) && close_to(dv(a, 1), Cubic::x(t), Cubic::x(t)), "slant look %g t %g: time %.15g px %.12g (cubic %.12g)", look, t, dv(a, 0), dv(a, 1), Cubic::x(t));
                compare(a, c_slant(core.s, look, sv), "hermite slant");
                compare(s_slant(sp.p, sp.n, look, sv), a, "hermite slant (span)");
            }
        }
        // ---- at a step end ----
        // get_at at the exact key of a step: that step, bit for bit
        for (i32 i = 1; i <= 5; ++i)
        {
            const Out a = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, sp.p[i].time, 0.0);
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            V3_CHECK_CTX(same_bits(dv(a, 0), sp.p[i].time) && same_bits(dv(a, 1), sp.p[i].px) && same_bits(dv(a, 4), sp.p[i].vx) && same_bits(dv(a, 7), sp.p[i].mach), "get_at at step %d is not the step", (int)i);
            const Out b = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, sp.p[i].px, 0.0);
            V3_CHECK(b.rc == BCLIBCFFI_OK && same_bits(dv(b, 0), sp.p[i].time));
        }
        // interpolate_at at the key of the end of a step (no exact check there): the Hermite of the step ends on the step
        for (i32 idx = 1; idx <= 5; ++idx)
        {
            for (int side = 0; side < 2; ++side)
            {
                const double t = sp.p[idx + side].time;
                const Out a = h_interp(q.s, idx, BCLIBCFFI_INTERP_KEY_TIME, t);
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                const Base &e = sp.p[idx + side];
                V3_CHECK_CTX(same_bits(dv(a, 0), t) && close_to(dv(a, 1), e.px, e.px) && close_to(dv(a, 2), e.py, e.py) && close_to(dv(a, 4), e.vx, e.vx) && close_to(dv(a, 5), e.vy, e.vy), "interpolate_at idx %d at the end %d of the step: px %.12g (step %.12g)", (int)idx, side, dv(a, 1), e.px);
                compare(a, c_interp(core.s, idx, BCLIBCFFI_INTERP_KEY_TIME, t), "hermite step end");
            }
        }
        // ---- no bracketing step: the 3-point PCHIP of the three steps, field by field ----
        {
            const i32 idx = 3;
            const Base &p0 = sp.p[idx - 1], &p1 = sp.p[idx], &p2 = sp.p[idx + 1];
            for (double t : {2.0, -1.0, 0.9})
            {
                const Out a = h_interp(q.s, idx, BCLIBCFFI_INTERP_KEY_TIME, t);
                V3_CHECK(a.rc == BCLIBCFFI_OK);
                V3_CHECK(same_bits(dv(a, 0), t));
                // against the helper (a separate implementation of the same scalar interpolation)
                const double ex[7] = {BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.px, p1.px, p2.px),
                                      BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.py, p1.py, p2.py),
                                      BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.pz, p1.pz, p2.pz),
                                      BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.vx, p1.vx, p2.vx),
                                      BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.vy, p1.vy, p2.vy),
                                      BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.vz, p1.vz, p2.vz),
                                      BCLIBCFFI_interpolate_3pt(t, p0.time, p1.time, p2.time, p0.mach, p1.mach, p2.mach)};
                for (int f = 0; f < 7; ++f)
                    V3_CHECK_CTX(close_to(dv(a, 1 + f), ex[f], ex[f]), "PCHIP fallback t %g field %d: %.15g, helper %.15g", t, f, dv(a, 1 + f), ex[f]);
                // and it is not the cubic of the step: the fallback is a PCHIP (the test would not tell them apart if it were)
                compare(a, c_interp(core.s, idx, BCLIBCFFI_INTERP_KEY_TIME, t), fmt("pchip fallback t %g", t));
                // the same value through base_traj_interpolate (the standalone form of the same convention)
                Canary<Base> c;
                Err er = junk_err();
                const i32 rc = BCLIBCFFI_base_traj_interpolate(BCLIBCFFI_INTERP_KEY_TIME, t, &p0, &p1, &p2, &c.v, &er);
                V3_CHECK(rc == BCLIBCFFI_OK);
                Out b = fin(rc, er, c);
                compare(a, b, fmt("interpolate_at idx %d == base_traj_interpolate (fallback) t %g", (int)idx, t));
            }
        }
        // inside a step the sequence form and the standalone 3-step form are the same call
        for (i32 idx = 1; idx <= 5; ++idx)
            for (i32 key = 0; key < 8; ++key)
            {
                const double a = field(sp.p[idx], key), b = field(sp.p[idx + 1], key);
                const double v = a + (b - a) * 0.37;
                const Out s = h_interp(q.s, idx, key, v);
                Canary<Base> c;
                Err er = junk_err();
                const i32 rc = BCLIBCFFI_base_traj_interpolate(key, v, &sp.p[idx - 1], &sp.p[idx], &sp.p[idx + 1], &c.v, &er);
                const Out t = fin(rc, er, c);
                V3_CHECK_CTX(s.rc == t.rc, "idx %d key %d: sequence rc %d, standalone rc %d", (int)idx, (int)key, (int)s.rc, (int)t.rc);
                if (s.rc == BCLIBCFFI_OK && t.rc == BCLIBCFFI_OK)
                    compare(s, t, fmt("interpolate_at idx %d key %d == base_traj_interpolate", (int)idx, (int)key));
            }
    }

    // The span free functions are the sequence's own code, without a copy (X6).
    static void case_no_copy()
    {
        SeqH q;
        fill_cubic(q, 3000, 0.0005);
        const Steps sp = q.copy();
        Canary<Base> c;
        Err er = junk_err();
        // warm the paths (first use may allocate in a lazily initialised library)
        V3_CHECK(BCLIBCFFI_traj_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_TIME, 0.7, 0.0, &c.v, &er) == BCLIBCFFI_OK);
        long allocs[6];
        i32 rc[6];
        {
            AllocCount a;
            er = junk_err();
            rc[0] = BCLIBCFFI_traj_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_TIME, 0.7001, 0.0, &c.v, &er);
            allocs[0] = a.count();
        }
        {
            AllocCount a;
            er = junk_err();
            rc[1] = BCLIBCFFI_traj_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_POS_X, Cubic::x(0.7001), 0.3, &c.v, &er);
            allocs[1] = a.count();
        }
        {
            AllocCount a;
            er = junk_err();
            rc[2] = BCLIBCFFI_traj_get_at_slant_height(sp.p, sp.n, 0.05, Cubic::y(0.7) * std::cos(0.05) - Cubic::x(0.7) * std::sin(0.05), &c.v, &er);
            allocs[2] = a.count();
        }
        {
            AllocCount a;
            er = junk_err();
            rc[3] = BCLIBCFFI_traj_interpolate_at(sp.p, sp.n, 1400, BCLIBCFFI_INTERP_KEY_TIME, 0.70001, &c.v, &er);
            allocs[3] = a.count();
        }
        {
            AllocCount a;
            er = junk_err();
            rc[4] = BCLIBCFFI_traj_seq_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, 0.70002, 0.0, &c.v, &er);
            allocs[4] = a.count();
        }
        {
            AllocCount a;
            er = junk_err();
            rc[5] = BCLIBCFFI_traj_seq_interpolate_at(q.s, 1400, BCLIBCFFI_INTERP_KEY_TIME, 0.70003, &c.v, &er);
            allocs[5] = a.count();
        }
        const char *names[6] = {"traj_get_at", "traj_get_at (px, start_from_time)", "traj_get_at_slant_height", "traj_interpolate_at", "traj_seq_get_at", "traj_seq_interpolate_at"};
        for (int i = 0; i < 6; ++i)
        {
            V3_CHECK_CTX(rc[i] == BCLIBCFFI_OK, "%s: rc %d", names[i], (int)rc[i]);
            V3_CHECK_CTX(allocs[i] == 0, "%s allocated %ld times on a 3000-step input (X6: no dense copy)", names[i], allocs[i]);
        }
        // the same pins on the helper forms
        const Base &p0 = sp.p[10], &p1 = sp.p[11], &p2 = sp.p[12];
        {
            AllocCount a;
            er = junk_err();
            const i32 r = BCLIBCFFI_base_traj_interpolate(BCLIBCFFI_INTERP_KEY_TIME, 0.5 * (p0.time + p1.time), &p0, &p1, &p2, &c.v, &er);
            V3_CHECK(r == BCLIBCFFI_OK);
            V3_CHECK_CTX(a.count() == 0, "base_traj_interpolate allocated %ld times", a.count());
        }
    }

    // ------------------------------------------------------------------------------------------------------------
    // Gaps named by the independent review of phase 4. Each pins a behaviour the header or the core documents that the
    // handle / span / member comparisons alone cannot see (they all run the same core code, so a changed constant moves all
    // three forms together): the expected value is stated here, not read back from the core.
    // ------------------------------------------------------------------------------------------------------------

    // The exact-match tolerance is 1e-9 (absolute): a value 5e-10 from a step key IS that step (bit-equal), a value 2e-9
    // or 5e-9 from it is NOT: it is interpolated, so the answer is not the step. Tested at the start step (start_from_time > 0)
    // and at the target step (start_from_time == 0).
    static void case_exact_epsilon()
    {
        SeqH q;
        fill_liclose_to(q, 8); // t 0..7, px 10 t
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        const i32 X = BCLIBCFFI_INTERP_KEY_POS_X;
        for (double sft : {2.5, 3.0}) // the first step with t >= sft is t = 3 (px 30)
            for (double d : {2.0e-9, 5.0e-9, -2.0e-9, -5.0e-9, 1.0e-8, -1.0e-8})
            {
                const double v = 30.0 + d;
                const Three t{h_get_at(q.s, X, v, sft), s_get_at(sp.p, sp.n, X, v, sft), c_get_at(core.s, X, v, sft)};
                check3(t, fmt("px 30%+g sft %g", d, sft));
                V3_CHECK_CTX(t.h.rc == BCLIBCFFI_OK, "px 30%+g sft %g: rc %d", d, sft, (int)t.h.rc);
                if (t.h.rc != BCLIBCFFI_OK)
                    continue;
                // interpolated, not the step: t = 3 + d / 10, px = v (a linear flight: the interpolation is exact to rounding)
                V3_CHECK_CTX(!same_bits(dv(t.h, 0), 3.0) && !same_bits(dv(t.h, 1), 30.0), "px 30%+g sft %g answered with the step t = 3 (tolerance wider than 1e-9)", d, sft);
                V3_CHECK_CTX(std::fabs(dv(t.h, 1) - v) < 1e-12 && std::fabs(dv(t.h, 0) - (3.0 + d / 10.0)) < 1e-12, "px 30%+g sft %g: time %.17g px %.17g", d, sft, dv(t.h, 0), dv(t.h, 1));
            }
        // inside the tolerance: the step itself, bit for bit (a within 1e-9 value at the start step and at the target step)
        for (double d : {0.0, 5.0e-10, -5.0e-10, 9.0e-10, -9.0e-10})
        {
            const double v = 30.0 + d;
            const Out a = h_get_at(q.s, X, v, 2.5);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && same_bits(dv(a, 0), 3.0) && same_bits(dv(a, 1), 30.0), "px 30%+g sft 2.5: not the step t = 3 (time %.17g)", d, dv(a, 0));
            compare(a, c_get_at(core.s, X, v, 2.5), fmt("px 30%+g sft 2.5", d));
        }
        // (the target step, sft == 0: a value below a key is bracketed by the step before it, so the key is the target)
        for (double d : {-5.0e-10, 0.0, -9.0e-10})
        {
            const Out a = h_get_at(q.s, X, 30.0 + d, 0.0);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && same_bits(dv(a, 0), 3.0) && same_bits(dv(a, 1), 30.0), "px 30%+g sft 0: time %.17g", d, dv(a, 0));
        }
        for (double d : {-2.0e-9, -5.0e-9})
        {
            const Out a = h_get_at(q.s, X, 30.0 + d, 0.0);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && !same_bits(dv(a, 0), 3.0), "px 30%+g sft 0 answered with the step", d);
        }
    }

    // a successful Out whose result is exactly this step (bit for bit)
    static bool is_step(const Out &o, const Base &b)
    {
        Out w;
        push_base(w.d, b);
        if (o.rc != BCLIBCFFI_OK || o.d.size() != w.d.size())
            return false;
        for (size_t i = 0; i < w.d.size(); ++i)
            if (!same_bits(o.d[i], w.d[i]))
                return false;
        return true;
    }

    // M34: the exact match at the START step (the first step with t >= start_from_time) is tested BEFORE the search, and its
    // answer is the step itself, bit for bit, even where the search would have found the same place by interpolation. With
    // 8 steps and a value 5e-10 above the key of step 3 the search target is step 4 (the first key >= value), whose own
    // key is far away: only the start-step test returns step 3.
    static void case_start_step_exact()
    {
        SeqH q;
        fill_liclose_to(q, 8);
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        for (i32 k : {2, 3, 4})
        {
            const double v = 10.0 * k + 5.0e-10;
            const double sft = k - 0.5;
            const Out a = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, v, sft);
            V3_CHECK(a.rc == BCLIBCFFI_OK);
            const Out sa = s_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_POS_X, v, sft);
            V3_CHECK_CTX(is_step(a, sp.p[k]), "step %d: the start-step exact match is not bit-equal to the step (time %.17g)", (int)k, dv(a, 0));
            V3_CHECK_CTX(is_step(sa, sp.p[k]), "step %d (span): not bit-equal to the step", (int)k);
            compare(a, c_get_at(core.s, BCLIBCFFI_INTERP_KEY_POS_X, v, sft), fmt("step %d (core)", (int)k));
        }
        // a flight with a curved path, the same pin by Mach (a different key)
        SeqH c;
        fill_cubic(c, 40, 0.05);
        const Steps cs = c.copy();
        for (i32 k : {10, 20})
        {
            const double v = cs.p[k].mach - 5.0e-10; // decreasing key: below the step's key is "after" it
            const double sft = cs.p[k].time - 0.001; // first step with t >= sft is step k
            const Out a = h_get_at(c.s, BCLIBCFFI_INTERP_KEY_MACH, v, sft);
            V3_CHECK_CTX(is_step(a, cs.p[k]), "cubic step %d mach: the start-step exact match is not bit-equal to the step", (int)k);
        }
    }

    // M17: the target index for a value at (or within the tolerance beyond) the last key is n-2 for an increasing key and a
    // decreasing one: the answer is the Hermite / 3-point interpolant of the last bracket, not the last step, so a value
    // 5e-10 beyond the last key is NOT the last step (n-1 as the clamp would answer with that step, bit for bit).
    static void case_target_upper_clamp()
    {
        SeqH q;
        fill_liclose_to(q, 5); // px 0..40 increasing, mach 0.6..0.64 increasing
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        {
            const double v = 40.0 + 5.0e-10; // within the 1e-9 range tolerance, beyond the last key
            const Three t{h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, v, 2.5), s_get_at(sp.p, sp.n, BCLIBCFFI_INTERP_KEY_POS_X, v, 2.5), c_get_at(core.s, BCLIBCFFI_INTERP_KEY_POS_X, v, 2.5)};
            check3(t, "px beyond the last key (increasing)");
            V3_CHECK_CTX(t.h.rc == BCLIBCFFI_OK && std::fabs(dv(t.h, 1) - v) < 1e-11 && dv(t.h, 0) > 4.0 && std::fabs(dv(t.h, 0) - (4.0 + 5.0e-11)) < 1e-11,
                         "px 40+5e-10 sft 2.5: rc %d time %.17g px %.17g (the last step is t = 4, px = 40)", (int)t.h.rc, dv(t.h, 0), dv(t.h, 1));
        }
        {
            // the same at the last key itself: the bracket [3, 4] ends at the value; the answer is the last step's values
            const Out a = h_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, 40.0, 2.5);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_OK && std::fabs(dv(a, 0) - 4.0) < 1e-12 && std::fabs(dv(a, 1) - 40.0) < 1e-12, "px 40 sft 2.5: rc %d", (int)a.rc);
        }
        SeqH c;
        fill_cubic(c, 7, 0.1); // mach 1116 - 20 t: decreasing
        const Steps cs = c.copy();
        const CoreSeq cc(cs.p, cs.n);
        {
            const double last = cs.p[6].mach;
            const double v = last - 5.0e-10; // beyond the last key of a decreasing key
            const Three t{h_get_at(c.s, BCLIBCFFI_INTERP_KEY_MACH, v, 0.25), s_get_at(cs.p, cs.n, BCLIBCFFI_INTERP_KEY_MACH, v, 0.25), c_get_at(cc.s, BCLIBCFFI_INTERP_KEY_MACH, v, 0.25)};
            check3(t, "mach beyond the last key (decreasing)");
            V3_CHECK_CTX(t.h.rc == BCLIBCFFI_OK && !same_bits(dv(t.h, 0), cs.p[6].time) && std::fabs(dv(t.h, 7) - v) < 1e-9,
                         "mach last-5e-10 sft 0.25: rc %d time %.17g (the last step is t = %.17g)", (int)t.h.rc, dv(t.h, 0), cs.p[6].time);
        }
    }

    // M19: the slant-height form rejects only ox0 == ox1 or ox1 == ox2 (the two slant values it divides by), NOT ox0 == ox2: a
    // flight that rises and falls back to the same slant height around the middle step (an apex) is a valid query.
    static void case_slant_equal_ends()
    {
        // look angle 0: the slant height is py. py 0, 1, 0 around the middle step (the apex); velocities consistent
        SeqH q;
        q.append(mk(0.0, 0.0, 0.0, 0.0, 100.0, 2.0, 0.0, 1100.0));
        q.append(mk(1.0, 100.0, 1.0, 0.0, 100.0, 0.0, 0.0, 1100.0));
        q.append(mk(2.0, 200.0, 0.0, 0.0, 100.0, -2.0, 0.0, 1100.0));
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        for (double v : {0.5, 0.25, 0.75})
        {
            const Three t{h_slant(q.s, 0.0, v), s_slant(sp.p, sp.n, 0.0, v), c_slant(core.s, 0.0, v)};
            check3(t, fmt("slant, ox0 == ox2, v %g", v));
            V3_CHECK_CTX(t.h.rc == BCLIBCFFI_OK, "slant height %g with equal outer slant values: rc %d \"%s\" (only ox0 == ox1 or ox1 == ox2 is degenerate)", v, (int)t.h.rc, t.h.msg.c_str());
            if (t.h.rc == BCLIBCFFI_OK)
                V3_CHECK_CTX(std::fabs(dv(t.h, 2) - v) < 1e-9, "slant %g: py %.17g", v, dv(t.h, 2));
        }
        // the neighbours that ARE degenerate stay DOMAIN (ox0 == ox1, ox1 == ox2), with the slant values as the payload
        SeqH d1;
        d1.append(mk(0.0, 0.0, 1.0, 0.0, 100.0, 0.0, 0.0, 1100.0));
        d1.append(mk(1.0, 100.0, 1.0, 0.0, 100.0, 0.0, 0.0, 1100.0));
        d1.append(mk(2.0, 200.0, 3.0, 0.0, 100.0, 2.0, 0.0, 1100.0));
        const Out a = h_slant(d1.s, 0.0, 2.0);
        V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_DOMAIN && a.ef[0] == 1.0 && a.ef[1] == 1.0, "ox0 == ox1: rc %d", (int)a.rc);
    }

    // M23: a NaN `value` is not "outside the range" (the core's comparisons are false for NaN, so the range check passes and the
    // search runs): the handle, the span and the core answer alike, and never with the OUT_OF_BOUNDS of the range check.
    // An infinite value IS outside the range.
    static void case_nan_value()
    {
        SeqH q;
        fill_liclose_to(q, 8);
        const Steps sp = q.copy();
        const CoreSeq core(sp.p, sp.n);
        for (i32 key : {BCLIBCFFI_INTERP_KEY_POS_X, BCLIBCFFI_INTERP_KEY_TIME, BCLIBCFFI_INTERP_KEY_MACH})
            for (double sft : {0.0, 2.5})
            {
                const Three t{h_get_at(q.s, key, nan_(), sft), s_get_at(sp.p, sp.n, key, nan_(), sft), c_get_at(core.s, key, nan_(), sft)};
                check3(t, fmt("NaN %s sft %g", kKeyName[key], sft));
                V3_CHECK_CTX(t.h.rc != BCLIBCFFI_ERR_OUT_OF_BOUNDS, "a NaN value is rejected as out of range (key %s, sft %g): the core lets it through", kKeyName[key], sft);
                const Three u{h_get_at(q.s, key, inf_(), sft), s_get_at(sp.p, sp.n, key, inf_(), sft), c_get_at(core.s, key, inf_(), sft)};
                check3(u, fmt("+inf %s sft %g", kKeyName[key], sft));
                V3_CHECK_CTX(u.h.rc == BCLIBCFFI_ERR_OUT_OF_BOUNDS, "+inf %s: rc %d", kKeyName[key], (int)u.h.rc);
            }
    }

    // M26: the NULL-argument check comes before the key check on every function that has both: a NULL steps / seq / out
    // together with an unknown key is the NULL argument.
    static void case_null_before_key()
    {
        SeqH q;
        fill_liclose_to(q, 5);
        const Steps sp = q.copy();
        const std::string expect_get_at = "BCLIBCFFI_traj_get_at: NULL argument";
        const std::string expect_interp = "BCLIBCFFI_traj_interpolate_at: NULL argument";
        Base out;
        Err er;
        const i32 bad_keys[] = {99, -1, 8, 2147483647};
        for (i32 key : bad_keys)
        {
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_get_at(nullptr, 5, key, 1.0, 0.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == expect_get_at, "traj_get_at(NULL steps, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_get_at(sp.p, 5, key, 1.0, 0.0, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == expect_get_at, "traj_get_at(NULL out, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_get_at(sp.p, -1, key, 1.0, 0.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == expect_get_at, "traj_get_at(count -1, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_interpolate_at(nullptr, 5, 1, key, 1.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == expect_interp, "traj_interpolate_at(NULL steps, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_interpolate_at(sp.p, 5, 1, key, 1.0, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == expect_interp, "traj_interpolate_at(NULL out, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_interpolate_at(sp.p, -2, 1, key, 1.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == expect_interp, "traj_interpolate_at(count -2, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_seq_get_at(nullptr, key, 1.0, 0.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_seq_get_at: NULL argument", "traj_seq_get_at(NULL seq, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_seq_get_at(q.s, key, 1.0, 0.0, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_seq_get_at: NULL argument", "traj_seq_get_at(NULL out, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_seq_interpolate_at(nullptr, 1, key, 1.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_seq_interpolate_at: NULL argument", "traj_seq_interpolate_at(NULL seq, key %d): \"%s\"", (int)key, er.message);
            er = junk_err();
            V3_CHECK_CTX(BCLIBCFFI_traj_seq_interpolate_at(q.s, 1, key, 1.0, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_seq_interpolate_at: NULL argument", "traj_seq_interpolate_at(NULL out, key %d): \"%s\"", (int)key, er.message);
        }
        // and the unknown key, with everything else valid, is the key's own message
        er = junk_err();
        V3_CHECK(BCLIBCFFI_traj_get_at(sp.p, 5, 99, 1.0, 0.0, &out, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && std::string(er.message) == "BCLIBCFFI_traj_get_at: unknown key");
    }

    // The documented invalidation of `traj_seq_data` (header: by `append`): once enough appends have forced a reallocation the
    // pointer read AGAIN is a different one, it addresses the whole sequence (count and contents bit-equal to what was
    // appended), and an earlier copy of the contents is still equal to its prefix. The old pointer is only compared as an
    // address and is never read through (it may be freed).
    static void case_data_pointer_realloc()
    {
        SeqH q;
        const int N = 5000; // (no std::vector over the ABI step type: a plain array, see Steps)
        Base *want = new Base[static_cast<size_t>(N)];
        i32 cnt = -1;
        std::uintptr_t prev = 0;
        int changes = 0;
        Base early[100];
        for (int i = 0; i < N; ++i)
        {
            const Base b = Cubic::at(0.0001 * i);
            q.append(b);
            want[i] = b;
            const Base *p = BCLIBCFFI_traj_seq_data(q.s, &cnt);
            V3_CHECK_CTX(cnt == i + 1 && p != nullptr, "after %d appends: count %d", i + 1, (int)cnt);
            const std::uintptr_t a = reinterpret_cast<std::uintptr_t>(p);
            if (i > 0 && a != prev)
                ++changes;
            prev = a;
            if (i == 99)
                std::memcpy(early, p, sizeof early);
            // the fresh pointer reads correctly at the moment it is obtained (checked at the growth points and the end)
            if ((i & (i + 1)) == 0 || i == N - 1)
                V3_CHECK_CTX(std::memcmp(p, want, sizeof(Base) * static_cast<size_t>(i + 1)) == 0, "after %d appends: the data differs from what was appended", i + 1);
        }
        V3_CHECK_CTX(changes >= 5, "the data pointer changed only %d times over %d appends: no reallocation observed", changes, N);
        // the final view: count, every step bit-equal, and the copy taken at 100 steps is the prefix
        const Base *p = BCLIBCFFI_traj_seq_data(q.s, &cnt);
        V3_CHECK(cnt == N && q.length() == N && p != nullptr);
        if (cnt == N && p != nullptr)
        {
            bool all = true;
            for (int i = 0; i < N; ++i)
                all = all && same_step(p[i], want[i]);
            V3_CHECK_CTX(all, "the final view differs from what was appended");
            V3_CHECK(std::memcmp(early, p, sizeof early) == 0);
            for (int i : {0, 99, 100, 2500, N - 1})
            {
                const Out g = h_get(q.s, i);
                V3_CHECK_CTX(g.rc == BCLIBCFFI_OK && same_bits(dv(g, 0), want[i].time), "traj_seq_get(%d)", i);
            }
        }
        delete[] want;
    }

#if defined(__linux__)
    // The peak resident set (VmHWM, kB) of this process, or -1; and a reset of it (clear_refs "5"), true if it worked.
    static long peak_rss_kb()
    {
        std::FILE *f = std::fopen("/proc/self/status", "r");
        if (f == nullptr)
            return -1;
        char line[256];
        long kb = -1;
        while (std::fgets(line, sizeof line, f) != nullptr)
            if (std::strncmp(line, "VmHWM:", 6) == 0)
            {
                kb = std::strtol(line + 6, nullptr, 10);
                break;
            }
        std::fclose(f);
        return kb;
    }
    static bool reset_peak_rss()
    {
        std::FILE *f = std::fopen("/proc/self/clear_refs", "w");
        if (f == nullptr)
            return false;
        const bool ok = std::fputs("5", f) >= 0;
        return (std::fclose(f) == 0) && ok;
    }
#endif

    // The "no dense copy" check beyond the operator new counter (which a malloc or an mmap would not move): the span and the
    // handle forms run on a 1.5 million step sequence (96 MB) and the peak resident set must not grow by anything near a
    // copy of it. Linux only (it reads and resets /proc/self/status VmHWM); skipped, with a note, where that is not possible.
    static void case_no_copy_rss()
    {
#if defined(__linux__)
        const long before0 = peak_rss_kb();
        if (before0 < 0 || !reset_peak_rss())
        {
            std::printf("    no-copy RSS check skipped (no /proc/self/clear_refs)\n");
            return;
        }
        const int N = 1500000;
        SeqH q;
        {
            Err er = junk_err();
            for (int i = 0; i < N; ++i)
            {
                const Base b = Cubic::at(1.0e-6 * i);
                if (BCLIBCFFI_traj_seq_append(q.s, &b, &er) != BCLIBCFFI_OK)
                {
                    V3_CHECK(false);
                    return;
                }
            }
        }
        i32 n = 0;
        const Base *data = BCLIBCFFI_traj_seq_data(q.s, &n);
        V3_CHECK(n == N && data != nullptr);
        if (n != N || data == nullptr)
            return;
        const double sz_kb = static_cast<double>(sizeof(Base)) * N / 1024.0;
        if (!reset_peak_rss()) // the build's own peak (the vector's growth) is behind us: measure from here
        {
            std::printf("    no-copy RSS check skipped (the peak could not be reset)\n");
            return;
        }
        const long base = peak_rss_kb();
        Canary<Base> c;
        Err er = junk_err();
        i32 bad = 0;
        for (int rep = 0; rep < 4; ++rep)
        {
            const double t = 0.3 + 0.1 * rep + 0.37e-6;
            bad += BCLIBCFFI_traj_get_at(data, n, BCLIBCFFI_INTERP_KEY_TIME, t, 0.0, &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_get_at(data, n, BCLIBCFFI_INTERP_KEY_POS_X, Cubic::x(t), t - 0.01, &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_get_at_slant_height(data, n, 0.05, Cubic::y(t) * std::cos(0.05) - Cubic::x(t) * std::sin(0.05), &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_interpolate_at(data, n, 1000000 + rep, BCLIBCFFI_INTERP_KEY_TIME, 1.0e-6 * (1000000 + rep) + 3.0e-7, &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_seq_get_at(q.s, BCLIBCFFI_INTERP_KEY_TIME, t, 0.0, &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_seq_get_at(q.s, BCLIBCFFI_INTERP_KEY_POS_X, Cubic::x(t), t - 0.01, &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_seq_get_at_slant_height(q.s, 0.05, Cubic::y(t) * std::cos(0.05) - Cubic::x(t) * std::sin(0.05), &c.v, &er) != BCLIBCFFI_OK;
            bad += BCLIBCFFI_traj_seq_interpolate_at(q.s, 1000000 + rep, BCLIBCFFI_INTERP_KEY_TIME, 1.0e-6 * (1000000 + rep) + 3.0e-7, &c.v, &er) != BCLIBCFFI_OK;
        }
        const long after = peak_rss_kb();
        V3_CHECK_CTX(bad == 0, "%d of the queries on the large sequence failed", (int)bad);
        V3_CHECK(base >= 0 && after >= 0);
        std::printf("    no-copy RSS: sequence %.0f kB, peak growth over the queries %ld kB\n", sz_kb, after - base);
        // a dense copy would add the whole size; allow a tenth of it (page-table, stack, stdio noise)
        V3_CHECK_CTX(after - base < static_cast<long>(sz_kb / 10.0), "the peak resident set grew by %ld kB over the queries on a %.0f kB sequence: a dense copy", after - base, sz_kb);
#else
        std::printf("    no-copy RSS check skipped (not Linux)\n");
#endif
    }

    static void case_null_and_err_null()
    {
        SeqH q;
        fill_liclose_to(q, 5);
        const Steps sp = q.copy();
        Base out;
        std::memset(&out, 0xCD, sizeof out);
        auto null_case = [&](const char *fn, i32 rc, const Err &er, bool untouched)
        {
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc, "%s with a NULL argument: rc %d", fn, (int)rc);
            V3_CHECK_CTX(std::string(er.message) == std::string("BCLIBCFFI_") + fn + ": NULL argument", "%s: message \"%s\"", fn, er.message);
            V3_CHECK(er.f64_0 == 0.0 && er.f64_1 == 0.0 && er.f64_2 == 0.0 && er.i32_0 == 0);
            V3_CHECK_CTX(untouched, "%s wrote an out-parameter on a NULL argument", fn);
        };
        auto out_untouched = [&]()
        {
            Base w;
            std::memset(&w, 0xCD, sizeof w);
            return std::memcmp(&w, &out, sizeof w) == 0;
        };
        Err er = junk_err();
        // create
        er = junk_err();
        i32 rc = BCLIBCFFI_traj_seq_create(nullptr, &er);
        null_case("traj_seq_create", rc, er, true);
        V3_CHECK(BCLIBCFFI_traj_seq_create(nullptr, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
        // append
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_append(nullptr, &out, &er);
        null_case("traj_seq_append", rc, er, true);
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_append(q.s, nullptr, &er);
        null_case("traj_seq_append", rc, er, true);
        V3_CHECK(q.length() == 5);
        // get
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get(nullptr, 0, &out, &er);
        null_case("traj_seq_get", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get(q.s, 0, nullptr, &er);
        null_case("traj_seq_get", rc, er, true);
        // get_at, slant, interpolate_at (handle)
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get_at(nullptr, 0, 1.0, 0.0, &out, &er);
        null_case("traj_seq_get_at", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get_at(q.s, 0, 1.0, 0.0, nullptr, &er);
        null_case("traj_seq_get_at", rc, er, true);
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get_at_slant_height(nullptr, 0.0, 1.0, &out, &er);
        null_case("traj_seq_get_at_slant_height", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get_at_slant_height(q.s, 0.0, 1.0, nullptr, &er);
        null_case("traj_seq_get_at_slant_height", rc, er, true);
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_interpolate_at(nullptr, 1, 0, 1.0, &out, &er);
        null_case("traj_seq_interpolate_at", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_interpolate_at(q.s, 1, 0, 1.0, nullptr, &er);
        null_case("traj_seq_interpolate_at", rc, er, true);
        // the NULL argument is reported before an unknown key
        er = junk_err();
        rc = BCLIBCFFI_traj_seq_get_at(nullptr, 99, 1.0, 0.0, &out, &er);
        null_case("traj_seq_get_at", rc, er, out_untouched());
        // span forms
        er = junk_err();
        rc = BCLIBCFFI_traj_get_at(nullptr, 5, 0, 1.0, 0.0, &out, &er);
        null_case("traj_get_at", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_get_at(sp.p, 5, 0, 1.0, 0.0, nullptr, &er);
        null_case("traj_get_at", rc, er, true);
        er = junk_err();
        rc = BCLIBCFFI_traj_get_at_slant_height(nullptr, 5, 0.0, 1.0, &out, &er);
        null_case("traj_get_at_slant_height", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_get_at_slant_height(sp.p, 5, 0.0, 1.0, nullptr, &er);
        null_case("traj_get_at_slant_height", rc, er, true);
        er = junk_err();
        rc = BCLIBCFFI_traj_interpolate_at(nullptr, 5, 1, 0, 1.0, &out, &er);
        null_case("traj_interpolate_at", rc, er, out_untouched());
        er = junk_err();
        rc = BCLIBCFFI_traj_interpolate_at(sp.p, 5, 1, 0, 1.0, nullptr, &er);
        null_case("traj_interpolate_at", rc, er, true);
        // a negative count is not a length (INVALID_ARGUMENT; the message of this case is not pinned)
        for (i32 cnt : {-1, -100, -2147483647 - 1})
        {
            er = junk_err();
            rc = BCLIBCFFI_traj_get_at(sp.p, cnt, 0, 1.0, 0.0, &out, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && out_untouched() && std::string(er.message).rfind("BCLIBCFFI_traj_get_at: ", 0) == 0, "count %d: rc %d \"%s\"", (int)cnt, (int)rc, er.message);
            er = junk_err();
            rc = BCLIBCFFI_traj_get_at_slant_height(sp.p, cnt, 0.0, 1.0, &out, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && out_untouched(), "slant count %d: rc %d", (int)cnt, (int)rc);
            er = junk_err();
            rc = BCLIBCFFI_traj_interpolate_at(sp.p, cnt, 1, 0, 1.0, &out, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && out_untouched(), "interpolate_at count %d: rc %d", (int)cnt, (int)rc);
        }

        // err == NULL: the status only, same value as with an err
        {
            Base o2;
            std::memset(&o2, 0xCD, sizeof o2);
            V3_CHECK(BCLIBCFFI_traj_seq_get(q.s, 99, &o2, nullptr) == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
            V3_CHECK(BCLIBCFFI_traj_seq_get(q.s, 1, &o2, nullptr) == BCLIBCFFI_OK && o2.time == 1.0);
            V3_CHECK(BCLIBCFFI_traj_seq_get_at(q.s, 2, 1.0e9, 0.0, &o2, nullptr) == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
            V3_CHECK(BCLIBCFFI_traj_seq_get_at(q.s, 2, 15.0, 0.0, &o2, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_traj_seq_get_at(q.s, 99, 15.0, 0.0, &o2, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_traj_seq_get_at_slant_height(q.s, 0.0, 1.0, &o2, nullptr) == BCLIBCFFI_ERR_DOMAIN);
            V3_CHECK(BCLIBCFFI_traj_seq_interpolate_at(q.s, 0, 0, 1.0, &o2, nullptr) == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
            V3_CHECK(BCLIBCFFI_traj_seq_interpolate_at(q.s, 2, 0, 1.5, &o2, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_traj_get_at(sp.p, 5, 2, 15.0, 0.0, &o2, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_traj_get_at(sp.p, 5, 2, 150.0, 0.0, &o2, nullptr) == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
            V3_CHECK(BCLIBCFFI_traj_get_at(nullptr, 5, 2, 15.0, 0.0, &o2, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_traj_get_at_slant_height(sp.p, 2, 0.0, 1.0, &o2, nullptr) == BCLIBCFFI_ERR_DOMAIN);
            V3_CHECK(BCLIBCFFI_traj_interpolate_at(sp.p, 5, 7, 0, 1.0, &o2, nullptr) == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
            V3_CHECK(BCLIBCFFI_traj_seq_append(nullptr, &o2, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_traj_seq_append(q.s, &o2, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(q.length() == 6);
            Seq *s2 = nullptr;
            V3_CHECK(BCLIBCFFI_traj_seq_create(&s2, nullptr) == BCLIBCFFI_OK && s2 != nullptr);
            BCLIBCFFI_traj_seq_destroy(s2);
        }
        // a failure leaves the bytes of a reused Error that the code does not use alone; the success clears all of it
        {
            Err e = junk_err();
            Base o2;
            const i32 bad = BCLIBCFFI_traj_seq_get(q.s, 9999, &o2, &e);
            V3_CHECK(bad == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
            Err j = junk_err();
            V3_CHECK(std::memcmp(&e.raw_data, &j.raw_data, sizeof e.raw_data) == 0 && std::memcmp(&e.full_data, &j.full_data, sizeof e.full_data) == 0);
            V3_CHECK(e.reserved0 == 0 && e.reserved1 == 0 && e.i32_0 == 0);
            const i32 good = BCLIBCFFI_traj_seq_get(q.s, 0, &o2, &e);
            V3_CHECK(good == BCLIBCFFI_OK);
            Err z = zero_err();
            V3_CHECK(std::memcmp(&e, &z, sizeof e) == 0);
        }
    }

    // ============================================================================================================
    // golden: the phase 0 goldens recorded at 57bc92f
    // ============================================================================================================
    struct Hasher
    {
        unsigned long long h = 1469598103934665603ull;
        void bytes(const void *p, size_t n)
        {
            const unsigned char *c = static_cast<const unsigned char *>(p);
            for (size_t i = 0; i < n; ++i)
            {
                h ^= c[i];
                h *= 1099511628211ull;
            }
        }
        void i32v(i32 v) { bytes(&v, sizeof v); }
        // every NaN is hashed as the positive quiet NaN (the sign and payload of a NaN depend on the CPU: 0.0/0.0 is -nan on x86)
        void dbl(double v)
        {
            if (v != v)
                v = std::numeric_limits<double>::quiet_NaN();
            bytes(&v, sizeof v);
        }
    };
    static unsigned long long fnv_bytes(const void *p, size_t n)
    {
        Hasher h;
        h.bytes(p, n);
        return h.h;
    }

    struct Collector
    {
        std::vector<std::string> ids;
        std::vector<unsigned long long> hs;
        std::vector<std::string> rcs;                      // the status of every query of the group, one digit each
        std::vector<std::vector<std::vector<double>>> oks; // the (first two) successful results of the group
        Hasher cur;
        void group(const std::string &id)
        {
            if (ids.empty() || ids.back() != id)
            {
                ids.push_back(id);
                hs.push_back(0);
                rcs.push_back(std::string());
                oks.push_back(std::vector<std::vector<double>>());
                cur = Hasher();
            }
        }
        void seal() { hs.back() = cur.h; }
        void note(i32 rc, const double *d, int nd)
        {
            rcs.back() += (rc >= 0 && rc <= 9) ? static_cast<char>('0' + rc) : '#';
            if (rc == BCLIBCFFI_OK && oks.back().size() < 2)
                oks.back().push_back(std::vector<double>(d, d + nd));
        }
        // the result the coarse goldens keep: result 1 of the group, result 0 when there is a single successful result
        const std::vector<double> &pick(size_t g) const
        {
            static const std::vector<double> none;
            const std::vector<std::vector<double>> &o = oks[g];
            return o.size() > 1 ? o[1] : (o.empty() ? none : o[0]);
        }
        // one query result (BaseTrajData out): int32 rc, then the 8 doubles or the message, a NUL and the payload
        void base(i32 rc, const Err &er, const Base &o)
        {
            cur.i32v(rc);
            if (rc == BCLIBCFFI_OK)
            {
                double d[8];
                std::memcpy(d, &o, sizeof d);
                for (int i = 0; i < 8; ++i)
                    cur.dbl(d[i]);
                note(rc, d, 8);
            }
            else
            {
                cur.bytes(er.message, bounded_len(er.message, sizeof er.message));
                const char nul = 0;
                cur.bytes(&nul, 1);
                cur.dbl(er.f64_0);
                cur.dbl(er.f64_1);
                cur.dbl(er.f64_2);
                note(rc, nullptr, 0);
            }
            seal();
        }
        void traj(i32 rc, const Err &er, const Traj &o)
        {
            cur.i32v(rc);
            if (rc == BCLIBCFFI_OK)
            {
                double d[15];
                std::memcpy(d, &o, sizeof d);
                for (int i = 0; i < 15; ++i)
                    cur.dbl(d[i]); // NaN-canonical (the key 11 interpolation of the golden produces NaN fields)
                cur.i32v(o.flag);
                note(rc, d, 15);
            }
            else
            {
                cur.bytes(er.message, bounded_len(er.message, sizeof er.message));
                const char nul = 0;
                cur.bytes(&nul, 1);
                cur.dbl(er.f64_0);
                cur.dbl(er.f64_1);
                cur.dbl(er.f64_2);
                note(rc, nullptr, 0);
            }
            seal();
        }
    };

    // The shots of the baseline driver (golden.cpp `make`), written again.
    struct GoldTables
    {
        std::vector<DragPoint> g7s, min2;
        GoldTables()
        {
            const DragPoint a[] = {{0.0, 0.1198}, {0.5, 0.1197}, {0.8, 0.1202}, {0.9, 0.1235}, {1.0, 0.3803}, {1.1, 0.3902}, {1.2, 0.3814}, {1.5, 0.3392}, {2.0, 0.2905}, {3.0, 0.2276}, {4.0, 0.1822}};
            g7s.assign(a, a + sizeof a / sizeof a[0]);
            const DragPoint b[] = {{0.0, 0.30}, {5.0, 0.30}};
            min2.assign(b, b + 2);
        }
    };
    static ShotSpec gold_shot(int p, double look_deg, double cant_deg)
    {
        static const GoldTables tabs;
        ShotSpec sp;
        Shot &s = sp.s;
        s.bc = 0.243;
        s.weight_grain = 175;
        s.diameter_inch = 0.308;
        s.length_inch = 1.26;
        s.muzzle_velocity_fps = 2700;
        s.sight_height_ft = 0.15;
        s.twist_inch = 10;
        s.temp_c = 15;
        s.pressure_hpa = 1013.25;
        s.humidity = 0;
        s.latitude_deg = nan_();
        s.azimuth_deg = nan_();
        sp.set_table(g7_table());
        switch (p)
        {
        case 1:
            s.bc = 0.45; s.weight_grain = 300; s.diameter_inch = 0.338; s.length_inch = 1.7; s.sight_height_ft = 0.1667; s.twist_inch = 9.5;
            sp.set_table(g1_table());
            break;
        case 2:
            s.bc = 0.25; s.weight_grain = 55; s.diameter_inch = 0.224; s.length_inch = 0.75; s.muzzle_velocity_fps = 3200; s.twist_inch = 7;
            sp.set_table(g1_table());
            break;
        case 3:
            s.bc = 0.3; s.muzzle_velocity_fps = 2500;
            sp.set_table(tabs.min2);
            break;
        case 4: s.pressure_hpa = 0; break;
        case 5: sp.set_winds(std::vector<BCLIBCFFI_Wind>(1, make_wind(5, 180, 3000))); break;
        case 6:
        {
            s.temp_c = 30; s.altitude_ft = 3000; s.humidity = 0.5; s.pressure_hpa = 900; s.latitude_deg = 45; s.azimuth_deg = 90; s.twist_inch = 12;
            std::vector<BCLIBCFFI_Wind> w;
            w.push_back(make_wind(3, 45, 200));
            w.push_back(make_wind(6, 100, 600));
            w.push_back(make_wind(2, 270, 3000));
            sp.set_winds(w);
            break;
        }
        case 7:
            s.bc = 0.15; s.weight_grain = 230; s.diameter_inch = 0.452; s.length_inch = 0.68; s.muzzle_velocity_fps = 850; s.sight_height_ft = 0.1; s.twist_inch = 16;
            sp.set_table(g1_table());
            break;
        case 8:
            sp.set_winds(std::vector<BCLIBCFFI_Wind>(1, make_wind(8, 90, 3000)));
            sp.set_table(tabs.g7s);
            s.bc = 0.3;
            break;
        default: break;
        }
        s.look_angle_rad = look_deg * kPi / 180;
        s.cant_angle_rad = cant_deg * kPi / 180;
        s.barrel_elevation_rad = s.look_angle_rad + 0.02;
        s.barrel_azimuth_rad = 0.0;
        sp.cfg.cStepMultiplier = 1.0;
        sp.cfg.cZeroFindingAccuracy = 5e-6;
        sp.cfg.cMinimumVelocity = 50.0;
        sp.cfg.cMaximumDrop = -15000.0;
        sp.cfg.cMaxIterations = 40;
        sp.cfg.cGravityConstant = -32.17405;
        sp.cfg.cMinimumAltitude = -1500.0;
        char nm[64];
        std::snprintf(nm, sizeof nm, "gold%d", p);
        sp.name = nm;
        return sp;
    }

    struct Req
    {
        double range, step, time_step;
        i32 flags;
    };
    static const Req kReqs[3] = {
        {1500.0, 300.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE | BCLIBCFFI_TRAJ_FLAG_ZERO | BCLIBCFFI_TRAJ_FLAG_APEX | BCLIBCFFI_TRAJ_FLAG_MACH},
        {3000.0, 300.0, 0.25, BCLIBCFFI_TRAJ_FLAG_RANGE | BCLIBCFFI_TRAJ_FLAG_MRT},
        {90.0, 10.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE},
    };

    // Integrate a request with a sequence; returns false when the call failed.
    static bool integrate_req(Abi &a, int req, Seq *q, const Traj **recs, i32 *count)
    {
        i32 reason = -1;
        Err er = junk_err();
        const i32 rc = BCLIBCFFI_engine_integrate(a.e, kReqs[req].range, kReqs[req].step, kReqs[req].time_step, kReqs[req].flags, q, recs, count, &reason, &er);
        return rc == BCLIBCFFI_OK;
    }

    static const char *const kReqName[3] = {"rng", "time", "short"};
    static const char *const kProfName[9] = {"g7_308", "g1_338", "g1_224", "min2_308", "vacuum_308", "wind_tail_308", "wind_multi_hot_coriolis", "pistol_g1", "g7_308_cross"};

    // the dense queries of the baseline driver over one stream, in its order (golden.cpp do_traj_dense), hashed per group
    static void gold_queries(Collector &col, const Seq *seq, const Steps &st, double look_deg, const Traj *recs, i32 nrec)
    {
        const i32 dn = st.n;
        const Base *dense = st.p;
        const i32 ks[4] = {1, dn / 3, dn / 2, dn - 2};
        for (int k = 0; k < 4; ++k)
        {
            i32 i = ks[k];
            if (i < 1) i = 1;
            if (i > dn - 2) i = dn - 2;
            for (i32 key = 0; key < 8; ++key)
            {
                const double v0 = field(dense[i], key), v1 = field(dense[i + 1], key);
                const double vals[4] = {v0, 0.5 * (v0 + v1), v0 + (v1 - v0) / 3.0, v1};
                col.group(fmt("get_at i=%d key=%s", (int)i, kKeyName[key]));
                for (int vi = 0; vi < 4; ++vi)
                {
                    Canary<Base> c;
                    Err er = junk_err();
                    const i32 rc = BCLIBCFFI_traj_seq_get_at(seq, key, vals[vi], 0.0, &c.v, &er);
                    col.base(rc, er, c.v);
                }
            }
        }
        const double outv[4] = {-1.0, dense[dn - 1].time + 10.0, 0.0, dense[dn / 2].time};
        for (int vi = 0; vi < 4; ++vi)
        {
            col.group(fmt("get_at time out%d", vi));
            Canary<Base> c;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_traj_seq_get_at(seq, 0, outv[vi], 0.0, &c.v, &er);
            col.base(rc, er, c.v);
        }
        for (int vi = 0; vi < 3; ++vi)
        {
            col.group(fmt("get_at px start_from_time%d", vi));
            Canary<Base> c;
            Err er = junk_err();
            const double target = dense[dn / 2].px;
            const i32 rc = BCLIBCFFI_traj_seq_get_at(seq, 2, target * (0.9 + 0.1 * vi), dense[dn / 4].time * vi, &c.v, &er);
            col.base(rc, er, c.v);
        }
        const double la = look_deg * kPi / 180;
        const double sh[6] = {-2.0, -0.5, 0.0, 0.3, 1.0, 5.0};
        for (int vi = 0; vi < 6; ++vi)
        {
            col.group("slant");
            Canary<Base> c;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_traj_seq_get_at_slant_height(seq, la, sh[vi], &c.v, &er);
            col.base(rc, er, c.v);
        }
        for (int k = 0; k < 4; ++k)
        {
            i32 i = ks[k];
            if (i < 1) i = 1;
            if (i > dn - 2) i = dn - 2;
            for (i32 key = 0; key < 8; ++key)
            {
                const double v = 0.5 * (field(dense[i], key) + field(dense[i + 1], key));
                {
                    col.group(fmt("btinterp i=%d key=%s", (int)i, kKeyName[key]));
                    Canary<Base> c;
                    Err er = junk_err();
                    const i32 rc = BCLIBCFFI_base_traj_interpolate(key, v, &dense[i - 1], &dense[i], &dense[i + 1], &c.v, &er);
                    col.base(rc, er, c.v);
                }
                {
                    col.group(fmt("btinterp_at i=%d key=%s", (int)i, kKeyName[key]));
                    Canary<Base> c;
                    Err er = junk_err();
                    const i32 rc = BCLIBCFFI_traj_interpolate_at(dense, dn, i, key, v, &c.v, &er);
                    col.base(rc, er, c.v);
                }
                {
                    col.group(fmt("btinterp_at_neg i=%d key=%s", (int)(i - dn), kKeyName[key]));
                    Canary<Base> c;
                    Err er = junk_err();
                    const i32 rc = BCLIBCFFI_traj_seq_interpolate_at(seq, i - dn, key, v, &c.v, &er);
                    col.base(rc, er, c.v);
                }
            }
        }
        const i32 oob[4] = {0, dn - 1, dn, -dn - 1};
        for (int g = 0; g < 4; ++g)
        {
            col.group(fmt("btinterp_at_oob idx=%d", (int)oob[g]));
            Canary<Base> c;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_traj_interpolate_at(dense, dn, oob[g], 0, dense[dn / 2].time, &c.v, &er);
            col.base(rc, er, c.v);
        }
        // interpolate_trajectory_data over the filter rows (all keys, both methods); the rows come from the same integration
        if (nrec >= 3)
            for (i32 key = 0; key < 16; ++key)
                for (i32 meth = 0; meth < 2; ++meth)
                {
                    double r0[15], r1[15];
                    std::memcpy(r0, &recs[0], sizeof r0);
                    std::memcpy(r1, &recs[1], sizeof r1);
                    double v = 0.5 * (r0[key == 15 ? 0 : key] + r1[key == 15 ? 0 : key]);
                    if (key == 15)
                        v = 0.0;
                    col.group(fmt("itd key=%d meth=%d", (int)key, (int)meth));
                    Traj o;
                    std::memset(&o, 0, sizeof o);
                    Err er = junk_err();
                    const i32 rc = BCLIBCFFI_interpolate_trajectory_data(key, v, &recs[0], &recs[1], &recs[2], 8, meth, &o, &er);
                    col.traj(rc, er, o);
                }
    }

    // ---- what the goldens can say on which machine ---------------------------------------------------------------
    // The goldens are hashes of bit patterns recorded on x86_64 Linux/glibc (gcc, SSE2 arithmetic without FMA, the library built with
    // -ffp-contract=off). A whole integration is not bit-portable: a libm that rounds exp/pow/sin differently (macOS, MSVC/UCRT,
    // musl), fused multiply-add (arm64 compilers contract by default, x86_64 with -mfma / -march=native) or another evaluation order
    // moves the last bits, and the adaptive integrators amplify that into different step sequences. So:
    //   - the bit-exact hash comparison is asserted only where the recording class is reproduced (kBitExactClass: x86_64, not MSVC,
    //     glibc, no FMA target feature); BCLIBC_GOLDEN_BITEXACT=1 / 0 in the environment forces it on / off (e.g. aarch64 Linux CI);
    //   - on every platform the coarse value set of the same goldens is compared within a tolerance (below): the structure (row and
    //     step counts, query ids and statuses, in order) exactly, the values within kGoldRel / kGoldAbs.
    // The hash mismatches of a platform outside the class are only counted and printed (information for the CI log).
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(_MSC_VER) && defined(__GLIBC__) && !defined(__FP_FAST_FMA)
    constexpr bool kBitExactClass = true;
#else
    constexpr bool kBitExactClass = false;
#endif
    static bool golden_bit_exact()
    {
#if defined(_MSC_VER)
        return kBitExactClass;
#else
        const char *e = std::getenv("BCLIBC_GOLDEN_BITEXACT");
        if (e && e[0] == '1')
            return true;
        if (e && e[0] == '0')
            return false;
        return kBitExactClass;
#endif
    }
    // The tolerance: |a - b| <= kGoldAbs + kGoldRel * max(|a|, |b|); two NaN are equal. The goldens keep 9 significant digits.
    // Chosen from the spread of the same goldens under -mfma -ffp-contract=fast on x86_64 (1762 of 1782 streams and 1674 of 2064
    // query groups then differ in the bits, none by more than 1e-7), with a margin of three orders of magnitude for a different
    // libm or step-count flips of the adaptive methods, and far below what a change of the model or of a formula does.
    constexpr double kGoldRel = 1e-4;
    constexpr double kGoldAbs = 1e-6;
    static bool gold_close(double a, double b)
    {
        if (a != a || b != b)
            return (a != a) && (b != b);
        const double m = std::fabs(a) > std::fabs(b) ? std::fabs(a) : std::fabs(b);
        return std::fabs(a - b) <= kGoldAbs + kGoldRel * m;
    }
    // compare n doubles; on the first difference: the index and both values
    static bool gold_close_vec(const double *a, const double *g, int n, int *where)
    {
        for (int i = 0; i < n; ++i)
            if (!gold_close(a[i], g[i]))
            {
                *where = i;
                return false;
            }
        return true;
    }

    static void suite_golden()
    {
        // 1. the dense stream of every request (594 shots x 3 requests): the FNV-1a of the stream bytes and the step count (bit
        //    exact, only where the platform class matches) and the coarse values of the same request (every platform)
        const bool exact = golden_bit_exact();
        std::printf("    golden: platform class %s, bit-exact hash check %s\n", kBitExactClass ? "x86_64 glibc, no FMA" : "other", exact ? "ON" : "off (coarse tolerance check only)");
        static_assert(sizeof kGoldDense / sizeof kGoldDense[0] == sizeof kGoldRows / sizeof kGoldRows[0], "one coarse row per dense stream");
        const size_t n_dense = sizeof kGoldDense / sizeof kGoldDense[0];
        size_t bad = 0, cbad = 0, hash_diff = 0;
        int last_prof = -1, last_method = -1;
        std::unique_ptr<Pair> pair;
        for (size_t gi = 0; gi < n_dense; ++gi)
        {
            const GoldDense &g = kGoldDense[gi];
            const GoldRow &gr = kGoldRows[gi];
            if (g.prof != last_prof || g.method != last_method)
            {
                pair.reset(new Pair(gold_shot(g.prof, 0.0, 0.0), kAllMethods[g.method], false));
                last_prof = g.prof;
                last_method = g.method;
            }
            // Cash-Karp (method 3) on the multi-segment wind profile: the 57bc92f goldens were recorded when Cash-Karp let a step
            // straddle a wind-segment boundary (carrying the wind of the segment it started in across the boundary: a crosswind error
            // of ~1 ft at 1000 m, the finding "rkck-wind-segments" of tests/convergence/README.md). It now limits its step at the
            // boundary like Dormand-Prince and Tsitouras, so its dense stream (more, shorter steps there) and last rows differ from
            // those goldens by design; tests/test_adaptive_endings.cpp holds the replacement check (windage within 0.5 inch of a
            // fine RK4).
            if (g.method == 3 && g.prof == 6)
                continue;
            ShotSpec sp = gold_shot(g.prof, g.look_deg, g.cant_deg);
            pair->spec = sp;
            Err er = junk_err();
            const i32 rc = BCLIBCFFI_engine_set_shot(pair->abi.e, &pair->spec.shot(), &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_OK, "gold set_shot: rc %d: %s", (int)rc, er.message);
            SeqH q;
            const Traj *recs = nullptr;
            i32 count = 0;
            const bool ok = integrate_req(pair->abi, g.req, q.s, &recs, &count);
            i32 n = 0;
            const Base *d = BCLIBCFFI_traj_seq_data(q.s, &n);
            const unsigned long long h = fnv_bytes(d, static_cast<size_t>(n) * sizeof(Base));
            const bool same = ok && n == g.dn && h == g.hash;
            if (!same)
            {
                ++hash_diff;
                if (exact)
                {
                    ++bad;
                    if (bad <= 12)
                        std::fprintf(stderr, "GOLDEN dense stream differs: %s m%d L%d C%d %s: ok %d dn %d (golden %d) hash %016llx (golden %016llx)\n", kProfName[g.prof], g.method, g.look_deg, g.cant_deg, kReqName[g.req], (int)ok, (int)n, g.dn, h, g.hash);
                }
            }
            // coarse: the step count (exact for the fixed-step methods 0..2, +-2 for the adaptive ones), the row count, the last row
            const int dn_slack = g.method >= 3 ? 2 : 0;
            bool cok = ok && n >= g.dn - dn_slack && n <= g.dn + dn_slack && count == gr.n;
            int where = -1;
            if (cok)
            {
                double row[15];
                std::memcpy(row, &recs[count - 1], sizeof row);
                static const int cols[6] = {0, 1, 2, 4, 7, 13};
                double mine[6];
                for (int k = 0; k < 6; ++k)
                    mine[k] = row[cols[k]];
                cok = gold_close_vec(mine, gr.v, 6, &where);
                if (!cok && ++cbad <= 12)
                    std::fprintf(stderr, "GOLDEN coarse row differs: %s m%d L%d C%d %s: last row value %d (time distance velocity height windage energy) %.17g, golden %.9g\n", kProfName[g.prof], g.method, g.look_deg, g.cant_deg, kReqName[g.req], where, mine[where], gr.v[where]);
                continue; // (the structure matched: a difference in the values was reported above)
            }
            if (++cbad <= 12)
                std::fprintf(stderr, "GOLDEN coarse structure differs: %s m%d L%d C%d %s: ok %d dn %d (golden %d) rows %d (golden %d)\n", kProfName[g.prof], g.method, g.look_deg, g.cant_deg, kReqName[g.req], (int)ok, (int)n, g.dn, (int)count, gr.n);
        }
        V3_CHECK_CTX(cbad == 0, "%zu of %zu dense streams differ from the 57bc92f goldens beyond the tolerance (rel %g, abs %g)", cbad, n_dense, kGoldRel, kGoldAbs);
        V3_CHECK_CTX(bad == 0, "%zu of %zu dense streams differ bit for bit from the 57bc92f goldens", bad, n_dense);
        std::printf("    golden dense streams: %zu compared, %zu differ beyond the tolerance, %zu differ in the bits%s\n", n_dense, cbad, hash_diff, exact ? "" : " (informational here)");

        // 2. the answers of the dense queries on 12 streams
        size_t qbad = 0, qn = 0, qhash = 0, qcoarse = 0;
        const size_t n_combo = sizeof kGoldCombos / sizeof kGoldCombos[0];
        for (size_t ci = 0; ci < n_combo; ++ci)
        {
            const GoldCombo &gc = kGoldCombos[ci];
            if (gc.method == 3 && gc.prof == 6)
                continue; // Cash-Karp on the multi-segment wind profile: see the comment in the dense stream loop above
            Pair p(gold_shot(gc.prof, gc.look_deg, gc.cant_deg), kAllMethods[gc.method]);
            SeqH q;
            const Traj *recs = nullptr;
            i32 count = 0;
            V3_CHECK(integrate_req(p.abi, 0, q.s, &recs, &count));
            const Steps st = q.copy();
            V3_CHECK(st.n >= 5);
            if (st.n < 5)
                continue;
            Collector col;
            gold_queries(col, q.s, st, static_cast<double>(gc.look_deg), recs, count);
            const std::string tag = fmt("%s m%d L%d C%d", kProfName[gc.prof], gc.method, gc.look_deg, gc.cant_deg);
            V3_CHECK_CTX(static_cast<int>(col.ids.size()) == gc.count, "%s: %zu query groups, the golden has %d", tag.c_str(), col.ids.size(), gc.count);
            const size_t m = col.ids.size() < static_cast<size_t>(gc.count) ? col.ids.size() : static_cast<size_t>(gc.count);
            size_t here = 0, here_hash = 0;
            for (size_t i = 0; i < m; ++i)
            {
                const GoldQuery &g = kGoldQueries[gc.first + static_cast<int>(i)];
                ++qn;
                const bool hash_same = col.ids[i] == g.id && col.hs[i] == g.hash;
                if (!hash_same)
                {
                    ++qhash;
                    if (exact)
                    {
                        ++qbad;
                        if (++here_hash <= 6)
                            std::fprintf(stderr, "GOLDEN query differs: %s [%s] (golden id [%s]) hash %016llx (golden %016llx)\n", tag.c_str(), col.ids[i].c_str(), g.id, col.hs[i], g.hash);
                    }
                }
                // coarse: the id and the statuses of the group exactly, the picked successful result within the tolerance
                const std::vector<double> &pk = col.pick(i);
                const bool noise = g.rcs[0] == '*'; // conditioned by rounding noise (a key value of 1e-17): only the id is compared
                bool cok = col.ids[i] == g.id && (noise || (col.rcs[i] == g.rcs && static_cast<int>(pk.size()) == g.nv));
                int where = -1;
                if (cok && !noise && g.nv > 0)
                    cok = gold_close_vec(pk.data(), kGoldQVals + g.voff, g.nv, &where);
                if (!cok)
                {
                    ++qcoarse;
                    if (++here <= 6)
                    {
                        if (where >= 0)
                            std::fprintf(stderr, "GOLDEN coarse query differs: %s [%s] value %d: %.17g, golden %.9g\n", tag.c_str(), col.ids[i].c_str(), where, pk[static_cast<size_t>(where)], kGoldQVals[g.voff + where]);
                        else
                            std::fprintf(stderr, "GOLDEN coarse query structure differs: %s [%s] (golden id [%s]) statuses %s (golden %s) picked values %zu (golden %d)\n", tag.c_str(), col.ids[i].c_str(), g.id, col.rcs[i].c_str(), g.rcs, pk.size(), g.nv);
                    }
                }
            }
        }
        V3_CHECK_CTX(qcoarse == 0, "%zu of %zu dense query groups differ from the 57bc92f goldens beyond the tolerance (rel %g, abs %g)", qcoarse, qn, kGoldRel, kGoldAbs);
        V3_CHECK_CTX(qbad == 0, "%zu of %zu dense query groups differ bit for bit from the 57bc92f goldens", qbad, qn);
        std::printf("    golden query groups: %zu compared, %zu differ beyond the tolerance, %zu differ in the bits%s\n", qn, qcoarse, qhash, exact ? "" : " (informational here)");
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
        std::printf("  %-30s %7.1f s  %s\n", name, secs(t0), ::v3t::g_failures == before ? "ok" : "FAILED");       \
        std::fflush(stdout);                                                                                      \
    } while (0)

    static int run_suites(const char *which)
    {
        const bool all = std::strcmp(which, "all") == 0;
        if (all || std::strcmp(which, "cases") == 0)
        {
            V3_RUN("sequence basics", case_basic);
            V3_RUN("status codes and payloads", case_status_codes);
            V3_RUN("start_from_time", case_start_from_time);
            V3_RUN("hermite step convention", case_hermite);
            V3_RUN("span forms copy nothing", case_no_copy);
            V3_RUN("NULL and err == NULL", case_null_and_err_null);
            V3_RUN("exact-match epsilon", case_exact_epsilon);
            V3_RUN("start-step exact match", case_start_step_exact);
            V3_RUN("target index upper clamp", case_target_upper_clamp);
            V3_RUN("slant ox0 == ox2", case_slant_equal_ends);
            V3_RUN("NaN value", case_nan_value);
            V3_RUN("NULL before key", case_null_before_key);
            V3_RUN("data pointer reallocation", case_data_pointer_realloc);
            V3_RUN("no copy: peak RSS", case_no_copy_rss);
        }
        if (all || std::strcmp(which, "dense") == 0)
        {
            V3_RUN("integrate into a TrajSeq", suite_dense);
            V3_RUN("integrate failures", case_dense_failures);
        }
        if (all || std::strcmp(which, "golden") == 0)
            V3_RUN("golden 57bc92f", suite_golden);
        return finish("test_ffi_traj_seq");
    }
} // namespace v3t

int main(int argc, char **argv)
{
    if (argc > 2)
        v3t::g_only = argv[2];
    return v3t::run_suites(argc > 1 ? argv[1] : "all");
}
