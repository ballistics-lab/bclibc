// ABI v3 phase 4: the phase 4 symbols through the SHARED library (the other v3 tests compile the ABI layer into the executable).
// What only a shared build proves: the symbols are exported, the four names that collide with v2 are exported as BCLIBCFFI_v3_*
// next to the v2 ones (two different functions), and a sequence works across the library boundary. Plain C++17, no core headers.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "bclibc/ffi/bclibc_ffi_v3.h"

#if !defined(_WIN32)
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

    // the helpers (the names are the final ones; the four colliders are macros onto BCLIBCFFI_v3_*)
    CHECK(BCLIBCFFI_interpolate_3pt(1.0, 0.0, 1.0, 2.0, 0.0, 1.0, 4.0) == 1.0);
    double v = -1.0;
    CHECK(BCLIBCFFI_interpolate_2pt(0.5, 0.0, 1.0, 1.0, 3.0, &v, &err) == BCLIBCFFI_OK && v == 2.0);
    CHECK(BCLIBCFFI_interpolate_2pt(0.5, 1.0, 1.0, 1.0, 3.0, &v, &err) == BCLIBCFFI_ERR_DOMAIN);
    CHECK(BCLIBCFFI_calculate_energy(0.0, 100.0) == 0.0);
    int32_t lay[256];
    CHECK(BCLIBCFFI_get_layout(lay, 256) > 0);

#if !defined(_WIN32)
    // the exported names: the v3 spelling and the v2 one are both there and are different functions
    const char *pairs[4][2] = {{"BCLIBCFFI_v3_get_layout", "BCLIBCFFI_get_layout"},
                               {"BCLIBCFFI_v3_base_traj_interpolate", "BCLIBCFFI_base_traj_interpolate"},
                               {"BCLIBCFFI_v3_interpolate_2pt", "BCLIBCFFI_interpolate_2pt"},
                               {"BCLIBCFFI_v3_interpolate_trajectory_data", "BCLIBCFFI_interpolate_trajectory_data"}};
    for (int i = 0; i < 4; ++i)
    {
        void *a = dlsym(RTLD_DEFAULT, pairs[i][0]);
        void *b = dlsym(RTLD_DEFAULT, pairs[i][1]);
        if (!a || !b || a == b)
            std::fprintf(stderr, "symbols %s (%p) and %s (%p)\n", pairs[i][0], a, pairs[i][1], b);
        CHECK(a != nullptr);
        CHECK(b != nullptr);
        CHECK(a != b);
    }
    const char *plain[] = {"BCLIBCFFI_traj_seq_create", "BCLIBCFFI_traj_seq_destroy", "BCLIBCFFI_traj_seq_append", "BCLIBCFFI_traj_seq_length", "BCLIBCFFI_traj_seq_data", "BCLIBCFFI_traj_seq_get", "BCLIBCFFI_traj_seq_get_at", "BCLIBCFFI_traj_seq_get_at_slant_height", "BCLIBCFFI_traj_seq_interpolate_at", "BCLIBCFFI_traj_get_at", "BCLIBCFFI_traj_get_at_slant_height", "BCLIBCFFI_traj_interpolate_at", "BCLIBCFFI_interpolate_3pt", "BCLIBCFFI_hermite", "BCLIBCFFI_get_correction", "BCLIBCFFI_calculate_energy", "BCLIBCFFI_calculate_ogw"};
    for (const char *s : plain)
    {
        const bool found = dlsym(RTLD_DEFAULT, s) != nullptr;
        if (!found)
            std::fprintf(stderr, "symbol %s is not exported\n", s);
        CHECK(found);
    }
#endif
    if (g_fail)
    {
        std::fprintf(stderr, "test_ffi_v3_shared: %d check(s) failed\n", g_fail);
        return 1;
    }
    std::printf("test_ffi_v3_shared: ok\n");
    return 0;
}
