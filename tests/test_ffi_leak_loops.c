/*
 * Create/destroy loops of the bclibc C ABI (ABI v3, roadmap phase 6): the leak check.
 *
 * Pure C99 (the same flags as test_ffi_c99_consumer.c), linked against the shared library. The loops make many handles,
 * with failures in the middle of their life, and destroy every one; a leak of a single engine, integrator, records buffer,
 * dense sequence or error path then shows as a large total under a leak checker:
 *
 *   - the ASan job of CI (LeakSanitizer reports at exit; `ctest -L leak` runs just these);
 *   - the valgrind step of CI (`valgrind --leak-check=full --errors-for-leak-kinds=definite,indirect`);
 *   - a normal run only checks that every call returns the status the loop expects.
 *
 * Usage: test_ffi_leak_loops [percent]   scales every iteration count (default 100; the valgrind step passes 2).
 *
 * The cases: engine create/destroy; engine with every method, config, shot (with winds) and tolerances; a failure at
 * each step of the set-up (unknown method, a bad shot, a bad gravity constant) and a destroy in that state; repeated
 * integrates on one engine (the engine-owned records buffer is reused, not grown), with a dense sequence, and an
 * integrate that fails in the middle (a non-finite state) into a dense sequence; the searches, including the ones that
 * fail; dense sequences with many appends and failing calls.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bclibc/ffi/bclibc_ffi.h"

static int failures = 0;
static int checks = 0;
static int percent = 100;

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        ++checks;                                                                                                      \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            ++failures;                                                                                                \
            fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                                          \
        }                                                                                                              \
    } while (0)

/* The status is what the loop expects; checked on every iteration, but a failing loop stops reporting after a few. */
#define EXPECT(rc, want)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        ++checks;                                                                                                      \
        if ((rc) != (want))                                                                                            \
        {                                                                                                              \
            if (++failures < 20)                                                                                       \
                fprintf(stderr, "FAILED %s:%d: status %ld, expected %ld\n", __FILE__, __LINE__, (long)(rc),            \
                        (long)(want));                                                                                 \
        }                                                                                                              \
    } while (0)

static int scaled(int base)
{
    const int n = (int)(((long)base * (long)percent) / 100L);
    return n < 1 ? 1 : n;
}

static double make_nan(void)
{
    uint64_t bits = UINT64_C(0x7FF8000000000000);
    double d = 0.0;
    memcpy(&d, &bits, sizeof d);
    return d;
}

static const double kMach[4] = {0.0, 0.8, 1.2, 3.0};
static const double kCd[4] = {0.30, 0.32, 0.45, 0.35};
static const double kApexIsMaxRangeRad = 0.0003;
static const double kAllowedZeroErrorFt = 1e-2;

static const int32_t kMethods[6] = {BCLIBCFFI_INTEGRATION_RK4,          BCLIBCFFI_INTEGRATION_EULER,
                                    BCLIBCFFI_INTEGRATION_VELOCITY_VERLET, BCLIBCFFI_INTEGRATION_CASH_KARP,
                                    BCLIBCFFI_INTEGRATION_DORMAND_PRINCE, BCLIBCFFI_INTEGRATION_TSITOURAS};

static void fill_config(BCLIBCFFI_Config *c)
{
    memset(c, 0, sizeof *c);
    c->cStepMultiplier = 1.0;
    c->cZeroFindingAccuracy = 5e-6;
    c->cMinimumVelocity = 50.0;
    c->cMaximumDrop = -10000.0;
    c->cMaxIterations = 40;
    c->cGravityConstant = -9.80665 / 0.3048;
    c->cMinimumAltitude = -1500.0;
}

static BCLIBCFFI_Wind g_winds[2];

static void fill_shot(BCLIBCFFI_Shot *s)
{
    memset(s, 0, sizeof *s);
    s->bc = 0.4;
    s->weight_grain = 175.0;
    s->diameter_inch = 0.308;
    s->length_inch = 1.2;
    s->muzzle_velocity_fps = 2700.0;
    s->sight_height_ft = 0.15;
    s->twist_inch = 10.0;
    s->temp_c = 15.0;
    s->pressure_hpa = 1013.25;
    s->latitude_deg = make_nan();
    s->azimuth_deg = make_nan();
    s->drag_table_size = 4;
    s->mach_data = kMach;
    s->cd_data = kCd;
    g_winds[0].velocity_fps = 10.0;
    g_winds[0].direction_from_rad = 1.5;
    g_winds[0].until_distance_ft = 500.0;
    g_winds[0].max_distance_ft = 500.0;
    g_winds[1].velocity_fps = 5.0;
    g_winds[1].direction_from_rad = 0.5;
    g_winds[1].until_distance_ft = 5000.0;
    g_winds[1].max_distance_ft = 5000.0;
    s->wind_count = 2;
    s->winds = g_winds;
}

/* An engine with a method, tolerances (adaptive), config and shot. The status of every step is checked. */
static BCLIBCFFI_Engine *setup_engine(int32_t method, double elevation_rad, const BCLIBCFFI_Shot *shot_override)
{
    BCLIBCFFI_Engine *e = NULL;
    BCLIBCFFI_Error err;
    BCLIBCFFI_Config cfg;
    BCLIBCFFI_Shot shot;
    int32_t rc;

    rc = BCLIBCFFI_engine_create(&e, &err);
    EXPECT(rc, BCLIBCFFI_OK);
    if (e == NULL)
        return NULL;
    rc = BCLIBCFFI_engine_set_method(e, method, &err);
    EXPECT(rc, BCLIBCFFI_OK);
    if (method >= BCLIBCFFI_INTEGRATION_CASH_KARP)
    {
        rc = BCLIBCFFI_engine_set_tolerances(e, 1e-7, 1e-8, &err);
        EXPECT(rc, BCLIBCFFI_OK);
    }
    fill_config(&cfg);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    EXPECT(rc, BCLIBCFFI_OK);
    if (shot_override != NULL)
        shot = *shot_override;
    else
        fill_shot(&shot);
    shot.barrel_elevation_rad = elevation_rad;
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    EXPECT(rc, BCLIBCFFI_OK);
    return e;
}

/* engine create / destroy, nothing else */
static void loop_engine_lifecycle(void)
{
    const int n = scaled(20000);
    int i;
    for (i = 0; i < n; ++i)
    {
        BCLIBCFFI_Engine *e = NULL;
        BCLIBCFFI_Error err;
        const int32_t rc = BCLIBCFFI_engine_create(&e, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        BCLIBCFFI_engine_destroy(e);
    }
    for (i = 0; i < n; ++i)
        BCLIBCFFI_engine_destroy(NULL);
}

/* every method with its integrator, config and shot; set_method over a built integrator replaces it */
static void loop_engine_setup(void)
{
    const int n = scaled(300);
    int i, m;
    for (m = 0; m < 6; ++m)
    {
        for (i = 0; i < n; ++i)
        {
            BCLIBCFFI_Engine *e = setup_engine(kMethods[m], 0.0, NULL);
            BCLIBCFFI_Error err;
            int32_t rc, k;
            if (e == NULL)
                continue;
            /* every method over the one just set: the old integrator is freed, a fresh one built */
            for (k = 0; k < 6; ++k)
            {
                rc = BCLIBCFFI_engine_set_method(e, kMethods[(m + k) % 6], &err);
                EXPECT(rc, BCLIBCFFI_OK);
            }
            BCLIBCFFI_engine_destroy(e);
        }
    }
}

/* failures at each step of the set-up; the engine is destroyed in whatever state they leave it */
static void loop_failures_in_the_middle(void)
{
    const int n = scaled(400);
    int i;
    for (i = 0; i < n; ++i)
    {
        BCLIBCFFI_Engine *e = NULL;
        BCLIBCFFI_Error err;
        BCLIBCFFI_Config cfg;
        BCLIBCFFI_Shot shot;
        BCLIBCFFI_TrajSeq *seq = NULL;
        const BCLIBCFFI_TrajectoryData *rows = NULL;
        int32_t count = 0, reason = 0, rc;

        rc = BCLIBCFFI_engine_create(&e, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        if (e == NULL)
            continue;
        rc = BCLIBCFFI_engine_set_method(e, BCLIBCFFI_INTEGRATION_DORMAND_PRINCE, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        rc = BCLIBCFFI_engine_set_method(e, 99, &err); /* fails, the integrator is kept */
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        rc = BCLIBCFFI_engine_set_tolerances(e, -1.0, 1e-6, &err); /* fails */
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        fill_shot(&shot);
        rc = BCLIBCFFI_engine_set_shot(e, &shot, &err); /* default calc_step without a config: fails */
        EXPECT(rc, BCLIBCFFI_ERR_LOGIC);
        fill_config(&cfg);
        rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        shot.drag_table_size = 1; /* fails */
        rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        fill_shot(&shot);
        shot.winds = NULL; /* fails: wind_count > 0 */
        rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        fill_shot(&shot);
        shot.wind_count = -1; /* fails */
        rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        rc = BCLIBCFFI_engine_integrate(e, 600.0, 100.0, 0.0, 0, NULL, &rows, &count, &reason, &err); /* no shot */
        EXPECT(rc, BCLIBCFFI_ERR_LOGIC);

        fill_shot(&shot);
        rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
        EXPECT(rc, BCLIBCFFI_OK);

        /* a bad gravity constant: the operations refuse, with a dense sequence handed over */
        rc = BCLIBCFFI_traj_seq_create(&seq, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        cfg.cGravityConstant = 0.0;
        rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        rc = BCLIBCFFI_engine_integrate(e, 600.0, 100.0, 0.0, 0, seq, &rows, &count, &reason, &err);
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        BCLIBCFFI_traj_seq_destroy(seq);

        BCLIBCFFI_engine_destroy(e); /* never integrated; destroyed after every kind of failure */
    }
}

/* repeated integrates on one engine, with and without a dense stream; and an integrate that fails after it has run */
static void loop_integrate(void)
{
    const int n = scaled(100);
    int i, m;
    for (m = 0; m < 6; ++m)
    {
        BCLIBCFFI_Engine *e = setup_engine(kMethods[m], 0.0, NULL);
        BCLIBCFFI_Engine *bad = NULL;
        BCLIBCFFI_Shot nan_shot;
        BCLIBCFFI_Error err;
        if (e == NULL)
            continue;

        /* a shot in a NaN atmosphere: the integration meets a non-finite state after it has appended steps */
        fill_shot(&nan_shot);
        nan_shot.pressure_hpa = make_nan();
        bad = setup_engine(kMethods[m], 0.0, &nan_shot);

        for (i = 0; i < n; ++i)
        {
            BCLIBCFFI_TrajSeq *seq = NULL;
            const BCLIBCFFI_TrajectoryData *rows = NULL;
            int32_t count = 0, reason = 0, rc;

            if (i % 2 == 0)
            {
                rc = BCLIBCFFI_traj_seq_create(&seq, &err);
                EXPECT(rc, BCLIBCFFI_OK);
            }
            /* the records buffer of the engine is reused by the next call, and replaced by a failing one */
            rc = BCLIBCFFI_engine_integrate(e, 600.0, 100.0, 0.0, BCLIBCFFI_TRAJ_FLAG_ALL, seq, &rows, &count, &reason, &err);
            EXPECT(rc, BCLIBCFFI_OK);
            CHECK(count > 0 && rows != NULL);
            if (seq != NULL)
            {
                CHECK(BCLIBCFFI_traj_seq_length(seq) > 0);
                BCLIBCFFI_traj_seq_destroy(seq);
                seq = NULL;
            }
            if (bad != NULL)
            {
                rc = BCLIBCFFI_traj_seq_create(&seq, &err);
                EXPECT(rc, BCLIBCFFI_OK);
                rc = BCLIBCFFI_engine_integrate(bad, 600.0, 100.0, 0.0, 0, seq, &rows, &count, &reason, &err);
                CHECK(rc != BCLIBCFFI_OK); /* a failing integrate leaves its partial stream: destroyed here */
                BCLIBCFFI_traj_seq_destroy(seq);
            }
        }
        BCLIBCFFI_engine_destroy(bad);
        BCLIBCFFI_engine_destroy(e);
    }
}

/* the searches, successful and failing, on a fixed and an adaptive method; each runs many integrations */
static void loop_searches(void)
{
    const int n = scaled(10);
    int i, m;
    for (m = 0; m < 6; m += 4) /* RK4 and Dormand-Prince */
    {
        for (i = 0; i < n; ++i)
        {
            BCLIBCFFI_Engine *e = setup_engine(kMethods[m], 0.0, NULL);
            BCLIBCFFI_Error err;
            BCLIBCFFI_MaxRangeResult mr;
            BCLIBCFFI_ZeroPointResult zp;
            BCLIBCFFI_BaseTrajData apex;
            double angle = 0.0, range = 0.0;
            int32_t rc;
            if (e == NULL)
                continue;
            rc = BCLIBCFFI_engine_zero_angle_with_fallback(e, 900.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle, &err);
            EXPECT(rc, BCLIBCFFI_OK);
            rc = BCLIBCFFI_engine_zero_point_with_fallback(e, 900.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &err);
            EXPECT(rc, BCLIBCFFI_OK);
            rc = BCLIBCFFI_engine_find_max_range(e, 0.0, 90.0, kApexIsMaxRangeRad, &mr, &err);
            EXPECT(rc, BCLIBCFFI_OK);
            rc = BCLIBCFFI_engine_range_for_angle(e, 0.5, &range, &err);
            EXPECT(rc, BCLIBCFFI_OK);
            rc = BCLIBCFFI_engine_zero_angle_with_fallback(e, 1.0e6, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle, &err);
            EXPECT(rc, BCLIBCFFI_ERR_OUT_OF_RANGE); /* a failing search */
            rc = BCLIBCFFI_engine_find_apex(e, &apex, &err); /* the aim is the last probe of the search: any status */
            (void)rc;
            BCLIBCFFI_engine_destroy(e);
        }
    }
}

static void make_step(BCLIBCFFI_BaseTrajData *p, double t)
{
    memset(p, 0, sizeof *p);
    p->time = t;
    p->px = 2000.0 * t;
    p->py = 100.0 * t - 16.0 * t * t;
    p->vx = 2000.0;
    p->vy = 100.0 - 32.0 * t;
    p->mach = 1100.0;
}

/* dense sequences: many appends (the buffer reallocates), failing calls, destroy */
static void loop_traj_seq(void)
{
    const int n = scaled(2000);
    const int big = scaled(20);
    int i, k;
    for (i = 0; i < n; ++i)
    {
        BCLIBCFFI_TrajSeq *seq = NULL;
        BCLIBCFFI_Error err;
        BCLIBCFFI_BaseTrajData p, out;
        int32_t rc, count = 0;
        rc = BCLIBCFFI_traj_seq_create(&seq, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        for (k = 0; k < 40; ++k)
        {
            make_step(&p, 0.1 * k);
            rc = BCLIBCFFI_traj_seq_append(seq, &p, &err);
            EXPECT(rc, BCLIBCFFI_OK);
        }
        rc = BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_POS_X, 3000.0, 0.0, &out, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        rc = BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_POS_X, 1.0e9, 0.0, &out, &err); /* fails */
        EXPECT(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS);
        rc = BCLIBCFFI_traj_seq_get(seq, 40, &out, &err); /* fails */
        EXPECT(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS);
        rc = BCLIBCFFI_traj_seq_append(seq, NULL, &err); /* fails */
        EXPECT(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT);
        CHECK(BCLIBCFFI_traj_seq_data(seq, &count) != NULL && count == 40);
        BCLIBCFFI_traj_seq_destroy(seq);
    }
    for (i = 0; i < big; ++i)
    {
        BCLIBCFFI_TrajSeq *seq = NULL;
        BCLIBCFFI_Error err;
        BCLIBCFFI_BaseTrajData p;
        int32_t rc;
        rc = BCLIBCFFI_traj_seq_create(&seq, &err);
        EXPECT(rc, BCLIBCFFI_OK);
        for (k = 0; k < 5000; ++k)
        {
            make_step(&p, 0.001 * k);
            rc = BCLIBCFFI_traj_seq_append(seq, &p, &err);
            EXPECT(rc, BCLIBCFFI_OK);
        }
        CHECK(BCLIBCFFI_traj_seq_length(seq) == 5000);
        BCLIBCFFI_traj_seq_destroy(seq);
    }
    for (i = 0; i < n; ++i)
    {
        BCLIBCFFI_TrajSeq *seq = NULL;
        BCLIBCFFI_Error err;
        int32_t rc = BCLIBCFFI_traj_seq_create(&seq, &err); /* created and destroyed empty */
        EXPECT(rc, BCLIBCFFI_OK);
        BCLIBCFFI_traj_seq_destroy(seq);
        BCLIBCFFI_traj_seq_destroy(NULL);
    }
}

int main(int argc, char **argv)
{
    if (argc > 1)
    {
        percent = atoi(argv[1]);
        if (percent < 1)
            percent = 1;
    }
    loop_engine_lifecycle();
    loop_engine_setup();
    loop_failures_in_the_middle();
    loop_integrate();
    loop_searches();
    loop_traj_seq();

    if (failures != 0)
    {
        fprintf(stderr, "test_ffi_leak_loops: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("test_ffi_leak_loops: ok (%d checks, %d%% iterations)\n", checks, percent);
    return 0;
}
