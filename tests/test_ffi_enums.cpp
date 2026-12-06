// ABI v3 enum contract (plan 4.3, roadmap phase 3): every constant of the v3 header's enums equals the core's enum
// constant it stands for, so the ABI never needs a translation table for them (the values cross the boundary as they
// are, bind.pyx casts and the layer's static_cast rely on that).
//
// Compile-time only: this TU includes the v3 header and the core headers and links no v3 function. It lives apart from
// the engine tests so that a renumbering of a core enum fails the build of exactly this file, with the name of the
// constant in the message.
#include <cstdio>
#include <cstdint>

#ifndef BCLIBCFFI_TEST_HEADER
#define BCLIBCFFI_TEST_HEADER "bclibc/ffi/bclibc_ffi.h"
#endif
#include BCLIBCFFI_TEST_HEADER

#include "bclibc/base_types.hpp"
#include "bclibc/engine.hpp"
#include "bclibc/exceptions.hpp"
#include "bclibc/interp.hpp"
#include "bclibc/traj_data.hpp"

namespace
{
    using namespace bclibc;

    template <class E>
    constexpr int v(E e)
    {
        return static_cast<int>(e);
    }

#define SAME(ffi, core) static_assert(static_cast<int>(ffi) == v(core), #ffi " must equal " #core)

    // BCLIBC_BaseTrajData_InterpKey
    SAME(BCLIBCFFI_INTERP_KEY_TIME, BCLIBC_BaseTrajData_InterpKey::TIME);
    SAME(BCLIBCFFI_INTERP_KEY_MACH, BCLIBC_BaseTrajData_InterpKey::MACH);
    SAME(BCLIBCFFI_INTERP_KEY_POS_X, BCLIBC_BaseTrajData_InterpKey::POS_X);
    SAME(BCLIBCFFI_INTERP_KEY_POS_Y, BCLIBC_BaseTrajData_InterpKey::POS_Y);
    SAME(BCLIBCFFI_INTERP_KEY_POS_Z, BCLIBC_BaseTrajData_InterpKey::POS_Z);
    SAME(BCLIBCFFI_INTERP_KEY_VEL_X, BCLIBC_BaseTrajData_InterpKey::VEL_X);
    SAME(BCLIBCFFI_INTERP_KEY_VEL_Y, BCLIBC_BaseTrajData_InterpKey::VEL_Y);
    SAME(BCLIBCFFI_INTERP_KEY_VEL_Z, BCLIBC_BaseTrajData_InterpKey::VEL_Z);

    // BCLIBC_TrajectoryData_InterpKey
    SAME(BCLIBCFFI_TRAJ_KEY_TIME, BCLIBC_TrajectoryData_InterpKey::TIME);
    SAME(BCLIBCFFI_TRAJ_KEY_DISTANCE, BCLIBC_TrajectoryData_InterpKey::DISTANCE);
    SAME(BCLIBCFFI_TRAJ_KEY_VELOCITY, BCLIBC_TrajectoryData_InterpKey::VELOCITY);
    SAME(BCLIBCFFI_TRAJ_KEY_MACH, BCLIBC_TrajectoryData_InterpKey::MACH);
    SAME(BCLIBCFFI_TRAJ_KEY_HEIGHT, BCLIBC_TrajectoryData_InterpKey::HEIGHT);
    SAME(BCLIBCFFI_TRAJ_KEY_SLANT_HEIGHT, BCLIBC_TrajectoryData_InterpKey::SLANT_HEIGHT);
    SAME(BCLIBCFFI_TRAJ_KEY_DROP_ANGLE, BCLIBC_TrajectoryData_InterpKey::DROP_ANGLE);
    SAME(BCLIBCFFI_TRAJ_KEY_WINDAGE, BCLIBC_TrajectoryData_InterpKey::WINDAGE);
    SAME(BCLIBCFFI_TRAJ_KEY_WINDAGE_ANGLE, BCLIBC_TrajectoryData_InterpKey::WINDAGE_ANGLE);
    SAME(BCLIBCFFI_TRAJ_KEY_SLANT_DISTANCE, BCLIBC_TrajectoryData_InterpKey::SLANT_DISTANCE);
    SAME(BCLIBCFFI_TRAJ_KEY_ANGLE, BCLIBC_TrajectoryData_InterpKey::ANGLE);
    SAME(BCLIBCFFI_TRAJ_KEY_DENSITY_RATIO, BCLIBC_TrajectoryData_InterpKey::DENSITY_RATIO);
    SAME(BCLIBCFFI_TRAJ_KEY_DRAG, BCLIBC_TrajectoryData_InterpKey::DRAG);
    SAME(BCLIBCFFI_TRAJ_KEY_ENERGY, BCLIBC_TrajectoryData_InterpKey::ENERGY);
    SAME(BCLIBCFFI_TRAJ_KEY_OGW, BCLIBC_TrajectoryData_InterpKey::OGW);
    SAME(BCLIBCFFI_TRAJ_KEY_FLAG, BCLIBC_TrajectoryData_InterpKey::FLAG);

    // BCLIBC_TrajFlag
    SAME(BCLIBCFFI_TRAJ_FLAG_NONE, BCLIBC_TRAJ_FLAG_NONE);
    SAME(BCLIBCFFI_TRAJ_FLAG_ZERO_UP, BCLIBC_TRAJ_FLAG_ZERO_UP);
    SAME(BCLIBCFFI_TRAJ_FLAG_ZERO_DOWN, BCLIBC_TRAJ_FLAG_ZERO_DOWN);
    SAME(BCLIBCFFI_TRAJ_FLAG_ZERO, BCLIBC_TRAJ_FLAG_ZERO);
    SAME(BCLIBCFFI_TRAJ_FLAG_MACH, BCLIBC_TRAJ_FLAG_MACH);
    SAME(BCLIBCFFI_TRAJ_FLAG_RANGE, BCLIBC_TRAJ_FLAG_RANGE);
    SAME(BCLIBCFFI_TRAJ_FLAG_APEX, BCLIBC_TRAJ_FLAG_APEX);
    SAME(BCLIBCFFI_TRAJ_FLAG_ALL, BCLIBC_TRAJ_FLAG_ALL);
    SAME(BCLIBCFFI_TRAJ_FLAG_MRT, BCLIBC_TRAJ_FLAG_MRT);

    // BCLIBC_TerminationReason
    SAME(BCLIBCFFI_TERM_NO_TERMINATE, BCLIBC_TerminationReason::NO_TERMINATE);
    SAME(BCLIBCFFI_TERM_TARGET_RANGE_REACHED, BCLIBC_TerminationReason::TARGET_RANGE_REACHED);
    SAME(BCLIBCFFI_TERM_MINIMUM_VELOCITY_REACHED, BCLIBC_TerminationReason::MINIMUM_VELOCITY_REACHED);
    SAME(BCLIBCFFI_TERM_MAXIMUM_DROP_REACHED, BCLIBC_TerminationReason::MAXIMUM_DROP_REACHED);
    SAME(BCLIBCFFI_TERM_MINIMUM_ALTITUDE_REACHED, BCLIBC_TerminationReason::MINIMUM_ALTITUDE_REACHED);
    SAME(BCLIBCFFI_TERM_HANDLER_REQUESTED_STOP, BCLIBC_TerminationReason::HANDLER_REQUESTED_STOP);

    // BCLIBC_InterpMethod, BCLIBC_ZeroInitialStatus
    SAME(BCLIBCFFI_INTERP_PCHIP, BCLIBC_InterpMethod::PCHIP);
    SAME(BCLIBCFFI_INTERP_LINEAR, BCLIBC_InterpMethod::LINEAR);
    SAME(BCLIBCFFI_ZERO_INIT_CONTINUE, BCLIBC_ZeroInitialStatus::CONTINUE);
    SAME(BCLIBCFFI_ZERO_INIT_DONE, BCLIBC_ZeroInitialStatus::DONE);

    // The integration methods have no core enum (the exts picked the integrator by class): their values are the contract
    // of the ABI itself, pinned here with the status codes.
    static_assert(BCLIBCFFI_INTEGRATION_NONE == -1 && BCLIBCFFI_INTEGRATION_RK4 == 0 && BCLIBCFFI_INTEGRATION_EULER == 1 &&
                      BCLIBCFFI_INTEGRATION_VELOCITY_VERLET == 2 && BCLIBCFFI_INTEGRATION_CASH_KARP == 3 &&
                      BCLIBCFFI_INTEGRATION_DORMAND_PRINCE == 4 && BCLIBCFFI_INTEGRATION_TSITOURAS == 5,
                  "integration method values");
    static_assert(BCLIBCFFI_OK == 0 && BCLIBCFFI_ERR_SOLVER_RUNTIME == 1 && BCLIBCFFI_ERR_OUT_OF_RANGE == 2 &&
                      BCLIBCFFI_ERR_ZERO_FINDING == 3 && BCLIBCFFI_ERR_INTERCEPTION == 4 && BCLIBCFFI_ERR_DOMAIN == 6 &&
                      BCLIBCFFI_ERR_INVALID_ARGUMENT == 7 && BCLIBCFFI_ERR_OUT_OF_BOUNDS == 8 && BCLIBCFFI_ERR_LOGIC == 9 &&
                      BCLIBCFFI_ERR_RUNTIME == 10,
                  "status values (5 is reserved)");

    // The enums are int32 in every struct and parameter (the header says so; a C++ enum constant here is an int).
    static_assert(sizeof(BCLIBCFFI_Status) == sizeof(int) || sizeof(BCLIBCFFI_Status) == sizeof(std::int32_t),
                  "status enum is int-sized");
} // namespace

int main()
{
    std::printf("test_ffi_enums: all enum constants of the v3 header equal the core's (checked at compile time)\n");
    return 0;
}
