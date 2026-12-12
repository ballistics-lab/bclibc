// The ABI through the SHARED library (the other ABI tests compile the ABI layer into the executable).
// What only a shared build proves: the 45 functions of the header are exported under their final names, and a sequence works
// across the library boundary. Plain C++17, no core headers.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "bclibc/ffi/bclibc_ffi.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static int g_fail = 0;
#define CHECK(c)                                                                            \
    do                                                                                      \
    {                                                                                       \
        if (!(c))                                                                           \
        {                                                                                   \
            ++g_fail;                                                                       \
            std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #c);            \
        }                                                                                   \
    } while (0)

static BCLIBCFFI_BaseTrajData pt(double t)
{
    BCLIBCFFI_BaseTrajData b;
    std::memset(&b, 0, sizeof b);
    b.time = t;
    b.px = 100.0 * t;
    b.py = 1.0 + t;
    b.vx = 100.0;
    b.vy = 1.0;
    b.mach = 2.0;
    return b;
}

int main()
{
    BCLIBCFFI_Error err;
    std::memset(&err, 0x5A, sizeof err);

    BCLIBCFFI_TrajSeq *seq = nullptr;
    CHECK(BCLIBCFFI_traj_seq_create(&seq, &err) == BCLIBCFFI_OK && seq);
    CHECK(BCLIBCFFI_traj_seq_length(seq) == 0);
    for (int i = 0; i < 5; ++i)
    {
        const BCLIBCFFI_BaseTrajData p = pt(0.5 * i);
        CHECK(BCLIBCFFI_traj_seq_append(seq, &p, &err) == BCLIBCFFI_OK);
    }
    CHECK(BCLIBCFFI_traj_seq_length(seq) == 5);
    int32_t n = -1;
    const BCLIBCFFI_BaseTrajData *d = BCLIBCFFI_traj_seq_data(seq, &n);
    CHECK(d != nullptr && n == 5 && d[4].time == 2.0);

    BCLIBCFFI_BaseTrajData o;
    CHECK(BCLIBCFFI_traj_seq_get(seq, 2, &o, &err) == BCLIBCFFI_OK && o.time == 1.0);
    CHECK(BCLIBCFFI_traj_seq_get(seq, 5, &o, &err) == BCLIBCFFI_ERR_OUT_OF_BOUNDS && err.code == BCLIBCFFI_ERR_OUT_OF_BOUNDS);
    CHECK(BCLIBCFFI_traj_seq_get_at(seq, BCLIBCFFI_INTERP_KEY_TIME, 1.25, 0.0, &o, &err) == BCLIBCFFI_OK && std::fabs(o.px - 125.0) < 1e-9);
    BCLIBCFFI_BaseTrajData o2;
    CHECK(BCLIBCFFI_traj_get_at(d, n, BCLIBCFFI_INTERP_KEY_TIME, 1.25, 0.0, &o2, &err) == BCLIBCFFI_OK && std::memcmp(&o, &o2, sizeof o) == 0);
    CHECK(BCLIBCFFI_traj_get_at_slant_height(d, n, 1.5707963267948966, 10.0, &o2, &err) == BCLIBCFFI_OK);
    CHECK(BCLIBCFFI_traj_interpolate_at(d, n, 2, BCLIBCFFI_INTERP_KEY_TIME, 1.25, &o2, &err) == BCLIBCFFI_OK);
    CHECK(std::memcmp(&o, &o2, sizeof o) == 0);
    CHECK(BCLIBCFFI_traj_seq_interpolate_at(seq, 2, BCLIBCFFI_INTERP_KEY_TIME, 1.25, &o2, &err) == BCLIBCFFI_OK && std::memcmp(&o, &o2, sizeof o) == 0);
    BCLIBCFFI_traj_seq_destroy(seq);
    BCLIBCFFI_traj_seq_destroy(nullptr);

    // the helpers
    CHECK(BCLIBCFFI_interpolate_3pt(1.0, 0.0, 1.0, 2.0, 0.0, 1.0, 4.0) == 1.0);
    double v = -1.0;
    CHECK(BCLIBCFFI_interpolate_2pt(0.5, 0.0, 1.0, 1.0, 3.0, &v, &err) == BCLIBCFFI_OK && v == 2.0);
    CHECK(BCLIBCFFI_interpolate_2pt(0.5, 1.0, 1.0, 1.0, 3.0, &v, &err) == BCLIBCFFI_ERR_DOMAIN);
    CHECK(BCLIBCFFI_calculate_energy(0.0, 100.0) == 0.0);
    int32_t lay[256];
    CHECK(BCLIBCFFI_get_layout(lay, 256) > 0);

    // the 45 exported names (dlsym on POSIX, GetProcAddress on Windows); the exact set of the library is checked by
    // bclibc_ffi_exports (Linux), its macOS form, and, on Windows, by the dllexport declarations of the header alone
    const char *names[] = {
        "BCLIBCFFI_get_version", "BCLIBCFFI_get_layout", "BCLIBCFFI_engine_create", "BCLIBCFFI_engine_destroy",
        "BCLIBCFFI_engine_set_method", "BCLIBCFFI_engine_get_method", "BCLIBCFFI_engine_set_config",
        "BCLIBCFFI_engine_get_config", "BCLIBCFFI_engine_set_shot", "BCLIBCFFI_engine_set_tolerances",
        "BCLIBCFFI_engine_get_tolerances", "BCLIBCFFI_engine_get_step_stats", "BCLIBCFFI_engine_trajectory_data_from_base",
        "BCLIBCFFI_engine_integrate", "BCLIBCFFI_engine_integrate_at", "BCLIBCFFI_engine_find_apex",
        "BCLIBCFFI_engine_error_at_distance", "BCLIBCFFI_engine_init_zero_calculation", "BCLIBCFFI_engine_find_max_range",
        "BCLIBCFFI_engine_zero_angle_with_fallback", "BCLIBCFFI_engine_zero_angle", "BCLIBCFFI_engine_find_zero_angle",
        "BCLIBCFFI_engine_zero_point_with_fallback", "BCLIBCFFI_engine_find_zero_point", "BCLIBCFFI_engine_range_for_angle",
        "BCLIBCFFI_traj_seq_create", "BCLIBCFFI_traj_seq_destroy", "BCLIBCFFI_traj_seq_append", "BCLIBCFFI_traj_seq_length",
        "BCLIBCFFI_traj_seq_data", "BCLIBCFFI_traj_seq_get", "BCLIBCFFI_traj_seq_get_at",
        "BCLIBCFFI_traj_seq_get_at_slant_height", "BCLIBCFFI_traj_seq_interpolate_at", "BCLIBCFFI_traj_get_at",
        "BCLIBCFFI_traj_get_at_slant_height", "BCLIBCFFI_traj_interpolate_at", "BCLIBCFFI_get_correction",
        "BCLIBCFFI_calculate_energy", "BCLIBCFFI_calculate_ogw", "BCLIBCFFI_hermite", "BCLIBCFFI_interpolate_3pt",
        "BCLIBCFFI_interpolate_2pt", "BCLIBCFFI_base_traj_interpolate", "BCLIBCFFI_interpolate_trajectory_data"};
    CHECK(sizeof names / sizeof names[0] == 45);
#if defined(_WIN32)
    // the DLL is loaded: the executable imports from it (the CMake target is named bclibc_ffi, no prefix, ".dll")
    HMODULE dll = GetModuleHandleA("bclibc_ffi.dll");
    CHECK(dll != nullptr);
#endif
    for (const char *s : names)
    {
#if defined(_WIN32)
        const bool found = dll != nullptr && GetProcAddress(dll, s) != nullptr;
#else
        const bool found = dlsym(RTLD_DEFAULT, s) != nullptr;
#endif
        if (!found)
            std::fprintf(stderr, "symbol %s is not exported\n", s);
        CHECK(found);
    }
    if (g_fail)
    {
        std::fprintf(stderr, "test_ffi_v3_shared: %d check(s) failed\n", g_fail);
        return 1;
    }
    std::printf("test_ffi_v3_shared: ok\n");
    return 0;
}
