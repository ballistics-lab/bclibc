/*
 * ABI v3 layout contract (plan section 1.1, 1.3, 1.4, 1.6; roadmap phase 2).
 *
 * Pure C99: built with -std=c99 -Wall -Wextra -pedantic -Werror (tests/CMakeLists.txt). The header must compile as C99.
 *
 * What is checked:
 *   1. the value of every enum constant of section 1.3 (the status codes with 5 reserved, the methods with NONE = -1);
 *   2. sizeof, offsetof and the exact C type of every struct member of section 1.4, with the offsets of every target
 *      except the pointer tail (Shot.mach_data, cd_data, winds): those are derived from sizeof(void *);
 *   3. BCLIBCFFI_get_layout() against BCLIBCFFI_LAYOUT_FIELD_COUNT and against offsetof()/sizeof() (section 1.6);
 *   4. the opaque handles are usable as pointers.
 *
 * C99 has no _Static_assert (C11), and -pedantic warns about it. BC_STATIC_ASSERT is the C99 form: a typedef of an
 * array whose size is negative when the condition is false. One use per source line.
 *
 * Which header: BCLIBCFFI_TEST_HEADER (set by tests/CMakeLists.txt; the default is the public header). The header must
 * define BCLIBCFFI_LAYOUT_FIELD_COUNT, which v2 refers to in a comment and never defines (audit 2.11).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef BCLIBCFFI_TEST_HEADER
#define BCLIBCFFI_TEST_HEADER "bclibc/ffi/bclibc_ffi.h"
#endif
#include BCLIBCFFI_TEST_HEADER

#ifndef BCLIBCFFI_LAYOUT_FIELD_COUNT
#error "the ABI v3 header must define BCLIBCFFI_LAYOUT_FIELD_COUNT (plan 1.5, 1.6)"
#endif

#define BC_CAT2(a, b) a##b
#define BC_CAT(a, b) BC_CAT2(a, b)
#define BC_STATIC_ASSERT(cond) typedef char BC_CAT(bc_static_assert_line_, __LINE__)[(cond) ? 1 : -1]

/* Pointer-dependent numbers. Struct doubles align to 8 everywhere except i386 (4); the alignment is measured. */
#define BC_PTR ((size_t)sizeof(void *))
struct bc_align_probe
{
    char c;
    double d;
};
#define BC_DALIGN ((size_t)offsetof(struct bc_align_probe, d))
#define BC_ROUND_UP(n, a) ((((size_t)(n)) + (a)-1) / (a) * (a))

/* ---- Struct size and member checks. ---------------------------------------------------------------------------- */
#define BC_SIZE(T, bytes) BC_STATIC_ASSERT(sizeof(T) == (size_t)(bytes))
#define BC_MEMBER_SIZE(T, m) ((size_t)sizeof(((T *)0)->m))
/* One member: offset and size. */
#define BC_D(T, m, off)                                                                                                \
    BC_STATIC_ASSERT(offsetof(T, m) == (size_t)(off) && BC_MEMBER_SIZE(T, m) == sizeof(double))
#define BC_I(T, m, off)                                                                                                \
    BC_STATIC_ASSERT(offsetof(T, m) == (size_t)(off) && BC_MEMBER_SIZE(T, m) == sizeof(int32_t))
#define BC_S(T, m, off, bytes)                                                                                         \
    BC_STATIC_ASSERT(offsetof(T, m) == (size_t)(off) && BC_MEMBER_SIZE(T, m) == (size_t)(bytes))
/* A pointer member: the offset is a function of the pointer size (the plan's "pointer tail"). */
#define BC_P(T, m, off) BC_STATIC_ASSERT(offsetof(T, m) == (size_t)(off) && BC_MEMBER_SIZE(T, m) == BC_PTR)

BC_STATIC_ASSERT(sizeof(int32_t) == 4);
BC_STATIC_ASSERT(sizeof(double) == 8);
BC_STATIC_ASSERT(BC_PTR == 4 || BC_PTR == 8);
BC_STATIC_ASSERT(BC_DALIGN == 4 || BC_DALIGN == 8);

/* BaseTrajData: 64 bytes, 8 doubles. */
BC_SIZE(BCLIBCFFI_BaseTrajData, 64);
BC_D(BCLIBCFFI_BaseTrajData, time, 0);
BC_D(BCLIBCFFI_BaseTrajData, px, 8);
BC_D(BCLIBCFFI_BaseTrajData, py, 16);
BC_D(BCLIBCFFI_BaseTrajData, pz, 24);
BC_D(BCLIBCFFI_BaseTrajData, vx, 32);
BC_D(BCLIBCFFI_BaseTrajData, vy, 40);
BC_D(BCLIBCFFI_BaseTrajData, vz, 48);
BC_D(BCLIBCFFI_BaseTrajData, mach, 56);

/* TrajectoryData: 128 bytes on every target (the reserved member removes the i386 124/128 difference). */
BC_SIZE(BCLIBCFFI_TrajectoryData, 128);
BC_D(BCLIBCFFI_TrajectoryData, time, 0);
BC_D(BCLIBCFFI_TrajectoryData, distance_ft, 8);
BC_D(BCLIBCFFI_TrajectoryData, velocity_fps, 16);
BC_D(BCLIBCFFI_TrajectoryData, mach, 24);
BC_D(BCLIBCFFI_TrajectoryData, height_ft, 32);
BC_D(BCLIBCFFI_TrajectoryData, slant_height_ft, 40);
BC_D(BCLIBCFFI_TrajectoryData, drop_angle_rad, 48);
BC_D(BCLIBCFFI_TrajectoryData, windage_ft, 56);
BC_D(BCLIBCFFI_TrajectoryData, windage_angle_rad, 64);
BC_D(BCLIBCFFI_TrajectoryData, slant_distance_ft, 72);
BC_D(BCLIBCFFI_TrajectoryData, angle_rad, 80);
BC_D(BCLIBCFFI_TrajectoryData, density_ratio, 88);
BC_D(BCLIBCFFI_TrajectoryData, drag, 96);
BC_D(BCLIBCFFI_TrajectoryData, energy_ft_lb, 104);
BC_D(BCLIBCFFI_TrajectoryData, ogw_lb, 112);
BC_I(BCLIBCFFI_TrajectoryData, flag, 120);
BC_I(BCLIBCFFI_TrajectoryData, reserved, 124);

/* Error: 744 bytes. f64_0 is at 520 on every target because reserved0 comes first (plan 1.4 notes). */
BC_SIZE(BCLIBCFFI_Error, 744);
BC_I(BCLIBCFFI_Error, code, 0);
BC_I(BCLIBCFFI_Error, reserved0, 4);
BC_S(BCLIBCFFI_Error, message, 8, 512);
BC_D(BCLIBCFFI_Error, f64_0, 520);
BC_D(BCLIBCFFI_Error, f64_1, 528);
BC_D(BCLIBCFFI_Error, f64_2, 536);
BC_I(BCLIBCFFI_Error, i32_0, 544);
BC_I(BCLIBCFFI_Error, reserved1, 548);
BC_S(BCLIBCFFI_Error, raw_data, 552, 64);
BC_S(BCLIBCFFI_Error, full_data, 616, 128);

/* Config: 56 bytes. */
BC_SIZE(BCLIBCFFI_Config, 56);
BC_D(BCLIBCFFI_Config, cStepMultiplier, 0);
BC_D(BCLIBCFFI_Config, cZeroFindingAccuracy, 8);
BC_D(BCLIBCFFI_Config, cMinimumVelocity, 16);
BC_D(BCLIBCFFI_Config, cMaximumDrop, 24);
BC_I(BCLIBCFFI_Config, cMaxIterations, 32);
BC_I(BCLIBCFFI_Config, reserved, 36);
BC_D(BCLIBCFFI_Config, cGravityConstant, 40);
BC_D(BCLIBCFFI_Config, cMinimumAltitude, 48);

/* Wind: 32 bytes. */
BC_SIZE(BCLIBCFFI_Wind, 32);
BC_D(BCLIBCFFI_Wind, velocity_fps, 0);
BC_D(BCLIBCFFI_Wind, direction_from_rad, 8);
BC_D(BCLIBCFFI_Wind, until_distance_ft, 16);
BC_D(BCLIBCFFI_Wind, max_distance_ft, 24);

/* Shot: 176 bytes with 8-byte pointers, 168 on wasm32 (4-byte pointers, 8-byte double alignment), 164 on i386.
 * Everything before the pointer tail (offset 152) is the same everywhere. */
BC_SIZE(BCLIBCFFI_Shot, BC_ROUND_UP(152 + 3 * BC_PTR, BC_DALIGN));
BC_STATIC_ASSERT(sizeof(BCLIBCFFI_Shot) == (BC_PTR == 8 ? 176u : (BC_DALIGN == 8 ? 168u : 164u)));
BC_D(BCLIBCFFI_Shot, bc, 0);
BC_D(BCLIBCFFI_Shot, weight_grain, 8);
BC_D(BCLIBCFFI_Shot, diameter_inch, 16);
BC_D(BCLIBCFFI_Shot, length_inch, 24);
BC_D(BCLIBCFFI_Shot, muzzle_velocity_fps, 32);
BC_D(BCLIBCFFI_Shot, sight_height_ft, 40);
BC_D(BCLIBCFFI_Shot, twist_inch, 48);
BC_D(BCLIBCFFI_Shot, temp_c, 56);
BC_D(BCLIBCFFI_Shot, pressure_hpa, 64);
BC_D(BCLIBCFFI_Shot, altitude_ft, 72);
BC_D(BCLIBCFFI_Shot, humidity, 80);
BC_D(BCLIBCFFI_Shot, look_angle_rad, 88);
BC_D(BCLIBCFFI_Shot, barrel_elevation_rad, 96);
BC_D(BCLIBCFFI_Shot, barrel_azimuth_rad, 104);
BC_D(BCLIBCFFI_Shot, cant_angle_rad, 112);
BC_D(BCLIBCFFI_Shot, latitude_deg, 120);
BC_D(BCLIBCFFI_Shot, azimuth_deg, 128);
BC_D(BCLIBCFFI_Shot, calc_step, 136);
BC_I(BCLIBCFFI_Shot, drag_table_size, 144);
BC_I(BCLIBCFFI_Shot, wind_count, 148);
/* The pointer tail: 152, then 160 / 156, then 168 / 160 (64-bit / 32-bit). */
BC_P(BCLIBCFFI_Shot, mach_data, 152);
BC_P(BCLIBCFFI_Shot, cd_data, 152 + BC_PTR);
BC_P(BCLIBCFFI_Shot, winds, 152 + 2 * BC_PTR);

/* MaxRangeResult: 16 bytes. */
BC_SIZE(BCLIBCFFI_MaxRangeResult, 16);
BC_D(BCLIBCFFI_MaxRangeResult, max_range_ft, 0);
BC_D(BCLIBCFFI_MaxRangeResult, angle_at_max_rad, 8);

/* ZeroPointResult: 144 bytes. */
BC_SIZE(BCLIBCFFI_ZeroPointResult, 144);
BC_D(BCLIBCFFI_ZeroPointResult, angle_rad, 0);
BC_S(BCLIBCFFI_ZeroPointResult, point, 8, 128);
BC_I(BCLIBCFFI_ZeroPointResult, has_point, 136);
BC_I(BCLIBCFFI_ZeroPointResult, reserved, 140);

/* ZeroInit: 48 bytes. */
BC_SIZE(BCLIBCFFI_ZeroInit, 48);
BC_I(BCLIBCFFI_ZeroInit, status, 0);
BC_I(BCLIBCFFI_ZeroInit, reserved, 4);
BC_D(BCLIBCFFI_ZeroInit, look_angle_rad, 8);
BC_D(BCLIBCFFI_ZeroInit, slant_range_ft, 16);
BC_D(BCLIBCFFI_ZeroInit, target_x_ft, 24);
BC_D(BCLIBCFFI_ZeroInit, target_y_ft, 32);
BC_D(BCLIBCFFI_ZeroInit, start_height_ft, 40);

/* StepStats: 16 bytes. */
BC_SIZE(BCLIBCFFI_StepStats, 16);
BC_I(BCLIBCFFI_StepStats, integration_step_count, 0);
BC_I(BCLIBCFFI_StepStats, accepted, 4);
BC_I(BCLIBCFFI_StepStats, rejected, 8);
BC_I(BCLIBCFFI_StepStats, reserved, 12);

/* ---- Enum values (plan 1.3). ------------------------------------------------------------------------------------ */
/* An enum value must survive the trip through int32_t, the type every member and parameter carries it in. */
#define BC_ENUM(name, value)                                                                                           \
    BC_STATIC_ASSERT((name) == (value) && (long)(int32_t)(name) == (long)(name))

/* Status: 5 is reserved (it was GENERIC in v2) and is never returned; the other values keep their v2 numbers. */
BC_ENUM(BCLIBCFFI_OK, 0);
BC_ENUM(BCLIBCFFI_ERR_SOLVER_RUNTIME, 1);
BC_ENUM(BCLIBCFFI_ERR_OUT_OF_RANGE, 2);
BC_ENUM(BCLIBCFFI_ERR_ZERO_FINDING, 3);
BC_ENUM(BCLIBCFFI_ERR_INTERCEPTION, 4);
BC_ENUM(BCLIBCFFI_ERR_DOMAIN, 6);
BC_ENUM(BCLIBCFFI_ERR_INVALID_ARGUMENT, 7);
BC_ENUM(BCLIBCFFI_ERR_OUT_OF_BOUNDS, 8);
BC_ENUM(BCLIBCFFI_ERR_LOGIC, 9);
BC_ENUM(BCLIBCFFI_ERR_RUNTIME, 10);

/* Integration method: NONE is -1 (empty integrate_func), so this enum is signed. */
BC_ENUM(BCLIBCFFI_INTEGRATION_NONE, -1);
BC_ENUM(BCLIBCFFI_INTEGRATION_RK4, 0);
BC_ENUM(BCLIBCFFI_INTEGRATION_EULER, 1);
BC_ENUM(BCLIBCFFI_INTEGRATION_VELOCITY_VERLET, 2);
BC_ENUM(BCLIBCFFI_INTEGRATION_CASH_KARP, 3);
BC_ENUM(BCLIBCFFI_INTEGRATION_DORMAND_PRINCE, 4);
BC_ENUM(BCLIBCFFI_INTEGRATION_TSITOURAS, 5);

/* TrajFlag (core BCLIBC_TrajFlag, base_types.hpp:90). */
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_NONE, 0);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_ZERO_UP, 1);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN, 2);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_ZERO, 3);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_MACH, 4);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_RANGE, 8);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_APEX, 16);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_ALL, 31);
BC_ENUM(BCLIBCFFI_TRAJ_FLAG_MRT, 32);

/* TerminationReason (0..5, core BCLIBC_TerminationReason, base_types.hpp:78). */
BC_ENUM(BCLIBCFFI_TERM_NO_TERMINATE, 0);
BC_ENUM(BCLIBCFFI_TERM_TARGET_RANGE_REACHED, 1);
BC_ENUM(BCLIBCFFI_TERM_MINIMUM_VELOCITY_REACHED, 2);
BC_ENUM(BCLIBCFFI_TERM_MAXIMUM_DROP_REACHED, 3);
BC_ENUM(BCLIBCFFI_TERM_MINIMUM_ALTITUDE_REACHED, 4);
BC_ENUM(BCLIBCFFI_TERM_HANDLER_REQUESTED_STOP, 5);

/* BaseTrajInterpKey (TIME 0 .. VEL_Z 7, core BCLIBC_BaseTrajData_InterpKey, traj_data.hpp:43). */
BC_ENUM(BCLIBCFFI_INTERP_KEY_TIME, 0);
BC_ENUM(BCLIBCFFI_INTERP_KEY_MACH, 1);
BC_ENUM(BCLIBCFFI_INTERP_KEY_POS_X, 2);
BC_ENUM(BCLIBCFFI_INTERP_KEY_POS_Y, 3);
BC_ENUM(BCLIBCFFI_INTERP_KEY_POS_Z, 4);
BC_ENUM(BCLIBCFFI_INTERP_KEY_VEL_X, 5);
BC_ENUM(BCLIBCFFI_INTERP_KEY_VEL_Y, 6);
BC_ENUM(BCLIBCFFI_INTERP_KEY_VEL_Z, 7);

/* TrajectoryInterpKey (0..15, core BCLIBC_TrajectoryData_InterpKey, traj_data.hpp:60). */
BC_ENUM(BCLIBCFFI_TRAJ_KEY_TIME, 0);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_DISTANCE, 1);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_VELOCITY, 2);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_MACH, 3);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_HEIGHT, 4);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_SLANT_HEIGHT, 5);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_DROP_ANGLE, 6);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_WINDAGE, 7);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_WINDAGE_ANGLE, 8);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_SLANT_DISTANCE, 9);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_ANGLE, 10);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_DENSITY_RATIO, 11);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_DRAG, 12);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_ENERGY, 13);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_OGW, 14);
BC_ENUM(BCLIBCFFI_TRAJ_KEY_FLAG, 15);

/* InterpMethod (PCHIP 0, LINEAR 1) and ZeroInitStatus (CONTINUE 0, DONE 1). */
BC_ENUM(BCLIBCFFI_INTERP_PCHIP, 0);
BC_ENUM(BCLIBCFFI_INTERP_LINEAR, 1);
BC_ENUM(BCLIBCFFI_ZERO_INIT_CONTINUE, 0);
BC_ENUM(BCLIBCFFI_ZERO_INIT_DONE, 1);

/* ---- Exact member types (plan 1.1: every scalar is double, int32_t, char[], a pointer or an opaque handle; enums are
 * carried as int32_t). Taking the address into a pointer of the exact type is a constraint violation, and with -Werror
 * a compile error, if the member has another type (an enum, long, int64_t, float, bool). -------------------------- */
#define BC_TYPE_D(T, m)                                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        T v_;                                                                                                          \
        double *p_ = &v_.m;                                                                                            \
        (void)p_;                                                                                                      \
    } while (0)
#define BC_TYPE_I(T, m)                                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        T v_;                                                                                                          \
        int32_t *p_ = &v_.m;                                                                                           \
        (void)p_;                                                                                                      \
    } while (0)
/* char message[512]: a pointer to an array needs the array declarator, so it has its own form. */
#define BC_TYPE_CHARS(T, m, n)                                                                                         \
    do                                                                                                                 \
    {                                                                                                                  \
        T v_;                                                                                                          \
        char(*p_)[n] = &v_.m;                                                                                          \
        (void)p_;                                                                                                      \
    } while (0)
#define BC_TYPE_AS(T, m, ty)                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        T v_;                                                                                                          \
        ty *p_ = &v_.m;                                                                                                \
        (void)p_;                                                                                                      \
    } while (0)

static void check_member_types(void)
{
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, time);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, px);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, py);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, pz);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, vx);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, vy);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, vz);
    BC_TYPE_D(BCLIBCFFI_BaseTrajData, mach);

    BC_TYPE_D(BCLIBCFFI_TrajectoryData, time);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, distance_ft);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, velocity_fps);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, mach);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, height_ft);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, slant_height_ft);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, drop_angle_rad);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, windage_ft);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, windage_angle_rad);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, slant_distance_ft);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, angle_rad);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, density_ratio);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, drag);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, energy_ft_lb);
    BC_TYPE_D(BCLIBCFFI_TrajectoryData, ogw_lb);
    BC_TYPE_I(BCLIBCFFI_TrajectoryData, flag);
    BC_TYPE_I(BCLIBCFFI_TrajectoryData, reserved);

    BC_TYPE_I(BCLIBCFFI_Error, code);
    BC_TYPE_I(BCLIBCFFI_Error, reserved0);
    BC_TYPE_CHARS(BCLIBCFFI_Error, message, 512);
    BC_TYPE_D(BCLIBCFFI_Error, f64_0);
    BC_TYPE_D(BCLIBCFFI_Error, f64_1);
    BC_TYPE_D(BCLIBCFFI_Error, f64_2);
    BC_TYPE_I(BCLIBCFFI_Error, i32_0);
    BC_TYPE_I(BCLIBCFFI_Error, reserved1);
    BC_TYPE_AS(BCLIBCFFI_Error, raw_data, BCLIBCFFI_BaseTrajData);
    BC_TYPE_AS(BCLIBCFFI_Error, full_data, BCLIBCFFI_TrajectoryData);

    BC_TYPE_D(BCLIBCFFI_Config, cStepMultiplier);
    BC_TYPE_D(BCLIBCFFI_Config, cZeroFindingAccuracy);
    BC_TYPE_D(BCLIBCFFI_Config, cMinimumVelocity);
    BC_TYPE_D(BCLIBCFFI_Config, cMaximumDrop);
    BC_TYPE_I(BCLIBCFFI_Config, cMaxIterations);
    BC_TYPE_I(BCLIBCFFI_Config, reserved);
    BC_TYPE_D(BCLIBCFFI_Config, cGravityConstant);
    BC_TYPE_D(BCLIBCFFI_Config, cMinimumAltitude);

    BC_TYPE_D(BCLIBCFFI_Wind, velocity_fps);
    BC_TYPE_D(BCLIBCFFI_Wind, direction_from_rad);
    BC_TYPE_D(BCLIBCFFI_Wind, until_distance_ft);
    BC_TYPE_D(BCLIBCFFI_Wind, max_distance_ft);

    BC_TYPE_D(BCLIBCFFI_Shot, bc);
    BC_TYPE_D(BCLIBCFFI_Shot, weight_grain);
    BC_TYPE_D(BCLIBCFFI_Shot, diameter_inch);
    BC_TYPE_D(BCLIBCFFI_Shot, length_inch);
    BC_TYPE_D(BCLIBCFFI_Shot, muzzle_velocity_fps);
    BC_TYPE_D(BCLIBCFFI_Shot, sight_height_ft);
    BC_TYPE_D(BCLIBCFFI_Shot, twist_inch);
    BC_TYPE_D(BCLIBCFFI_Shot, temp_c);
    BC_TYPE_D(BCLIBCFFI_Shot, pressure_hpa);
    BC_TYPE_D(BCLIBCFFI_Shot, altitude_ft);
    BC_TYPE_D(BCLIBCFFI_Shot, humidity);
    BC_TYPE_D(BCLIBCFFI_Shot, look_angle_rad);
    BC_TYPE_D(BCLIBCFFI_Shot, barrel_elevation_rad);
    BC_TYPE_D(BCLIBCFFI_Shot, barrel_azimuth_rad);
    BC_TYPE_D(BCLIBCFFI_Shot, cant_angle_rad);
    BC_TYPE_D(BCLIBCFFI_Shot, latitude_deg);
    BC_TYPE_D(BCLIBCFFI_Shot, azimuth_deg);
    BC_TYPE_D(BCLIBCFFI_Shot, calc_step);
    BC_TYPE_I(BCLIBCFFI_Shot, drag_table_size);
    BC_TYPE_I(BCLIBCFFI_Shot, wind_count);
    BC_TYPE_AS(BCLIBCFFI_Shot, mach_data, const double *);
    BC_TYPE_AS(BCLIBCFFI_Shot, cd_data, const double *);
    BC_TYPE_AS(BCLIBCFFI_Shot, winds, const BCLIBCFFI_Wind *);

    BC_TYPE_D(BCLIBCFFI_MaxRangeResult, max_range_ft);
    BC_TYPE_D(BCLIBCFFI_MaxRangeResult, angle_at_max_rad);

    BC_TYPE_D(BCLIBCFFI_ZeroPointResult, angle_rad);
    BC_TYPE_AS(BCLIBCFFI_ZeroPointResult, point, BCLIBCFFI_TrajectoryData);
    BC_TYPE_I(BCLIBCFFI_ZeroPointResult, has_point);
    BC_TYPE_I(BCLIBCFFI_ZeroPointResult, reserved);

    BC_TYPE_I(BCLIBCFFI_ZeroInit, status);
    BC_TYPE_I(BCLIBCFFI_ZeroInit, reserved);
    BC_TYPE_D(BCLIBCFFI_ZeroInit, look_angle_rad);
    BC_TYPE_D(BCLIBCFFI_ZeroInit, slant_range_ft);
    BC_TYPE_D(BCLIBCFFI_ZeroInit, target_x_ft);
    BC_TYPE_D(BCLIBCFFI_ZeroInit, target_y_ft);
    BC_TYPE_D(BCLIBCFFI_ZeroInit, start_height_ft);

    BC_TYPE_I(BCLIBCFFI_StepStats, integration_step_count);
    BC_TYPE_I(BCLIBCFFI_StepStats, accepted);
    BC_TYPE_I(BCLIBCFFI_StepStats, rejected);
    BC_TYPE_I(BCLIBCFFI_StepStats, reserved);
}

/* ---- Opaque handles: pointers only (plan 1.2). They are incomplete types, so this compiles and nothing more can. -- */
static int check_opaque_handles(void)
{
    BCLIBCFFI_Engine *eng = NULL;
    BCLIBCFFI_TrajSeq *seq = NULL;
    BCLIBCFFI_Engine **eng_out = &eng;
    BCLIBCFFI_TrajSeq **seq_out = &seq;
    const BCLIBCFFI_Engine *ceng = eng;
    const BCLIBCFFI_TrajSeq *cseq = seq;
    return eng_out != NULL && seq_out != NULL && ceng == NULL && cseq == NULL;
}

/* ---- get_layout() (plan 1.5, 1.6; open question Q4 positional format, see the report). ------------------------------
 * Positional list in the order of the plan's section 1.4 table: for every struct, sizeof then the offsetof of every
 * member in table order, reserved members and nested struct members included, a char[] counted once. */
#define BC_MAX_LAYOUT 256
static int32_t expected_layout[BC_MAX_LAYOUT];
static int expected_n = 0;

#define BC_EXP_SIZE(T) (expected_layout[expected_n++] = (int32_t)sizeof(T))
#define BC_EXP_OFF(T, m) (expected_layout[expected_n++] = (int32_t)offsetof(T, m))

/* The count of values the plan's table gives: 10 sizeofs plus 87 members. */
#define BC_EXPECTED_FIELD_COUNT 97
BC_STATIC_ASSERT(BCLIBCFFI_LAYOUT_FIELD_COUNT == BC_EXPECTED_FIELD_COUNT);
BC_STATIC_ASSERT(BCLIBCFFI_LAYOUT_FIELD_COUNT > 0 && BCLIBCFFI_LAYOUT_FIELD_COUNT <= BC_MAX_LAYOUT);
/* The version of the interface (the layout above is version 3.0.0; a layout change is a major bump). */
BC_STATIC_ASSERT(BCLIBCFFI_ABI_VERSION_MAJOR == 3 && BCLIBCFFI_ABI_VERSION_MINOR == 0 && BCLIBCFFI_ABI_VERSION_PATCH == 0);

static void build_expected_layout(void)
{
    BC_EXP_SIZE(BCLIBCFFI_BaseTrajData);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, time);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, px);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, py);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, pz);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, vx);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, vy);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, vz);
    BC_EXP_OFF(BCLIBCFFI_BaseTrajData, mach);

    BC_EXP_SIZE(BCLIBCFFI_TrajectoryData);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, time);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, distance_ft);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, velocity_fps);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, mach);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, height_ft);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, slant_height_ft);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, drop_angle_rad);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, windage_ft);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, windage_angle_rad);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, slant_distance_ft);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, angle_rad);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, density_ratio);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, drag);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, energy_ft_lb);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, ogw_lb);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, flag);
    BC_EXP_OFF(BCLIBCFFI_TrajectoryData, reserved);

    BC_EXP_SIZE(BCLIBCFFI_Error);
    BC_EXP_OFF(BCLIBCFFI_Error, code);
    BC_EXP_OFF(BCLIBCFFI_Error, reserved0);
    BC_EXP_OFF(BCLIBCFFI_Error, message);
    BC_EXP_OFF(BCLIBCFFI_Error, f64_0);
    BC_EXP_OFF(BCLIBCFFI_Error, f64_1);
    BC_EXP_OFF(BCLIBCFFI_Error, f64_2);
    BC_EXP_OFF(BCLIBCFFI_Error, i32_0);
    BC_EXP_OFF(BCLIBCFFI_Error, reserved1);
    BC_EXP_OFF(BCLIBCFFI_Error, raw_data);
    BC_EXP_OFF(BCLIBCFFI_Error, full_data);

    BC_EXP_SIZE(BCLIBCFFI_Config);
    BC_EXP_OFF(BCLIBCFFI_Config, cStepMultiplier);
    BC_EXP_OFF(BCLIBCFFI_Config, cZeroFindingAccuracy);
    BC_EXP_OFF(BCLIBCFFI_Config, cMinimumVelocity);
    BC_EXP_OFF(BCLIBCFFI_Config, cMaximumDrop);
    BC_EXP_OFF(BCLIBCFFI_Config, cMaxIterations);
    BC_EXP_OFF(BCLIBCFFI_Config, reserved);
    BC_EXP_OFF(BCLIBCFFI_Config, cGravityConstant);
    BC_EXP_OFF(BCLIBCFFI_Config, cMinimumAltitude);

    BC_EXP_SIZE(BCLIBCFFI_Wind);
    BC_EXP_OFF(BCLIBCFFI_Wind, velocity_fps);
    BC_EXP_OFF(BCLIBCFFI_Wind, direction_from_rad);
    BC_EXP_OFF(BCLIBCFFI_Wind, until_distance_ft);
    BC_EXP_OFF(BCLIBCFFI_Wind, max_distance_ft);

    BC_EXP_SIZE(BCLIBCFFI_Shot);
    BC_EXP_OFF(BCLIBCFFI_Shot, bc);
    BC_EXP_OFF(BCLIBCFFI_Shot, weight_grain);
    BC_EXP_OFF(BCLIBCFFI_Shot, diameter_inch);
    BC_EXP_OFF(BCLIBCFFI_Shot, length_inch);
    BC_EXP_OFF(BCLIBCFFI_Shot, muzzle_velocity_fps);
    BC_EXP_OFF(BCLIBCFFI_Shot, sight_height_ft);
    BC_EXP_OFF(BCLIBCFFI_Shot, twist_inch);
    BC_EXP_OFF(BCLIBCFFI_Shot, temp_c);
    BC_EXP_OFF(BCLIBCFFI_Shot, pressure_hpa);
    BC_EXP_OFF(BCLIBCFFI_Shot, altitude_ft);
    BC_EXP_OFF(BCLIBCFFI_Shot, humidity);
    BC_EXP_OFF(BCLIBCFFI_Shot, look_angle_rad);
    BC_EXP_OFF(BCLIBCFFI_Shot, barrel_elevation_rad);
    BC_EXP_OFF(BCLIBCFFI_Shot, barrel_azimuth_rad);
    BC_EXP_OFF(BCLIBCFFI_Shot, cant_angle_rad);
    BC_EXP_OFF(BCLIBCFFI_Shot, latitude_deg);
    BC_EXP_OFF(BCLIBCFFI_Shot, azimuth_deg);
    BC_EXP_OFF(BCLIBCFFI_Shot, calc_step);
    BC_EXP_OFF(BCLIBCFFI_Shot, drag_table_size);
    BC_EXP_OFF(BCLIBCFFI_Shot, wind_count);
    BC_EXP_OFF(BCLIBCFFI_Shot, mach_data);
    BC_EXP_OFF(BCLIBCFFI_Shot, cd_data);
    BC_EXP_OFF(BCLIBCFFI_Shot, winds);

    BC_EXP_SIZE(BCLIBCFFI_MaxRangeResult);
    BC_EXP_OFF(BCLIBCFFI_MaxRangeResult, max_range_ft);
    BC_EXP_OFF(BCLIBCFFI_MaxRangeResult, angle_at_max_rad);

    BC_EXP_SIZE(BCLIBCFFI_ZeroPointResult);
    BC_EXP_OFF(BCLIBCFFI_ZeroPointResult, angle_rad);
    BC_EXP_OFF(BCLIBCFFI_ZeroPointResult, point);
    BC_EXP_OFF(BCLIBCFFI_ZeroPointResult, has_point);
    BC_EXP_OFF(BCLIBCFFI_ZeroPointResult, reserved);

    BC_EXP_SIZE(BCLIBCFFI_ZeroInit);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, status);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, reserved);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, look_angle_rad);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, slant_range_ft);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, target_x_ft);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, target_y_ft);
    BC_EXP_OFF(BCLIBCFFI_ZeroInit, start_height_ft);

    BC_EXP_SIZE(BCLIBCFFI_StepStats);
    BC_EXP_OFF(BCLIBCFFI_StepStats, integration_step_count);
    BC_EXP_OFF(BCLIBCFFI_StepStats, accepted);
    BC_EXP_OFF(BCLIBCFFI_StepStats, rejected);
    BC_EXP_OFF(BCLIBCFFI_StepStats, reserved);
}

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        ++checks;                                                                                                      \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            ++failures;                                                                                                \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);                                   \
        }                                                                                                              \
    } while (0)

static void check_get_layout(void)
{
    int32_t out[BC_MAX_LAYOUT];
    int32_t ret;
    int i;

    build_expected_layout();
    CHECK(expected_n == BC_EXPECTED_FIELD_COUNT);
    CHECK(expected_n == BCLIBCFFI_LAYOUT_FIELD_COUNT);

    /* Full buffer: the return value is the count and every value is the compiler's own sizeof/offsetof. */
    for (i = 0; i < BC_MAX_LAYOUT; ++i)
        out[i] = -12345;
    ret = BCLIBCFFI_get_layout(out, BC_MAX_LAYOUT);
    CHECK(ret == BCLIBCFFI_LAYOUT_FIELD_COUNT);
    for (i = 0; i < BCLIBCFFI_LAYOUT_FIELD_COUNT && i < BC_MAX_LAYOUT; ++i)
    {
        ++checks;
        if (out[i] != expected_layout[i])
        {
            ++failures;
            fprintf(stderr, "get_layout[%d] = %ld, offsetof/sizeof says %ld\n", i, (long)out[i],
                    (long)expected_layout[i]);
        }
    }
    /* Nothing past the count is written. */
    for (i = BCLIBCFFI_LAYOUT_FIELD_COUNT; i < BC_MAX_LAYOUT; ++i)
        CHECK(out[i] == -12345);

    /* Exact capacity: same result. */
    for (i = 0; i < BC_MAX_LAYOUT; ++i)
        out[i] = -12345;
    ret = BCLIBCFFI_get_layout(out, BCLIBCFFI_LAYOUT_FIELD_COUNT);
    CHECK(ret == BCLIBCFFI_LAYOUT_FIELD_COUNT);
    CHECK(memcmp(out, expected_layout, sizeof(int32_t) * (size_t)BCLIBCFFI_LAYOUT_FIELD_COUNT) == 0);
    CHECK(out[BCLIBCFFI_LAYOUT_FIELD_COUNT] == -12345);

    /* Short buffer (plan 1.5: "returns BCLIBCFFI_LAYOUT_FIELD_COUNT; writes min(out_len, count)"; v2 returned -1). */
    for (i = 0; i < BC_MAX_LAYOUT; ++i)
        out[i] = -12345;
    ret = BCLIBCFFI_get_layout(out, 5);
    CHECK(ret == BCLIBCFFI_LAYOUT_FIELD_COUNT);
    CHECK(memcmp(out, expected_layout, sizeof(int32_t) * 5u) == 0);
    CHECK(out[5] == -12345);

    /* Zero capacity: the count, and not one write. */
    for (i = 0; i < 4; ++i)
        out[i] = -12345;
    ret = BCLIBCFFI_get_layout(out, 0);
    CHECK(ret == BCLIBCFFI_LAYOUT_FIELD_COUNT);
    CHECK(out[0] == -12345);

    /* The values the plan fixes, spelled out (a regenerated table that drifts from section 1.4 fails here even if
     * the generator and the header drift together). The first block is BaseTrajData: sizeof, then 8 offsets. */
    CHECK(expected_layout[0] == 64);
    CHECK(expected_layout[1] == 0 && expected_layout[2] == 8 && expected_layout[7] == 48 && expected_layout[8] == 56);
    CHECK(expected_layout[9] == 128); /* TrajectoryData: size, then 17 offsets */
    CHECK(expected_layout[10 + 15] == 120 && expected_layout[10 + 16] == 124);
    CHECK(expected_layout[27] == 744); /* Error */
}

int main(void)
{
    check_member_types();
    CHECK(check_opaque_handles());
    CHECK(BCLIBCFFI_get_version() != NULL);
    check_get_layout();

    if (failures != 0)
    {
        fprintf(stderr, "test_ffi_layout: %d of %d runtime checks failed\n", failures, checks);
        return 1;
    }
    printf("test_ffi_layout: ok (%d runtime checks, the rest are compile-time)\n", checks);
    return 0;
}
