#include "bclibc/ffi/bclibc_ffi.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
static const double M[] = {0.0, 0.8, 1.2, 3.0}, C[] = {0.26, 0.30, 0.55, 0.45};
int main()
{
    const int meth[] = {BCLIBCFFI_INTEGRATION_RK4, BCLIBCFFI_INTEGRATION_DORMAND_PRINCE};
    const char *nm[] = {"rk4", "dopri"};
    for (int k = 0; k < 2; ++k)
    {
        BCLIBCFFI_Shot s; std::memset(&s, 0, sizeof s);
        s.bc = 0.243; s.weight_grain = 175; s.diameter_inch = 0.308; s.length_inch = 1.26; s.muzzle_velocity_fps = 2700;
        s.sight_height_ft = 0.15; s.twist_inch = 10; s.temp_c = 15; s.pressure_hpa = 1013.25; s.mach_data = M; s.cd_data = C;
        s.drag_table_size = 4; s.barrel_elevation_rad = 0.02; s.latitude_deg = NAN; s.azimuth_deg = NAN;
        s.config = {1.0, 5e-6, 50.0, -15000.0, 40, -32.17405, -1500.0};
        s.method = (BCLIBCFFI_IntegrationMethod)meth[k];
        BCLIBCFFI_TrajectoryRequest req{9000.0, 300.0, 0.0, BCLIBCFFI_TRAJ_FLAG_RANGE};
        double best = 1e9;
        for (int rep = 0; rep < 25; ++rep)
        {
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 40; ++i)
            {
                BCLIBCFFI_TrajectoryData *r = nullptr; int32_t n = 0, reason = 0, dn = 0; BCLIBCFFI_Error e;
                if (k == 1) BCLIBCFFI_integrate_adaptive_shot(&s, s.method, 1e-8, 1e-8, &req, 0, &r, &n, nullptr, &dn, &reason, nullptr, &e);
                else BCLIBCFFI_integrate_shot(&s, &req, &r, &n, &reason, &e);
                BCLIBCFFI_free_trajectory(r);
            }
            best = std::fmin(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 40 * 1e3);
        }
        std::printf("%s integrate %.4f ms\n", nm[k], best);
        // zero solves: low zero (Newton), Ridder-only low zero (lofted=0 path), lofted
        for (int mode = 0; mode < 3; ++mode)
        {
            double bz = 1e9;
            for (int rep = 0; rep < 9; ++rep)
            {
                auto t0 = std::chrono::steady_clock::now();
                const int N = mode == 2 ? 2 : 6;
                for (int i = 0; i < N; ++i)
                {
                    double ang = 0; BCLIBCFFI_Error e; BCLIBCFFI_StepStats st;
                    double d = 300.0 * 3.28084 * (1 + i);
                    if (k == 1) BCLIBCFFI_find_zero_angle_lofted_adaptive_shot(&s, s.method, 1e-6, 1e-6, d, mode == 2 ? 1 : 0, &ang, &st, &e);
                    else if (mode == 0) BCLIBCFFI_find_zero_angle_shot(&s, d, &ang, &e);
                    else BCLIBCFFI_find_zero_angle_lofted_shot(&s, d, mode == 2 ? 1 : 0, &ang, &e);
                }
                bz = std::fmin(bz, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / N * 1e3);
            }
            std::printf("%s zero mode%d %.4f ms\n", nm[k], mode, bz);
        }
    }
}
