// ABI v3 implementation (src/ffi side of include/bclibc/ffi/bclibc_ffi_v3.h).
//
// Phase 2 of the ABI v3 work implements the layout table only; every other v3 function is declared in the header and
// implemented in a later phase. This translation unit includes the v3 header and never the v2 header: the two declare
// types of the same names with different layouts.
//
// While v2 and v3 live in one library, the header maps four final names onto BCLIBCFFI_v3_* (see its COEXISTENCE
// note). The definitions below are written with the final names; the header macros give them the prefixed symbol.
#include "bclibc/ffi/bclibc_ffi_v3.h"

#include <cstddef>
#include <cstdint>

namespace
{
    // The table of BCLIBCFFI_get_layout: sizeof, then the offsetof of every member in declaration order, struct by
    // struct, in the order of the plan's section 1.4. The header documents it; test_ffi_layout.c re-derives it with
    // offsetof() in its own file and compares.
#define BCLIBC_LAYOUT_SIZE(T) static_cast<int32_t>(sizeof(T)),
#define BCLIBC_LAYOUT_OFF(T, m) static_cast<int32_t>(offsetof(T, m)),

    constexpr int32_t kLayout[] = {
        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_BaseTrajData)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, time)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, px)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, py)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, pz)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, vx)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, vy)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, vz)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_BaseTrajData, mach)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_TrajectoryData)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, time)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, distance_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, velocity_fps)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, mach)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, height_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, slant_height_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, drop_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, windage_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, windage_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, slant_distance_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, density_ratio)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, drag)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, energy_ft_lb)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, ogw_lb)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, flag)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_TrajectoryData, reserved)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Error)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, code)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, reserved0)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, message)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, f64_0)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, f64_1)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, f64_2)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, i32_0)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, reserved1)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, raw_data)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Error, full_data)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Config)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cStepMultiplier)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cZeroFindingAccuracy)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMinimumVelocity)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMaximumDrop)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMaxIterations)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, reserved)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cGravityConstant)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Config, cMinimumAltitude)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Wind)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, velocity_fps)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, direction_from_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, until_distance_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Wind, max_distance_ft)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_Shot)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, bc)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, weight_grain)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, diameter_inch)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, length_inch)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, muzzle_velocity_fps)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, sight_height_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, twist_inch)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, temp_c)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, pressure_hpa)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, altitude_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, humidity)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, look_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, barrel_elevation_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, barrel_azimuth_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, cant_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, latitude_deg)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, azimuth_deg)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, calc_step)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, drag_table_size)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, wind_count)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, mach_data)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, cd_data)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_Shot, winds)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_MaxRangeResult)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_MaxRangeResult, max_range_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_MaxRangeResult, angle_at_max_rad)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_ZeroPointResult)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, point)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, has_point)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroPointResult, reserved)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_ZeroInit)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, status)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, reserved)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, look_angle_rad)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, slant_range_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, target_x_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, target_y_ft)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_ZeroInit, start_height_ft)

        BCLIBC_LAYOUT_SIZE(BCLIBCFFI_StepStats)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, integration_step_count)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, accepted)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, rejected)
        BCLIBC_LAYOUT_OFF(BCLIBCFFI_StepStats, reserved)};

#undef BCLIBC_LAYOUT_SIZE
#undef BCLIBC_LAYOUT_OFF

    constexpr int32_t kLayoutCount = static_cast<int32_t>(sizeof(kLayout) / sizeof(kLayout[0]));
    static_assert(kLayoutCount == BCLIBCFFI_LAYOUT_FIELD_COUNT,
                  "BCLIBCFFI_LAYOUT_FIELD_COUNT in the header must equal the number of values of the table");
} // namespace

extern "C"
{
    int32_t BCLIBCFFI_get_layout(int32_t *out, int32_t out_len)
    {
        if (out != nullptr)
        {
            const int32_t n = out_len < kLayoutCount ? out_len : kLayoutCount;
            for (int32_t i = 0; i < n; ++i) // n <= 0 writes nothing
                out[i] = kLayout[i];
        }
        return kLayoutCount;
    }
}
