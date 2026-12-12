/*
 * A pure C99 consumer of the bclibc C ABI (ABI v3, roadmap phase 6).
 *
 * This file is what a binding author's C code looks like: it includes ONLY <bclibc/ffi/bclibc_ffi.h> (plus the C99
 * standard headers), is built as C99 (no GNU extensions) with -Wall -Wextra -pedantic -Werror (/W4 /WX on MSVC) and is
 * linked by the C linker against the library, so it proves that the header needs no C++ header and that a consumer needs
 * no C++ runtime of its own. It is built twice (tests/CMakeLists.txt): against the shared library, and against the C ABI
 * translation unit and the core linked statically into the executable.
 *
 * It walks the public surface end to end: version and layout, engine create/destroy, set_config / set_shot, integrate
 * with all six methods (with a dense stream), the zero searches, max range, apex, the dense trajectory (create, append,
 * get, get_at, interpolate_at, destroy), the stateless helpers, and the error paths (NULL arguments, unknown enums, a
 * missing config/shot, a bad gravity constant) with the message text.
 *
 * MSVC /W4 notes: no aggregate initialisers with non-constant members (C4204), no NAN/INFINITY constants (the NaN is
 * built from its bit pattern), no unused statics, no %zu, no deprecated CRT functions.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bclibc/ffi/bclibc_ffi.h"

static int failures = 0;
static int checks = 0;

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

/* A status and the start of the message: the message is the library's verbatim text. */
#define CHECK_ERR(rc, want_code, err, want_msg_prefix)                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        ++checks;                                                                                                      \
        if ((rc) != (want_code) || (err).code != (want_code) ||                                                        \
            strncmp((err).message, (want_msg_prefix), strlen(want_msg_prefix)) != 0)                                   \
        {                                                                                                              \
            ++failures;                                                                                                \
            fprintf(stderr, "FAILED %s:%d: rc=%ld code=%ld (want %ld), message \"%s\" (want prefix \"%s\")\n",       \
                    __FILE__, __LINE__, (long)(rc), (long)(err).code, (long)(want_code), (err).message,                \
                    (want_msg_prefix));                                                                                \
        }                                                                                                              \
    } while (0)

#define CHECK_OK(rc, err)                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        ++checks;                                                                                                      \
        if ((rc) != BCLIBCFFI_OK || (err).code != 0 || (err).message[0] != '\0')                                       \
        {                                                                                                              \
            ++failures;                                                                                                \
            fprintf(stderr, "FAILED %s:%d: rc=%ld code=%ld message \"%s\"\n", __FILE__, __LINE__, (long)(rc),         \
                    (long)(err).code, (err).message);                                                                  \
        }                                                                                                              \
    } while (0)

static void clear_err(BCLIBCFFI_Error *e)
{
    memset(e, 0xAB, sizeof *e); /* a dirty struct: the library must overwrite code and message on entry */
}

static double make_nan(void)
{
    uint64_t bits = UINT64_C(0x7FF8000000000000);
    double d = 0.0;
    memcpy(&d, &bits, sizeof d);
    return d;
}

/* ---- the fixture: a .308 175 gr bullet with a small synthetic drag table ---------------------------------------- */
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
    s->altitude_ft = 0.0;
    s->humidity = 0.0;
    s->latitude_deg = make_nan(); /* no Coriolis */
    s->azimuth_deg = make_nan();
    s->calc_step = 0.0; /* the method default times cStepMultiplier */
    s->drag_table_size = 4;
    s->wind_count = 0;
    s->mach_data = kMach;
    s->cd_data = kCd;
    s->winds = NULL;
}

/* An engine with a method, a config and a shot. Returns NULL (after reporting) on failure. */
static BCLIBCFFI_Engine *make_engine(int32_t method, double elevation_rad)
{
    BCLIBCFFI_Engine *e = NULL;
    BCLIBCFFI_Error err;
    BCLIBCFFI_Config cfg;
    BCLIBCFFI_Shot shot;
    int32_t rc;

    clear_err(&err);
    rc = BCLIBCFFI_engine_create(&e, &err);
    CHECK_OK(rc, err);
    if (e == NULL)
        return NULL;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_method(e, method, &err);
    CHECK_OK(rc, err);
    fill_config(&cfg);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    CHECK_OK(rc, err);
    fill_shot(&shot);
    shot.barrel_elevation_rad = elevation_rad;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_OK(rc, err);
    return e;
}

/* ---- version and layout ----------------------------------------------------------------------------------------- */
static void test_version_and_layout(void)
{
    const char *v = BCLIBCFFI_get_version();
    int32_t table[BCLIBCFFI_LAYOUT_FIELD_COUNT];
    int32_t n;

    CHECK(v != NULL);
    CHECK(v != NULL && v[0] >= '0' && v[0] <= '9'); /* "MAJOR.MINOR.PATCH..." or a git describe; never empty */
    CHECK(BCLIBCFFI_ABI_VERSION_MAJOR == 3);

    n = BCLIBCFFI_get_layout(NULL, 0);
    CHECK(n == BCLIBCFFI_LAYOUT_FIELD_COUNT);
    memset(table, 0, sizeof table);
    n = BCLIBCFFI_get_layout(table, BCLIBCFFI_LAYOUT_FIELD_COUNT);
    CHECK(n == BCLIBCFFI_LAYOUT_FIELD_COUNT);
    CHECK(table[0] == (int32_t)sizeof(BCLIBCFFI_BaseTrajData)); /* the first struct: its size, then its offsets */
    CHECK(table[1] == 0);
    CHECK(table[8] == (int32_t)offsetof(BCLIBCFFI_BaseTrajData, mach));
}

/* ---- engine lifecycle and state --------------------------------------------------------------------------------- */
static void test_lifecycle_and_state(void)
{
    BCLIBCFFI_Engine *e = NULL;
    BCLIBCFFI_Error err;
    BCLIBCFFI_Config cfg, back;
    BCLIBCFFI_Shot shot;
    BCLIBCFFI_StepStats st;
    double rtol = -1.0, atol = -1.0;
    int32_t rc, i;

    clear_err(&err);
    rc = BCLIBCFFI_engine_create(&e, &err);
    CHECK_OK(rc, err);
    CHECK(e != NULL);
    CHECK(BCLIBCFFI_engine_get_method(e) == BCLIBCFFI_INTEGRATION_NONE);

    /* a fresh engine has no config */
    clear_err(&err);
    rc = BCLIBCFFI_engine_get_config(e, &back, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_LOGIC, err, "");

    fill_config(&cfg);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    CHECK_OK(rc, err);
    memset(&back, 0, sizeof back);
    clear_err(&err);
    rc = BCLIBCFFI_engine_get_config(e, &back, &err);
    CHECK_OK(rc, err);
    CHECK(back.cStepMultiplier == cfg.cStepMultiplier && back.cZeroFindingAccuracy == cfg.cZeroFindingAccuracy);
    CHECK(back.cMinimumVelocity == cfg.cMinimumVelocity && back.cMaximumDrop == cfg.cMaximumDrop);
    CHECK(back.cMaxIterations == cfg.cMaxIterations && back.cGravityConstant == cfg.cGravityConstant);
    CHECK(back.cMinimumAltitude == cfg.cMinimumAltitude);

    /* every method value is accepted and read back; the adaptive ones have tolerances, the fixed ones do not */
    for (i = 0; i < 6; ++i)
    {
        const int32_t m = kMethods[i];
        const int adaptive = m >= BCLIBCFFI_INTEGRATION_CASH_KARP;
        clear_err(&err);
        rc = BCLIBCFFI_engine_set_method(e, m, &err);
        CHECK_OK(rc, err);
        CHECK(BCLIBCFFI_engine_get_method(e) == m);
        clear_err(&err);
        rc = BCLIBCFFI_engine_get_tolerances(e, &rtol, &atol, &err);
        if (adaptive)
        {
            CHECK_OK(rc, err);
            CHECK(rtol == 1e-6 && atol == 1e-6);
            clear_err(&err);
            rc = BCLIBCFFI_engine_set_tolerances(e, 1e-8, 1e-9, &err);
            CHECK_OK(rc, err);
            rtol = atol = 0.0;
            clear_err(&err);
            rc = BCLIBCFFI_engine_get_tolerances(e, &rtol, &atol, &err);
            CHECK_OK(rc, err);
            CHECK(rtol == 1e-8 && atol == 1e-9);
        }
        else
        {
            CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "");
            clear_err(&err);
            rc = BCLIBCFFI_engine_set_tolerances(e, 1e-8, 1e-9, &err);
            CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "");
        }
    }

    /* an unknown method leaves the engine unchanged */
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_method(e, BCLIBCFFI_INTEGRATION_RK4, &err);
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_method(e, 99, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_method: unknown method");
    CHECK(BCLIBCFFI_engine_get_method(e) == BCLIBCFFI_INTEGRATION_RK4);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_method(e, -2, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_method: unknown method");
    CHECK(BCLIBCFFI_engine_get_method(e) == BCLIBCFFI_INTEGRATION_RK4);

    /* set_shot: the input contract, each violation is INVALID_ARGUMENT and leaves the engine usable */
    fill_shot(&shot);
    shot.drag_table_size = 1;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_shot: the drag table needs at least 2 points");
    fill_shot(&shot);
    shot.mach_data = NULL;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_shot: mach_data and cd_data must not be NULL");
    fill_shot(&shot);
    shot.cd_data = NULL;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_shot: mach_data and cd_data must not be NULL");
    fill_shot(&shot);
    shot.wind_count = -1;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_shot: wind_count must not be negative");
    fill_shot(&shot);
    shot.wind_count = 2;
    shot.winds = NULL;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_shot: winds must not be NULL");

    /* a good shot, then the step stats (nothing integrated yet: 0) */
    fill_shot(&shot);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_OK(rc, err);
    memset(&st, 0x55, sizeof st);
    clear_err(&err);
    rc = BCLIBCFFI_engine_get_step_stats(e, &st, &err);
    CHECK_OK(rc, err);
    CHECK(st.integration_step_count == 0 && st.accepted == 0 && st.rejected == 0);

    BCLIBCFFI_engine_destroy(e);
    BCLIBCFFI_engine_destroy(NULL); /* NULL-safe */
}

/* ---- integrate with every method ------------------------------------------------------------------------------- */
static void test_integrate_all_methods(void)
{
    const double kRange = 3000.0; /* ft of x: 1000 yd */
    double ref_height = 0.0, ref_velocity = 0.0;
    int32_t i;

    for (i = 0; i < 6; ++i)
    {
        BCLIBCFFI_Engine *e = make_engine(kMethods[i], 0.0);
        BCLIBCFFI_TrajSeq *seq = NULL;
        BCLIBCFFI_Error err;
        BCLIBCFFI_StepStats st;
        const BCLIBCFFI_TrajectoryData *rows = NULL;
        const BCLIBCFFI_BaseTrajData *steps = NULL;
        int32_t count = -1, reason = -1, nsteps = -1, rc, k;
        int monotonic = 1;

        if (e == NULL)
            continue;
        clear_err(&err);
        rc = BCLIBCFFI_traj_seq_create(&seq, &err);
        CHECK_OK(rc, err);
        CHECK(seq != NULL);

        clear_err(&err);
        rc = BCLIBCFFI_engine_integrate(e, kRange, 300.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, seq, &rows, &count, &reason, &err);
        CHECK_OK(rc, err);
        CHECK(reason == BCLIBCFFI_TERM_TARGET_RANGE_REACHED);
        CHECK(rows != NULL && count >= 10 && count <= 12); /* 0, 300, ... 3000 ft of x */
        if (rows != NULL && count >= 2)
        {
            for (k = 1; k < count; ++k)
            {
                if (!(rows[k].distance_ft > rows[k - 1].distance_ft) || !(rows[k].velocity_fps < rows[k - 1].velocity_fps) ||
                    !(rows[k].time > rows[k - 1].time))
                    monotonic = 0;
            }
            CHECK(monotonic);
            CHECK(rows[0].flag & BCLIBCFFI_TRAJ_FLAG_RANGE);
            CHECK(fabs(rows[0].velocity_fps - 2700.0) < 1.0);
            CHECK(fabs(rows[count - 1].distance_ft - kRange) < 1.0);
            CHECK(rows[count - 1].velocity_fps > 1000.0 && rows[count - 1].velocity_fps < 2000.0);
            CHECK(rows[count - 1].height_ft < -10.0 && rows[count - 1].height_ft > -400.0); /* a level shot drops */
            CHECK(rows[count - 1].reserved == 0 && rows[0].reserved == 0);
            if (i == 0)
            {
                ref_height = rows[count - 1].height_ft;
                ref_velocity = rows[count - 1].velocity_fps;
            }
            else
            {
                /* every method integrates the same ballistics: within a few percent of RK4 at 1000 yd */
                CHECK(fabs(rows[count - 1].height_ft - ref_height) < 0.05 * fabs(ref_height));
                CHECK(fabs(rows[count - 1].velocity_fps - ref_velocity) < 0.03 * ref_velocity);
            }
        }

        /* the dense stream: the accepted steps, appended in place */
        nsteps = BCLIBCFFI_traj_seq_length(seq);
        CHECK(nsteps > 10);
        steps = BCLIBCFFI_traj_seq_data(seq, &count);
        CHECK(steps != NULL && count == nsteps);
        if (steps != NULL && count > 2)
        {
            monotonic = 1;
            for (k = 1; k < count; ++k)
                if (!(steps[k].px > steps[k - 1].px) || !(steps[k].time > steps[k - 1].time))
                    monotonic = 0;
            CHECK(monotonic);
            CHECK(steps[count - 1].px >= kRange);
        }

        memset(&st, 0, sizeof st);
        clear_err(&err);
        rc = BCLIBCFFI_engine_get_step_stats(e, &st, &err);
        CHECK_OK(rc, err);
        CHECK(st.integration_step_count > 0);
        if (kMethods[i] >= BCLIBCFFI_INTEGRATION_CASH_KARP)
            CHECK(st.accepted > 0 && st.rejected >= 0);
        else
            CHECK(st.accepted == 0 && st.rejected == 0);

        BCLIBCFFI_traj_seq_destroy(seq);
        BCLIBCFFI_engine_destroy(e);
    }
}

/* ---- zero angle, max range, apex, range_for_angle --------------------------------------------------------------- */
static void test_searches(void)
{
    BCLIBCFFI_Engine *e = make_engine(BCLIBCFFI_INTEGRATION_RK4, 0.0);
    BCLIBCFFI_Error err;
    BCLIBCFFI_ZeroInit zi;
    BCLIBCFFI_ZeroPointResult zp;
    BCLIBCFFI_MaxRangeResult mr;
    BCLIBCFFI_Shot shot;
    BCLIBCFFI_BaseTrajData apex, hit;
    double angle = 0.0, angle2 = 0.0, error_ft = 1e9, range_ft = 0.0;
    int32_t rc;
    const double distance = 900.0; /* 300 yd, slant distance along a level line of sight */

    if (e == NULL)
        return;

    /* init_zero_calculation: a normal distance needs a search */
    memset(&zi, 0xCD, sizeof zi);
    clear_err(&err);
    rc = BCLIBCFFI_engine_init_zero_calculation(e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zi, &err);
    CHECK_OK(rc, err);
    CHECK(zi.status == BCLIBCFFI_ZERO_INIT_CONTINUE);
    CHECK(fabs(zi.target_x_ft - distance) < 1e-9 && fabs(zi.target_y_ft) < 1e-9);
    CHECK(zi.reserved == 0);
    /* a distance below the allowed error is not aimed: DONE */
    clear_err(&err);
    rc = BCLIBCFFI_engine_init_zero_calculation(e, 1e-3, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zi, &err);
    CHECK_OK(rc, err);
    CHECK(zi.status == BCLIBCFFI_ZERO_INIT_DONE);

    /* Newton's method: the shot fired at the answer meets the line of sight at the target */
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_angle(e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle, &err);
    CHECK_OK(rc, err);
    CHECK(angle > 0.0 && angle < 0.05);
    clear_err(&err);
    rc = BCLIBCFFI_engine_error_at_distance(e, angle, distance, 0.0, &error_ft, &hit, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(error_ft) < 0.05);
    CHECK(fabs(hit.px - distance) < 3.0);
    /* hit_out is nullable */
    clear_err(&err);
    rc = BCLIBCFFI_engine_error_at_distance(e, angle, distance, 0.0, &error_ft, NULL, &err);
    CHECK_OK(rc, err);

    /* with the Ridder fallback, and the Ridder flat arc, agree with Newton */
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_angle_with_fallback(e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle2, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(angle2 - angle) < 1e-4);
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_zero_angle(e, distance, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle2, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(angle2 - angle) < 1e-4);
    /* the lofted arc has a larger angle */
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_zero_angle(e, distance, 1, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle2, &err);
    CHECK_OK(rc, err);
    CHECK(angle2 > angle * 2.0 && angle2 < 1.6);

    /* the zero with its terminal point */
    memset(&zp, 0xCD, sizeof zp);
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_point_with_fallback(e, distance, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &err);
    CHECK_OK(rc, err);
    CHECK(zp.has_point == 1 && zp.reserved == 0);
    CHECK(fabs(zp.angle_rad - angle) < 1e-4);
    CHECK(fabs(zp.point.distance_ft - distance) < 1.0 && fabs(zp.point.height_ft) < 0.05);
    memset(&zp, 0xCD, sizeof zp);
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_zero_point(e, distance, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &zp, &err);
    CHECK_OK(rc, err);
    CHECK(zp.has_point == 1 && fabs(zp.angle_rad - angle) < 1e-4);

    /* a target beyond the maximum range (13.6 thousand ft for this shot): the Ridder forms report OUT_OF_RANGE with the
     * distance and the range; Newton alone only reports that it did not converge */
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_angle_with_fallback(e, 1.0e6, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle2, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_RANGE, err, "");
    CHECK(err.f64_0 == 1.0e6 && err.f64_1 > 3000.0 && err.f64_1 < 1.0e5);
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_zero_angle(e, 1.0e6, 0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle2, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_RANGE, err, "");
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_angle(e, 1.0e6, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &angle2, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_ZERO_FINDING, err, "");

    /* the maximum range, and range_for_angle at its angle */
    memset(&mr, 0, sizeof mr);
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_max_range(e, 0.0, 90.0, kApexIsMaxRangeRad, &mr, &err);
    CHECK_OK(rc, err);
    CHECK(mr.max_range_ft > 10000.0 && mr.max_range_ft < 60000.0);
    CHECK(mr.angle_at_max_rad > 0.3 && mr.angle_at_max_rad < 1.0);
    clear_err(&err);
    rc = BCLIBCFFI_engine_range_for_angle(e, mr.angle_at_max_rad, &range_ft, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(range_ft - mr.max_range_ft) < 0.005 * mr.max_range_ft);
    CHECK(range_ft > 0.0);
    /* and at the zero angle of 900 ft the shot comes back through the line of sight at the 900 ft of the zero */
    clear_err(&err);
    rc = BCLIBCFFI_engine_range_for_angle(e, angle, &range_ft, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(range_ft - distance) < 0.05);

    /* the apex of a shot fired upward (the searches overwrote the aim: set the shot again) */
    fill_shot(&shot);
    shot.barrel_elevation_rad = 0.1;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_OK(rc, err);
    memset(&apex, 0, sizeof apex);
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_apex(e, &apex, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(apex.vy) < 0.5);                  /* the top of the arc */
    CHECK(apex.py > 10.0 && apex.px > 100.0 && apex.time > 0.1);
    CHECK(apex.mach > 900.0 && apex.mach < 1200.0); /* the speed of sound in ft/s, not a Mach number */
    /* a level barrel has no apex to find */
    shot.barrel_elevation_rad = 0.0;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_apex(e, &apex, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "");

    /* integrate_at: the step at which x = 1500 ft */
    {
        BCLIBCFFI_BaseTrajData raw;
        BCLIBCFFI_TrajectoryData full;
        memset(&raw, 0, sizeof raw);
        memset(&full, 0, sizeof full);
        clear_err(&err);
        rc = BCLIBCFFI_engine_integrate_at(e, BCLIBCFFI_INTERP_KEY_POS_X, 1500.0, &raw, &full, &err);
        CHECK_OK(rc, err);
        CHECK(fabs(raw.px - 1500.0) < 1e-6 && fabs(full.distance_ft - 1500.0) < 1e-6);
        CHECK(raw.time > 0.3 && raw.time < 1.0);
        CHECK(full.mach > 0.5 && full.mach < 3.0);
        /* and the conversion of the same raw step */
        memset(&full, 0, sizeof full);
        clear_err(&err);
        rc = BCLIBCFFI_engine_trajectory_data_from_base(e, &raw, BCLIBCFFI_TRAJ_FLAG_RANGE, &full, &err);
        CHECK_OK(rc, err);
        CHECK(fabs(full.distance_ft - 1500.0) < 1e-6 && full.flag == BCLIBCFFI_TRAJ_FLAG_RANGE);
    }

    BCLIBCFFI_engine_destroy(e);
}

/* ---- the dense trajectory (no engine) -------------------------------------------------------------------------- */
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

static void test_traj_seq(void)
{
    BCLIBCFFI_TrajSeq *seq = NULL;
    BCLIBCFFI_Error err;
    BCLIBCFFI_BaseTrajData p, out;
    const BCLIBCFFI_BaseTrajData *data;
    int32_t rc, count = -1, i;

    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_create(&seq, &err);
    CHECK_OK(rc, err);
    CHECK(seq != NULL);
    CHECK(BCLIBCFFI_traj_seq_length(seq) == 0);
    BCLIBCFFI_traj_seq_data(seq, &count);
    CHECK(count == 0);
    CHECK(BCLIBCFFI_traj_seq_length(NULL) == 0);
    CHECK(BCLIBCFFI_traj_seq_data(NULL, &count) == NULL);

    /* get on an empty sequence */
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(seq, 0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS, err, "");

    for (i = 0; i < 6; ++i)
    {
        make_step(&p, 0.5 * i);
        clear_err(&err);
        rc = BCLIBCFFI_traj_seq_append(seq, &p, &err);
        CHECK_OK(rc, err);
        if (i == 0)
        {
            /* one step: the view is the step itself (an empty sequence may give NULL, a non-empty one never does) */
            data = BCLIBCFFI_traj_seq_data(seq, &count);
            CHECK(data != NULL && count == 1 && data[0].time == 0.0);
            CHECK(BCLIBCFFI_traj_seq_length(seq) == 1);
        }
    }
    CHECK(BCLIBCFFI_traj_seq_length(seq) == 6);
    data = BCLIBCFFI_traj_seq_data(seq, &count);
    CHECK(data != NULL && count == 6);
    CHECK(data != NULL && data[5].time == 2.5 && data[5].px == 5000.0);

    /* get: a copy; a negative index counts from the end; out of range is OUT_OF_BOUNDS with the bounds */
    memset(&out, 0, sizeof out);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(seq, 2, &out, &err);
    CHECK_OK(rc, err);
    CHECK(out.time == 1.0 && out.px == 2000.0);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(seq, -1, &out, &err);
    CHECK_OK(rc, err);
    CHECK(out.time == 2.5);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(seq, 6, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS, err, "");
    CHECK(err.f64_0 == 6.0 && err.f64_1 == 0.0 && err.f64_2 == 5.0);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(seq, -7, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS, err, "");

    /* get_at: an interpolated step by a key (time 0..2.5 s, x = 2000 t) */
    memset(&out, 0, sizeof out);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_POS_X, 3000.0, 0.0, &out, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(out.px - 3000.0) < 1e-6 && fabs(out.time - 1.5) < 1e-6);
    CHECK(fabs(out.py - (100.0 * 1.5 - 16.0 * 1.5 * 1.5)) < 1e-6);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_TIME, 1.25, 0.0, &out, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(out.time - 1.25) < 1e-9 && fabs(out.px - 2500.0) < 1e-6);
    /* a value outside the data */
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_POS_X, 99999.0, 0.0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS, err, "");
    CHECK(err.f64_0 == 99999.0 && err.f64_1 == 0.0 && err.f64_2 == 5000.0);
    /* an unknown key */
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get_at(seq, 99, 3000.0, 0.0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_get_at: unknown key");
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get_at(seq, -1, 3000.0, 0.0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_get_at: unknown key");

    /* interpolate_at needs a neighbour on each side: idx 1..count-2 */
    memset(&out, 0, sizeof out);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_interpolate_at(seq, 2, BCLIBCFFI_INTERP_KEY_TIME, 1.2, &out, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(out.time - 1.2) < 1e-9 && fabs(out.px - 2400.0) < 1e-6);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_interpolate_at(seq, 0, BCLIBCFFI_INTERP_KEY_TIME, 0.2, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_OUT_OF_BOUNDS, err, "");
    CHECK(err.f64_0 == 0.0 && err.f64_1 == 1.0 && err.f64_2 == 4.0);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_interpolate_at(seq, 2, 99, 1.2, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_interpolate_at: unknown key");

    /* the slant height at look angle 0 is y: the first y that equals the value on the way up */
    memset(&out, 0, sizeof out);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get_at_slant_height(seq, 0.0, 40.0, &out, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(out.py - 40.0) < 1e-6);

    /* the span forms read the same steps without a sequence */
    memset(&out, 0, sizeof out);
    clear_err(&err);
    rc = BCLIBCFFI_traj_get_at(data, count, BCLIBCFFI_INTERP_KEY_POS_X, 3000.0, 0.0, &out, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(out.px - 3000.0) < 1e-6);
    clear_err(&err);
    rc = BCLIBCFFI_traj_get_at(NULL, count, BCLIBCFFI_INTERP_KEY_POS_X, 3000.0, 0.0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_get_at: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_traj_get_at(data, 2, BCLIBCFFI_INTERP_KEY_POS_X, 3000.0, 0.0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_DOMAIN, err, "");

    /* NULL arguments */
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_append(NULL, &p, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_append: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_append(seq, NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_append: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(NULL, 0, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_get: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_get(seq, 0, NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_get: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_create(NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_traj_seq_create: NULL argument");

    BCLIBCFFI_traj_seq_destroy(seq);
    BCLIBCFFI_traj_seq_destroy(NULL); /* NULL-safe */
}

/* ---- error paths of the engine ---------------------------------------------------------------------------------- */
static void test_engine_errors(void)
{
    BCLIBCFFI_Engine *e = NULL;
    BCLIBCFFI_Error err;
    BCLIBCFFI_Config cfg;
    BCLIBCFFI_Shot shot;
    BCLIBCFFI_TrajSeq *seq = NULL;
    const BCLIBCFFI_TrajectoryData *rows = NULL;
    BCLIBCFFI_BaseTrajData raw;
    BCLIBCFFI_TrajectoryData full;
    double d = 0.0;
    int32_t count = 0, reason = 0, rc;
    const char *const not_ready = "BCLIBCFFI_engine_integrate: call set_config/set_shot first";

    /* NULL engine, every kind of entry */
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(NULL, 1000.0, 100.0, 0.0, 0, NULL, &rows, &count, &reason, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_integrate: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_method(NULL, 0, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_method: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_apex(NULL, &raw, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_find_apex: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_angle(NULL, 900.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_zero_angle: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_engine_create(NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_create: NULL argument");
    CHECK(BCLIBCFFI_engine_get_method(NULL) == BCLIBCFFI_INTEGRATION_NONE);

    clear_err(&err);
    rc = BCLIBCFFI_engine_create(&e, &err);
    CHECK_OK(rc, err);
    if (e == NULL)
        return;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_config: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_set_shot: NULL argument");

    /* no config, no shot: LOGIC */
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, NULL, &rows, &count, &reason, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_LOGIC, err, not_ready);

    /* a default calc_step needs the config */
    fill_shot(&shot);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_LOGIC, err, "BCLIBCFFI_engine_set_shot: ");

    fill_config(&cfg);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_shot(e, &shot, &err);
    CHECK_OK(rc, err);

    /* method NONE: an operation that has to integrate is LOGIC */
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, NULL, &rows, &count, &reason, &err);
    CHECK(rc == BCLIBCFFI_ERR_LOGIC && err.code == BCLIBCFFI_ERR_LOGIC && err.message[0] != '\0');
    CHECK(rows == NULL && count == 0 && reason == 0); /* the outputs are cleared first */

    clear_err(&err);
    rc = BCLIBCFFI_engine_set_method(e, BCLIBCFFI_INTEGRATION_RK4, &err);
    CHECK_OK(rc, err);

    /* NULL outputs */
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, NULL, NULL, &count, &reason, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_integrate: NULL argument");
    clear_err(&err);
    rc = BCLIBCFFI_engine_find_apex(e, NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_find_apex: NULL argument");

    /* an unknown key of integrate_at, in both directions */
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate_at(e, 8, 1000.0, &raw, &full, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_integrate_at: unknown key");
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate_at(e, -1, 1000.0, &raw, &full, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_engine_integrate_at: unknown key");

    /* the engine is still usable after the errors */
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE, NULL, &rows, &count, &reason, &err);
    CHECK_OK(rc, err);
    CHECK(count > 0 && reason == BCLIBCFFI_TERM_TARGET_RANGE_REACHED);

    /* a gravity constant that is not negative and finite: every operation refuses */
    cfg.cGravityConstant = 9.8;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err); /* set_config does not validate */
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, NULL, &rows, &count, &reason, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "Value error (gravity_constant must be negative and finite");
    cfg.cGravityConstant = make_nan();
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_engine_zero_angle(e, 900.0, kApexIsMaxRangeRad, kAllowedZeroErrorFt, &d, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "Value error (gravity_constant must be negative and finite");

    /* a failing integrate into a dense sequence, then destroy both: nothing is left dangling */
    fill_config(&cfg);
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_traj_seq_create(&seq, &err);
    CHECK_OK(rc, err);
    cfg.cGravityConstant = 0.0;
    clear_err(&err);
    rc = BCLIBCFFI_engine_set_config(e, &cfg, &err);
    CHECK_OK(rc, err);
    clear_err(&err);
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, seq, &rows, &count, &reason, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "Value error (gravity_constant");
    BCLIBCFFI_traj_seq_destroy(seq);

    /* err == NULL is accepted: the status is the only report */
    rc = BCLIBCFFI_engine_integrate(e, 1000.0, 100.0, 0.0, 0, NULL, &rows, &count, &reason, NULL);
    CHECK(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT);
    rc = BCLIBCFFI_engine_set_method(e, 99, NULL);
    CHECK(rc == BCLIBCFFI_ERR_INVALID_ARGUMENT);

    BCLIBCFFI_engine_destroy(e);
}

/* ---- the stateless helpers and the interpolation functions ------------------------------------------------------ */
static void test_helpers(void)
{
    BCLIBCFFI_Error err;
    BCLIBCFFI_BaseTrajData p0, p1, p2, out;
    BCLIBCFFI_TrajectoryData t0, t1, t2, tout;
    double y = 0.0;
    int32_t rc;

    CHECK(fabs(BCLIBCFFI_calculate_energy(175.0, 2700.0) - 175.0 * 2700.0 * 2700.0 / 450400.0) < 1e-6);
    CHECK(BCLIBCFFI_calculate_ogw(175.0, 2700.0) > 0.0);
    CHECK(fabs(BCLIBCFFI_get_correction(900.0, 0.0)) < 1e-12);
    CHECK(BCLIBCFFI_get_correction(900.0, 9.0) > 0.0);
    /* a cubic Hermite segment from (0, 0) to (1, 1) with slopes 1 is the line y = x */
    CHECK(fabs(BCLIBCFFI_hermite(0.25, 0.0, 1.0, 0.0, 1.0, 1.0, 1.0) - 0.25) < 1e-12);
    CHECK(fabs(BCLIBCFFI_interpolate_3pt(1.5, 0.0, 1.0, 2.0, 0.0, 2.0, 4.0) - 3.0) < 1e-12);

    clear_err(&err);
    rc = BCLIBCFFI_interpolate_2pt(1.5, 1.0, 10.0, 2.0, 20.0, &y, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(y - 15.0) < 1e-12);
    clear_err(&err);
    rc = BCLIBCFFI_interpolate_2pt(1.5, 1.0, 10.0, 1.0, 20.0, &y, &err); /* a zero-width segment */
    CHECK(rc == BCLIBCFFI_ERR_DOMAIN && err.code == BCLIBCFFI_ERR_DOMAIN && err.message[0] != '\0');
    clear_err(&err);
    rc = BCLIBCFFI_interpolate_2pt(1.5, 1.0, 10.0, 2.0, 20.0, NULL, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_interpolate_2pt: NULL argument");

    make_step(&p0, 0.0);
    make_step(&p1, 1.0);
    make_step(&p2, 2.0);
    memset(&out, 0, sizeof out);
    clear_err(&err);
    rc = BCLIBCFFI_base_traj_interpolate(BCLIBCFFI_INTERP_KEY_TIME, 0.5, &p0, &p1, &p2, &out, &err);
    CHECK_OK(rc, err);
    CHECK(fabs(out.time - 0.5) < 1e-9 && fabs(out.px - 1000.0) < 1e-6);
    clear_err(&err);
    rc = BCLIBCFFI_base_traj_interpolate(99, 0.5, &p0, &p1, &p2, &out, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_base_traj_interpolate: unknown key");

    memset(&t0, 0, sizeof t0);
    t1 = t0;
    t2 = t0;
    t0.time = 0.0;
    t1.time = 1.0;
    t2.time = 2.0;
    t0.distance_ft = 0.0;
    t1.distance_ft = 100.0;
    t2.distance_ft = 200.0;
    memset(&tout, 0, sizeof tout);
    clear_err(&err);
    rc = BCLIBCFFI_interpolate_trajectory_data(BCLIBCFFI_TRAJ_KEY_TIME, 0.5, &t0, &t1, &t2, 0, BCLIBCFFI_INTERP_LINEAR, &tout,
                                               &err);
    CHECK_OK(rc, err);
    CHECK(fabs(tout.time - 0.5) < 1e-9 && fabs(tout.distance_ft - 50.0) < 1e-9 && tout.reserved == 0);
    clear_err(&err);
    rc = BCLIBCFFI_interpolate_trajectory_data(99, 0.5, &t0, &t1, &t2, 0, BCLIBCFFI_INTERP_LINEAR, &tout, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_interpolate_trajectory_data: unknown key");
    clear_err(&err);
    rc = BCLIBCFFI_interpolate_trajectory_data(BCLIBCFFI_TRAJ_KEY_TIME, 0.5, &t0, &t1, &t2, 0, 99, &tout, &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_INVALID_ARGUMENT, err, "BCLIBCFFI_interpolate_trajectory_data: unknown method");
    clear_err(&err);
    rc = BCLIBCFFI_interpolate_trajectory_data(BCLIBCFFI_TRAJ_KEY_FLAG, 0.5, &t0, &t1, &t2, 0, BCLIBCFFI_INTERP_LINEAR, &tout,
                                               &err);
    CHECK_ERR(rc, BCLIBCFFI_ERR_LOGIC, err, "Cannot interpolate by unsupported key");
}

int main(void)
{
    test_version_and_layout();
    test_lifecycle_and_state();
    test_integrate_all_methods();
    test_searches();
    test_traj_seq();
    test_engine_errors();
    test_helpers();

    if (failures != 0)
    {
        fprintf(stderr, "test_ffi_c99_consumer: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("test_ffi_c99_consumer: ok (%d checks)\n", checks);
    return 0;
}
