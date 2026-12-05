# ABI v3 phase 1 spike: cost of create / set_config / set_shot / records conversion (throw-away)

Date 2026-12-04. Result: **PASS on every scenario and method** (gate: SPIKE <= FIX + max(A/A spread, 1 %), per-run `min_ms`, median over runs).
No header change, no remedy (no inline `toC`, no `set_shot` cache, no R3 exception) is needed.

## 1. What was built (all under `scratchpad/abi_v3/spike/`; nothing in the real repositories)
- `src_bclibc/` = `git archive 57bc92f` of /home/user/bclibc-comb; `src_pbc/` = `git archive 1b4e21f` of /home/user/pbc-c8b with `external/bclibc` filled from `src_bclibc` (the submodule pin ce9aa77 differs from 57bc92f only in tiny/CI/CHANGELOG files, `git diff ce9aa77 57bc92f -- src include` is empty, see BASELINE.md).
- `src_bclibc/src/ffi/bclibc_ffi_v3_spike.cpp` (401 lines, incl. all operations) and `include/bclibc/ffi/bclibc_ffi_v3_spike.h`: opaque `BCLIBCFFI_Engine` (BaseEngine + `std::variant` of the three adaptive integrators + `records` + `records_c` + has_config/has_shot) and `BCLIBCFFI_TrajSeq`; `engine_create/destroy/set_method/set_config/set_shot/set_tolerances/get_step_stats/trajectory_data_from_base`, `integrate` (borrowed `records_c`, dense seq written in place), `integrate_at`, `find_apex`, `find_max_range`, `zero_angle_with_fallback`, `find_zero_angle`, `zero_point_with_fallback`, `find_zero_point`, `traj_seq_create/destroy/append/length/get/get_at/get_at_slant_height/interpolate_at`. `set_shot` is the v2 `initEngineFromShot` without the config/integrate_func parts (winds copied, `to_shot_props`, shot kept on failure); `toC` is the v2 one. Error mapping is compact (no InterceptionError payload copy; error paths are not benchmarked).
- Cython copy (`src_pbc/py_ballisticcalc.exts/py_ballisticcalc_exts/`): `spike.pxd` (extern view of the header), `base_engine.pyx/.pxd` (`BCLIBCFFI_Engine *_this`, created in `__cinit__`, destroyed in `__dealloc__`; `_init_trajectory` = `BCLIBC_Config_from_pyobject` (the old helper) -> `engine_set_config`, then the same attribute reads as old `BCLIBC_ShotProps_from_pyobject` into a plain-C `BCLIBCFFI_ShotV3` -> `engine_set_shot`; borrowed records loop `TrajectoryData_list_from_c`), `engines.pyx/.pxd` (`set_method` in `__cinit__` for all six methods; adaptive ones call `engine_set_tolerances` per call as old did), `traj_data.pyx/.pxd` (`CythonizedBaseTrajSeq` holds `BCLIBCFFI_TrajSeq *`). All six methods (the plan names RK4 and Cash-Karp; the whole set was cheap to cover). `setup.py` adds the spike source; the two `_test_*.pyx` modules are not built. Same compiler flags as the FIX exts (`-O3 -g -fno-exceptions -fno-rtti`, abi3 cp311, strip); built with Cython 3.x from `venv_build`.
- `venv_spike/` = copy of the FIX venv with only the four extension `.so` replaced (py code is the same 1b4e21f tree). FIX = `abi_v3/baseline/venv_fix` (old exts architecture on the 57bc92f core).
- Output equality: `scripts/check.py` (6 methods x 3 shots incl. winds, look angle, cant, Coriolis: fire with ALL flags, RANGE/ZERO/MACH/APEX rows, `get_at`, zero_angle at 300 and 2000 m, find_zero_angle lofted/low, zero_point, find_zero_point, find_apex, find_max_range, integrate_raw_at incl. an interception error, step stats): `out/check_fix.txt` and `out/check_spike.txt` (985 lines each) are **identical** (`diff` empty).

## 2. Method (the phase 0 benchmark method)
- Pinned `taskset -c 3`, `PYTHONHASHSEED=0`, GC suppressed in the timer loop, shot built outside the timer, `python -I`.
- 5 rounds; each round runs three builds in a rotating order: A = FIX, B = SPIKE, C = FIX again (A/A control). Each run = S-gate (`benchmark.py -e` six methods `-w 200 -r 2000 -f json`, the unmodified script) plus the scenario script `scripts/bench_scen.py`. FIX = A and C pooled (10 runs), SPIKE = B (5 runs).
- Columns: min_ms (best run) = smallest per-run `min_ms`; median = median over runs of the per-run `min_ms` (the quantity of the gate, as in bench.md); delta % = (SPIKE median - FIX median) / FIX median; A/A spread = (max - min) / median over the 10 FIX runs; limit = max(A/A spread, 1 %); A/A median diff = |median A - median C| / median.
- S-short: 100 m, 10 m step, RANGE, 2000 repeats (`warmup` 200). S-dense: `dense_output=True` at 2000 m / 100 m step / flags ALL (30 warmup, 300 repeats), then 1000 `HitResult.get_at` (500 distance, 500 time; native `CythonizedBaseTrajSeq.get_at`; 5 warmup, 60 repeats). S-raw: `integrate_raw_at('time', 0.5)`, `find_apex` (2000 repeats), `find_max_range` (100 repeats). S-reuse: a new `Calculator(engine=...)` per call + the S-short fire (the reused-calculator reference is S-short), plus the creation and destruction of the engine object (1000 per sample). S-create (C): section 4.

## 3. Results (Python level)
### S-gate and the other scenarios: per-run min_ms
### S-gate (benchmark.py -w 200 -r 2000): per-run min_ms

| scenario | method | FIX min_ms (best run) | SPIKE min_ms (best run) | FIX median of run min_ms | SPIKE median | delta % (median) | delta % (best) | A/A spread % | A/A median diff % | limit % | result |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Trajectory | cython+dopri | 0.2313 | 0.2279 | 0.2329 | 0.2315 | -0.59 | -1.46 | 2.48 | 0.40 | 2.48 | PASS |
| Trajectory | cython+euler | 1.9514 | 1.9580 | 1.9594 | 1.9636 | +0.21 | +0.34 | 1.75 | 0.20 | 1.75 | PASS |
| Trajectory | cython+rk4 | 0.6273 | 0.6272 | 0.6309 | 0.6286 | -0.37 | -0.01 | 1.14 | 0.13 | 1.14 | PASS |
| Trajectory | cython+rkck | 0.2290 | 0.2289 | 0.2306 | 0.2295 | -0.45 | -0.07 | 1.46 | 0.30 | 1.46 | PASS |
| Trajectory | cython+tsitouras | 0.2316 | 0.2308 | 0.2327 | 0.2321 | -0.23 | -0.35 | 1.45 | 0.08 | 1.45 | PASS |
| Trajectory | cython+verlet | 0.8653 | 0.8668 | 0.8734 | 0.8689 | -0.52 | +0.18 | 1.13 | 0.54 | 1.13 | PASS |
| Zero | cython+dopri | 0.1479 | 0.1475 | 0.1489 | 0.1479 | -0.65 | -0.29 | 3.66 | 0.47 | 3.66 | PASS |
| Zero | cython+euler | 6.4529 | 6.4448 | 6.4625 | 6.4506 | -0.18 | -0.13 | 5.50 | 0.05 | 5.50 | PASS |
| Zero | cython+rk4 | 1.7216 | 1.7272 | 1.7248 | 1.7307 | +0.34 | +0.33 | 0.39 | 0.03 | 1.00 | PASS |
| Zero | cython+rkck | 0.1460 | 0.1458 | 0.1466 | 0.1467 | +0.05 | -0.10 | 4.02 | 0.00 | 4.02 | PASS |
| Zero | cython+tsitouras | 0.1483 | 0.1478 | 0.1493 | 0.1480 | -0.88 | -0.30 | 3.85 | 0.08 | 3.85 | PASS |
| Zero | cython+verlet | 2.3642 | 2.3652 | 2.3665 | 2.3692 | +0.11 | +0.04 | 35.72 | 0.02 | 35.72 | PASS |

All PASS: True  (rows 12, FAIL 0; FIX runs 10, SPIKE runs 5)

### S-short / S-dense / S-raw / S-reuse: per-run min_ms

| scenario | method | FIX min_ms (best run) | SPIKE min_ms (best run) | FIX median of run min_ms | SPIKE median | delta % (median) | delta % (best) | A/A spread % | A/A median diff % | limit % | result |
|---|---|---|---|---|---|---|---|---|---|---|---|
| S-dense 1000 get_at | cython+dopri | 8.5569 | 8.6979 | 8.8313 | 8.7366 | -1.07 | +1.65 | 4.59 | 1.57 | 4.59 | PASS |
| S-dense 1000 get_at | cython+euler | 8.6479 | 8.6585 | 8.8704 | 8.8581 | -0.14 | +0.12 | 4.95 | 1.35 | 4.95 | PASS |
| S-dense 1000 get_at | cython+rk4 | 8.5509 | 8.6742 | 8.7813 | 8.8416 | +0.69 | +1.44 | 6.74 | 0.47 | 6.74 | PASS |
| S-dense 1000 get_at | cython+rkck | 8.5413 | 8.5473 | 8.7985 | 8.6842 | -1.30 | +0.07 | 6.21 | 0.32 | 6.21 | PASS |
| S-dense 1000 get_at | cython+tsitouras | 8.5756 | 8.5775 | 8.8649 | 8.7670 | -1.10 | +0.02 | 4.56 | 0.31 | 4.56 | PASS |
| S-dense 1000 get_at | cython+verlet | 8.6743 | 8.7205 | 8.8403 | 8.7359 | -1.18 | +0.53 | 4.64 | 1.94 | 4.64 | PASS |
| S-dense fire(dense) | cython+dopri | 0.2307 | 0.2296 | 0.2339 | 0.2325 | -0.61 | -0.51 | 1.76 | 0.34 | 1.76 | PASS |
| S-dense fire(dense) | cython+euler | 2.1097 | 2.1089 | 2.1207 | 2.1124 | -0.39 | -0.03 | 1.50 | 0.15 | 1.50 | PASS |
| S-dense fire(dense) | cython+rk4 | 0.6516 | 0.6517 | 0.6561 | 0.6549 | -0.18 | +0.02 | 2.54 | 0.43 | 2.54 | PASS |
| S-dense fire(dense) | cython+rkck | 0.2309 | 0.2325 | 0.2328 | 0.2339 | +0.50 | +0.68 | 2.06 | 0.44 | 2.06 | PASS |
| S-dense fire(dense) | cython+tsitouras | 0.2322 | 0.2330 | 0.2336 | 0.2351 | +0.64 | +0.38 | 2.63 | 0.65 | 2.63 | PASS |
| S-dense fire(dense) | cython+verlet | 0.9309 | 0.9267 | 0.9348 | 0.9321 | -0.29 | -0.46 | 1.35 | 0.04 | 1.35 | PASS |
| S-raw find_apex | cython+dopri | 0.0296 | 0.0289 | 0.0302 | 0.0294 | -2.65 | -2.41 | 4.10 | 1.29 | 4.10 | PASS |
| S-raw find_apex | cython+euler | 0.7111 | 0.7083 | 0.7128 | 0.7117 | -0.15 | -0.40 | 10.52 | 0.00 | 10.52 | PASS |
| S-raw find_apex | cython+rk4 | 0.1516 | 0.1516 | 0.1525 | 0.1521 | -0.23 | +0.02 | 7.62 | 0.25 | 7.62 | PASS |
| S-raw find_apex | cython+rkck | 0.0293 | 0.0289 | 0.0296 | 0.0290 | -2.20 | -1.22 | 1.89 | 0.35 | 1.89 | PASS |
| S-raw find_apex | cython+tsitouras | 0.0297 | 0.0294 | 0.0301 | 0.0297 | -1.51 | -0.82 | 2.32 | 0.17 | 2.32 | PASS |
| S-raw find_apex | cython+verlet | 0.2027 | 0.2019 | 0.2033 | 0.2021 | -0.60 | -0.41 | 26.06 | 0.15 | 26.06 | PASS |
| S-raw find_max_range | cython+dopri | 3.6769 | 3.6656 | 3.6862 | 3.6751 | -0.30 | -0.31 | 2.20 | 0.16 | 2.20 | PASS |
| S-raw find_max_range | cython+euler | 122.8008 | 122.5769 | 123.0956 | 122.7177 | -0.31 | -0.18 | 0.44 | 0.04 | 1.00 | PASS |
| S-raw find_max_range | cython+rk4 | 59.8610 | 59.8218 | 60.0877 | 59.9489 | -0.23 | -0.07 | 0.55 | 0.05 | 1.00 | PASS |
| S-raw find_max_range | cython+rkck | 3.4644 | 3.4705 | 3.4901 | 3.4748 | -0.44 | +0.18 | 1.52 | 0.66 | 1.52 | PASS |
| S-raw find_max_range | cython+tsitouras | 3.7444 | 3.7509 | 3.7620 | 3.7539 | -0.22 | +0.17 | 1.09 | 0.34 | 1.09 | PASS |
| S-raw find_max_range | cython+verlet | 82.5631 | 83.0045 | 83.0521 | 83.2751 | +0.27 | +0.53 | 1.01 | 0.25 | 1.01 | PASS |
| S-raw integrate_raw_at(time,0.5) | cython+dopri | 0.0213 | 0.0205 | 0.0216 | 0.0208 | -3.90 | -4.10 | 3.73 | 1.34 | 3.73 | PASS |
| S-raw integrate_raw_at(time,0.5) | cython+euler | 0.1956 | 0.1950 | 0.1962 | 0.1957 | -0.28 | -0.31 | 0.73 | 0.00 | 1.00 | PASS |
| S-raw integrate_raw_at(time,0.5) | cython+rk4 | 0.0424 | 0.0421 | 0.0431 | 0.0426 | -1.31 | -0.65 | 2.67 | 0.36 | 2.67 | PASS |
| S-raw integrate_raw_at(time,0.5) | cython+rkck | 0.0212 | 0.0203 | 0.0215 | 0.0208 | -3.06 | -4.32 | 3.95 | 1.48 | 3.95 | PASS |
| S-raw integrate_raw_at(time,0.5) | cython+tsitouras | 0.0214 | 0.0209 | 0.0217 | 0.0210 | -3.26 | -2.25 | 3.52 | 1.97 | 3.52 | PASS |
| S-raw integrate_raw_at(time,0.5) | cython+verlet | 0.0506 | 0.0504 | 0.0512 | 0.0507 | -1.01 | -0.30 | 2.58 | 0.37 | 2.58 | PASS |
| S-reuse engine_object_create+destroy | cython+dopri | 0.0040 | 0.0042 | 0.0041 | 0.0042 | +2.64 | +2.52 | 3.12 | 0.93 | 3.12 | PASS |
| S-reuse engine_object_create+destroy | cython+euler | 0.0038 | 0.0039 | 0.0039 | 0.0040 | +1.62 | +3.19 | 16.41 | 0.41 | 16.41 | PASS |
| S-reuse engine_object_create+destroy | cython+rk4 | 0.0038 | 0.0039 | 0.0039 | 0.0039 | +0.91 | +2.13 | 4.12 | 0.40 | 4.12 | PASS |
| S-reuse engine_object_create+destroy | cython+rkck | 0.0041 | 0.0041 | 0.0041 | 0.0042 | +1.79 | +0.58 | 3.94 | 0.91 | 3.94 | PASS |
| S-reuse engine_object_create+destroy | cython+tsitouras | 0.0040 | 0.0041 | 0.0041 | 0.0042 | +2.31 | +2.71 | 7.10 | 0.94 | 7.10 | PASS |
| S-reuse engine_object_create+destroy | cython+verlet | 0.0038 | 0.0039 | 0.0039 | 0.0040 | +2.41 | +2.80 | 4.50 | 0.81 | 4.50 | PASS |
| S-reuse new_calc+fire100m | cython+dopri | 0.1632 | 0.1646 | 0.1653 | 0.1649 | -0.26 | +0.83 | 1.89 | 0.20 | 1.89 | PASS |
| S-reuse new_calc+fire100m | cython+euler | 0.2094 | 0.2101 | 0.2127 | 0.2114 | -0.60 | +0.29 | 1.76 | 0.69 | 1.76 | PASS |
| S-reuse new_calc+fire100m | cython+rk4 | 0.1664 | 0.1675 | 0.1682 | 0.1687 | +0.30 | +0.61 | 2.56 | 0.52 | 2.56 | PASS |
| S-reuse new_calc+fire100m | cython+rkck | 0.1628 | 0.1629 | 0.1645 | 0.1646 | +0.07 | +0.02 | 1.70 | 0.22 | 1.70 | PASS |
| S-reuse new_calc+fire100m | cython+tsitouras | 0.1627 | 0.1632 | 0.1643 | 0.1646 | +0.15 | +0.33 | 2.16 | 0.75 | 2.16 | PASS |
| S-reuse new_calc+fire100m | cython+verlet | 0.1703 | 0.1699 | 0.1716 | 0.1710 | -0.35 | -0.24 | 1.81 | 0.07 | 1.81 | PASS |
| S-short | cython+dopri | 0.1548 | 0.1559 | 0.1566 | 0.1565 | -0.04 | +0.68 | 2.41 | 0.23 | 2.41 | PASS |
| S-short | cython+euler | 0.2024 | 0.2021 | 0.2038 | 0.2030 | -0.42 | -0.11 | 1.33 | 0.53 | 1.33 | PASS |
| S-short | cython+rk4 | 0.1589 | 0.1579 | 0.1601 | 0.1596 | -0.35 | -0.62 | 1.64 | 0.42 | 1.64 | PASS |
| S-short | cython+rkck | 0.1551 | 0.1556 | 0.1563 | 0.1559 | -0.24 | +0.30 | 1.41 | 0.03 | 1.41 | PASS |
| S-short | cython+tsitouras | 0.1544 | 0.1553 | 0.1561 | 0.1558 | -0.16 | +0.61 | 2.17 | 0.14 | 2.17 | PASS |
| S-short | cython+verlet | 0.1623 | 0.1619 | 0.1635 | 0.1630 | -0.27 | -0.26 | 2.33 | 1.27 | 2.33 | PASS |

All PASS: True  (rows 48, FAIL 0; FIX runs 10, SPIKE runs 5)

Reading: 60 of 60 rows PASS. The largest deltas against the median FIX are +0.34 % (Zero rk4, gate; limit 1.00 %), +0.21 % (Trajectory euler), and, for the scenarios, +0.9 to +2.6 % on the creation of a bare Python engine object (about 0.1 us on 3.9 us, i.e. 0.05 % of a 160 us call; PASS only through the A/A spread, see section 4 for the C cost: 42 ns against 34 ns). Everything else is within +-1 % or faster (adaptive methods about 2 to 4 % faster on `integrate_raw_at` and `find_apex`, where the FIX re-reads `ammo.dm.drag_table` once more, section 5). 1000 `get_at` on a dense seq: -1.3 to +0.7 % (written in place, as the plan expects; the 500 + 500 queries are dominated by building Python `TrajectoryData`). The informational `mean_ms` and `median_ms` tables of the run are in `out/stats.md` (all PASS; they are noisy, A/A spread up to 40 %).
Strict reading (limit fixed at 1 %, ignoring a larger A/A spread): all S-gate rows, S-short, S-dense, S-raw and S-reuse(new Calculator) are within 1 %; the only rows above 1 % are the engine-object creation rows (+0.9 to +2.6 %, absolute 0.1 us) and the faster-than-FIX rows.

## 4. S-create and the C-level halves (`micro/micro.cpp`, pinned core 3, best of N; three runs in `out/micro_run{1,2,3}.txt`, values below from run 1, the others within noise)
```
G7 points: 84
S-create create+set_method(0)+destroy: 42.5 ns
S-create create+set_method(3)+destroy: 43.0 ns
S-create create+set_method(4)+destroy: 42.8 ns
S-create OLD-equivalent BaseEngine new+assign+delete (rk4): 33.6 ns
set_config: 12.4 ns
OLD config assign:  8.5 ns
set_shot (G7 84 pts, 0 winds): SPIKE 1059 ns   OLD-equivalent (wind vec + Shot + to_shot_props + assign) 1041 ns   delta +18 ns
set_shot (G7 84 pts, 1 winds): SPIKE 1100 ns   OLD-equivalent (wind vec + Shot + to_shot_props + assign) 1100 ns   delta +0 ns
set_shot (G7 84 pts, 3 winds): SPIKE 1106 ns   OLD-equivalent (wind vec + Shot + to_shot_props + assign) 1119 ns   delta -13 ns
100 m / 10 m (S-short), RK4: integrate+toC 9198 ns, core integrate_filtered 9155 ns, delta +43 ns (0.47%), rows 11
2000 m / 100 m (S-gate), RK4: integrate+toC 434619 ns, core integrate_filtered 433265 ns, delta +1354 ns (0.31%), rows 21
set_tolerances (dopri): 21.4 ns
  steps spike 4/0  old 4/0
100 m / 10 m (S-short), RK4 (dopri variant): integrate+toC 3991 ns, core 3960 ns, delta +31 ns (0.78%)
  steps spike 43/3  old 43/3
2000 m / 100 m (S-gate), RK4 (dopri variant): integrate+toC 29975 ns, core 29911 ns, delta +64 ns (0.21%)
```
- `create + set_method + destroy`: 42 ns (adaptive too, the variant emplace costs nothing visible); the old equivalent (new BaseEngine + assign function + delete) 34 ns.
- `set_config` 12 ns against 8 ns for the old assignment; `set_tolerances` 22 ns (adaptive, one call replacing the two per-call setters).
- `set_shot` with the G7 table (84 points): 1.06 us (0 winds), 1.10 us (1), 1.11 us (3) against 1.04 / 1.10 / 1.12 us for the old sequence (wind vector + `BCLIBC_Shot` + `to_shot_props` + assign); the delta is within +-20 ns, i.e. the work is the same `to_shot_props` the old path did. (The plan's "a few us" was an upper bound; it is 1 us.)
- `toC` pass over the records: +30 to 90 ns for 11 rows and about 0 to +1 us (noise) for 21 rows, against 9.2 us (RK4, 100 m) and 430 us (RK4, 2000 m); it is below the noise of every measurement here.
- Whole C-level per-call chain (set_config + set_shot + toC) adds about 1.1 us to a call that costs 160 us at the Python level (0.7 %), and it replaces the same set of operations the old path already performed, which is why the Python-level deltas are zero.

## 5. `cython -a` on `_init_trajectory` (the exit criterion on Python interaction)
Source: `annot/fix_base_engine.html` (old, lines 413-437), `annot/fix_bind.html` (old `BCLIBC_ShotProps_from_pyobject`), `annot/spike_base_engine.html` (new, lines 416-496); raw output `out/annot_report.txt`, script `scripts/annot.py`.
- The old `_init_trajectory` is short on its own (3 lines with a score, sum 22) because the reads live in `bind.pyx::BCLIBC_ShotProps_from_pyobject`; the equivalent unit is `_init_trajectory` + that function. The spike's `_init_trajectory` has the reads inline (36 scored lines): the same operations by name.
- Ledger from the generated C++ of the two function bodies (FIX: `_init_trajectory` + `BCLIBC_ShotProps_from_pyobject`; SPIKE: `_init_trajectory`; plus the identical `BCLIBC_Config_fromPyObject` C helper in both):
```
== Python-interaction ledger: FIX (_init_trajectory + BCLIBC_ShotProps_from_pyobject) vs SPIKE (_init_trajectory)
attribute reads (name: FIX, SPIKE):
   BC: 1, 1
   CD: 1, 1
   MAX_DISTANCE_FEET: 1, 1
   Mach: 1, 1
   a0: 1, 1
   ammo: 2, 1   <-- differs
   atmo: 1, 1
   azimuth: 2, 2
   barrel_azimuth: 1, 1
   barrel_elevation: 1, 1
   cant_angle: 1, 1
   diameter: 1, 1
   direction_from: 1, 1
   dm: 2, 1   <-- differs
   drag_table: 2, 1   <-- differs
   feet: 2, 2
   fps: 2, 2
   grain: 1, 1
   humidity: 1, 1
   inch: 3, 3
   latitude: 2, 2
   length: 1, 1
   look_angle: 1, 1
   p0: 1, 1
   powder_temp: 1, 1
   rad: 5, 5
   sight_height: 1, 1
   t0: 1, 1
   twist: 1, 1
   until_distance: 1, 1
   velocity: 1, 1
   weapon: 1, 1
   weight: 1, 1
   winds: 1, 1
total attr reads: 47 44
other API (FIX / SPIKE):
   PyObject_GetIter: 1, 1
   PyObject_Length: 1, 1
   __Pyx_GetItemInt_List: 2, 2
   __Pyx_PyFloat_AsDouble: 23, 23
   __Pyx_PyList_GET_SIZE: 2, 2
   __Pyx_PyObject_FastCallMethod: 1, 1
   __Pyx_PyTuple_GET_SIZE: 1, 1
```
- Result: **no extra Python interaction**. The attribute reads are the same set; the spike has 44 against 47 (the old path reads `shot_info.ammo.dm.drag_table` a second time in `_init_trajectory`, then again in `from_pyobject`: `ammo`, `dm`, `drag_table` once less); float conversions (23), list item reads (2), list/tuple size (3), iteration (1) and the `get_velocity_for_temp` method call (1) are identical. The calls into the engine (`set_config`, `set_shot`, `set_tolerances`) are plain C calls with no Python object; `integrate` runs `nogil` as before; the records loop reads a C array instead of a `std::vector` (same number of `TrajectoryData` constructions).

## 6. Header-affecting findings
None that forces a change; phase 2 can freeze the header as in plan r3 1.5 with respect to cost. Observations from writing the spike, for the header author:
1. `calc_step` in `BCLIBCFFI_Shot` (plan 1.5, "calc_step if > 0") is what a wrapper needs: the wrapper multiplies its `DEFAULT_TIME_STEP` by `cStepMultiplier` read from the Python config (the spike keeps `_step_mult` in the wrapper because old `get_calc_step()` read it from the engine's config). The plan already covers this; no extra getter is needed.
2. The core `BaseTrajSeq::get_at/get_at_slant_height/interpolate_at/operator[]` are already `const`, so `traj_seq_get_at(const BCLIBCFFI_TrajSeq *...)` needs no `const_cast` (the spike has an unneeded one).
3. `BCLIBCFFI_BaseTrajData` and `BCLIBC_BaseTrajData` have the same layout (8 doubles; `static_assert` in the spike on x86_64), so `traj_seq_get/get_at` can write straight into the wrapper's `BaseTrajData` (Cython pointer cast) with no copy; this supports the planned `traj_seq_data` zero-copy view on 64-bit targets (the 124-byte i386 case concerns only `TrajectoryData`).
4. The v2 `BCLIBCFFI_ZeroPointResult` has no `has_point` (the spike returned it as an out parameter); the v3 struct of plan 1.4 has it, nothing to change.
5. Not exercised (not in any scenario): error paths and the `err->raw_data/full_data` payload of `INTERCEPTION`, the `ERR_LOGIC "call set_config/set_shot first"` guard cost (one branch), `integrate_at` on failure, `set_shot` failure keeping the previous shot (implemented, not timed).

## 7. Caveats
- Single machine (Xeon 2.10 GHz, 4 vCPU, gcc 13.3, CPython 3.13.18), core 3; 5 rounds instead of the 6 of phase 0 (SPIKE has 5 runs, FIX 10). The A/A spread of some rows (Zero verlet 35.7 %, Zero euler 5.5 %) is dominated by single outlier runs and makes the formal limit generous there; the strict 1 % reading (section 3) holds as well.
- The spike measures the exts-style wrapper on the C ABI with the engine reused across calls and per Calculator (as the old exts held a `_this` per engine). cabi (current v2 FFI wrapper) and OLD cf13f5e were not run (not requested).
- The wrapper ran `set_tolerances` per call for the adaptive methods, like old; the plan 2.1 may move that to the setters; that can only make it cheaper (22 ns here).

## 8. Real repositories untouched
- /home/user/bclibc-comb: HEAD `57bc92fbde7d49a4560709b53434de3dcd230a94`, branch `fix/ridder-zero-fixes`, `git status --short` empty (checked after all runs).
- /home/user/pbc-c8b: HEAD `1b4e21f503cb19b2838543000100cc8070e5a184`, branch `test/interpolation-spec`, `git status --short` empty; submodule gitlink ce9aa77 unchanged.
- Only `git archive` (read-only) was run against them; no branch, commit, push, `uv run`, build or edit inside them.

## 9. Reproduce
1. `git -C /home/user/bclibc-comb archive 57bc92f | tar -x -C src_bclibc`; `git -C /home/user/pbc-c8b archive 1b4e21f | tar -x -C src_pbc`; copy `src_bclibc/{include,src}` into `src_pbc/py_ballisticcalc.exts/py_ballisticcalc_exts/external/bclibc/`; apply the spike files (this directory holds the result).
2. `venv_build/bin/python setup.py build_ext --inplace` in `src_pbc/py_ballisticcalc.exts` with `SETUPTOOLS_SCM_PRETEND_VERSION=3.1.2.dev72+g1b4e21f`; copy the four `.so` into a copy of `baseline/venv_fix` (`venv_spike`), and point its editable finder at `src_pbc`.
3. `scripts/check.py <engines>` in both venvs and `diff`; `scripts/run_all.sh 5` (about 21 min); `python3 scripts/stats.py out/bench`; `micro/micro` (built with `g++ -O3 -std=c++17 -fno-exceptions -fno-rtti` over the core sources plus the spike cpp); `python3 -I scripts/annot.py ../baseline/src_pbc src_pbc`.
