# ABI v3, phase 0: baselines (recorded 2026-12-03/04)

## SHAs (verified, nothing moved)
- bclibc: `57bc92fbde7d49a4560709b53434de3dcd230a94` (`fix/ridder-zero-fixes`, `git rev-parse HEAD`), status clean.
- pbc-c8b: `1b4e21f503cb19b2838543000100cc8070e5a184` (`test/interpolation-spec`), status clean.
- pinned exts submodule: `ce9aa77a781623dc1a7a5263fe1ea0c6d342f0b6` (gitlink, and the checked-out submodule HEAD). It is an ancestor of 57bc92f; `git diff ce9aa77 57bc92f -- src include` is empty (the 3 commits in between touch only tiny_bclibc tests/CMake, CI and CHANGELOG), so the py FIX exts and the C FIX goldens run on the same core. (The roadmap says "exts built against 57bc92f"; the task says ce9aa77: equivalent, see above.)
- Toolchain: gcc 13.3.0, cmake 3.28.3, CPython 3.13.18, numpy 2.5.5, scipy 1.18.1, Intel Xeon 2.10GHz 4 vCPU (x86_64). Release = CMake default flags of the project.

## Layout (all under `scratchpad/abi_v3/baseline/`, built from `git archive` copies; the repos were never touched)
- `src_bclibc/` git archive of 57bc92f; `build_core/` Release build with tests; `build_tiny_d/`, `build_tiny_f/` tiny builds.
- `src_pbc/` git archive of 1b4e21f, with `py_ballisticcalc.exts/py_ballisticcalc_exts/external/bclibc/` = git archive of ce9aa77 (archives do not carry submodules); `venv_fix/` the FIX venv.
- `driver/` all sources/scripts: `golden.cpp` (new C driver), `baseline.cpp` + `bench2.cpp` (copies of c37cpp/), `pygolden.py`, `step_table.py`, `run_c_goldens.sh`, `run_py_goldens.sh`, `suites.sh`, `bench_*.sh`, `bench_stats.py`, `manifest.py`.
- `golden/` C goldens + `MANIFEST.md`; `golden_py/` py goldens + `MANIFEST.md` + `step_table.txt`; `golden_runA/B`, `golden_py_runA/B` the two independent runs; `bench/`, `bench.md`, `suites.md`, `logs/`.

## Reproduce
1. Core: `git -C /home/user/bclibc-comb archive 57bc92f | tar -x -C src_bclibc; cmake -S src_bclibc -B build_core -DCMAKE_BUILD_TYPE=Release -DBCLIBC_BUILD_TESTS=ON && cmake --build build_core -j4 && ctest --test-dir build_core`.
2. Drivers: `g++ -O1 -std=c++17 -Isrc_bclibc/include -Ibuild_core/generated -Isrc_bclibc/tests driver/<n>.cpp -Lbuild_core -lbclibc_ffi -Wl,-rpath,build_core -o driver/<n>` for n in golden, baseline, bench2 (needs `g7_table.inc` from src_bclibc/tests).
3. C goldens: `driver/run_c_goldens.sh <dir>` (golden + baseline for cant 0/10/45/60, about 10 min); twice, then `python3 driver/manifest.py runA runB golden golden/MANIFEST.md`.
4. py venv: `git -C /home/user/pbc-c8b archive 1b4e21f | tar -x -C src_pbc`; `git -C /home/user/bclibc-comb archive ce9aa77 | tar -x -C src_pbc/py_ballisticcalc.exts/py_ballisticcalc_exts/external/bclibc`; in src_pbc: `SETUPTOOLS_SCM_PRETEND_VERSION=3.1.2.dev72+g1b4e21f UV_PROJECT_ENVIRONMENT=<abs>/venv_fix uv sync -p 3.13 --no-dev --group test --extra exts --extra scipy; uv pip install --python venv_fix/bin/python pytest-xdist` (the pretend version is needed because the archive has no .git; both packages must carry the same version).
5. py goldens: `driver/run_py_goldens.sh <dir>` (about 50 min, 10 engines), twice, then manifest.py as above with golden_py. Step table: `python -I driver/step_table.py out`.
6. Suites: `driver/suites.sh`. Benchmarks: `driver/bench_all.sh 6`, then `python3 driver/bench_stats.py bench`.

## What the goldens contain
- C (`golden/`, %.17g text, every status/message/payload, via the v2 C ABI): 9 shots (g7 .308, g1 .338, g1 .224, 2-point table, vacuum, tailwind, multi-wind+hot+high+Coriolis+twist, subsonic pistol, crosswind with another G7-like table) x 6 methods x (look 0, +-5, +-10 at cant 0; cant 10/45/60 at look 0 and 5). Files: traj (3 requests per combo: range rows with ZERO/APEX/MACH, time rows with MRT, short; step counts and a hash of the full dense stream; the non-dense path is compared in-line), dense (full dense steps for look 0/cant 0, get_at for all 8 keys at step ends / 1/3 / mid / outside, start_from_time, slant height, trajectory_data_from_step, base_traj_interpolate and interpolate_at incl. negative and out-of-bound idx), zero (zero angle/point: lofted 0/1, newton, default, zero_init, stats, at 5/100/300/800 m), range (max range two brackets, apex, error_at_distance, range_for_angle), integrate_at (8 keys x 3 values, raw + full point, errors), helpers (energy, ogw, correction, hermite, interpolate_3pt incl. degenerate, interpolate_2pt, base_traj_interpolate synthetic cases, buf append growth, interpolate_trajectory_data 16 keys x 2 methods). `baseline_cant{0,10,45,60}.txt` = the existing c37cpp/baseline.cpp (6 variants). The bit-identity gate (G-bit) is for cant == 0 (baseline_cant0 plus the cant-0 rows of the others); cant != 0 rows are recorded too.
- py (`golden_py/`, repr floats, unit values as raw_value): per engine cython+{rk4,euler,verlet,rkck,dopri,tsitouras} (9 shots, same combos as C), python+{rk4,euler,verlet} (shots g7_308 and wind_multi_hot_coriolis only, looks 0/+-5 and cant 45, zero at 100/300 m: python euler/verlet cost minutes per shot), scipy+rk45 (5 shots). Per combo: integrate (3 requests, dense output, base data hash, rows), HitResult.get_at on 7 attributes, zero_angle, zero_point, find_zero_angle lofted True/False, find_max_range (2 brackets), find_apex, integrate_raw_at 8 keys x 3 values; exceptions recorded as type + message. `step_table.txt`: integration_step_count after 12 call kinds for the six cython engines.

## A/A (two independent runs, byte compare)
All 10 C files and all 10 py engine files (plus the step table) are byte-identical between run A and run B, including scipy+rk45 (no CPU-dependent spread seen on this one machine; the scipy values may still differ on another CPU). Counts and SHA256 in the two MANIFEST.md files.

## Noise and benchmarks, suites
See `bench.md` (minima, medians, spread, A/A diff per quantity) and `suites.md` (counts).

## Not reproducible byte-for-byte / caveats
- Nothing was found nondeterministic. The old `c37cpp/base_dump.txt` differs from `golden/baseline_cant0.txt` (first diff at line 94): it was recorded on an older tree; use the new file.
- Lofted/long-range zero searches in vacuum with Euler/Verlet have no bounded run time (hours); the driver skips lofted zero and 800 m zero for the vacuum shot (a time-bounded case would be nondeterministic, plan 4.4).
- Python `mach` key of `integrate_raw_at` / C `integrate_at` is the speed of sound in fps (constant over the flight), so most mach targets error by design; one exact-match value is included.
- py goldens for python+* engines cover fewer shots than the cython ones (cost).

## Missing from the roadmap's phase 0 list (not done, not in the task list)
- OLD cf13f5e: benchmark row (informative) and the OLD-vs-FIX allowlist rows with C-ids.
- "X6 golden" as a separate file: covered by `golden/dense.txt` (dense get_at/interpolate_at/slant height on the same stream) but not a dedicated spec file; `exts/tests/data/` candidates were not produced.
- The step table covers the cython exts engines (integration_step_count); the C driver records step counts per integrate/adaptive call only.
- "existing py spec pass/skip table": counts only in suites.md; per-test skip reasons in logs/suites/*.txt (-rs).
