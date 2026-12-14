// Internal helpers of the ABI v3 implementation (src/ffi/bclibc_ffi.cpp): the error struct writer, the core Error ->
// BCLIBCFFI_Error mapping and the row conversions. They live in a header only so that tests/test_ffi_errors.cpp can call the
// REAL mapping with synthetic core errors. This file is not installed, declares nothing extern "C", and its functions are
// `inline` in namespace bclibcffi::detail: none is an exported symbol (the version script exports BCLIBCFFI_* only).
#ifndef BCLIBC_FFI_DETAIL_HPP
#define BCLIBC_FFI_DETAIL_HPP

#include "bclibc/ffi/bclibc_ffi.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "bclibc/base_types.hpp"
#include "bclibc/exceptions.hpp"
#include "bclibc/traj_data.hpp"

namespace bclibcffi
{
    namespace detail
    {
        using namespace bclibc;

        inline void begin_failure(BCLIBCFFI_Error &e, int32_t code, const char *msg)
        {
            e.code = code;
            e.reserved0 = 0;
            // ASCII, truncated to 511 bytes, the bytes after the terminator zeroed
            std::size_t n = std::strlen(msg);
            if (n > sizeof(e.message) - 1)
                n = sizeof(e.message) - 1;
            std::memcpy(e.message, msg, n);
            std::memset(e.message + n, 0, sizeof(e.message) - n);
            e.f64_0 = 0.0;
            e.f64_1 = 0.0;
            e.f64_2 = 0.0;
            e.i32_0 = 0;
            e.reserved1 = 0;
        }

        // BCLIBC_TrajectoryData and BCLIBCFFI_TrajectoryData: 15 doubles, then the flag (4 bytes), then 4 bytes that are padding in
        // the core and `reserved` in the ABI. The 15 doubles and the flag have the same offsets, so they are copied as one block
        // (a memcpy); the padding of the core is NOT copied (it is indeterminate) and `reserved` is written 0.
        constexpr std::size_t kTrajRowDoubles = offsetof(BCLIBCFFI_TrajectoryData, flag);
#define BCLIBC_ROW_OFF(m) \
        static_assert(offsetof(BCLIBC_TrajectoryData, m) == offsetof(BCLIBCFFI_TrajectoryData, m), "TrajectoryData layout: " #m)
        // The ABI row is 128 bytes on every target (`reserved` pads it). The core row is 128 bytes where double is 8-aligned in a
        // struct and 124 on SysV i386 (4-aligned double, no tail padding): so only "not larger" is asserted for the core. Nothing
        // copies the core row as a whole: to_c copies the bytes up to the flag and writes `flag` and `reserved` itself.
        static_assert(sizeof(BCLIBCFFI_TrajectoryData) == 128 && sizeof(BCLIBC_TrajectoryData) <= sizeof(BCLIBCFFI_TrajectoryData) &&
                          sizeof(BCLIBC_TrajectoryData) >= offsetof(BCLIBC_TrajectoryData, flag) + sizeof(int32_t),
                      "TrajectoryData: the ABI row is 128 bytes on every target and the core row fits in it");
        static_assert(std::is_trivially_copyable<BCLIBC_TrajectoryData>::value && std::is_trivially_copyable<BCLIBCFFI_TrajectoryData>::value,
                      "TrajectoryData rows are copied with memcpy");
        static_assert(sizeof(BCLIBC_TrajFlag) == sizeof(int32_t) && sizeof(double) == 8, "TrajectoryData: the flag is a 4-byte int");
        BCLIBC_ROW_OFF(time);
        BCLIBC_ROW_OFF(distance_ft);
        BCLIBC_ROW_OFF(velocity_fps);
        BCLIBC_ROW_OFF(mach);
        BCLIBC_ROW_OFF(height_ft);
        BCLIBC_ROW_OFF(slant_height_ft);
        BCLIBC_ROW_OFF(drop_angle_rad);
        BCLIBC_ROW_OFF(windage_ft);
        BCLIBC_ROW_OFF(windage_angle_rad);
        BCLIBC_ROW_OFF(slant_distance_ft);
        BCLIBC_ROW_OFF(angle_rad);
        BCLIBC_ROW_OFF(density_ratio);
        BCLIBC_ROW_OFF(drag);
        BCLIBC_ROW_OFF(energy_ft_lb);
        BCLIBC_ROW_OFF(ogw_lb);
        BCLIBC_ROW_OFF(flag);
#undef BCLIBC_ROW_OFF
        static_assert(offsetof(BCLIBC_TrajectoryData, flag) == 15 * sizeof(double), "TrajectoryData: the flag follows the 15 doubles");

        inline void to_c(const BCLIBC_TrajectoryData &s, BCLIBCFFI_TrajectoryData &d)
        {
            std::memcpy(&d, &s, kTrajRowDoubles);
            d.flag = static_cast<int32_t>(s.flag);
            d.reserved = 0;
        }

        inline void to_c(const BCLIBC_BaseTrajData &s, BCLIBCFFI_BaseTrajData &d)
        {
            d.time = s.time;
            d.px = s.px;
            d.py = s.py;
            d.pz = s.pz;
            d.vx = s.vx;
            d.vy = s.vy;
            d.vz = s.vz;
            d.mach = s.mach;
        }

        // Maps a core error (returned, never thrown) to its status. The message is the core's what(), byte for byte; the
        // payload of the kind goes to the members its status uses (header, BCLIBCFFI_Status), every other member is 0.
        // `raw_data` / `full_data` are written only for an INTERCEPTION: the core's last valid point, whose `full_data` is
        // already the core's from_base(raw).
        inline int32_t fail_core(BCLIBCFFI_Error *err, const BCLIBC_Error &error)
        {
            int32_t code = BCLIBCFFI_ERR_RUNTIME;
            switch (error.kind())
            {
            case BCLIBC_Error::Kind::Logic:
                code = BCLIBCFFI_ERR_LOGIC;
                break;
            case BCLIBC_Error::Kind::Domain:
                code = BCLIBCFFI_ERR_DOMAIN;
                break;
            case BCLIBC_Error::Kind::Runtime:
                code = BCLIBCFFI_ERR_RUNTIME;
                break;
            case BCLIBC_Error::Kind::OutOfRange:
                code = BCLIBCFFI_ERR_OUT_OF_BOUNDS;
                break;
            case BCLIBC_Error::Kind::InvalidArgument:
                code = BCLIBCFFI_ERR_INVALID_ARGUMENT;
                break;
            case BCLIBC_Error::Kind::SolverZeroFinding:
                code = BCLIBCFFI_ERR_ZERO_FINDING;
                break;
            case BCLIBC_Error::Kind::SolverOutOfRange:
                code = BCLIBCFFI_ERR_OUT_OF_RANGE;
                break;
            case BCLIBC_Error::Kind::SolverInterception:
                code = BCLIBCFFI_ERR_INTERCEPTION;
                break;
            case BCLIBC_Error::Kind::SolverRuntime:
                code = BCLIBCFFI_ERR_SOLVER_RUNTIME;
                break;
            }
            if (err == nullptr)
                return code;
            begin_failure(*err, code, error.what());
            switch (error.kind())
            {
            case BCLIBC_Error::Kind::SolverOutOfRange:
                if (const auto *p = error.payload<BCLIBC_SolverOutOfRangeError>())
                {
                    err->f64_0 = p->requested_distance_ft;
                    err->f64_1 = p->max_range_ft;
                    err->f64_2 = p->look_angle_rad;
                }
                break;
            case BCLIBC_Error::Kind::SolverZeroFinding:
                if (const auto *p = error.payload<BCLIBC_SolverZeroFindingError>())
                {
                    err->f64_0 = p->zero_finding_error;
                    err->f64_1 = p->last_barrel_elevation_rad;
                    err->i32_0 = p->iterations_count;
                }
                break;
            case BCLIBC_Error::Kind::OutOfRange:
                if (const auto *p = error.payload<BCLIBC_OutOfRangeError>())
                {
                    err->f64_0 = p->requested;
                    err->f64_1 = p->minimum;
                    err->f64_2 = p->maximum;
                }
                break;
            case BCLIBC_Error::Kind::Domain:
                if (const auto *p = error.payload<BCLIBC_DomainError>())
                {
                    err->f64_0 = p->lhs;
                    err->f64_1 = p->rhs;
                }
                break;
            case BCLIBC_Error::Kind::SolverInterception:
                if (const auto *p = error.payload<BCLIBC_SolverInterceptionError>())
                {
                    to_c(p->raw_data, err->raw_data);
                    to_c(p->full_data, err->full_data);
                }
                break;
            case BCLIBC_Error::Kind::Logic:
            case BCLIBC_Error::Kind::Runtime:
            case BCLIBC_Error::Kind::InvalidArgument:
            case BCLIBC_Error::Kind::SolverRuntime:
                break; // no payload
            }
            return code;
        }
    } // namespace detail
} // namespace bclibcffi

#endif // BCLIBC_FFI_DETAIL_HPP
