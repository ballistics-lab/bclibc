#pragma once
// compare.hpp — tolerance-based comparison of bclibc vs tbclibc trajectory points.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "bclibc/traj_data.hpp"
#include "tiny_bclibc/traj_data.h"

namespace identity
{
    // Double mode: bclibc (double) vs tbclibc (double) → tight tolerance.
    static constexpr double kAbsTol = 1e-9;

    // Single precision (TINY_BCLIBC_SINGLE_PRECISION, real_t = float): the reference stays bclibc in double, so the two
    // engines no longer do the same arithmetic. The same source runs in both precisions; every check that cannot hold at
    // 1e-6 and below in float takes its own float bound through by_precision(double bound, float bound), each justified at the call
    // site by the measured float error. kSingle is also true for a custom real_t that is a float.
    static constexpr bool kSingle = sizeof(real_t) == sizeof(float);
    constexpr double by_precision(double double_bound, double single_bound)
    {
        return kSingle ? single_bound : double_bound;
    }

    // Relative bound added to every trajectory field and every scalar in single precision only. The float unit round-off
    // is 6e-8; the errors of ~100 adaptive Tsitouras steps, the Hermite row reconstruction and the table interpolation
    // measured against bclibc's double run are below 2e-5 of the value for the rows and 6.4e-5 for the worst case (the
    // velocity.y of integrate_at on position.y = 50 ft, whose crossing is located on a float cubic; 3e-5 fails 7 checks,
    // 6e-5 still fails that one). 1e-4 leaves a factor of 1.6 over that worst case, and is far below what any algorithmic regression would produce.
    static constexpr double kSingleRelTol = 1e-4;

    struct FieldCmp
    {
        const char *name;
        double bclibc_val;
        double tbclibc_val;
    };

    inline bool check_field(const char *name, double a, double b, double tol,
                            int point_idx, bool verbose, double rel_tol = 0.0)
    {
        double diff = std::fabs(a - b);
        // rel_tol scales the bound by the larger operand's magnitude -- needed when comparing
        // two genuinely different (but both correct) algorithms, e.g. adaptive Cash-Karp vs a
        // fixed-step reference (see compare_trajectories' rel_tol doc comment), where a single
        // absolute tolerance can't cover fields spanning several orders of magnitude at once
        // (e.g. ogw_lb ~100 vs height_ft ~0.02 in the same trajectory).
        if (kSingle)
            rel_tol = std::max(rel_tol, kSingleRelTol);
        double bound = tol + rel_tol * std::max(std::fabs(a), std::fabs(b));
        bool ok = (diff <= bound);
        if (!ok || verbose)
        {
            std::printf("  [pt %d] %-22s  bclibc=%.12g  tbclibc=%.12g  diff=%.3e  %s\n",
                        point_idx, name, a, b, diff, ok ? "OK" : "FAIL");
        }
        return ok;
    }

    // Compare one full TrajectoryData point.
    // Returns true if all fields within tolerance (tol + rel_tol * max(|a|,|b|)).
    inline bool compare_point(const bclibc::BCLIBC_TrajectoryData &bc,
                              const TINY_BCLIBC_TrajectoryData &tb,
                              int idx, double tol = kAbsTol, bool verbose = false,
                              double rel_tol = 0.0)
    {
        bool ok = true;
#define CMP(field) ok &= check_field(#field, bc.field, tb.field, tol, idx, verbose, rel_tol)
        CMP(time);
        CMP(distance_ft);
        CMP(velocity_fps);
        CMP(mach);
        CMP(height_ft);
        CMP(slant_height_ft);
        CMP(drop_angle_rad);
        CMP(windage_ft);
        CMP(windage_angle_rad);
        CMP(slant_distance_ft);
        // angle_rad is atan2(vy, vx) of the velocity: where the shot is near its apex vy is a small difference of large terms,
        // so the float error of the speed (2e-5 of 457 fps, measured, in the Coriolis case) shows as an ABSOLUTE angle error
        // that the relative bound cannot cover (2.3e-5 rad on -2.6e-3 rad): single adds 1e-4 rad, the measured one times 4.
        ok &= check_field("angle_rad", bc.angle_rad, tb.angle_rad, tol + (kSingle ? 1e-4 : 0.0), idx, verbose, rel_tol);
        CMP(density_ratio);
        CMP(drag);
        CMP(energy_ft_lb);
        CMP(ogw_lb);
#undef CMP
        {
            bool flag_ok = (static_cast<int>(bc.flag) == tb.flag);
            if (!flag_ok || verbose)
                std::printf("  [pt %d] %-22s  bclibc=%d  tbclibc=%d  %s\n",
                            idx, "flag", static_cast<int>(bc.flag), tb.flag,
                            flag_ok ? "OK" : "FAIL");
            ok &= flag_ok;
        }
        return ok;
    }

    // Compare full trajectories (must be same length, matched by index).
    // rel_tol > 0 widens the bound to tol + rel_tol*max(|a|,|b|) per field -- use this when
    // comparing two different (but both individually correct) integration algorithms rather
    // than the same algorithm on two implementations (e.g. tiny_bclibc's Cash-Karp adaptive
    // integrator against bclibc's fixed-step RK4 reference): their raw sample points land at
    // different times, so even an exact reconstruction of the *requested* output rows still
    // differs from the reference by real, small, algorithm-dependent amounts -- not a bug.
    inline bool compare_trajectories(
        const std::vector<bclibc::BCLIBC_TrajectoryData> &bc_traj,
        const std::vector<TINY_BCLIBC_TrajectoryData> &tb_traj,
        const char *label, double tol = kAbsTol, double rel_tol = 0.0)
    {
        std::printf("\n=== %s ===\n", label);

        if (bc_traj.size() != tb_traj.size())
        {
            std::printf("  FAIL: different point counts: bclibc=%zu  tbclibc=%zu\n",
                        bc_traj.size(), tb_traj.size());
            return false;
        }
        bool all_ok = true;
        int failures = 0;
        for (int i = 0; i < static_cast<int>(bc_traj.size()); ++i)
        {
            bool ok = compare_point(bc_traj[i], tb_traj[i], i, tol, false, rel_tol);
            if (!ok)
            {
                compare_point(bc_traj[i], tb_traj[i], i, tol, true, rel_tol); // verbose on fail
                ++failures;
            }
            all_ok &= ok;
        }
        if (all_ok)
            std::printf("  PASS  (%zu points, tol=%.0e)\n", bc_traj.size(), tol);
        else
            std::printf("  FAIL  (%d/%zu points differ)\n", failures, bc_traj.size());
        return all_ok;
    }

    // Compare a single scalar (e.g., zero_angle result).
    inline bool compare_scalar(const char *label, double bc_val, double tb_val,
                               double tol = kAbsTol)
    {
        double diff = std::fabs(bc_val - tb_val);
        // single precision: the relative float bound (kSingleRelTol) is added; double mode is the plain absolute bound
        const double bound = kSingle ? tol + kSingleRelTol * std::max(std::fabs(bc_val), std::fabs(tb_val)) : tol;
        bool ok = (diff <= bound);
        std::printf("  %-30s  bclibc=%.12g  tbclibc=%.12g  diff=%.3e  %s\n",
                    label, bc_val, tb_val, diff, ok ? "PASS" : "FAIL");
        return ok;
    }

} // namespace identity
