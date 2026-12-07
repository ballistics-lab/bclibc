// ABI v3 error contract (plan 4.3 `test_ffi_errors.cpp`, roadmap phase 3). Red until the engine layer lands.
//
//   1. Error.message is the core's what() VERBATIM (kind prefixes "Value error (" / "Runtime error (" included), compared
//      with the direct-core path of the shared harness and with the literal texts of the core.
//   2. Every core Error::Kind has its status (all 9). The kinds a phase 3 operation can produce are forced through the ABI
//      and observed; the others (Domain, OutOfRange, Runtime) are reachable only through the dense/helper entry points of
//      phase 4 (or not at all): the sequence and helper entry points force Domain and OutOfBounds end to end here; the mapping of
//      every kind is also checked against the plan's table.
//   3. The payload fields of out-of-range, zero-finding and interception errors, bit for bit against the core's.
//   4. No entry point returns 5 (the v2 GENERIC slot), whatever the failure.
//   5. NULL arguments and err == NULL.
//   6. A ZeroFindingError text longer than 255 bytes is cut by the core payload (it cannot overrun the 256-byte buffer) and no
//      ZERO_FINDING message of the ABI exceeds it.
//
// usage: test_ffi_errors
#include "ffi_v3_harness.hpp"

// The library's own core Error -> BCLIBCFFI_Error mapping (src/ffi, not installed): the tests below call the real function.
#include "bclibc_ffi_v3_detail.hpp"

namespace v3t
{
    static const char *const kGravityText =
        "Value error (gravity_constant must be negative and finite, in ft/s^2 with the y axis up, e.g. -32.17404855643044; got "
        "zero, a positive value, NaN or infinity).";

    static bool code_is_valid(i32 rc)
    {
        // 0 and 1..4, 6..10; 5 is reserved
        return rc >= 0 && rc <= 10 && rc != 5;
    }

    // Every status seen from any failing call below goes through here (the "no 5" check and the kinds seen).
    static int g_seen[16];
    static void seen(const Out &o)
    {
        V3_CHECK_CTX(code_is_valid(o.rc), "status %d is not a v3 status (5 is reserved)", (int)o.rc);
        V3_CHECK(o.code == o.rc);
        if (o.rc >= 0 && o.rc < 16)
            ++g_seen[o.rc];
    }

    static Out run12(Pair &p, int which)
    {
        // The twelve operations on a shot, each after a fresh set_shot; `which` selects one.
        p.reshot();
        switch (which)
        {
        case 0: return abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
        case 1: return abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_TIME, 0.5);
        case 2: return abi_find_apex(p.abi);
        case 3: return abi_error_at_distance(p.abi, 0.02, 300.0 * kFt, 0.0, false);
        case 4: return abi_init_zero(p.abi, 300.0 * kFt);
        case 5: return abi_find_max_range(p.abi, 0.0, 90.0);
        case 6: return abi_angle_op(p.abi, kZeroAngleFallback, 300.0 * kFt);
        case 7: return abi_angle_op(p.abi, kZeroAngleNewton, 300.0 * kFt);
        case 8: return abi_angle_op(p.abi, kFindZeroAngleLofted, 300.0 * kFt);
        case 9: return abi_point_op(p.abi, 0, 300.0 * kFt);
        case 10: return abi_point_op(p.abi, 2, 300.0 * kFt);
        default: return abi_range_for_angle(p.abi, 0.02);
        }
    }
    static Out run12_core(Pair &p, int which)
    {
        Ora &c = *p.ora;
        switch (which)
        {
        case 0: return ora_integrate(c, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
        case 1: return ora_integrate_at(c, BCLIBCFFI_INTERP_KEY_TIME, 0.5);
        case 2: return ora_find_apex(c);
        case 3: return ora_error_at_distance(c, 0.02, 300.0 * kFt, 0.0, false);
        case 4: return ora_init_zero(c, 300.0 * kFt);
        case 5: return ora_find_max_range(c, 0.0, 90.0);
        case 6: return ora_angle_op(c, kZeroAngleFallback, 300.0 * kFt);
        case 7: return ora_angle_op(c, kZeroAngleNewton, 300.0 * kFt);
        case 8: return ora_angle_op(c, kFindZeroAngleLofted, 300.0 * kFt);
        case 9: return ora_point_op(c, 0, 300.0 * kFt);
        case 10: return ora_point_op(c, 2, 300.0 * kFt);
        default: return ora_range_for_angle(c, 0.02);
        }
    }
    static const char *const kOpNames[12] = {"integrate", "integrate_at", "find_apex", "error_at_distance", "init_zero_calculation", "find_max_range",
                                             "zero_angle_with_fallback", "zero_angle", "find_zero_angle(lofted)", "zero_point_with_fallback",
                                             "find_zero_point(lofted)", "range_for_angle"};

    // ----------------------------------------------------------------------------------------------------------------
    // 1 + 2 + 3: messages verbatim, kinds, payloads, forced through the ABI
    // ----------------------------------------------------------------------------------------------------------------
    static void test_messages_and_kinds()
    {
        // ---- InvalidArgument (7): the gravity text, from every operation ----
        for (int mi = 0; mi < kNumMethods; mi += 2)
        {
            ShotSpec spec = base_shot("gravity");
            spec.cfg.cGravityConstant = 0.0;
            Pair p(spec, kAllMethods[mi]);
            for (int op = 0; op < 12; ++op)
            {
                const Out a = run12(p, op);
                const Out c = run12_core(p, op);
                compare(a, c, p.tag(kOpNames[op]));
                seen(a);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && a.msg == kGravityText, "%s: rc %d \"%s\"", p.tag(kOpNames[op]).c_str(), (int)a.rc, a.msg.c_str());
                V3_CHECK(std::strncmp(a.msg.c_str(), "Value error (", 13) == 0);
            }
        }
        // find_apex of a shot with no elevation: "Value error (Barrel elevation must be greater than 0 to find apex)."
        {
            ShotSpec spec = base_shot("no_elevation");
            spec.s.barrel_elevation_rad = 0.0;
            for (int mi = 0; mi < kNumMethods; ++mi)
            {
                Pair p(spec, kAllMethods[mi]);
                const Out a = abi_find_apex(p.abi);
                compare(a, ora_find_apex(*p.ora), p.tag("find_apex(0 elevation)"));
                seen(a);
                V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && a.msg == "Value error (Barrel elevation must be greater than 0 to find apex).", "rc %d \"%s\"", (int)a.rc,
                             a.msg.c_str());
            }
        }
        // ---- SolverRuntime (1): "Runtime error (...)" and the non-finite text ----
        {
            ShotSpec spec = base_shot("no_apex");
            spec.s.calc_step = 1e9; // a step so long that no apex is flagged
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            const Out a = abi_find_apex(p.abi);
            compare(a, ora_find_apex(*p.ora), p.tag("find_apex(huge step)"));
            seen(a);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME && a.msg == "Runtime error (No apex flagged in trajectory data)", "rc %d \"%s\"", (int)a.rc, a.msg.c_str());
            V3_CHECK(std::strncmp(a.msg.c_str(), "Runtime error (", 15) == 0);
        }
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            ShotSpec spec = base_shot("nan_bc");
            spec.s.bc = 0.0; // 0 / 0 in the drag: a non-finite state
            Pair p(spec, kAllMethods[mi]);
            const Out a = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            compare(a, ora_integrate(*p.ora, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), p.tag("integrate(bc 0)"));
            seen(a);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME &&
                             a.msg == "Non-finite integration state (NaN or Inf in position or velocity): check the shot, atmosphere and configuration inputs",
                         "rc %d \"%s\"", (int)a.rc, a.msg.c_str());
        }
        // ---- Logic (9): no integrate function (method NONE) ----
        {
            Pair p(base_shot("none"), BCLIBCFFI_INTEGRATION_NONE);
            const Out a = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            compare(a, ora_integrate(*p.ora, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE), p.tag("integrate(NONE)"));
            seen(a);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_LOGIC && !a.msg.empty(), "rc %d \"%s\"", (int)a.rc, a.msg.c_str());
        }
        // ---- Interception (4): the message and the last valid point ----
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            // the shot ends at the minimum velocity long before 1e7 ft of downrange
            Pair p(base_shot("unreachable"), kAllMethods[mi]);
            const Out a = abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_POS_X, 1.0e7);
            compare(a, ora_integrate_at(*p.ora, BCLIBCFFI_INTERP_KEY_POS_X, 1.0e7), p.tag("integrate_at(unreachable)"));
            seen(a);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_INTERCEPTION && a.msg == "Intercept point not found for target key and value", "rc %d \"%s\"", (int)a.rc, a.msg.c_str());
            V3_CHECK(a.perr.size() == 23 && a.nerr.size() == 1);
            V3_CHECK(a.ef[0] == 0.0 && a.ef[1] == 0.0 && a.ef[2] == 0.0 && a.ei == 0); // the interception payload is the two records only
        }
        // ---- SolverOutOfRange (2): requested, maximum range, look angle ----
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            ShotSpec spec = base_shot("far");
            spec.s.look_angle_rad = rad(5.0);
            Pair p(spec, kAllMethods[mi]);
            p.reshot();
            const Out a = abi_angle_op(p.abi, kFindZeroAngleLow, 5.0e6);
            compare(a, ora_angle_op(*p.ora, kFindZeroAngleLow, 5.0e6), p.tag("find_zero_angle(5e6 ft)"));
            seen(a);
            V3_CHECK(a.rc == BCLIBCFFI_ERR_OUT_OF_RANGE && a.msg == "Out of range");
            V3_CHECK(a.ef[0] == 5.0e6 && a.ef[1] > 1000.0 && a.ef[1] < 5.0e6 && a.ef[2] == spec.s.look_angle_rad && a.ei == 0);
        }
        // ---- SolverZeroFinding (3): the Ridder texts, f64_0 error, f64_1 last elevation, i32_0 iterations ----
        {
            ShotSpec spec = base_shot("unconverged");
            spec.s.muzzle_velocity_fps = 800.0 * kFt;
            spec.s.sight_height_ft = 0.05 * kFt;
            spec.s.barrel_elevation_rad = 0.0;
            spec.cfg.cMinimumVelocity = 0.0;
            spec.cfg.cMaxIterations = 5;
            Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
            p.reshot();
            const Out a = abi_angle_op(p.abi, kFindZeroAngleLofted, 100.0 * kFt);
            compare(a, ora_angle_op(*p.ora, kFindZeroAngleLofted, 100.0 * kFt), p.tag("Ridder, 5 iterations"));
            seen(a);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_ZERO_FINDING, "rc %d \"%s\"", (int)a.rc, a.msg.c_str());
            V3_CHECK(a.ei > 0 && std::isfinite(a.ef[0]) && std::isfinite(a.ef[1]) && a.ef[2] == 0.0);
            V3_CHECK(a.msg.size() < 256); // the core's 255-byte payload buffer
        }
        // the no-bracket text, longest of the family: bracket numbers print with %.2f; never above 255
        for (int mi = 0; mi < kNumMethods; ++mi)
        {
            ShotSpec spec = base_shot("no_bracket_lofted");
            spec.s.muzzle_velocity_fps = 300.0 * kFt;
            spec.s.sight_height_ft = 0.05 * kFt;
            spec.s.barrel_elevation_rad = 0.0;
            Pair p(spec, kAllMethods[mi]);
            p.reshot();
            const Out a = abi_angle_op(p.abi, kFindZeroAngleLofted, 1.0 * kFt);
            compare(a, ora_angle_op(*p.ora, kFindZeroAngleLofted, 1.0 * kFt), p.tag("no bracket"));
            seen(a);
            if (a.rc == BCLIBCFFI_ERR_ZERO_FINDING)
                V3_CHECK(a.msg.size() < 256);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // 2 (continued): the table of the plan, all 9 core kinds, through the library's real mapping (fail_core) with synthetic
    // core errors that carry distinct payload values
    // ----------------------------------------------------------------------------------------------------------------
    static bool bytes_equal(const void *a, const void *b, size_t n) { return std::memcmp(a, b, n) == 0; }

    // The result of the real mapping on a junk-filled Error (0xA5 everywhere), plus the status it returned.
    struct Mapped
    {
        i32 rc;
        Err e;
        Err junk;
    };
    static Mapped map_error(const bclibc::BCLIBC_Error &error)
    {
        Mapped m;
        m.junk = junk_err();
        m.e = m.junk;
        m.rc = bclibcffi::detail::fail_core(&m.e, error);
        return m;
    }

    static void test_kind_table()
    {
        using namespace bclibc;
        // distinct, non-zero payload values so that a swapped or dropped member shows
        BCLIBC_BaseTrajData raw(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0);
        BCLIBC_TrajectoryData full;
        double *fp = &full.time;
        for (int i = 0; i < 15; ++i)
            fp[i] = 10.0 + i; // 15 consecutive doubles from `time` (layout asserted by the library)
        full.flag = BCLIBC_TRAJ_FLAG_APEX;
        static_assert(offsetof(BCLIBC_TrajectoryData, ogw_lb) == 14 * sizeof(double), "15 doubles");

        struct Row
        {
            BCLIBC_Error err;
            i32 code; // the plan's number, written out (not computed from the header's enum)
            const char *text;
            double f0, f1, f2;
            i32 i0;
        };
        const Row rows[9] = {
            {BCLIBC_Error{BCLIBC_LogicError{"logic text"}}, 9, "logic text", 0, 0, 0, 0},
            {BCLIBC_Error{BCLIBC_DomainError{"domain text", 1.5, 2.5}}, 6, "domain text", 1.5, 2.5, 0, 0}, // lhs, rhs
            {BCLIBC_Error{BCLIBC_RuntimeError{"runtime text"}}, 10, "runtime text", 0, 0, 0, 0},
            {BCLIBC_Error{BCLIBC_OutOfRangeError{"out of range text", 11.0, 22.0, 33.0}}, 8, "out of range text", 11.0, 22.0, 33.0, 0}, // requested, minimum, maximum
            {BCLIBC_Error{BCLIBC_InvalidArgumentError{"invalid text"}}, 7, "invalid text", 0, 0, 0, 0},
            {BCLIBC_Error{BCLIBC_SolverZeroFindingError{"zero finding text", 1.25, 7, 0.5}}, 3, "zero finding text", 1.25, 0.5, 0, 7}, // error, last elevation, iterations
            {BCLIBC_Error{BCLIBC_SolverOutOfRangeError{"solver out of range text", 100.0, 200.0, 0.3}}, 2, "solver out of range text", 100.0, 200.0, 0.3, 0},
            {BCLIBC_Error{BCLIBC_SolverInterceptionError{"interception text", raw, full}}, 4, "interception text", 0, 0, 0, 0},
            {BCLIBC_Error{BCLIBC_SolverRuntimeError{"solver runtime text"}}, 1, "solver runtime text", 0, 0, 0, 0},
        };
        for (int k = 0; k < 9; ++k)
        {
            const Row &r = rows[k];
            V3_CHECK_CTX(static_cast<int>(r.err.kind()) == k, "Kind %d is out of the order the plan table assumes", k);
            const Mapped m = map_error(r.err);
            V3_CHECK_CTX(m.rc == r.code && m.e.code == r.code, "kind %d: status %d, err.code %d, plan %d", k, (int)m.rc, (int)m.e.code, (int)r.code);
            // the harness's own table (written again) agrees with the plan
            V3_CHECK_CTX(core_code(r.err) == r.code, "kind %d: harness table %d, plan %d", k, (int)core_code(r.err), (int)r.code);
            V3_CHECK_CTX(std::strcmp(m.e.message, r.text) == 0, "kind %d: message \"%s\"", k, m.e.message);
            V3_CHECK(m.e.reserved0 == 0 && m.e.reserved1 == 0);
            V3_CHECK_CTX(same_bits(m.e.f64_0, r.f0) && same_bits(m.e.f64_1, r.f1) && same_bits(m.e.f64_2, r.f2) && m.e.i32_0 == r.i0,
                         "kind %d payload: %g %g %g %d (want %g %g %g %d)", k, m.e.f64_0, m.e.f64_1, m.e.f64_2, (int)m.e.i32_0, r.f0, r.f1, r.f2, (int)r.i0);
            if (k == 7)
            {
                // Interception: raw_data and full_data hold the core's two records, field by field; full.reserved is 0
                const BCLIBCFFI_BaseTrajData &b = m.e.raw_data;
                V3_CHECK(b.time == 1.0 && b.px == 2.0 && b.py == 3.0 && b.pz == 4.0 && b.vx == 5.0 && b.vy == 6.0 && b.vz == 7.0 && b.mach == 8.0);
                const BCLIBCFFI_TrajectoryData &f = m.e.full_data;
                const double *fd = &f.time;
                bool same = true;
                for (int i = 0; i < 15; ++i)
                    same = same && fd[i] == 10.0 + i;
                V3_CHECK(same && f.flag == BCLIBCFFI_TRAJ_FLAG_APEX && f.reserved == 0);
            }
            else
            {
                // every other kind leaves the caller's raw_data / full_data bytes alone (header, "Status codes")
                V3_CHECK_CTX(bytes_equal(&m.e.raw_data, &m.junk.raw_data, sizeof m.e.raw_data) && bytes_equal(&m.e.full_data, &m.junk.full_data, sizeof m.e.full_data),
                             "kind %d overwrote raw_data/full_data", k);
            }
            // err == NULL: the status only
            V3_CHECK(bclibcffi::detail::fail_core(nullptr, r.err) == r.code);
        }
        // The statuses a phase 3 operation produced above were observed through the ABI (the integrated mapping).
        const i32 reachable[6] = {BCLIBCFFI_ERR_LOGIC, BCLIBCFFI_ERR_INVALID_ARGUMENT, BCLIBCFFI_ERR_ZERO_FINDING,
                                  BCLIBCFFI_ERR_OUT_OF_RANGE, BCLIBCFFI_ERR_INTERCEPTION, BCLIBCFFI_ERR_SOLVER_RUNTIME};
        for (int i = 0; i < 6; ++i)
            V3_CHECK_CTX(g_seen[reachable[i]] > 0, "no operation produced status %d: the kind is not forced through the ABI", (int)reachable[i]);
        V3_CHECK(g_seen[5] == 0);
        // Domain (6), OUT_OF_BOUNDS (8) and RUNTIME (10) cannot be produced by a phase 3 operation (found by probing the
        // shot inputs): their mapping is checked above on synthetic errors; the phase 4 entry points force them end to end.
        {
            // DOMAIN (6): interpolate_2pt with equal key values; no payload (the core status carries none)
            double v = 0.0;
            Err er = junk_err();
            const i32 d = BCLIBCFFI_interpolate_2pt(1.0, 1.0, 5.0, 1.0, 6.0, &v, &er);
            V3_CHECK(d == BCLIBCFFI_ERR_DOMAIN && er.code == BCLIBCFFI_ERR_DOMAIN && er.f64_0 == 0.0 && er.f64_1 == 0.0 && er.f64_2 == 0.0 && er.message[0] != '\0');
            ++g_seen[BCLIBCFFI_ERR_DOMAIN];
            // DOMAIN with a payload: base_traj_interpolate on equal key values, f64_0/f64_1 = the first two key values
            Base p3[3];
            std::memset(p3, 0, sizeof p3);
            p3[0].time = 0.25;
            p3[1].time = 0.25;
            p3[2].time = 1.0;
            Base ob;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_base_traj_interpolate(BCLIBCFFI_INTERP_KEY_TIME, 0.5, &p3[0], &p3[1], &p3[2], &ob, &er) == BCLIBCFFI_ERR_DOMAIN && er.f64_0 == 0.25 && er.f64_1 == 0.25 && er.f64_2 == 0.0);
            // OUT_OF_BOUNDS (8): an index outside the data (f64: idx as passed, 0, count - 1), a value outside the key range
            BCLIBCFFI_TrajSeq *seq = nullptr;
            er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_create(&seq, &er) == BCLIBCFFI_OK);
            for (int i = 0; i < 4; ++i)
            {
                Base q;
                std::memset(&q, 0, sizeof q);
                q.time = 0.5 * i;
                q.px = 10.0 * i;
                q.vx = 20.0;
                V3_CHECK(BCLIBCFFI_traj_seq_append(seq, &q, nullptr) == BCLIBCFFI_OK);
            }
            Base b;
            er = junk_err();
            const i32 o = BCLIBCFFI_traj_seq_get(seq, 5, &b, &er);
            V3_CHECK(o == BCLIBCFFI_ERR_OUT_OF_BOUNDS && er.code == BCLIBCFFI_ERR_OUT_OF_BOUNDS && er.f64_0 == 5.0 && er.f64_1 == 0.0 && er.f64_2 == 3.0);
            ++g_seen[BCLIBCFFI_ERR_OUT_OF_BOUNDS];
            er = junk_err();
            V3_CHECK(BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_TIME, 9.0, 0.0, &b, &er) == BCLIBCFFI_ERR_OUT_OF_BOUNDS && er.f64_0 == 9.0 && er.f64_1 == 0.0 && er.f64_2 == 1.5);
            // no engine operation and no sequence function returns the reserved 5 or RUNTIME-less garbage: every status is a known one
            V3_CHECK(er.code != 5);
            BCLIBCFFI_traj_seq_destroy(seq);
            // RUNTIME (10) end to end needs a failing integrate that the core reports as a solver runtime error: see test_ffi_traj_seq
            // (case_dense_failures); the mapping of the kind itself is the synthetic check above.
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // 4 + 5: NULL arguments and err == NULL; no status 5
    // ----------------------------------------------------------------------------------------------------------------
    struct NullCase
    {
        const char *fn;
        std::function<i32(Eng *, Err *)> call;
    };

    static void test_null_arguments()
    {
        Eng *none = nullptr;
        // create / destroy / get_method
        {
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_create(nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.message[0] != '\0');
            V3_CHECK(BCLIBCFFI_engine_create(nullptr, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            Eng *e = reinterpret_cast<Eng *>(&er);
            V3_CHECK(BCLIBCFFI_engine_create(&e, nullptr) == BCLIBCFFI_OK && e != nullptr); // err == NULL is allowed on success
            BCLIBCFFI_engine_destroy(e);
            BCLIBCFFI_engine_destroy(nullptr);
            V3_CHECK(BCLIBCFFI_engine_get_method(nullptr) == BCLIBCFFI_INTEGRATION_NONE);
        }
        const ShotSpec spec = base_shot("null");
        Abi a;
        Err er0 = junk_err();
        V3_CHECK(BCLIBCFFI_engine_set_method(a.e, BCLIBCFFI_INTEGRATION_RK4, &er0) == BCLIBCFFI_OK);
        V3_CHECK(BCLIBCFFI_engine_set_config(a.e, &spec.cfg, &er0) == BCLIBCFFI_OK);
        V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, &spec.shot(), &er0) == BCLIBCFFI_OK);

        Cfg cfg = spec.cfg;
        Shot shot = spec.shot();
        Base base;
        Traj traj;
        BCLIBCFFI_StepStats st;
        double d1 = 0, d2 = 0;
        BCLIBCFFI_ZeroInit zi;
        BCLIBCFFI_MaxRangeResult mr;
        BCLIBCFFI_ZeroPointResult zp;
        const Traj *recs = nullptr;
        i32 cnt = 0, reason = 0;
        std::memset(&base, 0, sizeof base);

        std::vector<NullCase> cs;
#define CASE(name, expr) cs.push_back(NullCase{name, [&](Eng *e, Err *er) -> i32 { (void)e; (void)er; return expr; }})
        CASE("engine_set_method", BCLIBCFFI_engine_set_method(e, BCLIBCFFI_INTEGRATION_RK4, er));
        CASE("engine_set_config", BCLIBCFFI_engine_set_config(e, &cfg, er));
        CASE("engine_get_config", BCLIBCFFI_engine_get_config(e, &cfg, er));
        CASE("engine_set_shot", BCLIBCFFI_engine_set_shot(e, &shot, er));
        CASE("engine_set_tolerances", BCLIBCFFI_engine_set_tolerances(e, 1e-6, 1e-6, er));
        CASE("engine_get_tolerances", BCLIBCFFI_engine_get_tolerances(e, &d1, &d2, er));
        CASE("engine_get_step_stats", BCLIBCFFI_engine_get_step_stats(e, &st, er));
        CASE("engine_trajectory_data_from_base", BCLIBCFFI_engine_trajectory_data_from_base(e, &base, 0, &traj, er));
        CASE("engine_integrate", BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 8, nullptr, &recs, &cnt, &reason, er));
        CASE("engine_integrate_at", BCLIBCFFI_engine_integrate_at(e, 0, 0.5, &base, &traj, er));
        CASE("engine_find_apex", BCLIBCFFI_engine_find_apex(e, &base, er));
        CASE("engine_error_at_distance", BCLIBCFFI_engine_error_at_distance(e, 0.01, 1000.0, 0.0, &d1, nullptr, er));
        CASE("engine_init_zero_calculation", BCLIBCFFI_engine_init_zero_calculation(e, 1000.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zi, er));
        CASE("engine_find_max_range", BCLIBCFFI_engine_find_max_range(e, 0.0, 90.0, kApexIsMaxRangeRad, &mr, er));
        CASE("engine_zero_angle_with_fallback", BCLIBCFFI_engine_zero_angle_with_fallback(e, 1000.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d1, er));
        CASE("engine_zero_angle", BCLIBCFFI_engine_zero_angle(e, 1000.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d1, er));
        CASE("engine_find_zero_angle", BCLIBCFFI_engine_find_zero_angle(e, 1000.0, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d1, er));
        CASE("engine_zero_point_with_fallback", BCLIBCFFI_engine_zero_point_with_fallback(e, 1000.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, er));
        CASE("engine_find_zero_point", BCLIBCFFI_engine_find_zero_point(e, 1000.0, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, er));
        CASE("engine_range_for_angle", BCLIBCFFI_engine_range_for_angle(e, 0.01, &d1, er));
#undef CASE

        for (size_t i = 0; i < cs.size(); ++i)
        {
            Err er = junk_err();
            const i32 rc = cs[i].call(none, &er);
            V3_CHECK_CTX(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT && er.code == rc, "%s(NULL engine): rc %d", cs[i].fn, (int)rc);
            V3_CHECK_CTX(std::string(er.message) == std::string("BCLIBCFFI_") + cs[i].fn + ": NULL argument", "%s(NULL engine): message \"%s\"", cs[i].fn, er.message);
            V3_CHECK(er.f64_0 == 0.0 && er.f64_1 == 0.0 && er.f64_2 == 0.0 && er.i32_0 == 0);
            // err == NULL: the same status, no crash
            V3_CHECK_CTX(cs[i].call(none, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT, "%s(NULL engine, NULL err)", cs[i].fn);
        }
        // a NULL output with a good engine
        {
            Err er = junk_err();
            V3_CHECK(BCLIBCFFI_engine_get_config(a.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_set_config(a.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_set_shot(a.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_get_step_stats(a.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_find_apex(a.e, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_integrate_at(a.e, 0, 0.5, nullptr, &traj, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_integrate_at(a.e, 0, 0.5, &base, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_error_at_distance(a.e, 0.01, 1000.0, 0.0, nullptr, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_find_max_range(a.e, 0.0, 90.0, kApexIsMaxRangeRad, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_range_for_angle(a.e, 0.01, nullptr, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_integrate(a.e, 1000.0, 100.0, 0.0, 8, nullptr, nullptr, &cnt, &reason, &er) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            // and the engine is fine afterwards (nothing was half done)
            const Out o = abi_integrate(a, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE);
            V3_CHECK(o.rc == BCLIBCFFI_OK);
        }
        // err == NULL on a failing call of a good engine, and on a succeeding one
        {
            ShotSpec bad = base_shot("bad_gravity");
            bad.cfg.cGravityConstant = 1.0;
            Pair p(bad, BCLIBCFFI_INTEGRATION_RK4);
            V3_CHECK(BCLIBCFFI_engine_find_apex(p.abi.e, &base, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            V3_CHECK(BCLIBCFFI_engine_range_for_angle(p.abi.e, 0.01, &d1, nullptr) == BCLIBCFFI_ERR_INVALID_ARGUMENT);
            Pair q(base_shot("good"), BCLIBCFFI_INTEGRATION_RK4);
            V3_CHECK(BCLIBCFFI_engine_find_apex(q.abi.e, &base, nullptr) == BCLIBCFFI_OK);
            V3_CHECK(BCLIBCFFI_engine_range_for_angle(q.abi.e, 0.01, &d1, nullptr) == BCLIBCFFI_OK);
        }
    }

    // A failing call must not write its outputs; an error struct is fully rewritten (the junk is gone).
    static void test_failure_leaves_outputs()
    {
        ShotSpec spec = base_shot("fail_outputs");
        spec.cfg.cGravityConstant = 0.0;
        Pair p(spec, BCLIBCFFI_INTEGRATION_RK4);
        for (int op = 0; op < 12; ++op)
        {
            // the Out of the harness records "untouched" for the ops that have one out parameter
            bool outs_ok = false;
            p.reshot();
            Out a;
            switch (op)
            {
            case 1: a = abi_integrate_at(p.abi, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &outs_ok); break;
            case 2: a = abi_find_apex(p.abi, &outs_ok); break;
            case 3: a = abi_error_at_distance(p.abi, 0.02, 300.0 * kFt, 0.0, true, &outs_ok); break;
            case 4: a = abi_init_zero(p.abi, 300.0 * kFt, &outs_ok); break;
            case 5: a = abi_find_max_range(p.abi, 0.0, 90.0, &outs_ok); break;
            case 6: a = abi_angle_op(p.abi, kZeroAngleFallback, 300.0 * kFt, &outs_ok); break;
            case 7: a = abi_angle_op(p.abi, kZeroAngleNewton, 300.0 * kFt, &outs_ok); break;
            case 8: a = abi_angle_op(p.abi, kFindZeroAngleLofted, 300.0 * kFt, &outs_ok); break;
            case 9: a = abi_point_op(p.abi, 0, 300.0 * kFt, &outs_ok); break;
            case 10: a = abi_point_op(p.abi, 2, 300.0 * kFt, &outs_ok); break;
            case 11: a = abi_range_for_angle(p.abi, 0.02, &outs_ok); break;
            default: a = abi_integrate(p.abi, 1000.0 * kFt, 100.0 * kFt, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, &outs_ok); break;
            }
            seen(a);
            V3_CHECK_CTX(a.rc == BCLIBCFFI_ERR_INVALID_ARGUMENT, "%s: rc %d", kOpNames[op], (int)a.rc);
            V3_CHECK_CTX(outs_ok, "%s: a failed call wrote its output parameters", kOpNames[op]);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // 6: the ZeroFindingError text over 255 bytes is cut by the core payload
    // ----------------------------------------------------------------------------------------------------------------
    static void test_zero_finding_cut()
    {
        using namespace bclibc;
        // The core cuts a ZeroFindingError text to 255 characters (its 256-byte payload buffer); the library cuts any
        // message to 511 and writes NUL + zeroed tail (header: ASCII, the bytes after the terminator are 0).
        const std::string longtext(600, 'x');
        const BCLIBC_Error e{BCLIBC_SolverZeroFindingError{longtext.c_str(), 1.5, 7, 0.25}};
        V3_CHECK(std::strlen(e.what()) == 255); // the core's own cut
        {
            const Mapped m = map_error(e);
            V3_CHECK(m.rc == BCLIBCFFI_ERR_ZERO_FINDING && std::strlen(m.e.message) == 255 && std::string(m.e.message) == std::string(255, 'x'));
            for (size_t i = 255; i < sizeof m.e.message; ++i)
                V3_CHECK_CTX(m.e.message[i] == 0, "message[%zu] = %d after the NUL", i, (int)m.e.message[i]);
            V3_CHECK(m.e.f64_0 == 1.5 && m.e.f64_1 == 0.25 && m.e.i32_0 == 7);
        }
        // texts of 255 and 256 bytes
        const std::string t255(255, 'y'), t256(256, 'z');
        V3_CHECK(std::strlen(BCLIBC_Error{BCLIBC_SolverZeroFindingError{t255.c_str(), 0, 0, 0}}.what()) == 255);
        V3_CHECK(std::strlen(BCLIBC_Error{BCLIBC_SolverZeroFindingError{t256.c_str(), 0, 0, 0}}.what()) == 255);

        // The other payloads are not cut by the core: the library's own cut at 511 bytes, then the NUL, then zeros.
        const size_t cap = sizeof(BCLIBCFFI_Error::message);
        V3_CHECK(cap == 512);
        struct Len
        {
            size_t n;
            size_t kept;
        };
        const Len lens[] = {{0, 0}, {1, 1}, {510, 510}, {511, 511}, {512, 511}, {700, 511}, {5000, 511}};
        for (size_t li = 0; li < sizeof lens / sizeof lens[0]; ++li)
        {
            std::string text(lens[li].n, 'q');
            for (size_t i = 0; i < text.size(); ++i)
                text[i] = static_cast<char>('a' + i % 26); // a pattern, so a shifted cut shows
            const BCLIBC_Error r{BCLIBC_SolverRuntimeError{text.c_str()}};
            V3_CHECK(std::strlen(r.what()) == lens[li].n);
            const Mapped m = map_error(r);
            V3_CHECK(m.rc == BCLIBCFFI_ERR_SOLVER_RUNTIME && m.e.code == m.rc);
            V3_CHECK_CTX(std::memcmp(m.e.message, text.data(), lens[li].kept) == 0, "length %zu: the kept text differs", lens[li].n);
            V3_CHECK_CTX(std::strlen(m.e.message) == lens[li].kept, "length %zu: strlen %zu, want %zu", lens[li].n, std::strlen(m.e.message), lens[li].kept);
            for (size_t i = lens[li].kept; i < cap; ++i)
                V3_CHECK_CTX(m.e.message[i] == 0, "length %zu: message[%zu] = %d after the NUL", lens[li].n, i, (int)m.e.message[i]);
        }
    }
} // namespace v3t

int main()
{
    using namespace v3t;
    test_messages_and_kinds();
    test_kind_table();
    test_null_arguments();
    test_failure_leaves_outputs();
    test_zero_finding_cut();
    return finish("test_ffi_errors");
}
