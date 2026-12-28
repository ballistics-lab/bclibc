# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [3.0.0] - Unreleased (no tag yet)

The C ABI v3 release: the version of the interface is `BCLIBCFFI_ABI_VERSION_*` = 3.0.0 from this header on; `BCLIBCFFI_get_version()` starts with
it from the `v3.0.0` tag on (until then it is the git describe of the build). Nothing here is tagged or released.

### Fixed
- **`tiny_bclibc_integrate` / `_stream` end a flight that stopped on a limit with the terminal row, as bclibc and the spec (behaviour change for tiny users: one more row).**
  bclibc's `BCLIBC_TrajectoryDataFilter::finalize` appends the state of the last accepted step (flag 0) to the rows of every flight whose reason is not
  TARGET_RANGE_REACHED (minimum velocity / minimum altitude / maximum drop); tiny_bclibc returned the rows without it and gave the state only through `out_final_raw`, so
  every consumer added the row itself (tiny-bclibc-wasm-py's convergence test, MicroPython's strict xfail `tiny-no-terminal-row`: `steep_down_45` 5 rows against the spec's 6,
  `min_velocity_stop` 9 against 10). The row is now produced by `tiny_bclibc__integrate_finish` with the same rule as the C++ one (including the fix above: it follows an
  event row that lies on the last instant, and is not added after a row without an event flag there): `out_total` counts it (the two-call sizing protocol is unchanged), the
  stream delivers it as the last callback (not after a stop the callback asked for), `out_final_raw` is unchanged (the state of that row). A flight that reaches the range limit
  has no terminal row. The start row is now always recorded, as bclibc's (flag 0 when neither a range step nor a time step is requested; it was dropped then): a request
  with `range_step_ft = 0` and `time_step = 0` gets one more row at the start. Consumers that append the terminal row from `out_final_raw` must drop that (a flight stopped
  on a limit would get it twice): `tbw_integrate` rows now end with it, `[4..11]` is unchanged. New `tiny_bclibc/tests/test_fixture_stop_rows.cpp` (the two stop cases of the
  convergence fixture, rows 6 and 10, numbers of the spec) and the identity test `test_stop_events_identity` compares the rows including the terminal row (flags RANGE / ALL,
  time steps 0 / 0.02, four limits) plus a flight that ends at the range limit.
- **The terminal row of a flight that ends at a limit is not lost when an event row lies on the last instant (`BCLIBC_TrajectoryDataFilter::finalize`).** Regression of #67:
  with the root at the very end of the interval accepted, a flight whose last step ends AT its ZERO_DOWN crossing (an adaptive engine, maximum drop 0 / minimum altitude 0 against a
  line of sight at the muzzle height) reports the ZERO_DOWN row at exactly the terminal time, and `finalize` (which appended the terminal row only when the terminal time was later
  than the last row) added none: with the filter flags ZERO_DOWN / ZERO / ALL the rows were `[start, ZERO_DOWN]` instead of `[start, ZERO_DOWN, terminal (flag 0)]`, and a wrapper
  that builds its sample table from the RANGE / flag-less rows (py-ballisticcalc `HitResult.samples`, js-ballistics) lost the end point of the incomplete trajectory
  (js-ballistics `incomplete-shot` `test_end_points_are_included`, 13 failures with Cash-Karp / Dormand-Prince / Tsitouras on the shot 46.277 deg, 5281 m; it depends on the last bit of
  the step time whether the two rows have the same time, so one adaptive method showed it and another did not). The Python spec keeps both rows (the event row at the root and the
  terminal row at the end of the step; its SciPy engine, which ends at the event, gives them 2.5e-12 s apart) and never merges an event with a scheduled / terminal row. `finalize`
  now appends the terminal row unless a row without an event flag (RANGE, or an earlier terminal row) already lies on the last instant. The row sets of the fixed-step engines,
  the range-limit endings and every convergence fixture case are unchanged. `tiny_bclibc` has the same rule now (next entry; `test_degenerate_limits` checks the ZERO_DOWN
  integrations against bclibc). New `tests/test_terminal_row_after_event.cpp` (the shot with all six methods and the flags ALL / ZERO_DOWN / RANGE / NONE, and the filter alone with an event row at exactly the
  terminal time). Wrappers need only the repin.
- **`tiny_bclibc_find_apex` refuses a shot that is not aimed above the horizontal, as bclibc does.** `BCLIBC_BaseEngine::find_apex` returns an invalid-argument error ("Barrel
  elevation must be greater than 0 to find apex") for `barrel_elevation <= 0` (py-ballisticcalc: `ValueError`); tiny_bclibc answered OK with a row at the muzzle (distance 0) for
  elevation 0, and a runtime error (`TINY_BCLIBC_ERR_RUNTIME`) for a negative one. It now returns `TINY_BCLIBC_ERR_INVALID_ARG` (after the gravity check, as bclibc). Wrappers that
  map the status (`tbw_find_apex` returns and stores the code unchanged) see 5 instead of 0 / 1 for these shots. No convergence fixture case is affected (all `find_apex` shots climb).
- **A crossing at the very end of an integration interval is reported (`hermite_scalar_roots`, `tiny_bclibc__hermite_scalar_roots`): a flight that ends at a limit no longer loses
  the ZERO_DOWN / ZERO_UP row of a crossing that coincides with it.** A root in the last `1e-12` of the interval was dropped on the assumption that the next interval finds it;
  the interval that ends the flight never has a next one. Since the adaptive engines end a flight AT the event (#64) the end of the last step lies `~1e-15` of the step past the
  limit, so with a maximum drop of 0 ("stop at muzzle level", the limit of every maximum-range search of py-ballisticcalc's `BaseIntegrationEngine`) and a line of sight at the
  muzzle height (sight height 0) the descending crossing of the line of sight, which is that limit, was at `u = 1 - 1e-15` of the last step and was dropped: `integrate` with the
  ZERO_DOWN filter returned the start row alone, the search saw "no crossing" at every elevation and `find_max_range` gave 0 (py-ballisticcalc `test_find_max_range`,
  `Calculator(cMinimumVelocity=0)` and `tiny_bclibc_ctypes`: 0 ft instead of 194.1 m; the native `find_max_range` of bclibc and tiny_bclibc did not use the integrate rows and was
  right). The velocity limit 0 was not the cause (`cMinimumVelocity = 0` and the default behave alike); a shot with a sight height above 0 has its limit below the line of sight
  and was not affected. A root found by the sign change of a non-empty interval is one crossing (the next interval starts on the far side of it), so only the guard at the
  end of the interval is dropped. New `tiny_bclibc/tests/test_degenerate_limits.cpp`: the ZERO_DOWN rows, the max-range search through `integrate`, and max range / apex / zero
  with a minimum velocity 0, a minimum altitude 0 / -1e9 and a maximum drop 0, tiny_bclibc against bclibc.
  In `tiny_bclibc` (float, and double with a fused multiply-add) the root of that last step is within an ulp of the end: it is accepted at `u = 1` too, and the end points of
  the cubic are the given values `y0` / `y1`, not the rounded sum of its coefficients (a `y1` a hair beyond zero came out as `>= 0`).
- **The adaptive engines end a flight AT the event that stops it (minimum velocity, minimum altitude, maximum drop), not at the end of the accepted step that crossed
  it.** Cash-Karp, Dormand-Prince and Tsitouras take steps up to `64 x calc_step` (about 0.16 s at the default step); `EssentialTerminators` set the stop reason only
  after the whole step, and `TrajectoryDataFilter::finalize` appended that step end as the terminal row (rows between the event and the step end could be emitted too:
  Tsitouras emitted one more range row below the speed limit). The overshoot is set by the last step, not by the trajectory, so it shrinks only with the step: `rtol 1e-6`
  left the terminal row 0.06 .. 0.12 s past the limit, `1e-12` still 0.001 .. 0.016 s. The adaptive loop now asks its handler (`truncate_step`, new virtual of
  `BCLIBC_BaseTrajDataHandlerInterface`, implemented by `BCLIBC_EssentialTerminators`) about every accepted step before `handle_step`: when the step end is beyond a velocity /
  drop / altitude limit that the step start is not, the event is located by bisection on the step's Hermite dense output (the one `hermite_step::at_time` the filter already
  uses) and the step is passed on cut at the event, so no row lies past it and `finalize` appends the event point. The range limit keeps its priority and its own cut; a shot
  that starts outside or on a limit keeps its first full step and terminal row (as before); the fixed-step engines (Euler, RK4, Velocity Verlet) are not touched and still end at
  the step end, as the Python engines. Numbers, `steep_down_45` (minimum altitude -1500 ft) / `min_velocity_stop` (1200 fps), terminal row, default tolerances:
  Cash-Karp 1.1208 s, -1562.3 ft / 1.6703 s, 1161.6 fps -> 1.0621 s, -1500.000 ft / 1.5885 s, 1200.000 fps; Dormand-Prince 1.1841 s, -1627.6 ft / 1.7003 s, 1148.2 fps -> 1.0621 s,
  -1500.000 ft / 1.5885 s, 1200.000 fps; Tsitouras 1.1853 s, -1628.9 ft / 1.7067 s, 1145.4 fps (+1 range row) -> 1.0621 s, -1500.000 ft / 1.5885 s, 1200.000 fps. The Python SciPy
  engine (adaptive RK45 with terminal events) ends at 1.06215 s, -1500.00 ft, 1505.1 fps and 1.58849 s, 1200.00 fps. The searches (`zero_angle`, `find_max_range`,
  `find_apex`, the lofted zero) widen or switch off the limits they could hit before their target and are unchanged: over the 1278 cases of the convergence fixture only
  the 6 adaptive `integrate` cases of those two shots differ, the search results by <= 1e-11 (rounding of the last bisected step). `tiny_bclibc` had the same ending
  (`tiny_bclibc__run_tsitouras`) and gets the same cut (`tiny_bclibc__stop_ctrl_truncate`): its terminal state `out_final_raw` of `tiny_bclibc_integrate_stream` is the event
  point now. New tests: `bclibc_test_adaptive_stop_events` (last row on the limit within 0.1 ft / 0.1 fps and no row beyond it, 3 methods x 2 tolerances x with and without time
  rows x 3 limits; the fixed-step last rows asserted unchanged) and `stop event` in the tiny identity test (bclibc and tiny rows equal, double and single precision). No
  existing golden or test expectation changed.
- **The density ratio of a trajectory row is taken at the absolute altitude.** `BCLIBC_TrajectoryData::from_base` asked the atmosphere for the height above the muzzle
  (`range_vector.y`) instead of `alt0 + y`, as the integrators and the Python spec do; at a launch altitude of 3000 m the rows carried 1.027 where the spec gives 0.7576
  (the `mach` of a row comes from the integrator's own value and was right; the fix also covers a row built with no mach). The Mach-crossing check at the start of
  `BCLIBC_TrajectoryDataFilter::init` had the same defect (`data.py` alone). `tiny_bclibc` already used `alt0 + y`. New tests: `bclibc_test_row_altitude`, `row altitude`
  in the tiny identity test. The `wind_multi_hot_coriolis` (3000 ft) query goldens of `ffi_p4_golden.inc` were re-recorded: only the `density_ratio` column changed.
- **`tiny_bclibc`: the raw `mach` of a trajectory point is the speed of sound (fps), as in bclibc and the convergence fixture, and it is interpolated as such.**
  `BCLIBC_BaseTrajData::mach` (documented "Mach number", but every integrator stores the speed of sound in ft/s, and the fixture's `raw.mach` is the "speed of
  sound ... raw ft/s") was, in `tiny_bclibc`, the wind-relative Mach number (air-relative speed / speed of sound), and `tiny_bclibc__hermite_at_time` interpolated it
  by backing a "speed of sound" out of each end as ground speed / that ratio: with a wind that is not the speed of sound, so the raw point of `integrate_at` (and
  `tbw_integrate_at`, `tbw_integrate`'s final state) was a Mach-like number, 1.81044 where bclibc and the fixture have 1116.4499 fps, and the interpolation of it was
  off by up to 1.1 % (`rifle223_g1_short` at 984.25 ft: 1.81044 against the row's 1.81689 = 0.36 %; `multi_wind` at 2625 ft: 1.13798 against 1.15044 = 1.1 %; the row
  built from the same state was right). The raw point now stores the speed of sound at its altitude and interpolates it linearly in time, as `hermite_step::at_time`;
  the row of `TINY_BCLIBC_TrajectoryData_from_props` takes the point's own speed of sound (as `BCLIBC_TrajectoryData::from_base` does with `mach_arg`) instead of
  recomputing it. The same field drove the Mach-crossing row, found on the wind-relative speed: with a 60 fps tail wind the row lay 225.8 ft (0.20 s) too early
  (x 2909.2 ft, the row's own mach 1.054) and with a head wind 133.7 ft too late (2882.9 ft against 2749.2 ft, mach 0.946) against bclibc, which crosses where the
  ground speed equals the speed of sound (3135.0 ft / 2749.2 ft, mach 1.000000); without a wind nothing changes. `tiny_bclibc` now does the same. The raw `mach` of
  `integrate_at` equals bclibc's to 7e-15 relative (double) in head, tail and cross wind at 5000 ft; `integrate_at(KEY_MACH)` is on the speed of sound too. A consumer that
  read `raw.mach` as a Mach number (tiny-bclibc-wasm-py compared it with the fixture's row `mach`) takes the row's `mach` for that, or divides the raw speed by `raw.mach`.
  New test `raw_mach` (`tiny_bclibc/tests/test_raw_mach.cpp`, double and single precision); no existing test or golden changed.
- **`tiny_bclibc`: the rows of one accepted step come out ordered by time when several row flags are on.** An adaptive (Tsitouras) step can be wide enough to hold a
  scheduled row (range, time) and an event row (apex, Mach crossing, zero crossing); `tiny_bclibc__integrate_on_interval` emitted the scheduled rows first and the events
  after them in discovery order, so with all flags (31) a range row could come before an earlier apex (`rifle223_g1_short`, 100 m row t=0.1088 s before the apex at
  t=0.0894 s; `custom_drag_table`, the 656 ft row before the apex at 536 ft, and the zero-up / zero-down rows after the range rows of their step). bclibc's
  `BCLIBC_TrajectoryDataFilter::handle_step` stable-sorts the rows of the step by time (scheduled rows first, so a tie keeps the scheduled row), and the convergence spec
  requires rows ordered by time. `tiny_bclibc` now queues the step's event rows sorted by time (insertion sort over at most 4 rows: apex, Mach, zero up, zero down) and merges
  them with the scheduled rows, which are already in time order: same sequence as bclibc, no change of the row set, values or layout (`TINY_BCLIBC_TrajectoryData`, the API
  and the stream callback are unchanged; the stream callback sees the sorted order). Cost: 4 x `TINY_BCLIBC_BaseTrajData` + 4 flags + 2 counters more in the
  `integrate` context on the stack (280 bytes in double, 152 in single precision), no malloc, and per step at most 3 comparisons when events exist (none otherwise). Wrappers that sort rows by time to hide it
  (tiny-wasm-py) can drop the sort, and the MicroPython consumer's strict xfail `tiny-flag-row-order` now passes. New test `flag row order` in the tiny identity test
  (flags 31, with and without wind, 5 elevations x 3 range steps x time steps 0 / 0.3 s, and 0.037 / 0.05 s in double only; bclibc and tiny rows equal in order, double and single precision); no existing test
  or golden changed.

### Changed (BREAKING: the C ABI)
- **ABI v3 is the only C ABI.** The v2 interface is removed, and with it the `BCLIBCFFI_ShotProps` family (`BCLIBCFFI_ShotProps`, `BCLIBCFFI_Atmosphere`,
  `BCLIBCFFI_Coriolis`, `BCLIBCFFI_DragPoint`, `BCLIBCFFI_Interception`, `BCLIBCFFI_TrajectoryRequest`, `BCLIBCFFI_BaseTrajBuf`, `BCLIBCFFI_DenseStep`), every
  `BCLIBCFFI_*_shot` / `_adaptive_shot` / `_lofted_*` function, `BCLIBCFFI_integrate` and friends, `BCLIBCFFI_free_trajectory`, `BCLIBCFFI_free_base_trajectory`,
  `BCLIBCFFI_dense_get_at*`, `BCLIBCFFI_base_traj_buf_*`, `BCLIBCFFI_trajectory_data_from_step_shot`, and the status `BCLIBCFFI_ERR_GENERIC` (5, now
  reserved and never returned). Consumers move to the engine API of `include/bclibc/ffi/bclibc_ffi.h`: `BCLIBCFFI_engine_create`, `set_method`,
  `set_config`, `set_shot`, the 12 operations, `BCLIBCFFI_TrajSeq` and the span functions (see "FFI API" in the README).
- The v3 header is now `include/bclibc/ffi/bclibc_ffi.h` (`bclibc_ffi_v3.h` is gone; so are the `BCLIBC_FFI_V3_H` guard and the `BCLIBCFFI_V3_COEXIST` macros).
  The four functions that were bound to `BCLIBCFFI_v3_get_layout`, `BCLIBCFFI_v3_base_traj_interpolate`, `BCLIBCFFI_v3_interpolate_2pt` and
  `BCLIBCFFI_v3_interpolate_trajectory_data` while v2 existed are `BCLIBCFFI_get_layout`, `BCLIBCFFI_base_traj_interpolate`, `BCLIBCFFI_interpolate_2pt` and
  `BCLIBCFFI_interpolate_trajectory_data`; a binding generated from the prefixed names is regenerated. The header content is otherwise as frozen in phase 2
  (`BCLIBCFFI_ABI_VERSION_*` = 3.0.0).
- The shared library exports exactly the 45 functions of the header (checked by the ctest `bclibc_ffi_exports`). `get_version` stays the git describe of the build; it
  starts with the ABI version from the `v3.0.0` tag on.
- The shared-object version is the ABI: `libbclibc_ffi.so.3` (soname) / `libbclibc_ffi.so.3.0.0`, taken from `BCLIBCFFI_ABI_VERSION_*` of the header, no longer from the
  git describe of the checkout (it was `.so.2`). macOS and Windows names follow the same version properties.
- The wasm bare module and `tests/wasm_parity/parity.py` build and check the v3 unit (the only unit).
- `tiny_bclibc_find_zero_point` and `tiny_bclibc_find_zero_point_ridder` return `TINY_BCLIBC_ERR_RUNTIME` ("Zero-angle fast path did not evaluate a trajectory point") on the
  two fast paths of the zero search (a distance below 0.01 ft, or inside the close-target cutoff), as bclibc's `find_zero_point` reports `has_point == 0` there; they used
  to re-integrate and return a point. The angle entries are unchanged.

### Added
- Checks of the ABI contract that run as ctest entries on every platform of the tests job: `bclibc_ffi_projection` (every member of a core
  row and of a core error payload is read by the FFI layer, every `BCLIBC_Error::Kind` has its case in `fail_core()`), `bclibc_no_err_generic`
  (the reserved status name appears nowhere in `include/` or `src/`) and, with a 32-bit compiler, `bclibc_ffi_layout_c_i386` (the C99
  layout test compiled for SysV i386).
- CI: the layout test and the C ABI consumers also run on 32-bit targets, where `BCLIBCFFI_Shot` has another size (176 bytes with 8-byte
  pointers, 168 on wasm32 and ARM32, 164 on SysV i386): ARM32 under qemu-user (job "ARM32 layout and C ABI"), Windows x86 with MSVC
  (job "Windows x86 layout and C ABI"), and the wasm32 compile of the layout asserts in the "WASM (bare module)" workflow.
- CI: the ASan + UBSan check on pull requests is the fast subset (label `c_abi`, the header, export, enum, layout and shared-object tests);
  the full run is the nightly workflow `sanitizers-nightly.yml`. valgrind runs the C ABI engine tests and the leak loops (Linux x86-64
  Release); every ctest entry has a `TIMEOUT`.
- `tiny_bclibc_find_zero_angle_ridder` and `tiny_bclibc_find_zero_point_ridder`: the Ridder-only zero search of bclibc
  (`find_zero_angle_ridder`, `find_zero_point`) and Python (`find_zero_angle`, `find_zero_point`), without the Newton step. They run the
  maximum-range search first and return `TINY_BCLIBC_ERR_OUT_OF_RANGE` for a target beyond the maximum range or a start below
  `cMinimumAltitude`. `tiny_bclibc_find_zero_angle` / `tiny_bclibc_find_zero_point` are unchanged (Newton first, as `zero_angle_with_fallback`).
  The identity test compares both pairs with bclibc, including a start below the altitude limit.
- `tiny_bclibc` WebAssembly: `tbw_find_zero_angle_ridder` and `tbw_find_zero_point_ridder` export the Ridder-only zero search (`tiny_bclibc_find_zero_angle_ridder` /
  `_point_ridder`), laid out as `tbw_find_zero_angle` / `tbw_find_zero_point` (the module still imports nothing; `tiny_bclibc_dp.wasm` 66091 -> 65673 bytes,
  `_sp.wasm` 53172 -> 52878 bytes together with the `mach` change above). There is no lofted mode in `tiny_bclibc`, so the lofted fixture cases are not served by it.
  `tiny_bclibc/tests/wasm/test_wasm_exports.mjs` (Node; needs the built modules) checks the exports, ridder against Newton, the out-of-range and fast-path statuses and the
  raw `mach` of `tbw_integrate_at` in a wind.

### Fixed
- **BREAKING for Cash-Karp results: Cash-Karp now limits its step at a wind-segment boundary**, as Dormand-Prince and Tsitouras always did
  (`embedded_rk45_detail::limit_dt_at_wind_boundary`, shared by the three controllers). This withdraws an earlier promise: the entry that introduced
  the shared embedded RK45 core said that Cash-Karp's "lack of wind-boundary step limiting" was "preserved exactly, byte-for-byte" and that it "does not get this
  fix". That was a mistake in the model, kept for compatibility; it is not kept any longer. A step that straddled a boundary integrated its tail with the wind of the
  segment it started in (the wind is sampled once per step; the boundary is a step in the ODE that the embedded error estimate does not see), so Cash-Karp results
  on any shot with more than one wind segment were wrong at first order in the step and shrank only slowly with the tolerance. Numbers: a 1000 m shot with a calm
  first 40 m and 12 m/s across after it had 1.1 ft of crosswind error against a fine-step RK4 (Dormand-Prince and Tsitouras: 0.005 ft); the 3-segment wind shot of the
  golden suite (`wind_multi_hot_coriolis`, 200/600/3000 ft) had a windage of 1.07 ft at 1500 ft where RK4, Dormand-Prince and Tsitouras give 1.30 ft (up to 7.09 ft
  against 6.27 ft on the 3000 ft time request). Cash-Karp results change only when the shot has two or more wind segments and a step straddles a boundary; shots with
  no wind or one segment are bit-identical (all other goldens of `ffi_p4_golden.inc` are unchanged). The 22 dense streams and the 114 query groups of Cash-Karp on
  `wind_multi_hot_coriolis` in `ffi_p4_golden.inc` were re-recorded (see the note there; not skipped): they now agree with Dormand-Prince, Tsitouras and an RK4 with a
  quarter step to 1e-4 ft in position and 3.4e-4 ft in the windage of the last row. `test_adaptive_endings.cpp` checks the windage against a fine RK4 (0.5 in).
  `tiny_bclibc` has no Cash-Karp (its adaptive core is Tsitouras, which always limited its step): nothing to change there.
- **The time schedule of `TrajectoryDataFilter` ends at the time the range limit is crossed** (also in `tiny_bclibc`: `tiny_bclibc__integrate_on_interval`).
  A wide adaptive step holding the range limit and the time rows after it (time step shorter than the part of the step past the limit) emitted rows beyond the
  limit (a 9 mm shot to 200 m with `time_step` 0.1: a row at 741 ft for a 656 ft limit; Dormand-Prince and Tsitouras had it on other shots, a 25 m shot with a 0.05 s
  schedule got 8 rows against RK4's 6; in `tiny_bclibc` a 12 ft limit with a 0.002 s schedule gave 68 rows against bclibc's 3). The rows of steps that start past the
  limit (the limit is not tested before the third step) are dropped. Same as the Python SciPy engine, whose schedule ends at the limit crossing. Tests:
  `bclibc_test_adaptive_endings` and `test_time_rows_end_at_range_limit_identity` of the tiny identity test (16 limit/time-step combinations, all failed before).
- The ABI unit (`src/ffi/bclibc_ffi.cpp`) compiles without the CMake-generated `bclibc/version.h`: a consumer that compiles it into its own
  module gets the ABI version `MAJOR.MINOR.PATCH` as `BCLIBC_VERSION`. Behaviour with CMake is unchanged.
- The ABI unit compiles on SysV i386 (Linux i686, Android x86), where a `double` in a struct is 4-aligned and `BCLIBC_TrajectoryData` is 124
  bytes, not 128: the assert that pinned the core row to 128 bytes is now "the ABI row is 128 bytes and the core row fits in it" (nothing
  copies the core row as a whole). No header declaration changed. Results on i686 are bit-identical to x86-64 only with SSE2 arithmetic
  and `-ffp-contract=off`.
- `find_max_range` (`bclibc` and `tiny_bclibc`) rejects a non-finite (NaN or infinite) angle bound for every look angle and cant, with the
  non-finite-state `SolverRuntimeError` ("Non-finite integration state ..."; tiny: `TINY_BCLIBC_ERR_RUNTIME`). The cant clip (`fmin`/`fmax` drop a
  NaN), the downhill "no crossing" answer and the near-vertical shortcut used to swallow such a bound and answer a range of 0 ft. Finite empty or
  reversed brackets (`(0, 0)`, `(-5, -1)`) still answer 0 ft without an error.

### Changed
- **The rounded physical constants are exact (`bclibc` and `tiny_bclibc`; `py_ballisticcalc` mirrors the same values).** The standard gravity
  `BCLIBC_cGravityImperial` / `TINY_BCLIBC_GRAVITY_IMPERIAL` was the rounded `32.17405` ft/s^2 and is now `9.80665 / 0.3048`
  (= 32.17404855643044; both g0 and the foot are exact definitions): 4.5e-8 relative smaller. The metre-to-foot factor `BCLIBC_mToFeet` /
  `TINY_BCLIBC_M_TO_FEET` (the Mach 1 of the atmosphere model) was `3.280839895` and is now `1.0 / 0.3048` (= 3.280839895013123), 4.0e-12 relative
  larger. Both are one IEEE double division of two exact inputs, so py_ballisticcalc, which spells them the same way, gets the same bits (`tiny_bclibc`
  evaluates them in double and narrows to `real_t`). The caller-supplied gravity of the engine config (`cGravityConstant`, default `-32.17405` before,
  now `-9.80665 / 0.3048`), the tests and the messages of `check_gravity()` (still: finite and negative) follow. Effect on results: trajectories,
  zero angles and maximum ranges move by at most about 9e-7 relative (the maximum range by 8.8e-7, a zero angle by 4.5e-8, the distance, time and
  velocity of a trajectory row by 3e-8 to 1e-7); quantities near zero (the height at a zero crossing) move by up to 3e-5 ft absolute. `tiny_bclibc`
  in single precision is unchanged bit for bit (the change is below the float resolution). The pinned values of the tests that depend on them were
  re-recorded (`zero_close_target`, `zero_downhill`, `zero_ridder_angle`, `single_point_first_step` guards, `test_rk4_coriolis_stage`, the Python
  reference of `max_range_iterations`); tolerances are unchanged. The cases of `tiny_bclibc`'s `test_continuous_root` were moved to targets whose
  Ridder exit does not change with the last bits of the gravity. The ICAO and model constants (1.2250 kg/m^3, 288.15 K, the lapse rate, the speed
  of sound constants, the pressure exponent) are unchanged.
- **Max-range and zero searches with a cant no longer bracket above the reachable elevation (class C38; `tiny_bclibc` follows).** With a cant the
  elevation `E` that `set_aim` can reach is at most `asin(R)`, `R = hypot(sin L, cos L cos cant)` (30 degrees at cant 60 and a horizontal look).
  The golden-section search of the maximum range bracketed `(0, 90 degrees)`: for a large cant its first probes (34.4 and 55.6 degrees) were both
  above the limit, `set_aim` clamped both to the same state, their ranges were equal, `yc > yd` was false and the search walked towards 90 degrees,
  away from the real maximum (about 13 degrees), returning a max range of about 0 and `OutOfRange` for a shot whose zero exists (cant 60 degrees,
  target 0.1 or 0.2 m, sight height 0.05 m, look 0: zero 12.92 and 6.97 degrees). `find_max_range` (and the golden-section search inside
  `tiny_bclibc`'s Ridder zero) now clips the bracket to `[-asin(R), asin(R)]` when `cant_sine != 0` (`R >= 1` or a non-finite `R` keeps the bracket).
  **Without a cant the bounds are untouched and every result is bit-identical to before.** The lofted bracket, the Ridder bracket (it ends at the angle
  of the maximum), `find_apex`, the Newton start guesses and `range_for_angle` do not compare clamped probes and are unchanged.
- **The zero, max-range and error searches solve in the exact canted frame (class C37; `tiny_bclibc` follows).** A weapon canted by `c` about
  the line of sight (look angle `L`) and pitched by `r` in its sight plane points, in the world frame, at
  `x = cos L cos r - sin L sin r cos c`, `y = sin L cos r + cos L sin r cos c`, `z = sin r sin c`: elevation `E = atan2(y, hypot(x, z))`,
  azimuth `Az = atan2(z, x)` (`c = 0` is exactly `E = L + r`, `Az = 0`). The searches' unknown is the elevation `E` of the vertical plane; for
  every trial elevation `BCLIBC_BaseEngine::set_aim` (`tiny_bclibc__set_aim`) now derives the azimuth from this model
  (`r = asin(sin E / R) - phi`, `R = hypot(sin L, cos L cos c)`, `phi = atan2(sin L, cos L cos c)`) and aims the trial shot with both, so the shot
  that is solved is the shot that is fired with `(E, Az(E))` (the Python reference's `ShotProps.set_pitch`). Before, the trial shots kept the
  azimuth of the caller's shot (0), so with a cant a zero fired with the azimuth of the canted barrel missed, and the lofted zero of a canted
  rifle ended about a kilometre off. An elevation the cant cannot reach (`|sin E / R| > 1`, the elevation is at most `asin(R)`) is clamped to
  the reachable limit. Entries: `find_zero_angle` / `find_zero_point` (low and lofted, Newton and Ridder), `find_max_range`,
  `error_at_distance`, `range_for_angle`, `zero_angle_newton`, and the same in the adaptive and `_shot` C ABI forms; `integrate` / `find_apex`
  are unchanged (they receive the final elevation and azimuth). **Without a cant (`cant_sine == 0`) the new computation is skipped and every
  result is bit-identical to before** (verified on all six methods, look angles 0 and +-5 degrees, 6 shots, zero low/lofted/point/Newton,
  max range, apex, error_at_distance, range_for_angle, rows; double and float `tiny_bclibc`). With a cant the elevation of a zero moves, for
  ordinary shots by less than 1e-4 degree (G7 175 gr 800 m/s: cant 10 degrees, 1000 m, 0.725181 to 0.725184 degrees; cant 45 degrees, 1000 m,
  0.724385 to 0.724478, and at look 5 degrees 5.721565 to 5.721259 degrees, the largest of the grid, 3e-4); the maximum range of a canted shot is
  now the range of a shot that can be fired (cant 10: 18098.1 to 17936.8 ft at 36.64 degrees; cant 45: 18098.2 to 15079.4 ft at 23.91
  degrees); the lofted zero of cant 10 at 300 m is 79.8678 degrees elevation, 80.637 degrees azimuth (it was 88.41 degrees with azimuth 0 and
  missed by a kilometre). The very close shot shortcut of `init_zero_calculation` (a target closer than twice the sight height) follows the same
  model with a cant: the angle is the elevation of the shot that crosses the line of sight at the target, pitched by
  `r = atan2(h cos L, D + h cos c sin L)` (`h` sight height, `D` slant distance; at look 0 the straight line from the bore, which is also offset
  sideways, to the target), where it was `atan2(dy, dx)` (cant 30 degrees, sight 0.5 m, target 2.56 ft: 29.05 to 27.84 degrees); a target so
  close that this pitch is beyond the maximum elevation the cant can reach has no elevation to answer with and is clamped (the call still answers).
  Re-recorded guard: `tests/false_root_guard.inc` row `cant300` (rk4 1.5430550728187127 to 1.393955345706509 rad, 88.41 to 79.87 degrees; the 36
  other rows, cant 0, are unchanged); `test_zero_close_target.cpp` cant shortcut expectation. New test `bclibc_test_exact_cant` and an identity case
  for a canted zero in `tiny_bclibc`.
- tests (Windows): `bclibc_ffi.dll` is copied next to the tests that link it by one custom target they depend on, not by a POST_BUILD copy
  per test (three copies of one file to one directory raced under `cmake --build --parallel`).
- A raw atmosphere with base pressure `p0 <= 0` is a vacuum (density ratio 0) also within 30 ft of the base altitude, in bclibc and
  tiny_bclibc. The C ABI `BCLIBCFFI_ShotProps::atmo` takes `p0` and `density_ratio` separately, and an inconsistent pair (`p0 = 0`,
  `density_ratio != 0`) used the stored ratio near the muzzle and 0 beyond 30 ft. Atmospheres built from conditions are unchanged.
- `-ffast-math` / `-Ofast` / `-ffinite-math-only` now warns at compile time (GCC/Clang `#pragma GCC warning` in `bclibc/base_types.hpp` and `tiny_bclibc/platform.h`;
  no behaviour change). Such builds are unsupported and untested; the flags, the non-bit-identical results and any breakage are the
  consumer's responsibility. Measured with GCC, the flags remove the NaN checks (gravity, non-finite state, latitude) and sane shots fail in
  the zero search. Documented in `tiny_bclibc/README.md`.
- **One interpolation convention for everything that works with integration steps: the cubic Hermite of the step** (positions and
  velocities at its two ends; the velocity of the point is the derivative of the position polynomial, Mach is linear), for the six
  integration methods (RK4, Euler, Velocity Verlet, Cash-Karp, Dormand-Prince, Tsitouras), Euler included. The rows of the trajectory filter
  (range, time, apex, Mach, zero) already used it; `find_apex`, `integrate_at` / `integrate_raw_at` (every key but position.x) and the
  dense-output queries (`BCLIBC_BaseTrajSeq::get_at`, `interpolate_at`, `get_at_slant_height`, `BCLIBC_BaseTrajData::interpolate`, and the
  C ABI `BCLIBCFFI_dense_get_at`, `BCLIBCFFI_dense_get_at_slant_height`, `BCLIBCFFI_base_traj_interpolate`, `BCLIBCFFI_base_traj_interpolate_at`;
  signatures unchanged) used a 3-point PCHIP of the raw points. The 3-point PCHIP stays only as the fallback when no step brackets the query
  (`BCLIBC_SinglePointHandler` fed raw points only, a key that is not monotone around the bracket). The drag table (Mach to CD) PCHIP is
  untouched. The header text that said "3-point PCHIP" is updated. `tiny_bclibc` follows in lockstep.
  What changes for the user (largest differences, before to after, over `find_apex` at 5, 45 and 89.99 degrees and `integrate_at` for time,
  position.x / .y, velocity.x / .y and Mach, 800 m/s G7 0.31 shots): RK4 and Velocity Verlet move by at most 3.5e-4 ft in position, 4e-4 fps in
  velocity, 2.4e-7 s in time and 2e-5 ft in the apex height (the Hermite and the PCHIP of the raw points agree for them; the recorded-value
  guard holds to 1e-6 relative). Euler: the apex of a vertical shot moves from 23.846668 s to 23.790193 s, the value of the Python Euler engine
  (12861.4212 to 12861.5566 ft), the apex of a 5 and a 45 degree shot by 2.4e-4 s and 2.9e-4 s (0.23 and 0.12 ft of range), other keys by up to
  0.3 ft and 0.15 fps; Euler is first order, its step moves the position by the new velocity, so a Hermite with the old velocity as slope bows
  inside the step: a documented property, not a special case. Cash-Karp, Dormand-Prince and Tsitouras: the PCHIP across their wide steps was 10 to
  1000 times less accurate than the Hermite (measured against the same method at a tolerance of 1e-11 in the research behind this change), and
  the answers move accordingly: at a relative tolerance of 1e-8 by up to 6e-4 s in the apex time, 0.08 ft in its height, 0.4 ft in position and 0.7
  fps in velocity (1.4 ft in height for Cash-Karp), and at 1e-6, where the steps are wider, by up to 0.008 s, 0.1 ft in the apex height and 19 ft
  in position (Cash-Karp).
  Solver: the Hermite crossing is solved by a bracketed Newton iteration on the polynomial of the key (positions cubic, velocities quadratic, Mach
  linear; the bracket [0, 1] is kept and a step that leaves it becomes a bisection) instead of 40 bisections of the full interpolant. It gives
  the same roots to the roundoff of the step (1e-15 of the step length instead of 1e-12) and makes the Hermite path faster than the one it
  replaces: trajectory rows by range are 1.1 to 4 times faster (the 40 bisections per row were the cost of the filter), `get_at` of the dense
  output 1.7 to 2.6 times faster than the 3-point PCHIP, `find_apex` and `integrate_at` unchanged within measurement noise.
  `BCLIBC_ZeroCrossingHandler` locates the slant-height crossing with the same solver. New header `bclibc/hermite_step.hpp`.

### Fixed
- **The `tiny_bclibc` tests build and run in single precision (`-DTINY_BCLIBC_SINGLE_PRECISION=ON`).** `test_identity` and `test_min_velocity` did
  not compile with `real_t = float` (19 errors: the double G7 table and the double result variables were passed where `real_t*` is expected; since
  at least 2addefe), and `test_gravity_validation` and `test_ridder_unconverged` had the same defect but were never compiled in float: the
  tests that take the headers by include directory did not receive `TINY_BCLIBC_SINGLE_PRECISION` and silently ran in double (now defined for them).
  Real-valued data is `real_t` now, so one source builds in both precisions. Every bound that cannot hold in float is `identity::by_precision(double, float)`
  or a relative float bound (`kSingleRelTol = 1e-4`, measured worst 6.4e-5) with the measured error in a comment; the double bounds are unchanged.
  Float-only expected differences: the angle of a maximum range (flat optimum, ~sqrt of the float error, measured up to 3.0e-3 rad, bound 1e-2), the
  angle of a very close zero (the float zero search stops at a 1e-3 ft miss, up to 6.9e-4 rad at 0.33 ft), the miss of a Ridder zero at 4921 ft
  (stops on the 1e-5 rad bracket, 0.0155 ft); `test_ridder_unconverged` case 1 converges inside the lowered cap in float; `test_continuous_root`
  skips in float (reported as a skip by ctest: the exits are chaotic, 16 of 164 perturbed targets converge). No library code changed; no real
  float bug was found.
- **CI builds and tests `tiny_bclibc` in single precision.** A new job, `tiny_bclibc (single precision)`, builds the tiny tests with
  `TINY_BCLIBC_SINGLE_PRECISION=ON` (Debug and Release, Linux) and runs them with ctest; the identity build of `tiny_bclibc` also registers its tests
  with CTest from the top-level project (`ctest --test-dir build`).
- A lofted zero search no longer returns a jump of the error function as a root (class C18). The miss at the target is not
  continuous for a lofted shot near the vertical, and Ridder's method converged on the jump: `find_zero_angle` / `find_zero_point`
  returned an angle "within the angle tolerance" that misses by hundreds of feet or never reaches the target (175 gr G7, 800 m/s,
  5 m/s tail wind, 100 m zero: 88.4362 deg, 1300 ft short). At the two angle-tolerance exits (the step below 1e-7 rad, the collapse
  of the bracket) the search now fails with a `ZeroFindingError` ("No continuous lofted zero: ...") when the error at the returned
  angle is more than 0.45 of the smaller error at the ends of the initial bracket (as the Python reference's
  `CONTINUOUS_ROOT_RATIO`; measured on a 3360-run grid over the six methods: real roots at most 0.005, jumps at least 1.27).
  The exits on the height accuracy and real roots are unchanged. The same check is in `tiny_bclibc` (low zero only: never fires there).
- **The last time row before the range limit is no longer lost for the adaptive methods** (Cash-Karp, Dormand-Prince, Tsitouras, and
  `tiny_bclibc`). A RANGE row restarts the time schedule from its own time, and the trajectory filter emitted the range rows of a step
  before its time rows; a wide adaptive step that holds both the last time row (e.g. t = 3.3 s of a `time_step` 0.3) and the row at the
  range limit lost the time row, which RK4, Euler and Velocity Verlet (small steps) kept. The time rows due before a range row are now
  emitted first (`BCLIBC_TrajectoryDataFilter::handle_step`, `tiny_bclibc__integrate_on_interval`). Rows that were already present are
  unchanged; with a small step this adds the time row in the rare case it falls in the same step before a range row. New tests
  `bclibc_test_time_rows_before_range_end` and the identity test `test_time_rows_before_range_end_identity`.
- tiny_bclibc: the maximum-range search (`tiny_bclibc_find_max_range`) and the apex search (`tiny_bclibc_find_apex`) ignore the caller's
  `cMinimumVelocity`, as bclibc's `find_max_range` / `find_apex` do (a minimum velocity above the speed the bullet reaches made the maximum
  range 0 ft), and a non-downhill maximum-range search stops at muzzle level (`cMaximumDrop` 0) as bclibc's. The intercept shot of
  `tiny_bclibc_find_zero_point` / `_point_ridder` also runs without it, so a `cMinimumVelocity` above the muzzle velocity is no longer
  `TINY_BCLIBC_ERR_INTERCEPTION`. The caller's config is not changed. New test `test_min_velocity` compares with bclibc.
- A gravity constant of zero or a positive value (the y axis points up, the default is -32.17405 ft/s^2) in the engine config made the
  core never return: nothing ever reaches a terminator when the projectile does not fall. `integrate`, `integrate_at`, `find_apex`,
  `find_max_range` and every zero search now check `cGravityConstant` once at their entry and return a value error
  (`BCLIBC_InvalidArgumentError`, "Value error (gravity_constant must be negative and finite ...)", `BCLIBCFFI_ERR_INVALID_ARG` in the C
  ABI) for a gravity that is zero, positive, NaN or infinite. `tiny_bclibc` returns `TINY_BCLIBC_ERR_INVALID_ARG` from the same entry points
  (`tiny_bclibc_find_apex` used to turn every integration failure into `TINY_BCLIBC_ERR_RUNTIME`; it now passes this one through). Results for a
  negative gravity are unchanged.

- **The "no zero trajectory" error of the Ridder search carries its diagnostic text.** When the two ends of the elevation bracket
  do not straddle the target, bclibc formatted "No low|lofted zero trajectory in elevation range (A, B deg). Errors at bracket:
  f(low)=X, f(high)=Y" (the text of the Python reference's `ZeroFindingError`) but only logged it, because
  `BCLIBC_SolverZeroFindingError` held a non-owning `const char *` and could not carry a stack buffer out of the function; the
  returned error said only "No lofted zero trajectory in elevation search bracket". The payload now owns a fixed 256-byte buffer
  (no heap, no exceptions; longer texts are cut), so `BCLIBC_Error::what()` and the C ABI `BCLIBCFFI_Error.message` (already 512
  bytes, no layout change) hold the same text as Python, numbers included, and the native Python engines raise it after a repin.
  The `message` member of `BCLIBC_SolverZeroFindingError` is replaced by `what()` (read the text there); its numeric fields are
  unchanged. The other zero-finding errors (non-convergence, distance non-convergent, ...) carry constant texts that match
  Python's, and `tiny_bclibc` reports constant strings (no numbers), so they are unchanged.
- **A vacuum atmosphere (pressure 0) no longer hangs `integrate`, `find_apex`, `find_max_range` and every zero search** (all six integration
  methods; `tiny_bclibc` too). The density ratio for an altitude more than 30 ft from the base altitude divided by the base pressure,
  `0 / 0 = NaN` for a vacuum; the integrators carried the NaN, no terminator ever compared true, and nothing returned. A vacuum is now
  drag-free flight: the density ratio is 0 at every altitude (`BCLIBC_Atmosphere::update_density_factor_and_mach_for_altitude`,
  `TINY_BCLIBC_Atmosphere_update_density_mach`), and the speed of sound stays what the temperature gives (finite, positive). Nothing
  changes for a shot with a pressure above 0.
- **A state that becomes non-finite stops the integration with an error instead of looping.** The essential terminators (and the Tsitouras loop of
  `tiny_bclibc`) check once per step that the position and velocity are finite; if not, the integration fails with a
  `BCLIBC_SolverRuntimeError` (C ABI `BCLIBCFFI_ERR_SOLVER_RUNTIME`; `TINY_BCLIBC_ERR_RUNTIME`), e.g. for a NaN gravity, pressure, temperature,
  muzzle velocity or elevation. `integrate_at`, `find_apex`, `error_at_distance`, the zero solvers, `range_for_angle`
  (new `range_for_angle_checked`; `BCLIBCFFI_range_for_angle_*` returns the error) and `find_max_range`, and the plain
  `BCLIBCFFI_integrate` / `BCLIBCFFI_integrate_shot`, used to drop the status of the integration and now return it. No new error codes.
- The **golden-section search for the maximum range follows the Python reference**: `cMaxIterations` iterations, stopping when the bracket is
  narrower than 1e-6 rad. The C++ core ran a fixed 100 iterations and stopped at 1e-5 rad. With the default config the angle of maximum range
  moves by up to 4e-6 rad and the maximum range by up to 0.1 ft when the maximum lies at an edge of the bracket (12144.611 -> 12144.710 ft for
  the bracket 0..10 deg, as Python); with `cMaxIterations` 0, 1 or 5 the result is now the coarse Python one (17726 ft instead of 18098 ft at 0,
  the centre of the initial bracket). The search is the bracket of the lofted/low Ridder zero search too, so `last_barrel_elevation` in zero-finding
  errors and the bracket of the zero search follow Python; the zero angles move only within the zeroing accuracy. `tiny_bclibc` keeps its fixed limits
  (see its README, "Deliberate differences from bclibc").
- `find_apex` equals the `APEX` row of the filter for every integration method. For Euler it did not: on a vertical shot (89.99 degrees,
  G7 0.31, 800 m/s) `find_apex` returned 23.846668 s and the filter row 23.790163 s (the Python Euler engine: 23.790193 s), 6e-2 s apart, and on
  a 5 degree shot 2.4e-4 s and 0.23 ft of range.
- The **range limit is not tested before the third integration step**, as in the Python engines (`while x <= range_limit or step_count < 3`)
  and `tiny_bclibc`. The C++ gate (`BCLIBC_EssentialTerminators`) also counted the initial sample and opened after two steps, so a shot whose range
  limit lies inside the first steps ended with the start and two steps where the reference has the start and three. The rows are unchanged
  (they are interpolated at the requested ranges), but the dense steps returned by `integrate_dense_shot` / `integrate_adaptive_shot` (the data later
  queries interpolate from) had one step fewer, and `integration_step_count` was 2 instead of 3. The minimum velocity, maximum drop and minimum
  altitude limits were never gated (in Python either) and are unchanged. The adaptive methods, which have no Python reference, follow the
  fixed-step convention: three accepted steps.
- The **upper bound of the lofted zero search is 89.9 degrees**, as in the Python reference (`math.radians(89.9)` = 1.5690509975429023). The C++
  core used 1.5690308719637473 (a mistyped constant, 89.8988 degrees), in the code shared by all six engines (RK4, Euler, Velocity Verlet, Cash-Karp,
  Dormand-Prince, Tsitouras). It shows as a different `last_barrel_elevation` in "No lofted zero trajectory" errors and as a slightly different
  bracket for a lofted zero near the bound. `tiny_bclibc` has no lofted search and is not affected.
- The **single-point handler finds a key crossing inside the first integration step** (`BCLIBC_SinglePointHandler`, used by `find_apex`,
  `integrate_at` / `integrate_raw_at`). Its three-point window was only tested between its 2nd and 3rd points, so the segment from the start
  point to the end of the first step was never examined: the apex of a shot with a tiny elevation (relative angle 0.001 deg, apex at 1.4 ms)
  failed with "No apex flagged", and `integrate_at(time, t)` failed for every `t` before the end of the first step, `t = 0` included. The
  segment is now tested once, when the third point arrives, with the same three-point interpolation as the later steps; crossings in later steps
  are unchanged (recorded-value guard). `tiny_bclibc` had the same defect and is fixed the same way (identity test added).
- The Ridder zero search **fails when it runs out of iterations** instead of accepting an unconverged result. After the loop
  `find_zero_angle_ridder` accepted a bracket narrower than 10 angle tolerances, or a bracket end whose error was below
  10 * `cZeroFindingAccuracy`, so a search that had not converged returned an angle that could miss by feet (a lofted zero changes
  its miss by up to 6e6 ft per radian). It now returns `BCLIBC_SolverZeroFindingError` ("Ridder's method failed to converge.",
  `BCLIBCFFI_ERR_ZERO_FINDING`), as the Python reference raises `ZeroFindingError`. The accepting paths (which returned the bracket midpoint
  without a point and the last angle with one) and the unreachable "converged but no return" block are removed. `tiny_bclibc` fails the same way
  (`TINY_BCLIBC_ERR_ZERO_FINDING`, "not converged"). A search that converged is unchanged; one that used to be accepted on the fallback now
  fails and needs a larger `cMaxIterations`.
- **RK4 evaluates the Coriolis acceleration in each of its four stages**, with the stage's own ground velocity, as the Python RK4
  (`py_ballisticcalc/engines/rk4.py`, `coriolis_fn(ground_vel)` per stage). It used to evaluate it once per step, at the velocity the step
  started with, and reuse it in all four stages. On a 30 degree, 800 m/s G7 shot at 4000 m (latitude 45, azimuth 90) the result was off the
  Python one by 1.5e-3 ft in height and 1.8e-3 ft in windage (3e-3 ft windage at latitude -30, azimuth 0); it now agrees to 1e-6 ft. Shots
  without Coriolis (no latitude, or `flat_fire_only`) are unchanged. Euler, Velocity Verlet and the embedded RK45 engines were not changed.
- **The embedded RK45 engines (Cash-Karp, Dormand-Prince, Tsitouras) and `tiny_bclibc`'s adaptive engine evaluate the Coriolis acceleration at
  every stage**, with the stage's own ground velocity, as the Python scipy engine does (a derivative call per stage). It used to be computed
  once per step at the velocity the step started with and reused in all stages; being the same in every stage it cancels in the embedded error
  estimate, so the tolerance did not control its error (the windage error of a 30 degree, 800 m/s G7 shot at 4000 m, latitude 45, azimuth 90,
  was 0.11 ft at rtol = atol = 1e-4 and still 0.045 ft at 1e-10, against a converged Python scipy DOP853 solution; the height error of a
  near-vertical 85 degree shot was 0.65 ft). It is now 1e-4 ft at the default 1e-6 and below 1e-6 ft at 1e-10, shrinking with the tolerance, and
  the tiny/bclibc windage of a 30 degree, 12000 ft shot at the default tolerance moves from 0.119 ft off the Python one to 1.7e-4 ft. The
  derivative at the end of an accepted step is reused as the first stage of the next one (FSAL) for the whole shot, as without Coriolis; before
  it was evaluated again every step when Coriolis was on (a few percent faster now with Coriolis, no change without). Shots without Coriolis (no
  latitude, or `flat_fire_only`) are bit-identical. Euler and Velocity Verlet were not changed.
- A shot that **starts outside a termination limit gets its terminal row**. The essential terminators (minimum velocity, maximum drop,
  minimum altitude) were also run on the initial point, so a shot that began outside a limit (a minimum velocity above the muzzle velocity, a
  minimum altitude above the start with the bullet falling) stopped before its first integration step: the integrator never called
  `handle_step()`, `BCLIBC_TrajectoryDataFilter::finalize()` found nothing newer than the start row and the result was `[RANGE t=0]` alone. The
  limits are now tested after a step, as the Python engines do (they integrate one step, then test), and the result is
  `[RANGE t=0, NONE t=dt]` with the same termination reason, for RK4, Euler, Velocity Verlet and the embedded RK45 engines. `tiny_bclibc`
  tests the limits at step ends only and is not affected.
- The **wind sock is rewound at the start of every integration** (`BCLIBC_WindSock::reset()`, called by RK4, Euler, Velocity Verlet and the
  embedded RK45 engines). Every integration used to continue from the wind segment the previous one had ended on, so the trial shots of a
  zero or maximum-range search (`find_zero_angle`, `find_zero_point`, `find_max_range`, a lofted zero, Newton's `zero_angle` with more than
  one segment) saw the wind of their predecessors: a wind that ended inside the trajectory was ignored, and the zero or maximum range was that of
  still air (a 30 m/s head wind to 1000 m changed the zero of an 800 m/s shot by 0.2 ft, a 5 m/s wind to 3000 m made a lofted zero miss by
  thousands of feet). The Python engines build a new sock per integration and were right. `tiny_bclibc` copies the sock per integration and
  is not affected.
- `find_zero_angle` returns the same angle as `find_zero_point`: the bracket-width exit of the Ridder loop returned the midpoint of the
  bracket without a point and `next_angle` with one; it now returns `next_angle` in both (`BCLIBC_BaseEngine` and `tiny_bclibc`). The returned
  angle changes by up to the bracket width; the angle of a search that did not take that exit is unchanged.
- The angle tolerance of the Ridder zero search is **1e-7 rad**, as in the Python reference (py_ballisticcalc `base_engine.py`); it was 1e-5 rad
  (the constant introduced to decouple it from the height accuracy `cZeroFindingAccuracy`, with an unjustified value). A near-vertical lofted
  zero changes its miss by up to 6e6 ft per radian, so the search used to return an angle that missed by feet (3.5, 16.8 and 2.1 ft at 50, 100
  and 300 m for an 800 m/s G7 shot). `tiny_bclibc` keeps 1e-5 (single-precision floats cannot resolve 1e-7 rad above 1 rad).
- The zero angle of a shot with a **downhill look angle** no longer fails with `OutOfRangeError` / `BCLIBCFFI_ERR_OUT_OF_RANGE`
  ("maximum possible range" of a few feet) for a target well within range. The Ridder zero search (`find_zero_angle_ridder`,
  `find_zero_point`, `BCLIBCFFI_find_zero_{angle,point}_lofted_*` with `lofted == 0`, `BCLIBCFFI_find_max_range_*`, and `tiny_bclibc`'s
  Ridder fallback and `tiny_bclibc_find_max_range`) first finds the maximum range with a golden-section search over the barrel
  elevation, measuring each shot by the slant distance at which it comes back down through the line of sight. A downhill line of
  sight lies *below* the muzzle (at 10 degrees down it is 0.17 ft lower per foot of range), so a shot crosses it far below the
  muzzle altitude. The search ran with `cMaximumDrop = 0` ("stop at muzzle level"; in `tiny_bclibc` the caller's drop limit) and the
  caller's `cMinimumAltitude`, so every shot was stopped at muzzle level (or at the altitude limit) before the crossing: `range_for_angle()`
  answered 0 ("no crossing") for all but near-vertical elevations, the search converged on about 90 degrees with a maximum range of a few feet
  (2.98 ft, 5.87 ft ...), and every farther target was "out of range". For a downhill look angle the search now lifts the two limits
  (restored on return; the integration stops at the crossing). A level or uphill look angle is untouched, and so is every result that did
  not depend on the defect: the Newton-first entry points (`BCLIBCFFI_find_zero_angle_shot`, `zero_angle`, `zero_angle_with_fallback`) worked
  on every downhill shot tested, and their answers, the zeros of level and uphill shots and their maximum range are bit-for-bit what they were.
  `find_max_range` of a downhill shot is now the real maximum slant range (for example 15262 ft at 33.5 degrees for a 5 degree downhill
  shot of 2750 fps, G7 0.223) instead of a few feet at 89.9 degrees.
  For a downhill look angle the search ignores the caller's `cMinimumAltitude` and `cMaximumDrop` (lifted to 1e6 ft, so the
  reported maximum range can lie below the altitude floor the caller set), and two things keep that from running for ever:
  `range_for_angle` answers "no crossing" without integrating for a launch that cannot rise above the line of sight (the vacuum
  peak above it, `h0 + (v sin(elevation - look))^2 / (2 g cos(look))`, is not above it: this includes every elevation at or below
  the look angle, so a wide bracket such as (-90, 90) is cheap), and the flight is bounded to 600 s (a wind that carries a steep shot
  along the line of sight never lets it cross).
  The 600 s is a bound on a single probe's flight time (realistic flights are under about 400 s); a probe that exceeds it reports "no
  crossing", so for extreme inputs (for example look -20 degrees at 6000 fps in 0.05 hPa) `find_max_range` can return 0 ft instead of
  hanging, and a later zero search then reports out of range.
  `tiny_bclibc_find_zero_point` also widens the drop and altitude limits for its intercept shot (a long downhill target, for example
  1500 m at -30 degrees, lies below the default altitude limit and used to end with "target intercept not found").
  Tests: `tests/test_zero_downhill.cpp` (C ABI and C++ core: zero of downhill shots from -5 to -45 degrees, targets 0.5 to 300 m, must hit within
  2 mm; the maximum range equals a brute-force scan; recorded values of unaffected results) and the `tiny_bclibc` identity test.
- The zero angle of a very close target (closer than about twice the sight height) is right now, and the cutoff of the
  "very close shot" shortcut of `init_zero_calculation` (and `tiny_bclibc`'s `find_zero_angle`) is what it was meant to be.
  The shortcut returns a straight-line angle without a search ("ignore gravity and drag") and had two defects:
  - **The cutoff used the wrong quantity.** It was `2 * max(|sight height|, cStepMultiplier)`, and `cStepMultiplier` is a
    dimensionless factor (1.0 by default), so the cutoff was about 2 ft (0.6 m) whatever the sight height. It is now
    `2 * max(|sight height|, calc_step)` with the shot's `calc_step`, following the Python reference (`props.calc_step`).
    This is not a dimensional fix: `calc_step` is a time step in seconds for RK4, Velocity Verlet and the adaptive methods
    (distance-like only for Euler, 0.5), so in practice the cutoff is 2 * sight height. A target closer than 0.6 m with a low
    sight (for example 0.1 to 0.6 m with a 0.05 or 0.1 m sight) used to take the shortcut and is now searched for like any
    other target (a target exactly at the cutoff, such as 0.2 m with a 0.1 m sight, is searched: the test is `<`).
  - **The angle pointed the wrong way.** It was `atan2(target_y + start_height, target_x)`, but `start_height` is the *negative*
    sight height (the bore is below the line of sight), so for a sight above the bore the angle was negative: the bore pointed
    down, away from the line of sight, and the shot missed it by twice the sight height (0.2 m for a 0.1 m sight, 1 m for 0.5 m, at any
    close target). It is now `atan2(target_y - start_height, target_x)`, the line from the bore up to the target.
  The zero angle of a target closer than the cutoff **changes on purpose**: with a 0.1 m sight, a 0.2 m target is +26.565 deg
  (it was -26.565 deg), 0.4 m is +14.036 deg, 0.6 m is +9.46 deg (found by the search now); with a 0.5 m sight, 0.2 / 0.4 / 0.6 m
  give +68.2 / +51.3 / +39.8 deg (they were the negatives of these, a miss of 1 m). The shot fired with the zero reaches the line of sight
  at the target within 0.3 mm. The zero of any target at or beyond the cutoff (every target 2 m and farther, whatever the sight) is
  bit-for-bit what it was, and so is the answer for a target closer than 0.01 ft (the look angle) and for a vertical shot. For the
  lofted (higher) arc of a target that was between the old and the new cutoff, `BCLIBCFFI_find_zero_*_lofted_*` with `lofted != 0`
  now reports `BCLIBCFFI_ERR_ZERO_FINDING` (a flat shot has no higher arc) instead of the wrong shortcut angle, as for any
  target beyond the cutoff.
  `BCLIBCFFI_ZeroInit::look_angle_rad` of a `DONE` close shot is the corrected angle.
  Tests: `tests/test_zero_close_target.cpp` (C ABI and C++ core: the miss of the zero shot for close targets over sight heights,
  velocities, drag tables, look angles and integrators; the cutoff; recorded zeros of far targets), and the `tiny_bclibc` identity test.

### Documentation
- The header `include/bclibc/ffi/bclibc_ffi.h` and the README ("FFI API", "Conventions for bindings") state the rules of the interface in one place:
  the lifetime of borrowed memory (`*out_records` until the next `integrate` on the engine, the `Shot` pointers during `set_shot` only,
  the `traj_seq_data` view until `append`, `integrate` into the sequence or destroy), thread safety (one thread per engine), the aim that the
  search operations overwrite, verbatim error messages and the prefix strip rule that wrappers apply to `engine_*` messages only, finite-math
  builds only (no `-ffast-math`), the default gravity (-9.80665 / 0.3048 ft/s^2) and `-ffp-contract=off` for bit-identical results.
- `tiny_bclibc/README.md` ("Deliberate differences"): the single-precision (float32) time grid. Time-grid rows are exact to float32
  rounding and the schedule accumulates `time_of_last += time_step` in `real_t`, so the error grows on long trajectories with a small
  `time_step` (about 1.7e-4 s at dt = 0.01 s over 6000 m); double builds are exact to about 1e-13. No code change.

## [2.2.1] - 2026-11-21

### Added
- C ABI `BCLIBCFFI_integrate_dense_shot_stats()`: `BCLIBCFFI_integrate_dense_shot()` with an `out_stats`. For a fixed-step
  method (RK4, Euler, Velocity Verlet) `accepted` is the engine's step count of the call, `rejected` is 0, so a binding can
  report the step count the exts engine reports. The records and the status are those of `BCLIBCFFI_integrate_dense_shot()`.
  `BCLIBCFFI_get_layout()` is unchanged: no struct is added (`BCLIBCFFI_StepStats` is already in it).

## [2.2.0] - 2026-11-19

Closes the gaps a Cython prototype over the C ABI and `py_ballisticcalc.ctypes` found in `bclibc_ffi.h`: the pieces of the C++
API a binding had to rewrite (a trajectory buffer, interpolation over points) and the error kinds the ABI merged into one code. One
thing readers of the ABI have to know, under "Changed".

### Added
- C ABI for a growable buffer of base trajectory points: `BCLIBCFFI_BaseTrajBuf`, `BCLIBCFFI_base_traj_buf_append` and
  `BCLIBCFFI_base_traj_buf_free` (what `BCLIBC_BaseTrajSeq` is in C++). The memory is allocated and released by the library, next to
  `BCLIBCFFI_free_base_trajectory`, so a module with another C runtime (Windows) does not free it itself.
- C ABI for interpolation over points: `BCLIBCFFI_base_traj_interpolate` (`BCLIBC_BaseTrajData::interpolate`, three points) and
  `BCLIBCFFI_base_traj_interpolate_at` (`BCLIBC_BaseTrajSeq::interpolate_at`, the points around an index, a negative index counts
  from the end). The results are those of the C++ code; an unknown key fails with `BCLIBCFFI_ERR_INVALID_ARGUMENT`. Indices of the
  new calls are `int64_t` (the counts of the older ones stay `int32_t`).
- Status codes for the error kinds the ABI did not tell apart: `BCLIBCFFI_ERR_DOMAIN`, `BCLIBCFFI_ERR_INVALID_ARGUMENT`,
  `BCLIBCFFI_ERR_OUT_OF_BOUNDS` (an index or a value outside the data), `BCLIBCFFI_ERR_LOGIC`, `BCLIBCFFI_ERR_RUNTIME`. The fields
  of `BCLIBCFFI_Error` (`f64_0..f64_2`, `i32_0`) are described per code in a table in the header; `OUT_OF_BOUNDS` carries the
  requested value and the allowed minimum and maximum, `DOMAIN` the two values (for example the first two equal keys).
- `BCLIBC_FFI_PARSE_ONLY`: a macro for binding generators that read the header without a preprocessor (cffi, autopxd2); with it
  `BCLIBC_API` expands to nothing. Defining it together with `BCLIBC_FFI_EXPORT` (the build of the library) is an `#error`: a DLL built that way would export nothing.
- `tests/test_ffi_adaptive.cpp`: the error kinds and their fields, the buffer (growth, free, reuse), the interpolation (by every
  kind of key, negative index, the ends, equality with `BCLIBCFFI_dense_get_at`), and the new layout block.

### Changed
- **`BCLIBCFFI_get_layout()` returns 100 values (was 96):** `BCLIBCFFI_BaseTrajBuf` (its size and 3 offsets) is appended at the end, so
  no earlier offset moves. A reader that checks the exact count (js-ballistics, the web layer of dart-bclibc) must raise its
  expected count with the library.
- **A failed call no longer returns `BCLIBCFFI_ERR_GENERIC` for every kind of error that is not a solver's.** `setEngineError` maps
  all kinds of `BCLIBC_Error` (it translated only the `Solver*` ones), and the places that returned `GENERIC` for an engine error
  (the drag curve and shot properties of a shot, the trajectory record of the apex or of a dense step) go through it too. A drag
  table of fewer than 2 points is now `INVALID_ARGUMENT`; a tolerance that is not finite and positive, `INVALID_ARGUMENT`; a key outside
  the dense output, `OUT_OF_BOUNDS` (with the range of the stream); too few steps for an interpolation, `DOMAIN`. A caller that
  tested for `GENERIC` has to handle the new codes (a binding with a `default:` branch needs nothing). `GENERIC` stays for the
  checks of the C layer (a method that does not fit the call, no memory for a result array).
- `BCLIBCFFI_dense_get_at` and `BCLIBCFFI_dense_get_at_slant_height` no longer answer an empty stream with the text "dense output is
  empty" and `GENERIC`: the C++ code decides, as it does for any stream of fewer than 3 steps (`DOMAIN`). A negative count or a NULL
  array with a positive count is `INVALID_ARGUMENT`.
- The header notes that `sizeof(BCLIBCFFI_TrajectoryData)` is 128 bytes on most platforms and 124 on 32-bit x86 Linux, and that the
  size to use is the one `BCLIBCFFI_get_layout()` reports.

## [2.1.0] - 2026-11-18

Adds the C ABI the bindings were missing (adaptive integrators, dense output, the pieces of the solvers) and makes the zero
search independent of the early-termination limits (#45). Two things readers of the ABI have to know, under "Changed".

### Added
- C ABI for the adaptive integrators (Cash-Karp, Dormand-Prince, Tsitouras) in `bclibc_ffi.h`: `BCLIBCFFI_integrate_adaptive_shot`, `BCLIBCFFI_free_base_trajectory`, and the zero-angle, zero-point, max-range and apex variants `BCLIBCFFI_*_adaptive_shot`. Each takes per-call relative and absolute tolerances and reports accepted and rejected step counts (`BCLIBCFFI_StepStats`); the integrate call can also return the accepted-step stream as dense output. Each call owns its integrator, so no state is shared between calls.
- C ABI for the remaining engine paths: `BCLIBCFFI_integrate_dense_shot` (dense output for the fixed-step RK4, Euler and
  Velocity Verlet methods), `BCLIBCFFI_find_zero_angle_lofted_shot` and `BCLIBCFFI_find_zero_point_lofted_shot` (lofted
  solvers, fixed-step), their `*_lofted_adaptive_shot` variants, and `BCLIBCFFI_integrate_at_adaptive_shot` (interpolated
  point with per-call tolerances). Errors use the same `BCLIBCFFI_Status` codes.
- C ABI for the pieces the solvers are made of: `BCLIBCFFI_error_at_distance_shot`, `BCLIBCFFI_range_for_angle_shot`,
  `BCLIBCFFI_find_zero_angle_newton_shot` and `BCLIBCFFI_zero_init_shot` (each with an `_adaptive_shot` form taking
  per-call tolerances and reporting step counts), so a caller can run its own zero or range search.
- C ABI for working with dense output: `BCLIBCFFI_dense_get_at` and `BCLIBCFFI_dense_get_at_slant_height`
  (interpolation inside the accepted-step array) and `BCLIBCFFI_trajectory_data_from_step_shot` (a step as a full
  trajectory record), so dense output is usable without reimplementing PCHIP or the shot physics per language.
- `BCLIBCFFI_get_layout()` also reports `BCLIBCFFI_StepStats` and `BCLIBCFFI_ZeroInit`: appended at the end, so no earlier
  offset moves, and it now returns 96 values (was 85). A reader that checks the exact count (js-ballistics, the web layer of
  dart-bclibc) must raise its expected count with the library.
- `tests/test_ffi_adaptive.cpp`: C ABI tests for all of the above (status codes, tolerances, step statistics, dense
  output, every integration method, error paths), run by CTest.
- CI (`pr-check.yml`): an ASan + UBSan job (the C++ tests and the `tiny_bclibc` identity test) and a packaging job on
  Linux and macOS (the Makefile targets, and `cmake/check_package.sh`, which installs `bclibc` and `tiny_bclibc` and
  builds, links and runs a `find_package` consumer of each at `-O0`).
- `tests/wasm_parity/parity.py` covers the new entry points too (adaptive integrators with step statistics, dense
  output and its helpers, the lofted and Newton solvers, `error_at_distance`, `range_for_angle`, `zero_init`, error
  paths): 204 cases, identical between the native library and the wasi-sdk and zig modules (angles within a few ulp).

### Changed
- **BREAKING for a reader that checks the exact count: `BCLIBCFFI_get_layout()` returns 96 values (was 85).** `StepStats`
  and `ZeroInit` are appended at its end, so no earlier offset moves; a reader that passes the old buffer size gets `-1`. The
  web layer of dart-bclibc (`_Layout.fieldCount`) and js-ballistics (`LAYOUT_FIELD_COUNT`) must be raised with the library.
- **A zero beyond the maximum range is reported as `BCLIBCFFI_ERR_OUT_OF_RANGE` (2), not `BCLIBCFFI_ERR_SOLVER_RUNTIME` (1)**
  (`BCLIBC_SolverOutOfRangeError` in C++, with the requested and the maximum distance), as the documentation always said: the
  first shot of Newton's method ended short of the target, which no fallback caught, and now Ridder's method takes over and
  checks the range. Code that matched on status 1 for this case has to match 2.
- Ridder's method lost a branch that could not run any more (a "nudge" of the low bracket edge when `error_at_distance`
  failed): it returns a finite miss now, never a sentinel.

### Fixed
- The zero search no longer depends on the early-termination limits (#45). `find_zero_angle` failed with "Trajectory too
  short to determine error at distance" (or "Failed to interpolate trajectory at target distance") whenever a shot of the search
  was cut off before the target, which a tight `cMaximumDrop` or `cMinimumAltitude` (0 means "stop at muzzle level") does
  to the flat edge of the Ridder bracket and to the first Newton guess; the same inputs worked with the default limits. Now:
  - Ridder's method and Newton's method widen both limits (never narrow them) for the duration of the search, so the answer is the
    unconstrained zero, the same as with the default limits; the caller's limits apply to every later integration.
  - `error_at_distance` measures a trajectory that ends before the target at its last point (a finite, signed error), as the Python
    engine does, instead of failing; Newton does the same, so a trajectory that falls short is a failure to converge and
    `zero_angle_with_fallback` switches to Ridder's method (it was a `SolverRuntimeError`, which nothing caught).
  - The widening for `cMinimumAltitude` had the sign of its test inverted (`cMinimumAltitude - alt0 > required_drop`, ported
    from the Python engine): the limit was almost never widened, so long zeros failed even with the default limits. Over a grid
    of 1314 zeros (three shots, six engines, sight heights, look angles, 25 to 5000 yd) at the default limits, 72 that raised
    `SolverRuntimeError` now solve (3500 and 5000 yd), none got worse and no solved value changed.
  - The higher (lofted) zero, whose near-vertical bracket edge never reaches the target, is found instead of failing with
    "Trajectory too short".
  - `tiny_bclibc` has the same changes (its `error_at_distance` returned a `+1e9` sentinel, the wrong sign for a shot that falls
    short, and nothing widened the limits), so it solves the same zeros, to rounding, as bclibc.
- `BCLIBC_BaseEngine::range_for_angle` located the line-of-sight crossing by linear interpolation between two
  integrator steps. With the large steps of the adaptive integrators that is far off where the trajectory crosses the
  line of sight at a shallow angle (a 984 ft crossing came out at 952-978 ft; RK4's small steps were off by about
  0.004 ft). It now uses the cubic Hermite interpolant of the step, as the trajectory filter's `ZERO_DOWN` rows and
  `tiny_bclibc` already do, so every method gives the same answer. `find_max_range` uses it, but its landing crossing
  is steep: for a G7 2750 fps shot (about 18,420 ft) the maximum range moves by hundredths of a foot and the angle of the
  maximum by up to 0.06 degrees (adaptive methods), RK4 only at the milli-foot level. The py-ballisticcalc test suite
  (all six Cython engines) passes unchanged, and the `tiny_bclibc` identity test now also compares `find_max_range`
  (bclibc and `tiny_bclibc` agree to rounding).
- The `BCLIBCFFI_integrate_*` calls that return dense output now set their output pointers to `NULL`/`0` on failure
  instead of leaving them untouched.
- `make linux` and `make macos` failed (`cd build && cd build`): the Makefile's `MAKE_COMMAND` is GNU make's own variable
  (`$(MAKE)` is defined as `$(MAKE_COMMAND)`), so overriding it broke `$(MAKE)`. Renamed to `BUILD_COMMAND`.
- `cmake --install` left out `result.hpp`, `error.hpp` and `velocity_verlet.hpp`, so `#include <bclibc.hpp>` from the
  installed tree did not compile; the whole header tree is installed now instead of a hand-kept list.
- The installed `bclibc::bclibc_core` and `bclibc::bclibc_ffi` targets carried no include directory (`CMAKE_INSTALL_INCLUDEDIR`
  was still empty where the targets were declared), so `find_package(bclibc)` consumers could not find the headers.
  `bclibc_ffi` also exports its public include directory now.
- `tiny_bclibc` as a `find_package` package: the short target names of the README (`tiny_bclibc::headers`, `::baremetal`,
  `::static`, `::shared`) now exist there (and `::shared` in a subdirectory build); the exported long names are unchanged.
  `libm` is propagated to consumers, which compile the header-only math calls themselves, so linking the shared library
  or the headers no longer fails with undefined `sin`/`cos`/`atan2`.
- `tiny_bclibc` as a shared library did not link on macOS: Apple's `ld` has no `--strip-all` (it uses `-x` there now).

### Removed
- `build.sh`, `build.bat`, `build.ps1` and `clean.ps1`. Nothing used them (no workflow, no consumer: dart-bclibc,
  js-ballistics, micropython-bclibc and tiny-bclibc-wasm-py all build through `make`/`cmake`), `build.sh` reported
  "libraries not found" after a successful build and `build.ps1` needed a Developer prompt for `dumpbin`. The README
  describes `make` and `cmake` instead.

## [2.0.0] - 2026-10-03

Stable release, covering the whole arc from 1.1.8 through 2.0.0-rc.4. Highlights below; full details are in
the beta/rc entries beneath this one. The only change since rc.4 itself is CI-only: `release.yml` gates the
GitHub release job behind a manual-approval environment and no longer deletes a pre-existing release for the
same tag before publishing.

### Changed
- **BREAKING: bclibc no longer throws.** Every fallible function returns `BCLIBC_Result<T>` wrapping one
  tagged `BCLIBC_Error`, replacing the old exception classes and the `BCLIBC_BaseResult`/`BCLIBC_EngineResult`
  split. The flat C ABI, which already returned error codes, is unaffected at that boundary.
- **BREAKING: the RK45 tolerance/stats API is now per-instance.** The thread-local
  `BCLIBC_cashKarpSetRelativeTolerance`-style functions are replaced by `BCLIBC_CashKarpIntegrator`/
  `BCLIBC_DormandPrinceIntegrator`/`BCLIBC_TsitourasIntegrator` classes, each owning its own tolerances and
  accepted/rejected step counts (safe to share across threads via `std::ref`).
- **Event/row interpolation is interval-based, not per-raw-point**, and a scheduled sample no longer silently
  merges with a physical event at a nearby timestamp — both fix real accuracy/row-count bugs that adaptive
  stepping exposed.
- `tiny_bclibc` migrated its adaptive core from Cash-Karp to Tsitouras 5(4), matching bclibc's own default.
- The bare WebAssembly build (`BCLIBC_WASM_BARE=ON`) is one flavour for both toolchains (wasi-sdk, zig) now
  that the core never throws.

### Added
- Dormand-Prince 5(4) and Tsitouras 5(4) adaptive integrators, alongside the existing Cash-Karp.
- Bare (import-nothing) WebAssembly builds for both `bclibc` and `tiny_bclibc`, verified bit-identical to
  native.
- `BCLIBCFFI_interpolate_trajectory_data`, `BCLIBCFFI_hermite`, `BCLIBCFFI_interpolate_3pt`/`_2pt` in the flat
  C ABI.
- CI actually runs the C++ test suite and the `tiny_bclibc` identity test on every PR, plus a dedicated
  "no exceptions or RTTI in the core" guard.

### Removed
- The Emscripten-based wasm build (`build_wasm.sh`) and its automated emsdk-bump workflow, superseded by the
  bare wasm build.

## [2.0.0-rc.4] - 2026-10-01

### Changed
- **bclibc no longer throws.** Every fallible function returns `BCLIBC_Result<T>` (`include/bclibc/result.hpp`), the
  C++17 counterpart of `std::expected<T, BCLIBC_Error>` with no third-party dependency: `has_value()`/`has_error()`,
  `value()` and `error()` never throw (no `std::get`/`std::visit`; a wrong access asserts in debug). A
  default-constructed result holds a placeholder error, so one can be declared before it is assigned (Cython needs that).
- **One error type.** `BCLIBC_Error` (`include/bclibc/exceptions.hpp`) is a tagged sum of the payload structs
  `BCLIBC_LogicError`, `BCLIBC_DomainError`, `BCLIBC_RuntimeError`, `BCLIBC_OutOfRangeError`,
  `BCLIBC_InvalidArgumentError`, `BCLIBC_SolverZeroFindingError`, `BCLIBC_SolverOutOfRangeError`,
  `BCLIBC_SolverInterceptionError` and `BCLIBC_SolverRuntimeError`, each keeping the diagnostic fields the old exception
  classes carried. A failure propagates by returning the callee's error unchanged; consumers switch on `kind()` and read
  the payload with `payload<Payload>()` (`nullptr` for any other alternative). It replaces the
  `BCLIBC_BaseResult`/`BCLIBC_EngineResult` pair and `BCLIBC_BaseError`/`BCLIBC_EngineError` (and `widen()`).
  `BCLIBC_Error` needs the trajectory types its payloads carry, so a translation unit that reads a result includes
  `bclibc/exceptions.hpp`; the headers only declare `BCLIBC_Result`-returning functions (the default body of
  `BCLIBC_BaseTrajDataHandlerInterface::handle_step` moved to `src/traj_data.cpp` for that reason).
- Returning a result: `BCLIBC_BaseEngine::integrate`, `integrate_at`, `integrate_filtered`, `find_apex`,
  `error_at_distance`, `init_zero_calculation`, `zero_angle_newton`, `zero_angle_with_fallback`,
  `zero_point_with_fallback`, `find_zero_angle_ridder`, `find_max_range`, `zero_angle`, `find_zero_angle` and
  `find_zero_point`; the integrators; `BCLIBC_BaseTrajSeq`, `BCLIBC_TrajectoryData` and `BCLIBC_TrajectoryDataFilter`;
  `BCLIBC_ShotProps::drag_by_mach`/`update_stability_coefficient`, `BCLIBC_Shot::to_shot_props` and
  `build_pchip_curve_from_arrays`. Numerics are unchanged: only error propagation and handling moved.
- `BCLIBC_CashKarpIntegrator`/`BCLIBC_DormandPrinceIntegrator`/`BCLIBC_TsitourasIntegrator`'s
  `set_relative_tolerance`/`set_absolute_tolerance` return `BCLIBC_Result<std::monostate>` instead of
  throwing `std::invalid_argument`; their constructors log a warning and keep the field at its default
  (`embedded_rk45_detail::default_tolerance`) on an invalid value instead of failing to construct.
- `src/ffi/bclibc_ffi.cpp`: the `try`/`catch` safety net in `ffi_call` is gone, since nothing throws; every entry
  point maps a `BCLIBC_Error` to a `BCLIBCFFI_ERR_*` code through `setEngineError()` (`switch (error.kind())`),
  filling the same per-kind diagnostic fields as before. `BCLIBC_SolverRuntimeError` maps to
  `BCLIBCFFI_ERR_SOLVER_RUNTIME`, every other non-solver error to `BCLIBCFFI_ERR_GENERIC`, as on the previous release.
- **The bare WebAssembly build (`BCLIBC_WASM_BARE=ON`) is one flavour for both toolchains now.** Because the
  core never throws, it no longer needs real C++ exceptions: the `BCLIBC_WASM_EXCEPTIONS` option is gone, both
  `cmake/wasi-sdk-wasm32.cmake` and `cmake/zig-wasm32-wasi.cmake` build with `-fno-exceptions` and `-flto`, and wasi-sdk
  drops `-fwasm-exceptions`/`-lunwind` (so any wasm32 host works, not only one with WebAssembly's final exception
  encoding). A failed solve returns the same `BCLIBCFFI_ERR_*` code as the native library on both toolchains; zig's build
  no longer traps on an ordinary failed solve, only on something that would already be fatal natively.
  `src/wasm/bare_runtime.cpp`'s stubs are trimmed to what each toolchain's libc still pulls in without an exception
  runtime: the `__cxa_allocate_exception`/`__cxa_throw` traps are gone too (neither toolchain's link needs them any
  more). The module is built with `-fno-rtti` as well (zig: ~87 KB → ~84 KB); verified with zig and wasi-sdk 34 by
  `tests/wasm_parity/parity.py` on wasmtime and Node, bit-identical to native including the error path. The zig module was
  also run on wasmtime 24/36/49, wasm3, Node 18/20/22/24, bun 1.1/1.4, Deno 1.46/2.9 and Chrome 113/120/132/141, with
  identical results.
- `wasm-bare.yml` and the docs use `uv` (`uv pip install ziglang`, `uv run --with ziglang make wasm-zig`) instead of `pip`.
- `tests/wasm_parity/parity.py`: dropped `--errors codes|trap`; a trap during a normal case is always a failure now.

### Added
- `BCLIBCFFI_interpolate_trajectory_data` (with `BCLIBCFFI_TrajectoryInterpKey` and `BCLIBCFFI_InterpMethod`) in the flat C
  ABI: the point of a trajectory where a chosen field has a given value, interpolated from the three points around
  it (`BCLIBC_TrajectoryData::interpolate`, PCHIP or linear). Until now only the Embind bindings of js-ballistics
  had it, which the bare WebAssembly build has no use for. No struct changes: `BCLIBCFFI_get_layout()` is the same.
- `BCLIBCFFI_hermite`, `BCLIBCFFI_interpolate_3pt` and `BCLIBCFFI_interpolate_2pt` in the flat C ABI: the scalar interpolation
  functions of `interp.hpp`, for the same reason.
- `pr-check.yml` runs the C++ tests (`ctest`, Debug and Release, since the tests are assert-based) and the `tiny_bclibc`
  identity test; neither ran in CI before.
- `cmake/check_no_exceptions.sh` and a `No exceptions or RTTI in the core` job in `pr-check.yml`: builds the core and
  the C ABI natively with `-fno-exceptions -fno-rtti` (a `throw`, `try` or `catch` is a compile error) and fails if an
  object still references the C++ exception runtime or RTTI, so a regression shows up in the regular PR check and not
  only in the wasm one.

### Fixed
- `cmake/check_no_imports.cmake` now fails on an import section of any kind, by walking the module's sections, not only on
  a `wasi_snapshot_preview1` string.
- `tests/test_traj_data.cpp`: `test_streaming_step_coalesces_*` asserted that a ZERO_UP/ZERO_DOWN row merges with the
  RANGE row at the same point, which contradicts `BCLIBC_TrajectoryDataFilter::handle_step` (events and scheduled
  samples are separate rows by design since #30). They failed only with asserts enabled (Debug); CI's Release build
  compiles `assert` out. Renamed to `test_streaming_step_keeps_*_separate`, they now assert the real contract.

### Removed
- `build_wasm.sh` and `.github/workflows/emsdk-update.yml` (the Emscripten-based wasm build and its automated
  emsdk-bump PRs). CI (`build-lib.yml`, `build-libs.yml`, `pr-check.yml`, `release.yml`) now builds and publishes
  the bare wasm module(s) via `wasm-bare.yml` (made reusable via `workflow_call`) instead.

## [2.0.0-rc.3] - 2026-09-25

### Changed
- `BCLIBC_BaseEngine`'s lock is now the type `BCLIBC_Mutex`: `std::recursive_mutex` as before, except where the
  standard library has no threads (libc++ for a bare `wasm32-wasi`, or `-DBCLIBC_NO_THREADS`), where it is a lock
  that does nothing. WebAssembly's bare libc++ has no `std::recursive_mutex`, so the engine did not compile there.
  It follows libc++'s `_LIBCPP_HAS_THREADS`, not the target, so Emscripten (with or without `-pthread`) and every
  native build keep the real lock.
- `log.hpp` no longer includes `<iostream>` or uses exceptions: `BCLIBC_LOG_LEVEL` is read with `std::strtol`
  (the same values as `std::stoi` gave, anything else keeps the default) and the log line goes out through
  `fprintf(stderr)`, with the same text as before. A translation unit that got `<iostream>` (`std::cout`, `std::cerr`)
  only through `bclibc/log.hpp` has to include it itself now.
- Under `__wasm__` the log prints nothing by default (and does not even read `BCLIBC_LOG_LEVEL`, which would make
  a bare module import WASI's `environ_get`), so that it needs no WASI; define `BCLIBC_WASM_LOG` to have it (with WASI).

### Added
- `BCLIBC_WASM_BARE=ON`: builds the core and its flat C ABI (`bclibc_ffi.h`) into one WebAssembly module,
  `bclibc_wasm.wasm`, that imports nothing, so it runs with an empty import object in any host that has WebAssembly, and
  needs no Emscripten and no embind: CMake with one of two toolchain files (or `make wasm WASI_SDK_PATH=...` and
  `make wasm-zig`). The module exports `malloc` and `free`, is a reactor (the host calls `_initialize` first), its memory
  is its own and grows up to 2 GiB (`BCLIBC_WASM_MAX_MEMORY`, as Emscripten's `MAXIMUM_MEMORY`) with a 1 MiB stack
  (`BCLIBC_WASM_STACK_SIZE`), and the build fails if it imports from WASI.
  - `cmake/wasi-sdk-wasm32.cmake` (wasi-sdk 34, `-DWASI_SDK_PATH=`): **with C++ exceptions**, so the flat C ABI returns
    the same error codes as the native library. About 1.6 MB. It uses WebAssembly's final exception encoding
    (`try_table`), the only one wasi-sdk's libraries have, so the host must have it: wasmtime 49, wasm3 (a build from
    git), Node 25 and JavaScriptCore (WebKitGTK) were tried, and iOS 26 (an iPhone 16, Pythonista's `JSContext`, through
    `wasmhost.selftest`); `wasmhost.selftest` tells which encodings an engine takes. The build is deliberately not LTO:
    with LTO the option that selects the encoding is lost, and the module never catches.
  - `cmake/zig-wasm32-wasi.cmake` (zig 0.16): about 78 KB, but zig has no exception runtime, so **a `throw` is a trap**
    there: a failed solve ends the call instead of coming back as an error code, and the host makes a new instance
    after it.
- `src/wasm/bare_runtime.cpp` (only that build compiles it, it is not among `src/*.cpp`): libc++'s default
  `__libcpp_verbose_abort` writes to stderr, which makes a module import WASI's `fd_write`, `fd_seek` and `fd_close`
  as soon as it uses `std::vector`, `std::string` or `std::sort`; this one traps instead. Under wasi-sdk it also stands
  in for the parts of wasi-libc that libunwind and libc++abi would call (stderr, the environment, locks, the clock, the
  stack protector seed), and under zig it defines `__cxa_allocate_exception` and `__cxa_throw` as traps.
- `tests/wasm_parity/parity.py` and the `WASM (bare module)` workflow (`.github/workflows/wasm-bare.yml`): both
  flavours are built and the results of the same shots are compared with `libbclibc_ffi` on wasmtime and Node: every
  double is bit-identical except the angle fields (`drop_angle_rad`, `windage_angle_rad`, `angle_rad`), which differ by
  1 ulp (`atan`/`atan2` are not the same in glibc and in the module's musl; measured on x86-64, for all integration
  methods and atmospheres, and the same on wasmtime, wasm3, JavaScriptCore and Node), and a failed solve returns the
  native status (wasi-sdk) or traps (zig).

## [2.0.0-rc.2] - 2026-09-23

### Added
- `tiny_bclibc/build_wasm.sh` + `tiny_bclibc/wasm/tiny_bclibc_wasm.c`: builds tiny_bclibc
  (double and single precision) into WebAssembly modules that import nothing, so they run in a
  bare JS engine such as JavaScriptCore's `JSContext` on iOS (Pythonista) with no WASI or
  Emscripten glue. The wrapper exposes a flat, numbers-only ABI over two `double` buffers
  (`tbw_integrate` -> `tiny_bclibc_integrate_stream`, `tbw_find_zero_point` ->
  `tiny_bclibc_find_zero_point`). Toolchain: zig (`pip install ziglang`) or clang with a
  wasi-sdk sysroot.

## [2.0.0-rc.1] - 2026-09-22

### Changed
- **BREAKING**: The embedded RK45 methods' per-method tolerance/stats API
  (`BCLIBC_cashKarpSetRelativeTolerance`, `BCLIBC_cashKarpSetAbsoluteTolerance`,
  `BCLIBC_cashKarpGetStats`, and the equivalent `dormandPrince`/`tsitouras`
  functions) is replaced by stateful integrator classes
  (`BCLIBC_CashKarpIntegrator`, `BCLIBC_DormandPrinceIntegrator`,
  `BCLIBC_TsitourasIntegrator` — `set_relative_tolerance()`,
  `set_absolute_tolerance()`, `get_stats()`). The old functions read/wrote a
  `thread_local` keyed by `<Tableau, Controller>`, so every `BCLIBC_BaseEngine`
  on a thread using the same method shared one tolerance and one accepted/
  rejected step count, silently clobbering each other for any caller running
  more than one engine per thread (e.g. with intentionally different
  tolerances, or reading stats between two engines' runs). Each new
  integrator class instance owns its tolerances and stats independently, so
  it can be assigned straight to one engine's `BCLIBC_IntegrateCallable
  integrate_func` (wrap it in `std::ref` to keep reading its stats back
  afterward — `std::function` copies whatever is assigned to it otherwise).
  `BCLIBC_integrateCashKarp`/`BCLIBC_integrateDormandPrince`/
  `BCLIBC_integrateTsitouras` are unchanged as plain
  `BCLIBC_IntegrateCallable`-compatible free functions for the common case of
  running at the default 1e-6/1e-6 tolerances with no need to read back stats
  (e.g. `eng.integrate_func = bclibc::BCLIBC_integrateTsitouras;`).
- Each RK45 integrator class also gained an explicit constructor taking
  `(relative_tolerance, absolute_tolerance)` (each defaulting to 1e-6, same
  validation as the setters), so a configured instance can be built in one
  expression: `BCLIBC_CashKarpIntegrator(1e-8)`.
- The integrator classes' tolerances and step counts are each stored in a
  `std::atomic` (relaxed ordering), so a single instance can safely be
  shared across threads (e.g. via `std::ref`, driving several
  `BCLIBC_BaseEngine`s concurrently) — `set_relative_tolerance()` /
  `set_absolute_tolerance()` from one thread cannot race with a concurrent
  `operator()` or `get_stats()` call from another. `operator()` snapshots
  both tolerances once at the start of its run, so one integration always
  sees one consistent tolerance pair even if changed mid-run from another
  thread. `get_stats()`'s two fields are read independently, so a
  concurrent run can still return a non-atomic pairing of them (e.g. a
  fresh `accepted` count against the previous run's `rejected` count) —
  fine for approximate monitoring, not for anything requiring the two to
  agree exactly. Verified race-free under ThreadSanitizer with multiple
  engine threads sharing one integrator instance while a separate thread
  concurrently mutates tolerance and another polls stats
  (`tests/test_rk45_integrators.cpp::test_concurrent_tolerance_stats_access_is_race_free`,
  build with the new `-DBCLIBC_SANITIZE_THREAD=ON` CMake option); the same
  test against the pre-`std::atomic` version reproduces four real data
  races (one per atomic field), confirming both the fix and the test.
- Cash-Karp's doc comment (`BCLIBC_CashKarpIntegrator`, and by reference
  Dormand-Prince/Tsitouras) now also documents `std::function::target<T>()`
  as an alternative to `std::ref` for binding layers where
  `std::reference_wrapper`'s lack of a default constructor is inconvenient
  (e.g. Cython's C++ temp-variable codegen, which requires stack-allocated
  types to be default-constructible).

## [2.0.0-beta.8] - 2026-09-21

### Added
- New `BCLIBC_integrateTsitouras` (`bclibc/tsitouras.hpp`): Tsitouras 5(4) ("Tsit5"), a 7-stage
  FSAL RK45 pair structurally identical to `BCLIBC_integrateDormandPrince` (same
  `ScipyRKController`, same tolerance API shape), with coefficients verified against
  `ARKODE_TSITOURAS_7_4_5` in SUNDIALS/ARKODE. Adds `BCLIBCFFI_INTEGRATION_TSITOURAS` to the FFI
  enum and `build_wasm.sh`'s source list.
- `tiny_bclibc` migrated from Cash-Karp to Tsitouras as its baked-in adaptive core
  (`tiny_bclibc__run_tsitouras` in `engine.h`), including the FSAL derivative cache and
  wind-boundary step limiting the C++ `ScipyRKController` also does. Measured against the
  previous Cash-Karp build: within noise on wall-clock and accepted-step-count benchmarks for
  smooth ballistic trajectories — see [tiny_bclibc's README](tiny_bclibc/README.md#adaptive-integration-tsitouras)
  and the top-level [Adaptive integration](README.md#adaptive-integration) section for the
  measured numbers and why it was switched anyway.

### Fixed
- `bclibc_ffi.cpp`'s `calcStep()`/`selectIntegrateFunc()` grouped `BCLIBCFFI_INTEGRATION_EULER`
  with the switch's `default:` label, so any unrecognized/out-of-range method value silently ran
  (and step-sized for) Euler instead of RK4, the library's documented default. `default:` now
  falls back to RK4.
- `ScipyRKController::limit_step_at_wind_boundary` (shared logic duplicated in
  `dormand_prince.cpp` and `tsitouras.cpp`) could shrink `dt` toward zero without ever actually
  crossing a wind-zone boundary: it re-limits `dt` to the exact remaining distance every
  iteration, and floating-point rounding of that "land at, never past" step can leave `pos.x` a
  few ULPs short of the boundary instead of on or past it -- a Zeno's-paradox loop. Confirmed via
  `tiny_bclibc`'s C port of the same controller (which hit it in practice for a 3+ wind-zone
  shot, `tests/test_computer.py::test_multiple_wind` in py-ballisticcalc); Dormand-Prince simply
  hadn't hit it on the existing test suite, not because the logic was safe. Fixed by treating the
  boundary as already reached below a `1e-7` ft floor, matching the wind-change trigger's own
  epsilon.
- `tiny_bclibc`'s `ZERO_UP`/`ZERO_DOWN` event detection compared only each accepted interval's
  two endpoint signs, missing an up/down pair of crossings entirely contained within one interval
  (both endpoints land on the same side of the sight line). Cash-Karp's more conservative
  controller never grew a step wide enough to do this; Tsitouras's FSAL/larger-growth-cap
  controller does. Fixed by porting bclibc's own cubic-Hermite multi-root finder
  (`hermite_scalar_roots` in `src/traj_filter.cpp`) to `tiny_bclibc__hermite_scalar_roots` in
  `engine.h`, used the same way: split the interval at the cubic's own critical points so each
  sub-interval is monotonic, then bisect each for a sign change.

### Fixed
- `tiny_bclibc__run_tsitouras` folded `dt` into each stage's coefficient and added the result
  directly onto the (much larger-magnitude) `vr`/`pos` base, one term at a time -- unlike the
  C++ generic core (`embedded_rk45.hpp`), which accumulates the unscaled weighted sum of prior
  derivatives first and applies `dt` in a single multiply-then-add at the end. Both orders are
  algebraically identical, but repeatedly perturbing a large base with small per-term
  corrections rounds differently (and less favorably) than summing the small corrections
  together first. Rewrote all 6 stage computations (and the final FSAL `vr_next`/`pos_next`) to
  match the C++ core's accumulate-then-scale-then-add order. Confirmed via the identity test:
  per-field diffs on a simple no-wind shot dropped from ~1e-9 to ~1e-16-1e-13 (several fields
  now bit-identical). This alone didn't close py-ballisticcalc's
  `tests/test_hitresult.py::test_flags` divergence (see the next entry for why and how that
  got fixed too).

- `tiny_bclibc__hermite_at_time` reconstructed its interval-interior `.mach` (speed / local
  speed of sound) by linearly interpolating the *ratio* itself between the two accepted-step
  endpoints. Unlike position/velocity, `.mach` isn't part of the ODE's state, so there's no
  Hermite basis for it directly -- but the ratio's curvature over an interval comes almost
  entirely from velocity's curvature, and velocity *is* exactly reconstructable (it's what the
  Hermite derivative above already computes). Linearly interpolating the pre-divided ratio
  threw that away, costing real accuracy specifically at MACH crossings -- and specifically in
  the transonic region, where the drag curve's "bump" makes velocity's curvature largest.
  Confirmed via a step-by-step trajectory diff against the C++ engine on
  py-ballisticcalc's `tests/test_hitresult.py::test_flags` (a shot with wind and calculated
  powder sensitivity): every regularly-sampled point on both sides of the MACH crossing agreed
  to ~1e-14 (the accumulation-order fix above worked), but the crossing itself landed 0.67 yd
  off out of 963 yd (0.07%) -- isolated entirely to that one interpolated point, not a
  drifting/diverging step sequence as this entry previously (incorrectly) surmised. Fixed by
  matching bclibc's own C++ `traj_filter.cpp`: back out each endpoint's speed of sound (fps)
  from its already-known ratio and speed, linearly interpolate *that* (it varies smoothly with
  altitude, unlike the ratio near the transonic bump), and divide the accurately-reconstructed
  velocity magnitude by it. `test_flags` now passes bit-for-bit-adjacent under
  `TinyBclibcDoubleIntegrationEngine` (previously the suite's one known tiny_bclibc-only
  failure); no regressions across either precision's full suite.

### Known issues
- Single precision still shows two additional tolerance misses since the Tsitouras switch
  (`test_computer.py::test_wind_lag_rule`/`test_multiple_wind`), a side effect of the
  accumulation-order fix above shifting float32 rounding at already-marginal self-consistency
  tolerances -- same class as the rest of `TinyBclibcSingleIntegrationEngine`'s pre-existing
  documented precision-floor failures (see its docstring in py-ballisticcalc's
  `examples/tiny_bclibc/__init__.py`), not a logic bug.

## [2.0.0-beta.7] - 2026-09-18

### Changed
- `tiny_bclibc` full migration to Cash-Karp done

### Fix
- Got `bclibc` and `tiny_bclibc` identity test pass

## [2.0.0-beta.6] - 2026-09-17

### Fixed

- WASM builds now regenerate `build/generated/bclibc/version.h` on every invocation, preventing
  a header left by an earlier native build from embedding a stale `BCLIBC_VERSION` in the shipped
  `.wasm` artifact. The Emscripten export list now also includes `BCLIBCFFI_find_zero_point` and
  `BCLIBCFFI_find_zero_point_shot`, making the zero-point FFI API available to WASM consumers.

## [2.0.0-beta.5] - 2026-09-17

### Fixed
- `BCLIBCFFI_get_layout` add BCLIBCFFI_ZeroPointResult

## [2.0.0-beta.4] - 2026-09-17

### Added

- `tiny_bclibc`: `tiny_bclibc_find_zero_point()` returns the lower-arc zero angle together with
  the full `TINY_BCLIBC_TrajectoryData` RANGE point at the requested distance, without mutating
  the caller's `TINY_BCLIBC_ShotProps`.

## [2.0.0-beta.3] - 2026-09-17

- `tiny_bclibc`: Cash-Karp adaptive error control now matches the C++ engine's default
  solve_ivp-style policy: one `1e-6` absolute and relative tolerance for all six position and
  relative-velocity components, each independently scaled before calculating the RMS acceptance
  norm. This replaces the unequal position/velocity floors and max-of-vector-norms criterion.

## [2.0.0-beta.2] - 2026-09-17

### Added

- Public Dormand--Prince 5(4) integration (`BCLIBC_integrateDormandPrince`)
  and `BCLIBCFFI_INTEGRATION_DORMAND_PRINCE`.
- Compile-time embedded RK tableau/controller core (`integrate_embedded_rk45<Tableau, Controller>`,
  `bclibc/embedded_rk45.hpp`). Cash--Karp and Dormand--Prince are now both thin `.cpp` files that
  instantiate this core with their own tableau/controller instead of duplicating the adaptive
  step-control loop; `State<Tableau, Controller>` gives each method's tolerance/step-count
  thread-locals independent storage (previously, before this was templated, they would have been
  shared namespace-scope statics -- fine for Cash-Karp alone, but wrong once a second method
  shares the core). Cash--Karp's tableau and controller factors are preserved exactly, byte-for-byte compatible with the
  pre-refactor standalone implementation. (The lack of wind-boundary step limiting was preserved too; withdrawn in 3.0.0,
  see "Cash-Karp now limits its step at a wind-segment boundary" under 3.0.0 Fixed.)
- Dormand--Prince additionally clamps its step at a wind-zone boundary
  (`ScipyRKController::limit_step_at_wind_boundary`): wind is sampled once per step and held
  constant across all of that step's stage evaluations, so a large adaptive step that both starts
  before and would end past the next wind segment's boundary would otherwise integrate its tail
  through the wrong wind vector. FSAL cache invalidation (already centralized in the core) only
  fixes the *next* step's stale derivative, not this step's own wind model, so this needed its own
  fix. Cash-Karp did not get this fix at the time, matching its "preserve historical behavior" mandate above; it gets it in 3.0.0 (see 3.0.0 Fixed).

### Changed
- Cash-Karp error control now matches `scipy.integrate.solve_ivp`'s Runge-Kutta convention:
  `BCLIBC_cashKarpSetAbsoluteTolerance()` sets one thread-local scalar `atol` (default `1e-6`)
  for all six position/velocity components, replacing unequal hidden position/velocity floors.
  Each component is scaled by `atol + rtol * max(abs(y), abs(y_new))`, and the adaptive
  acceptance norm is the RMS across those six scaled errors.

## [2.0.0-beta.1] - 2026-09-16

### Added
- Cash-Karp adaptive RK45 integrator (`BCLIBC_integrateCashKarp`, `bclibc/cash_karp.hpp`) —
  Numerical Recipes' `rkck` embedded 4th/5th-order method, selectable via
  `BCLIBC_BaseEngine::integrate_func` like `BCLIBC_integrateRK4`. Grows its step up to 64x the
  configured base step during smooth flight and shrinks to base/64 on error-estimate rejection
  (retrying rather than accepting), typically needing 2-6x fewer total steps than fixed-step
  RK4 for comparable accuracy. `BCLIBC_cashKarpSetRelativeTolerance()` sets the thread-local
  relative error tolerance (default `1e-6`, empirically Pareto-optimal on the one profile
  measured so far — see its doc comment for the data); `BCLIBC_cashKarpGetStats()` returns the
  accepted/rejected step counts from the most recent call on the current thread.
- `tiny_bclibc`: adaptive Cash-Karp core (`tiny_bclibc__run_cashkarp`, `engine.h`), now backing
  `tiny_bclibc_integrate()`/`tiny_bclibc_integrate_stream()`.
- `tiny_bclibc`/`interp.h`: `tiny_bclibc_hermite_derivative()` — the exact derivative of
  `tiny_bclibc_hermite()`'s cubic, used to reconstruct a physically consistent velocity from an
  interval's endpoint (position, velocity) pairs instead of a separate finite-difference
  velocity estimate.

### Changed
- **Event/row interpolation is now interval-based, not per-raw-point.** Every integrator
  (`BCLIBC_integrateRK4`, `BCLIBC_integrateCashKarp`, Euler, Velocity Verlet; `tiny_bclibc`'s
  Cash-Karp core) streams each accepted `(start, end)` interval to the handler
  (`BCLIBC_BaseTrajDataHandlerInterface::handle_step`, added with a default that falls back to
  `handle(end)`). `BCLIBC_TrajectoryDataFilter`/`BCLIBC_SinglePointHandler` and `tiny_bclibc`'s
  own filter now reconstruct RANGE/time-step rows and APEX/MACH/ZERO event roots with a 2-point
  cubic Hermite built from each interval's *exact* endpoint state (bisecting on time where
  needed), replacing per-point interpolation over a 3-point window of raw samples
  (`BCLIBC_interpolate3pt`/`tiny_bclibc_interpolate3pt`, finite-difference PCHIP slopes). The
  old scheme's slopes were estimated from neighboring raw-sample spacing — accurate when RK4's
  fixed step keeps samples dense and uniform, but measurably wrong once an adaptive integrator's
  accepted steps are sparse and irregular (a multi-yard event-crossing miss was observed and is
  what motivated this fix).
- **Scheduled samples and physical events are no longer merged into one row when their
  timestamps happen to land close together.** `BCLIBC_TrajectoryDataFilter::add_row` and
  `merge_sorted_record`'s implicit time-tolerance merge is gone for the interval-based path —
  a RANGE-step row and a ZERO/MACH/APEX event are always independent records now, even at an
  identical timestamp. Merging depended on raw-sample spacing that adaptive stepping no longer
  guarantees, and previously produced a real bug: making event-time reconstruction more accurate
  could push a previously-"accidentally" coincident event/row pair just far enough apart that
  they stopped merging, silently changing output row counts. Downstream consumers that want the
  old "closest sample annotated with nearby event flags" view should compute that projection
  themselves from the exact records (see `py_ballisticcalc`'s `HitResult.trajectory` for a
  reference implementation).
- `tiny_bclibc`: `tiny_bclibc_integrate()`/`tiny_bclibc_integrate_stream()` now run the
  Cash-Karp core instead of fixed-step RK4. `tiny_bclibc_integrate_raw()`, `integrate_at()`,
  `find_apex()`, and `find_zero_angle()` are unchanged (still RK4-based internally).
- `tiny_bclibc`: the MACH-crossing and ZERO-crossing detection conditions in the interval-based
  filter now use strict `>`/`<` on both sides of the threshold, matching
  `py_ballisticcalc`'s `TrajectoryDataFilter.record_step` reference. The previous non-strict
  `>=`/`<=` treated a state exactly on the threshold (e.g. a muzzle velocity exactly at Mach 1)
  as already past it, which under interval-based (start-inclusive) detection could register a
  false crossing essentially at t=0 instead of at the real, later crossing.

### Fixed
- Cash-Karp: the drag coefficient **and** the atmosphere sample are now recomputed fresh at
  each of the 6 stages, from that stage's own intermediate velocity/altitude — unlike
  `BCLIBC_integrateRK4`, which freezes both once per step. An earlier variant that reused RK4's
  once-per-step freeze (extended to 6 stages) produced real, tolerance-independent accuracy
  failures: the embedded error estimator can't see model error from a stale drag/atmosphere
  sample, only discretization error of the frozen sub-problem, so tightening tolerance never
  helped.
- Cash-Karp: `time` now accumulates the step size actually integrated (captured before growing
  `dt` for the next attempt), not the already-grown value — the previous code produced a real
  ~4.3% flight-time error.
- `hermite_at_x()` (`src/traj_filter.cpp`, and its `tiny_bclibc` port in `engine.h`) now assigns
  the exact query target to the result's downrange position instead of re-deriving it from the
  bisection-converged Hermite sample. Invisible at double precision (residual is far below any
  existing tolerance), but at `tiny_bclibc`'s single-precision (`float`) build, one `float`
  ULP at typical trajectory ranges (~0.004 ft at 36000 ft) exceeded the bisection residual,
  measurably missing an exact RANGE-step target.
- `get_step_stats()`-equivalent (`BCLIBC_cashKarpGetStats`): documented as reading thread-local
  counters shared across every instance integrating on the same thread — callers needing a
  specific instance's own stats must snapshot immediately after that instance's own `integrate()`
  call returns (see `py_ballisticcalc.exts`' `CythonizedCashKarpIntegrationEngine` for the
  pattern), not read it lazily afterward.
- `std::clamp` (C++17) replaced with manual `std::min`/`std::max` clamping in `cash_karp.cpp`,
  matching `rk45.cpp`'s style — this project targets `-std=c++11`.

## [1.1.8] - 2026-09-26

### Added
- `tiny_bclibc`: `tiny_bclibc_integrate_raw()` — streams every raw RK4 step
  (`TINY_BCLIBC_BaseTrajData`: time/position/velocity/mach, no C-side filtering or
  interpolation) to a caller-supplied callback. Intended for external drivers (e.g. ctypes/FFI
  bindings) that want to reuse a host-language trajectory filter, zero-finding, apex, and
  max-range implementation while delegating only the numerically-sensitive RK4 stepping to
  tiny_bclibc, so the host can exercise tiny_bclibc's compiled precision (float or double) as
  the physics core of its own engine.
- `tiny_bclibc`: `tiny_bclibc_sizeof_shot_props()` / `tiny_bclibc_sizeof_curve_point()` — let
  external callers validate an opaque buffer size, or a struct-layout mirror (e.g. a ctypes
  `Structure`), against the actual compiled layout.
- `tiny_bclibc`: `tiny_bclibc_integrate_stream()` gains an optional `out_final_raw` parameter
  (`TINY_BCLIBC_BaseTrajData *`, may be `NULL`) exposing the exact terminal raw kinematic state
  of the integration, regardless of whether the C-side filter happened to emit a row for it.
  Lets a caller reconstruct the equivalent of `BCLIBC_TrajectoryDataFilter`'s
  destructor-time finalize (append the exact terminal point when a trajectory ends other than
  by reaching the requested range) without tiny_bclibc itself needing to grow that logic.

### Fixed
- `tiny_bclibc`: `tiny_bclibc__run_rk4`'s stop control (minimum velocity, maximum drop, minimum
  altitude) now reads from `TINY_BCLIBC_ShotProps::cfg` instead of hardcoded constants, and
  `tiny_bclibc_build_shot_props()` now populates `cfg` from `TINY_BCLIBC_Shot::config` (it
  previously left `cfg` unset). Previously every trajectory was silently capped at a hardcoded
  -15000 ft drop / -1500 ft altitude / 0 fps minimum velocity regardless of the caller's actual
  config, which in particular broke long-search algorithms (e.g. max-range / zero-angle search
  over a wide angle bracket) that rely on temporarily relaxing these limits.
- `tiny_bclibc`: gravity acceleration in `tiny_bclibc__run_rk4` now uses
  `props->cfg.cGravityConstant` instead of a hardcoded `-32.17405`, so a caller-supplied
  non-default gravity constant is honored.
- `tiny_bclibc__integrate_on_step`'s MACH crossing check compared ground velocity (fps)
  directly against `BaseTrajData::mach` (a dimensionless Mach *ratio* in this codebase, not a
  speed) -- `vel < pt->mach` was therefore false for any realistic velocity, so a MACH crossing
  could never be detected via this path. Now compares the ratio to `1.0` directly.
- `tiny_bclibc__integrate_on_step`'s ZERO crossing interpolated raw `py` against a reference
  height computed from the *current* point's `px` (`px * tan(look_angle)`), which drifts as
  `px` moves across the 3-point window and is only accurate for shallow look angles (confirmed
  ~27 ft off at a 30° look angle in a downstream consumer's test). Now interpolates the
  slant height directly (`py*cos(look_angle) - px*sin(look_angle)`, the same geometric
  quantity bclibc's C++ `BCLIBC_TrajectoryDataFilter`/`BCLIBC_TrajectoryData::interpolate`
  interpolates to zero) via the existing `tiny_bclibc_interpolate3pt`, which is exact
  regardless of angle.
- `tiny_bclibc__integrate_on_step`'s ZERO_UP/ZERO_DOWN branch tested `(bit_is_set &&
  geometric_condition)` for both directions in an if/else-if chain, rather than branching on
  which bit is still live first (as bclibc's C++ `BCLIBC_TrajectoryDataFilter::record` and
  py_ballisticcalc's `TrajectoryDataFilter.record` both do via `if ZERO_UP: ... elif
  ZERO_DOWN: ...`, gated on the bit alone). Concretely: while still waiting for a shot to cross
  *up* through the sight line, every step where it was still below the line (a legitimate,
  common state, not just a brief transient) satisfied the `ZERO_DOWN` branch's combined
  condition and got wrongly reported as a ZERO_DOWN crossing, since the ZERO_DOWN bit hadn't
  been cleared yet either. Fixed to branch on bit membership only, matching both reference
  implementations.
- `tiny_bclibc__integrate_on_step`'s RANGE-step target was accumulated via repeated
  `next_range_dist += range_step_ft`; replaced with a step index (`range_step_ft *
  step_index`), so per-target rounding no longer compounds across iterations. Note this does
  *not* recover full `range_limit_ft`/`range_step_ft` precision on its own: those fields are
  `real_t`, so a caller requesting a target more precise than `real_t` can represent already
  loses that precision at the call boundary, before this loop runs at all -- e.g. a
  single-precision consumer asking for an exact ~741 m range step is off by ~3e-5 m purely from
  that one rounding. Requesting sub-`real_t`-precision output from a `TINY_BCLIBC_SINGLE_PRECISION`
  build is not something any amount of downstream arithmetic can fix; the index-based change
  here only removes the *additional* drift repeated float32 addition was contributing on top of
  that inherent limit.

## [1.1.7] - 2026-07-24

### Added
- Velocity Verlet integration engine (`src/velocity_verlet.cpp`, `include/bclibc/velocity_verlet.hpp`,
  `BCLIBC_integrateVELOCITY_VERLET`): symplectic, time-reversible second-order integrator alongside
  RK4 and Euler. Like RK4 it uses a fixed (non-adaptive) time step and carries the
  end-of-step acceleration into the next step, so it costs one extra acceleration
  evaluation per step versus RK4's four. Wired into the FFI as
  `BCLIBCFFI_INTEGRATION_VELOCITY_VERLET = 2` (`BCLIBCFFI_IntegrationMethod`), selectable the same
  way as `BCLIBCFFI_INTEGRATION_RK4`/`BCLIBCFFI_INTEGRATION_EULER`.

## [1.1.6] - 2026-07-22

### Added
- WebAssembly build: `build_wasm.sh` compiles the existing flat C ABI
  (`bclibc_ffi.cpp`, `include/bclibc/ffi/bclibc_ffi.h`) to a WebAssembly +
  Emscripten JS-glue module (`build/web/bclibc_ffi.js` + `.wasm`), for
  consumers without `dart:ffi`/native FFI (e.g. Flutter/Dart web). No
  Embind — same `BCLIBCFFI_*` exports as the native shared library.
  Self-installs a pinned Emscripten SDK (`tool/emsdk/`, gitignored) on first
  run if `emcc` isn't already on `PATH`.
  - Everything the script writes stays inside `bclibc/` itself (not the
    embedding parent repo's directory), so it works whether `bclibc` is
    checked out standalone or as a submodule of any of its several
    consumers (dart-bclibc, js-ballistics, py-ballisticcalc,
    micropython-bclibc).
  - Do not add `-sSINGLE_FILE=1` back to the build flags: as of emsdk 6.0.3
    it produces a wasm blob Chrome's `WebAssembly.instantiate` rejects
    (`invalid value type 0x1`), even though the identical bytes load fine
    under Node. The two-file (`.js` + `.wasm`) layout is the
    verified-working one.
- `BCLIBCFFI_get_layout()`: new FFI export returning every
  `BCLIBCFFI_Shot`-family struct's field byte offsets/sizes, computed via
  `offsetof()`/`sizeof()` by whichever compiler built the library. Lets a
  hand-written JS/wasm binding (no Embind, no struct-aware FFI shim)
  marshal structs into wasm linear memory without hardcoding — or risking
  drift from — the C struct layout. Unused by the native `dart:ffi` path,
  which already gets struct layout from `ffigen` at bindings-generation
  time.
- CI: `arch: wasm` option on the reusable `build-lib.yml` (and wired into
  `build-libs.yml` / `pr-check.yml`), building via `build_wasm.sh` instead
  of CMake and caching the emsdk install.

## [1.1.5] - 2026-07-21

### Fixed
- `BCLIBC_BaseTrajSeq::get_at()` (`src/traj_data.cpp`) silently extrapolated instead of raising when
  `key_value` was outside the trajectory's range: `bisect_center_idx_buf()`/`find_target_index()` clamp
  their bracket index to `[1, n-2]` regardless of how far `key_value` falls outside the sequence, so
  `interpolate_at()` only ever validated the *index*, never the *value*. `get_at()` now checks `key_value`
  against `[min(buffer[0][key], buffer[n-1][key]), max(...)]` (± a `1e-9` epsilon) before searching and
  throws `std::out_of_range` if it falls outside. ([#19](https://github.com/ballistics-lab/bclibc/issues/19))
- `pre-commit-check.sh`: artifact check looked for `libbclibc_core.a` in the build root, but
  `ARCHIVE_OUTPUT_DIRECTORY` in `CMakeLists.txt` places it under `lib/`, so step 3 always failed
  (silently, since `pr-check.yml` invoked the script with `|| true`). Fixed the expected path.

### Added
- `tests/`: minimal CTest-based unit test target (`bclibc_tests`) covering `BCLIBC_BaseTrajSeq::get_at()`,
  wired up via the previously-unused `BCLIBC_BUILD_TESTS` CMake option
- `make test`: configures with `-DBCLIBC_BUILD_TESTS=ON`, builds, and runs `ctest`

### Changed
- `pre-commit-check.sh` now builds with `-DBCLIBC_BUILD_TESTS=ON` and runs `ctest` as a required step

### Removed
- Deprecated define `-DTINY_BCLIBC_USE_FLOAT` deleted from lib

## [1.1.4] - 2026-06-26

### Added

#### `tiny_bclibc_integrate_stream` — zero-allocation streaming integration
- New public API: `tiny_bclibc_integrate_stream(props, req, cb, cb_ctx, out_total, out_reason)`
  - Calls a C callback `tiny_bclibc_StreamCb` once per filtered output point instead of writing to a heap buffer
  - Callback returns `TINY_BCLIBC_TERM_HANDLER_STOP` (or any non-zero) to abort integration early
  - No intermediate `TrajectoryData` buffer allocated — suitable for RAM-constrained MCUs
  - Shares 100 % of the filtering logic with `tiny_bclibc_integrate` via the existing `tiny_bclibc__integrate_on_step` path; no code duplication
- New public typedef: `tiny_bclibc_StreamCb` — `int32_t (*)(const TINY_BCLIBC_TrajectoryData *, void *)`

#### Drag tables extracted to separate header
- `src/drag_tables.h`: G1 and G7 built-in drag tables extracted from the MicroPython binding into a standalone header with include guard

#### Experimental status documented
- `tiny_bclibc` and the MicroPython module are explicitly marked **experimental** in all README files. APIs, binary layout, and build system may change without notice until stabilised.

### Changed

- MicroPython module (natmod, usermod, FFI) moved to a dedicated repository: **[github.com/ballistics-lab/micropython-bclibc](https://github.com/ballistics-lab/micropython-bclibc)**

## [1.1.3] - 2026-06-22

### Fixed
- `tiny_bclibc`: `TINY_BCLIBC_FAST_ZERO_FIND` returned wrong zero angle (~0.078° instead of ~0.143° for a 300 m zero).
  Root cause: `acc = 0.01` (a height tolerance in feet) was also used for the Ridder's angle-bracket
  convergence checks (`|next_angle − mid_angle|` and `|high_angle − low_angle|`).  With `acc = 0.01 rad =
  0.573°`, the bracket triggered premature convergence before the true zero angle (~0.0025 rad) was reached.
  Fix: introduce a separate `angle_tol = 1e-5 rad` for the angle-difference checks; `acc` now governs only
  height-error convergence (`|f_mid|`, `|f_next|`) as intended.
- `bclibc` (C++ engine): same units mismatch in `find_zero_angle` — `cZeroFindingAccuracy` (height in ft) was
  used for Ridder's angle-bracket convergence.  Introduced `kRiddersAngleTol = 1e-5 rad` to decouple them.
  No observable regression at the default accuracy (`0.001`), but protects against incorrect results if a
  larger accuracy value is supplied.
- `test_bclibc.py` now asserts `find_zero_angle` returns within 1e-4 rad of the reference value
  (0.002502 rad = 0.1434° for G7 BC=0.310, 168 gr, 2750 fps, 1.5 in sight, 300 m zero).
  The test exits with a non-zero code when any assertion fails, making CI catch value regressions.

### Added

#### Experimental status
- `tiny_bclibc` (C99 engine) and `micropython-mod` are now explicitly marked **experimental**
  in all `README.md` files (`tiny_bclibc/README.md`, `micropython-mod/README.md`, root
  `README.md`). APIs, binary layout, and build system may change without notice until
  the features are stabilised.

#### Float32 vs Float64 precision comparison (natmod)
- Added `precision_run.py` (MicroPython worker) and `precision_compare.py` (CPython runner)
  to `micropython-mod/` for measuring accumulated trajectory deviation between the
  `float32` (`-DTINY_BCLIBC_USE_FLOAT`) and `float64` natmod builds.
- Test conditions: G7, BC=0.310, 168 gr, mv=2750 fps, T=15°C, P=1013.25 hPa, RH=0.5,
  0–3000 m, output step=25 m (120 sample points), MicroPython v1.26 unix x64.
  `range_step_ft` is the output sampling step only; internal RK4 sub-step is controlled
  independently by `step_multiplier` (default 0.5).
- Results (f32 − f64, double as reference):
  - Max vertical drop deviation: **0.108 cm** at 2975 m
  - Max velocity deviation: **0.0015 fps** (0.0005 m/s)
  - Max Mach deviation: **1.32 × 10⁻⁶**
  - `find_zero_angle` (300 m zero): **5 × 10⁻¹⁰ rad** (< 0.001 mrad)
  - Float32 is sufficient for all supported MCU targets over distances up to 3000 m.
- Documentation with full methodology added to `micropython-mod/README.md`,
  `tiny_bclibc/README.md`, and root `README.md`.

#### `tiny_bclibc` — Pure C99 ballistics engine
- New `tiny_bclibc/` subtree: header-only C99 port of the ballistics engine
  - `real_t` = `double` by default; `float` with `-DTINY_BCLIBC_USE_FLOAT`
  - Three usage modes: header-only (`static inline`), shared library, static library via single TU `src/tiny_bclibc_impl.c`
  - Public API: `tiny_bclibc_build_shot_props`, `tiny_bclibc_integrate`, `tiny_bclibc_integrate_at`, `tiny_bclibc_find_zero_angle`, `tiny_bclibc_find_apex`, `tiny_bclibc_find_max_range`, `tiny_bclibc_last_error`
  - CIPM-2007 atmosphere, PCHIP drag curves, Coriolis, spin drift, Ridder zero-finding, RK4 integration
  - Bare-metal / RTOS compatible: `TINY_BCLIBC_NO_THREAD_LOCAL`, `TINY_BCLIBC_NO_ERR_BUF`
  - CMake package with `tiny_bclibc::headers` / `tiny_bclibc::shared` / `tiny_bclibc::static` targets
  - Identity test suite (`tests/test_identity.cpp`) verifying numerical agreement with the C++ engine

#### `micropython-mod` — MicroPython native module
- New `micropython-mod/` subtree: `.mpy` native module wrapping `tiny_bclibc`
  - Supports 11 architectures: x64, x86, armv6m, armv7m, armv7emsp, armv7emdp, xtensa, xtensawin, rv32imc, rv64imc (single and double precision variants)
  - Bundled math: `libm_dbl` (musl-derived, x64/x86 double), fdlibm (x64/x86 single, RISC-V); ARM/Xtensa uses newlib via `LINK_RUNTIME`
  - `math_shim.c`: `sincos`/`sincosf` shim for GCC `-O2` merge optimisation
  - `mem_shim.c`: `memset`/`memcpy` shim for bare-metal targets
  - `math_shadow/math.h`: intercepts glibc `<math.h>` to prevent `__sin`/`__cos` signature conflict with musl libm_dbl
  - `tiny_bclibc_types.py`: `Shot`, `Wind`, `Config`, `Request` data classes with `pack()`/`unpack()`
  - `test_bclibc.py`: full test suite (integrate, find_zero_angle, find_apex, integrate_at, RAM test)
  - `tests/test_ffi.py`: mirror test suite using MicroPython `ffi` module against `libtiny_bclibc.so` — works on any unix port architecture (aarch64, mipsel, …) without a native module
  - `ci/run_qemu.py`: QEMU pty bridge for running natmod tests on emulated MCU targets; supports `--machine` and `--qemu-extra` for any QEMU ARM board
- CI workflow `.github/workflows/natmod.yml`:
  - Builds all arch/precision matrix in parallel
  - Tests on x64 and x86 unix port (both precisions)
  - Tests on QEMU Cortex-M3 (`MPS2_AN385` / armv7m)
  - `workflow_dispatch` trigger with `mpy_tag` input to test against any MicroPython release
- `TINY_BCLIBC_FAST_ZERO_FIND` compile-time flag for `find_zero_angle` on soft-float MCUs (Cortex-M0+, RISC-V without FPU):
  - GSS bracket search uses 8× coarser RK4 step — reduces steps per trajectory ~8×
  - GSS convergence threshold relaxed to `1e-2 rad` (~13 iterations vs ~25) — halves trajectory count
  - Ridder's height-error tolerance `acc` relaxed to `0.01 ft` (3 mm) — within `float` precision floor; angle-bracket convergence uses a separate `1e-5 rad` constant, unchanged
  - Final angle is computed by Ridder's at full `calc_step`; output accuracy is unchanged
  - Enabled automatically by natmod `Makefile` when `USE_FLOAT=1`; independent of `TINY_BCLIBC_USE_FLOAT`
- `micropython-mod/natmod/RISC-V_picolibc.md`: documents two `mpy_ld.py` bugs triggered by picolibc on RISC-V and the patch in `natmod/patches/micropython/mpy_ld_srodata.patch`
- `micropython-mod/src/sincosf_shim.md`: documents why `src/math_shim.c` is compiled only for x64/x86

### Changed
- `README.md`: added repository structure overview; sections for `tiny_bclibc` and `micropython-mod`
- Updated `Makefile`, `CMakeLists`, `build-libs` to be consistent and better structured
- natmod `math_shim.c` (`sincosf` shim) removed from RISC-V build — GCC does not generate `sincosf` calls on ARM/RISC-V with the flags used; saves 68 B of flash
- natmod armv6m QEMU test (`MICROBIT` board) removed — MICROBIT firmware does not support loading native `.mpy` for Cortex-M0; build verification in the `build` job is sufficient

## [1.1.2] - 2026-05-29

### Fixed
- `CMakeLists.txt`: removed `-ffast-math` from Release build flags; the flag broke trajectory event detection (apex, zero-angle) by relaxing IEEE 754 semantics required by the solver's sign-change logic.

## [1.1.1] - 2026-05-29

### Fixed
- `BCLIBC_Atmosphere::update_density_factor_and_mach_for_altitude()`: added vacuum guard (`_p0 <= 0`) before the barometric formula; previously `_p0 = 0` (set by `from_conditions(p_hpa=0)`) caused `0/0 = NaN` for `density_delta`, propagating NaN drag through any vacuum trajectory where altitude changes by more than 30 ft from base.
- `BCLIBC_Shot::to_shot_props()`: `BCLIBC_MachList` now move-constructed from `mach_v` instead of copy-constructed; eliminates one redundant O(N) heap allocation per shot.

## [1.1.0] - 2026-05-26

### Added
- `BCLIBC_Coriolis::from_lat_az(lat_deg, muzzle_velocity_fps, az_deg = NaN)` — static factory; computes all trig pre-computation (sin/cos lat, sin/cos az, range/cross offsets) from geographic degrees; NaN lat → no Coriolis; NaN az → flat-fire drift only
- `BCLIBC_Atmosphere::from_conditions(t_c, p_hpa, alt_ft, humidity = 0.0)` — static factory; CIPM-2007 moist-air density, Rankine Mach formula matching Python `machF()` exactly; p_hpa ≤ 0 → vacuum (zero density, no drag)
- `BCLIBC_cStandardDensityMetric` constant (1.2250 kg/m³) — ICAO sea-level standard density used to normalise CIPM-2007 output
- `BCLIBC_Shot` struct — user-facing shot descriptor (natural units, no pre-computation, non-owning pointers for drag table and winds arrays); `to_shot_props()` assembles engine-ready `BCLIBC_ShotProps` performing all conversions in one place: cant cos/sin, atmosphere, Coriolis, PCHIP drag curve, wind sock
- `BCLIBCFFI_Shot` C struct in `bclibc_ffi.h` — C-compatible mirror of `BCLIBC_Shot` for Dart FFI / other C consumers; takes raw user-facing units (`temp_c`, `pressure_hpa`, `latitude_deg`, `azimuth_deg`) and two parallel `mach_data`/`cd_data` arrays (same layout as `BCLIBC_Shot`); `pressure_hpa == 0` → vacuum
- `BCLIBCFFI_find_apex_shot`, `BCLIBCFFI_find_max_range_shot`, `BCLIBCFFI_find_zero_angle_shot`, `BCLIBCFFI_integrate_shot`, `BCLIBCFFI_integrate_at_shot` — FFI entry points accepting `BCLIBCFFI_Shot`; all physics conversion delegated to `BCLIBC_Shot::to_shot_props()` in C++

### Changed (**breaking** — requires new minor version for all C FFI consumers)
- `bclibc_ffi.h`: all C struct and enum types renamed from `BC*` to `BCLIBCFFI_*` to be consistent with the `BCLIBCFFI_` function prefix:
  - `BCConfig` → `BCLIBCFFI_Config`
  - `BCAtmosphere` → `BCLIBCFFI_Atmosphere`
  - `BCCoriolis` → `BCLIBCFFI_Coriolis`
  - `BCWind` → `BCLIBCFFI_Wind`
  - `BCDragPoint` → `BCLIBCFFI_DragPoint`
  - `BCShotProps` → `BCLIBCFFI_ShotProps`
  - `BCShot` → `BCLIBCFFI_Shot` (also changed `drag_table: BCDragPoint*` to separate `mach_data/cd_data: const double*` arrays, matching `BCLIBC_Shot` layout)
  - `BCTrajFlag` enum → `BCLIBCFFI_TrajFlag`; values `BC_TRAJ_FLAG_*` → `BCLIBCFFI_TRAJ_FLAG_*`
  - `BCTerminationReason` enum → `BCLIBCFFI_TerminationReason`; values `BC_TERM_*` → `BCLIBCFFI_TERM_*`
  - `BCBaseTrajInterpKey` enum → `BCLIBCFFI_BaseTrajInterpKey`; values `BC_INTERP_KEY_*` → `BCLIBCFFI_INTERP_KEY_*`
  - `BCIntegrationMethod` enum → `BCLIBCFFI_IntegrationMethod`; values `BC_INTEGRATION_*` → `BCLIBCFFI_INTEGRATION_*`
  - `BCTrajectoryRequest` → `BCLIBCFFI_TrajectoryRequest`
  - `BCBaseTrajData` → `BCLIBCFFI_BaseTrajData`
  - `BCTrajectoryData` → `BCLIBCFFI_TrajectoryData`
  - `BCMaxRangeResult` → `BCLIBCFFI_MaxRangeResult`
  - `BCInterception` → `BCLIBCFFI_Interception`
  - `BCLIBCFFIStatus` enum → `BCLIBCFFI_Status` (consistent with `BCLIBCFFI_<Name>` pattern)
  - `BCLIBCFFIError` struct → `BCLIBCFFI_Error`
- C++ internal types (`BCLIBC_TRAJ_FLAG_*`, `BCLIBC_Shot`, `BCLIBC_ShotProps`, etc. in `base_types.hpp`) are **unchanged** — this rename affects only the C FFI layer (`bclibc_ffi.h`)

## [1.0.5] - 2026-05-14

### Added
- Flatpak module descriptor (`bclibc.json`) for use in Flatpak/Flathub projects
- CMake install rules (`GNUInstallDirs`) — `cmake --install` now installs headers, libraries and cmake package config to prefix
- CMake package export (`find_package(bclibc)`) via `bclibc-config.cmake` and `bclibc-targets.cmake`
- `BCLIBC_BUILD_TESTS` cmake option

### Changed
- `git describe` no longer uses `--dirty` flag (required for Flathub sandbox builds)
- Source files listed explicitly instead of `GLOB_RECURSE`
- `target_include_directories` uses generator expressions for correct install-tree paths

### CI
- Auto-update `bclibc.json` on every release tag via GitHub Actions

## [1.0.4] - 2026-04-20

### Changed
- Replaced Ukrainian source code comments with English

## [1.0.3] - 2026-04-11

### Added
- `ffi_call<F>` template replacing `BCLIBCFFI_CATCH` macro — uniform catch logic across FFI boundary including non-std exceptions

### Changed
- `try_get_exact` return type changed from `void` (exception-as-control-flow) to `bool`; call sites converted from `try/catch` to plain `if` checks
- `build_pchip_curve_from_arrays` extracted into `base_types.hpp`/`base_types.cpp` eliminating code duplication between Cython and FFI paths

### CI
- Multi-platform build support (Linux x86\_64/arm64, Windows x86\_64/arm64, macOS universal)
- Fixed release assets upload

## [1.0.2] - 2026-03-30

### CI
- Added cross-platform CI builds for Linux, Windows and macOS

## [1.0.1] - 2026-03-25

### Added
- `build_pchip_curve_from_arrays` FFI function
- `buildCurve` FFI wrapper

## [1.0.0] - 2026-03-23

### Added
- Initial release

[Unreleased]: https://github.com/ballistics-lab/bclibc/compare/v2.2.1...HEAD
[2.2.1]: https://github.com/ballistics-lab/bclibc/compare/v2.2.0...v2.2.1
[2.2.0]: https://github.com/ballistics-lab/bclibc/compare/v2.1.0...v2.2.0
[2.1.0]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0...v2.1.0
[2.0.0]: https://github.com/ballistics-lab/bclibc/compare/v1.1.8...v2.0.0
[2.0.0-rc.4]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-rc.3...v2.0.0-rc.4
[2.0.0-rc.3]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-rc.2...v2.0.0-rc.3
[2.0.0-rc.2]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-rc.1...v2.0.0-rc.2
[2.0.0-rc.1]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.8...v2.0.0-rc.1
[2.0.0-beta.8]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.7...v2.0.0-beta.8
[2.0.0-beta.7]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.6...v2.0.0-beta.7
[2.0.0-beta.6]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.5...v2.0.0-beta.6
[2.0.0-beta.5]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.4...v2.0.0-beta.5
[2.0.0-beta.4]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.3...v2.0.0-beta.4
[2.0.0-beta.3]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.2...v2.0.0-beta.3
[2.0.0-beta.2]: https://github.com/ballistics-lab/bclibc/compare/v2.0.0-beta.1...v2.0.0-beta.2
[2.0.0-beta.1]: https://github.com/ballistics-lab/bclibc/compare/v1.1.8...v2.0.0-beta.1
[1.1.8]: https://github.com/ballistics-lab/bclibc/compare/v1.1.7...v1.1.8
[1.1.7]: https://github.com/ballistics-lab/bclibc/compare/v1.1.6...v1.1.7
[1.1.6]: https://github.com/ballistics-lab/bclibc/compare/v1.1.5...v1.1.6
[1.1.5]: https://github.com/ballistics-lab/bclibc/compare/v1.1.4...v1.1.5
[1.1.4]: https://github.com/ballistics-lab/bclibc/compare/v1.1.3...v1.1.4
[1.1.3]: https://github.com/ballistics-lab/bclibc/compare/v1.1.2...v1.1.3
[1.1.2]: https://github.com/ballistics-lab/bclibc/compare/v1.1.1...v1.1.2
[1.1.1]: https://github.com/ballistics-lab/bclibc/compare/v1.1.0...v1.1.1
[1.1.0]: https://github.com/ballistics-lab/bclibc/compare/v1.0.5...v1.1.0
[1.0.5]: https://github.com/ballistics-lab/bclibc/compare/v1.0.4...v1.0.5
[1.0.4]: https://github.com/ballistics-lab/bclibc/compare/v1.0.3...v1.0.4
[1.0.3]: https://github.com/ballistics-lab/bclibc/compare/v1.0.2...v1.0.3
[1.0.2]: https://github.com/ballistics-lab/bclibc/compare/v1.0.1...v1.0.2
[1.0.1]: https://github.com/ballistics-lab/bclibc/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/ballistics-lab/bclibc/releases/tag/v1.0.0
