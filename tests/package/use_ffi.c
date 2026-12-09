/* Includes the installed C ABI header as C99 and calls into the installed shared library. */
#include <stdio.h>
#include <bclibc/ffi/bclibc_ffi.h>

int main(void)
{
    const char *version = BCLIBCFFI_get_version();
    if (!version || !*version) return 1;
    printf("bclibc_ffi %s\n", version);

    /* the dense sequence and the interpolation of the C ABI, from C99: three points on a line, the middle one asked for */
    BCLIBCFFI_TrajSeq *seq = 0;
    BCLIBCFFI_Error err;
    int i;
    if (BCLIBCFFI_traj_seq_create(&seq, &err) != BCLIBCFFI_OK) return 2;
    for (i = 0; i < 3; ++i)
    {
        BCLIBCFFI_BaseTrajData p = {0};
        p.time = i;
        p.px = 10.0 * i;
        p.mach = 2.0;
        if (BCLIBCFFI_traj_seq_append(seq, &p, &err) != BCLIBCFFI_OK) return 3;
    }
    if (BCLIBCFFI_traj_seq_length(seq) != 3) return 4;
    {
        int32_t count = 0;
        const BCLIBCFFI_BaseTrajData *steps = BCLIBCFFI_traj_seq_data(seq, &count);
        BCLIBCFFI_BaseTrajData out;
        if (!steps || count != 3) return 5;
        if (BCLIBCFFI_traj_interpolate_at(steps, count, 1, BCLIBCFFI_INTERP_KEY_TIME, 1.5, &out, &err) != BCLIBCFFI_OK) return 6;
        if (out.time != 1.5 || out.px < 14.9 || out.px > 15.1) return 7;
        if (BCLIBCFFI_traj_interpolate_at(steps, count, 0, BCLIBCFFI_INTERP_KEY_TIME, 0.5, &out, &err) != BCLIBCFFI_ERR_OUT_OF_BOUNDS) return 8;
    }
    BCLIBCFFI_traj_seq_destroy(seq);
    return 0;
}
