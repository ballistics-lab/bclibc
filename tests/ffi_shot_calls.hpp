// One-call helpers over the ABI v3 engine API, for the tests that fire a whole shot per call (the shape of the removed
// ShotProps-era entry points: a shot with its config and method in one struct, one function per operation, tolerances per
// call for the adaptive methods).
//
// Every helper does what a wrapper does with the engine: create an engine, `set_method`, (adaptive) `set_tolerances`,
// `set_config`, `set_shot`, then ONE operation, then destroy. Nothing here is part of the library: it uses the public header
// only, so a test that includes it links either the shared library or the translation unit compiled in.
//
// The two zero-search constants are those every wrapper passes (the Python reference's APEX_IS_MAX_RANGE_RADIANS and
// ALLOWED_ZERO_ERROR_FEET).
//
// Portable C++17 (no VLA, no GNU extensions); MSVC-safe.
#ifndef BCLIBC_TESTS_FFI_SHOT_CALLS_HPP
#define BCLIBC_TESTS_FFI_SHOT_CALLS_HPP

#include "bclibc/ffi/bclibc_ffi.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace sc
{
    constexpr double kApexIsMaxRangeRad = 0.0003;
    constexpr double kAllowedZeroErrorFt = 1e-2;

    // A shot with the engine state it is fired with.
    struct Shot : BCLIBCFFI_Shot
    {
        BCLIBCFFI_Config config;
        int32_t method; // BCLIBCFFI_IntegrationMethod
    };

    struct StepStats
    {
        int32_t accepted;
        int32_t rejected;
    };

    struct TrajectoryRequest
    {
        double range_limit_ft;
        double range_step_ft;
        double time_step;
        int32_t filter_flags; // BCLIBCFFI_TrajFlag bitmask
    };

    using DenseStep = BCLIBCFFI_BaseTrajData;

    struct Interception
    {
        BCLIBCFFI_BaseTrajData raw_data;
        BCLIBCFFI_TrajectoryData full_data;
    };

    inline void free_trajectory(BCLIBCFFI_TrajectoryData *p) { std::free(p); }
    inline void free_base_trajectory(DenseStep *p) { std::free(p); }

    // The engine of one call.
    struct Run
    {
        BCLIBCFFI_Engine *e = nullptr;
        Run() = default;
        Run(const Run &) = delete;
        Run &operator=(const Run &) = delete;
        ~Run() { BCLIBCFFI_engine_destroy(e); }

        // tol: nullptr (fixed method, or an adaptive one at its default tolerances) or {rtol, atol}.
        int32_t open(const Shot &s, int32_t method, const double *tol, BCLIBCFFI_Error *err)
        {
            int32_t rc = BCLIBCFFI_engine_create(&e, err);
            if (rc != BCLIBCFFI_OK)
                return rc;
            rc = BCLIBCFFI_engine_set_method(e, method, err);
            if (rc != BCLIBCFFI_OK)
                return rc;
            if (tol != nullptr)
            {
                rc = BCLIBCFFI_engine_set_tolerances(e, tol[0], tol[1], err);
                if (rc != BCLIBCFFI_OK)
                    return rc;
            }
            rc = BCLIBCFFI_engine_set_config(e, &s.config, err);
            if (rc != BCLIBCFFI_OK)
                return rc;
            return BCLIBCFFI_engine_set_shot(e, &s, err);
        }
    };

    inline void adaptive_stats(const Run &r, StepStats *out)
    {
        if (out == nullptr)
            return;
        BCLIBCFFI_StepStats st;
        std::memset(&st, 0, sizeof st);
        BCLIBCFFI_Error e;
        std::memset(&e, 0, sizeof e);
        if (BCLIBCFFI_engine_get_step_stats(r.e, &st, &e) == BCLIBCFFI_OK)
        {
            out->accepted = st.accepted;
            out->rejected = st.rejected;
        }
    }

    // ---- the engine on a fixed method (shot.method) --------------------------------------------------------------------
    template <class Op>
    inline int32_t fixed(const Shot &s, BCLIBCFFI_Error *err, Op &&op)
    {
        Run r;
        const int32_t rc = r.open(s, s.method, nullptr, err);
        if (rc != BCLIBCFFI_OK)
            return rc;
        return op(r.e);
    }

    // ---- the engine on an adaptive method with per-call tolerances; stats are filled after the operation --------------
    template <class Op>
    inline int32_t adaptive(const Shot &s, int32_t method, double rtol, double atol, StepStats *stats, BCLIBCFFI_Error *err,
                            Op &&op)
    {
        Run r;
        const double tol[2] = {rtol, atol};
        const int32_t rc = r.open(s, method, tol, err);
        if (rc != BCLIBCFFI_OK)
            return rc;
        const int32_t st = op(r.e);
        adaptive_stats(r, stats);
        return st;
    }

    // ---- integrate -------------------------------------------------------------------------------------------------
    // Copies the engine's rows and the dense stream into malloc'ed arrays (free_trajectory / free_base_trajectory).
    inline int32_t integrate_on(BCLIBCFFI_Engine *e, const TrajectoryRequest *req, int32_t want_dense,
                                BCLIBCFFI_TrajectoryData **out_records, int32_t *out_count, DenseStep **out_dense,
                                int32_t *out_dense_count, int32_t *out_reason, BCLIBCFFI_Error *err)
    {
        *out_records = nullptr;
        *out_count = 0;
        *out_reason = 0;
        BCLIBCFFI_TrajSeq *seq = nullptr;
        if (want_dense && out_dense != nullptr)
        {
            const int32_t rc = BCLIBCFFI_traj_seq_create(&seq, err);
            if (rc != BCLIBCFFI_OK)
                return rc;
        }
        const BCLIBCFFI_TrajectoryData *rows = nullptr;
        int32_t n = 0, reason = 0;
        const int32_t rc = BCLIBCFFI_engine_integrate(e, req->range_limit_ft, req->range_step_ft, req->time_step,
                                                      req->filter_flags, seq, &rows, &n, &reason, err);
        if (rc != BCLIBCFFI_OK)
        {
            BCLIBCFFI_traj_seq_destroy(seq);
            return rc;
        }
        if (n > 0)
        {
            auto *arr = static_cast<BCLIBCFFI_TrajectoryData *>(std::malloc(sizeof(BCLIBCFFI_TrajectoryData) * static_cast<size_t>(n)));
            if (arr == nullptr)
            {
                BCLIBCFFI_traj_seq_destroy(seq);
                return BCLIBCFFI_ERR_RUNTIME;
            }
            std::memcpy(arr, rows, sizeof(BCLIBCFFI_TrajectoryData) * static_cast<size_t>(n));
            *out_records = arr;
        }
        *out_count = n;
        *out_reason = reason;
        if (seq != nullptr)
        {
            int32_t dn = 0;
            const BCLIBCFFI_BaseTrajData *steps = BCLIBCFFI_traj_seq_data(seq, &dn);
            if (dn > 0)
            {
                auto *darr = static_cast<DenseStep *>(std::malloc(sizeof(DenseStep) * static_cast<size_t>(dn)));
                if (darr == nullptr)
                {
                    std::free(*out_records);
                    *out_records = nullptr;
                    *out_count = 0;
                    BCLIBCFFI_traj_seq_destroy(seq);
                    return BCLIBCFFI_ERR_RUNTIME;
                }
                std::memcpy(darr, steps, sizeof(DenseStep) * static_cast<size_t>(dn));
                *out_dense = darr;
            }
            if (out_dense_count != nullptr)
                *out_dense_count = dn;
            BCLIBCFFI_traj_seq_destroy(seq);
        }
        return BCLIBCFFI_OK;
    }

    inline int32_t integrate_shot(const Shot *s, const TrajectoryRequest *req, BCLIBCFFI_TrajectoryData **out_records,
                                  int32_t *out_count, int32_t *out_reason, BCLIBCFFI_Error *err)
    {
        *out_records = nullptr;
        *out_count = 0;
        *out_reason = 0;
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return integrate_on(e, req, 0, out_records, out_count, nullptr, nullptr, out_reason, err); });
    }

    inline int32_t integrate_dense_shot(const Shot *s, const TrajectoryRequest *req, int32_t want_dense,
                                        BCLIBCFFI_TrajectoryData **out_records, int32_t *out_count, DenseStep **out_dense,
                                        int32_t *out_dense_count, int32_t *out_reason, BCLIBCFFI_Error *err)
    {
        if (out_dense != nullptr)
            *out_dense = nullptr;
        if (out_dense_count != nullptr)
            *out_dense_count = 0;
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return integrate_on(e, req, want_dense, out_records, out_count, out_dense, out_dense_count, out_reason, err); });
    }

    // out_stats->accepted is the engine's integration_step_count of the call, rejected is 0; filled also on a failure.
    inline int32_t integrate_dense_shot_stats(const Shot *s, const TrajectoryRequest *req, int32_t want_dense,
                                              BCLIBCFFI_TrajectoryData **out_records, int32_t *out_count, DenseStep **out_dense,
                                              int32_t *out_dense_count, int32_t *out_reason, StepStats *out_stats,
                                              BCLIBCFFI_Error *err)
    {
        if (out_dense != nullptr)
            *out_dense = nullptr;
        if (out_dense_count != nullptr)
            *out_dense_count = 0;
        if (out_stats != nullptr)
            out_stats->accepted = out_stats->rejected = 0;
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     {
            const int32_t rc = integrate_on(e, req, want_dense, out_records, out_count, out_dense, out_dense_count, out_reason, err);
            if (out_stats != nullptr)
            {
                BCLIBCFFI_StepStats st;
                std::memset(&st, 0, sizeof st);
                BCLIBCFFI_Error ignored;
                std::memset(&ignored, 0, sizeof ignored);
                if (BCLIBCFFI_engine_get_step_stats(e, &st, &ignored) == BCLIBCFFI_OK)
                    out_stats->accepted = st.integration_step_count;
                out_stats->rejected = 0;
            }
            return rc; });
    }

    inline int32_t integrate_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, const TrajectoryRequest *req,
                                           int32_t want_dense, BCLIBCFFI_TrajectoryData **out_records, int32_t *out_count,
                                           DenseStep **out_dense, int32_t *out_dense_count, int32_t *out_reason,
                                           StepStats *out_stats, BCLIBCFFI_Error *err)
    {
        if (out_dense != nullptr)
            *out_dense = nullptr;
        if (out_dense_count != nullptr)
            *out_dense_count = 0;
        return adaptive(*s, method, rtol, atol, out_stats, err, [&](BCLIBCFFI_Engine *e)
                        { return integrate_on(e, req, want_dense, out_records, out_count, out_dense, out_dense_count, out_reason, err); });
    }

    // ---- integrate_at ----------------------------------------------------------------------------------------------
    inline int32_t integrate_at_op(BCLIBCFFI_Engine *e, int32_t key, double target, Interception *out, BCLIBCFFI_Error *err)
    {
        BCLIBCFFI_BaseTrajData raw;
        BCLIBCFFI_TrajectoryData full;
        const int32_t rc = BCLIBCFFI_engine_integrate_at(e, key, target, &raw, &full, err);
        if (rc == BCLIBCFFI_OK)
        {
            out->raw_data = raw;
            out->full_data = full;
        }
        return rc;
    }
    inline int32_t integrate_at_shot(const Shot *s, int32_t key, double target, Interception *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e) { return integrate_at_op(e, key, target, out, err); });
    }
    inline int32_t integrate_at_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, int32_t key, double target,
                                              Interception *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e) { return integrate_at_op(e, key, target, out, err); });
    }

    // ---- find_apex (the apex row as a record, flag APEX) -----------------------------------------------------------------
    inline int32_t find_apex_op(BCLIBCFFI_Engine *e, BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err)
    {
        BCLIBCFFI_BaseTrajData apex;
        int32_t rc = BCLIBCFFI_engine_find_apex(e, &apex, err);
        if (rc != BCLIBCFFI_OK)
            return rc;
        return BCLIBCFFI_engine_trajectory_data_from_base(e, &apex, BCLIBCFFI_TRAJ_FLAG_APEX, out, err);
    }
    inline int32_t find_apex_shot(const Shot *s, BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e) { return find_apex_op(e, out, err); });
    }
    inline int32_t find_apex_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, BCLIBCFFI_TrajectoryData *out,
                                           StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e) { return find_apex_op(e, out, err); });
    }

    // ---- find_max_range --------------------------------------------------------------------------------------------
    inline int32_t find_max_range_shot(const Shot *s, double lo_deg, double hi_deg, BCLIBCFFI_MaxRangeResult *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_find_max_range(e, lo_deg, hi_deg, kApexIsMaxRangeRad, out, err); });
    }
    inline int32_t find_max_range_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double lo_deg, double hi_deg,
                                                BCLIBCFFI_MaxRangeResult *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_find_max_range(e, lo_deg, hi_deg, kApexIsMaxRangeRad, out, err); });
    }

    // ---- zero angle: Newton with the Ridder fallback ----------------------------------------------------------------------
    inline int32_t find_zero_angle_shot(const Shot *s, double distance_ft, double *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_zero_angle_with_fallback(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t find_zero_angle_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double distance_ft,
                                                 double *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_zero_angle_with_fallback(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }

    // ---- zero angle: Newton only -------------------------------------------------------------------------------------------
    inline int32_t find_zero_angle_newton_shot(const Shot *s, double distance_ft, double *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_zero_angle(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t find_zero_angle_newton_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double distance_ft,
                                                        double *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_zero_angle(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }

    // ---- zero angle: Ridder, low or lofted arc ------------------------------------------------------------------------------
    inline int32_t find_zero_angle_lofted_shot(const Shot *s, double distance_ft, int32_t lofted, double *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_find_zero_angle(e, distance_ft, lofted, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t find_zero_angle_lofted_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double distance_ft,
                                                        int32_t lofted, double *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_find_zero_angle(e, distance_ft, lofted, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }

    // ---- zero point: Newton with the Ridder fallback; Ridder with the terminal point ------------------------------------------
    inline int32_t find_zero_point_shot(const Shot *s, double distance_ft, BCLIBCFFI_ZeroPointResult *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_zero_point_with_fallback(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t find_zero_point_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double distance_ft,
                                                 BCLIBCFFI_ZeroPointResult *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_zero_point_with_fallback(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t find_zero_point_lofted_shot(const Shot *s, double distance_ft, int32_t lofted, BCLIBCFFI_ZeroPointResult *out,
                                               BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_find_zero_point(e, distance_ft, lofted, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t find_zero_point_lofted_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double distance_ft,
                                                        int32_t lofted, BCLIBCFFI_ZeroPointResult *out, StepStats *st,
                                                        BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_find_zero_point(e, distance_ft, lofted, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }

    // ---- building blocks ----------------------------------------------------------------------------------------------------
    inline int32_t error_at_distance_shot(const Shot *s, double angle, double tx, double ty, double *out_err, BCLIBCFFI_BaseTrajData *hit,
                                          BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e) { return BCLIBCFFI_engine_error_at_distance(e, angle, tx, ty, out_err, hit, err); });
    }
    inline int32_t error_at_distance_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double angle, double tx,
                                                   double ty, double *out_err, BCLIBCFFI_BaseTrajData *hit, StepStats *st,
                                                   BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err,
                        [&](BCLIBCFFI_Engine *e) { return BCLIBCFFI_engine_error_at_distance(e, angle, tx, ty, out_err, hit, err); });
    }
    inline int32_t range_for_angle_shot(const Shot *s, double angle, double *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e) { return BCLIBCFFI_engine_range_for_angle(e, angle, out, err); });
    }
    inline int32_t range_for_angle_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double angle, double *out,
                                                 StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e) { return BCLIBCFFI_engine_range_for_angle(e, angle, out, err); });
    }
    inline int32_t zero_init_shot(const Shot *s, double distance_ft, BCLIBCFFI_ZeroInit *out, BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e)
                     { return BCLIBCFFI_engine_init_zero_calculation(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }
    inline int32_t zero_init_adaptive_shot(const Shot *s, int32_t method, double rtol, double atol, double distance_ft,
                                           BCLIBCFFI_ZeroInit *out, StepStats *st, BCLIBCFFI_Error *err)
    {
        return adaptive(*s, method, rtol, atol, st, err, [&](BCLIBCFFI_Engine *e)
                        { return BCLIBCFFI_engine_init_zero_calculation(e, distance_ft, kApexIsMaxRangeRad, kAllowedZeroErrorFt, out, err); });
    }

    // The core's record of a dense step under the shot (what the engine's trajectory_data_from_base does).
    inline int32_t trajectory_data_from_step_shot(const Shot *s, const DenseStep *step, int32_t flag, BCLIBCFFI_TrajectoryData *out,
                                                  BCLIBCFFI_Error *err)
    {
        return fixed(*s, err, [&](BCLIBCFFI_Engine *e) { return BCLIBCFFI_engine_trajectory_data_from_base(e, step, flag, out, err); });
    }
} // namespace sc

#endif // BCLIBC_TESTS_FFI_SHOT_CALLS_HPP
