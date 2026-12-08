# Register of differential-run classes (C) - status 2026-11-24

FIXED (bclibc PR #53 / py-ballisticcalc PR #390):
C0 wind sock reset | C1 Ridder angle tol 1e-7 | C2 find_zero_angle == find_zero_point | C3 no-crossing -> 0 ft (Python)
C4 Newton restores config | C5 max-range golden section = Python | C6 range limit decided first (Python) | C7 downhill flight bound (accepted: -89.9 deg ~194 s pure Python)
C8a first-step crossing | C8b Hermite everywhere | C9 lofted bound 89.9 | C10 vacuum + finite guard + Atmo zeros | C11 Cython time_step double
C13 RK4 Coriolis per stage (rest open) | C14 Ridder no unconverged | C17 terminal row start outside limit

IN PROGRESS: C12 (prefixes in Cython wrapper; no-bracket message in C++); OutOfRangeError text/units: leave + document

DECIDED, DOCUMENT: C15 negative zero-target distance (ZeroFindingError in both)

OPEN, need decision / work:
C13b  Coriolis once per step in embedded RK45 (Cash-Karp, Dormand-Prince, Tsitouras) and tiny adaptive
C16   integrate_raw_at has no pure-Python counterpart -> decision B: implement in Python (rk4/euler/verlet via the filter; scipy: try or NotImplementedError; method in BaseIntegrationEngine, not in EngineProtocol) - awaiting confirmation
C18   false roots of the zero error function (head wind blowing a lofted shot backwards): both return 'converged' angles that miss (100 m: C++ 1.56156, Python 1.54350, both ~1328 ft short)
C19   gravity >= 0: Python ValueError 'math domain error', C++ never returns (no sign validation)
C20   target distance < 0.01 ft: both return the look angle (required by test_zero_too_close): by design, document
C21   cant: both keep the shot's barrel azimuth; C++ misses were from C0/C1/C14 (fixed): no action
C22   RESOLVED (tiny find_max_range / find_apex / lift_limits now zero cMinimumVelocity on the working copy, and cMaximumDrop 0 for a non-downhill look as bclibc; test_min_velocity) tiny: public find_max_range does not zero cMinimumVelocity (bclibc zeroes it inside find_max_range): at 1500 fps tiny gives 0 ft, bclibc 15153.6, Python 15277.6
C23   RESOLVED (zero_point_at_angle intercept runs without cMinimumVelocity; test_min_velocity) tiny: find_zero_point with cMinimumVelocity above the muzzle velocity returns INTERCEPTION (rc=4): the intercept shot keeps the caller's min velocity; bclibc rc=0
C24   RESOLVED (scipy time schedule covers the tail after the last range row; dist_step<=0 gives no range rows; tests/test_time_step_exact.py) scipy_engine with a large dist_step and time_step=0.3, flags RANGE returns only the t=0 row

C25   (found by the C12 wrapper agent) find_apex for a shot whose apex lies inside the first step (0.5 m/s muzzle, 1 deg): old-pin C++ raised SolverRuntimeError 'No apex flagged', Python returns the apex (~1e-5 ft). RESOLVED by C8a (first-step crossing) in the new bclibc: verified on the dry-run exts (bclibc 9fc986a): cython rk4 apex t=0.0008898250 h=1.27375e-5 ft == python rk4 to 1e-16. Action: add a parity test (find_apex first-step apex equals Python) at the repin stage; no code change.

C26   RESOLVED in bclibc (local commit on fix/ridder-zero-fixes, not pushed) adaptive engines (Cash-Karp, Dormand-Prince, Tsitouras) and tiny dropped the last time row before the range end (RANGE flags, time_step + dist_step, e.g. 3.3 s of 0.3 before the 1500 m row): the filter emitted the range rows of a step before its time rows, a RANGE row resets the time clock (time_of_last_record = row time), so a wide step holding both lost the time row; rk4/euler/verlet have small steps. Fix: emit the time rows due before a range row first (traj_filter.cpp handle_step; tiny engine.h on_interval). NOTE: Python TrajectoryDataFilter.record_step has the same order (range loop then time loop) -> same drop for a wide step (scipy) and in rare rk4 cases; the Python reference needs the same change to stay at parity.

C26b  Python part of C26: TrajectoryDataFilter.record_step (and scipy row generation) has the same range-before-time ordering; fix in progress (agent), local commit pending.
C27   RESOLVED (driver rejects lofted=True explicitly with NotImplementedError; tiny remains low-zero only by design). Was: tiny ignored `lofted` and returned the low angle.
C28   CLOSED 2026-11-27 (closed earlier, marker was stale; mitigation recorded below, no recurrence recorded) cause of the 6 h hang of CI job 'test (python+euler)' (coverage workflow, serial pytest --cov) at fbdf4b7 unknown, not reproducible locally; the log ends before test_downhill_flight_bound.py. Mitigation done (tests/time_bound.py repeating itimer + faulthandler kill); watch for recurrence.
C29   CLOSED 2026-11-27 at repin: test_unchanged_results passes on cython+rkck. Was: tests/test_zero_downhill.py::test_unchanged_results fails on local cython+rkck (old-pin build); not checked whether CI's old pin has it too. Re-check after repin.
C30   RESOLVED by documentation: tiny float32 row times are rounded and its schedule accumulates time in float32 (drift up to ~1e-4 s on 6000 m / dt 0.01); tiny schedule not changed; test tolerance abs=5e-5 for float32 (tests/test_time_step_exact.py); README note in tiny_bclibc (submodule bclibc, not edited here).
C31   CLOSED 2026-11-27 (see the RESOLVED C31 analysis entry below: no new cause) was: Pyodide cibuildwheel job log never read; unknown whether its failure has the same causes as the other wheel jobs.
C32   RESOLVED vacuum with an inconsistent raw ShotProps (p0=0 but density_ratio != 0 within 30 ft) not covered (review leftover).
C33   NOTED (user decision: compile-time WARNING only, GCC/Clang `_Pragma("GCC warning")` in both headers, ctest fast_math_warns; consumer owns the flag; no helper, no behaviour change; helper approach investigated: see scratchpad/fastmath) `-ffast-math` vs the tiny finite-state check.
C34   RESOLVED (Windows unverified) parallel POST_BUILD DLL copy race on Windows (review leftover).
C35   CLOSED 2026-11-27 (closed earlier, marker was stale; see docs_todo item (d): wheel CI applies "not slow" to all engines, e70987e) was: slow-test policy: other slow pure-Python tests (56 s, 46 s, 39 s locally) are not marked slow; CI job python+rk4 takes ~34 min; decide after the jobs are green.
C36   RESOLVED (scipy max_angle_deg compared with abs 0.05 deg; test-only) scipy_engine tests/test_zero_downhill.py::test_unchanged_results key ('max_angle_deg', 0.0, 0): max-range angle drifts (36.3534 vs recorded 36.3612, ~8e-3 deg) on CI CPU while max_range_m stays within 1e-6 (flat optimum, Brent). Decision pending: absolute tolerance for max_angle_deg (0.02 or 0.05 deg) vs re-run.
C31   RESOLVED (analysis only): mobile/wheel failures = test_gravity_validation (fixed by 41608fa) + C26 row-count (repin); no new cause, no hangs.
C26b  RESOLVED in py (83f21de pushed): TrajectoryDataFilter.record_step emits time rows before range rows; scipy engine already matched.
C18   RESOLVED in Python (72e21f4): ZeroFindingError when |f(returned)| > 0.45*min(|f_low0|,|f_high0|) at the angle-tolerance exits (rule: decisions/c18_rule.md). bclibc part RESOLVED in bclibc-comb (commit eee929d C++ core, c5bad72 tiny): same rule, R=0.45, re-measured with the fixed C++ Ridder on 6 methods (3360 runs): real roots S<=0.0047, false >=1.27; tiny low zeros S<=2.5e-4 (double)/1.8e-3 (float), check never fires there.
C37   RESOLVED 2026-11-27 in BOTH repos: bclibc 485064c core + 8c0b16b tiny; py c320c68 + 0fcd460 + tolerance fixes 09884db/6b46bde; all pushed; CI green incl. macOS scipy dop853 after SciPy height bound 5e-2 m. (Earlier status text follows.) by the exact cant model; Python part ported locally (Shot exact getters/setter, ShotProps.set_aim, solvers' unknown = total elevation E, close-shot shortcut; cant tests needing the solver frame are xfail_until_cant_repin on cythonized engines, see repin_patch/README.txt; not pushed). C++ part RESOLVED locally in bclibc-comb (commits 485064c core, 8c0b16b tiny; not pushed): exact canted model adopted: BCLIBC_BaseEngine::set_aim / tiny_bclibc__set_aim derive Az(E) for every trial elevation E (error_at_distance, range_for_angle, Newton, Ridder, max range), clamp when |sin E/R|>1; cant==0 bit-identical (baseline 74568 values bclibc + 12480 tiny, 0 mismatches). C++ results = Python scratch (rk4: cant10 lofted 300 m 79.86776 deg / az 80.63711, cant45 lofted 44.95579 / 86.81776, low 1000 m cant45 0.72448 / 0.72454). Spec gap found: the very-close-shot shortcut (|D| < 2*max(h,calc_step)) with cant in Python still uses atan2(dy,dx); exact: r=atan2(h cos L, D + h cos c sin L) in the sight plane, E=elevation of that direction (C++ done; Python needs the same). Orig: lofted zero with cant: firing the zero via `fire` ends ~1100 m off in height on rk4 and scipy.


C38   IN PROGRESS (2026-11-27) canted max-range bracket goes above the reachable elevation asin(hypot(sin L, cos L cos c)) (L look angle, c cant): Python _find_max_range and C++ core + tiny mirror; fix in progress by two agents. Cython close-target cant 60 xfail waits for it (repin_patch/README.txt).
C39   exact m/s to ft/s: Python unit table used 3.2808399, bclibc 3.280839895 (exact 1/0.3048 = 3.280839895013123). Python made exact (py d0dfbaf); bclibc untouched (4e-12 off exact); dart-bclibc lib/src/unit.dart:364 still rounded (fix in progress, local branch, not pushed). Other rounded unit entries in py unit.py (MPH 2.23693629, KT 1.94384449, Grain/Gram 15.4323584, Kilogram 15432.3584, Newton 1573.662597, NauticalMile 72913.3858, Bar 750.061683 / hPa, PSI 51.714924102396) are to be made exact in py (user decision, status TODO).
C40   DONE in py 6959497 (2026-11-27) BaseTrajData.interpolate: bclibc 58c3172 (C8b, 2026-11-23) moved C++ to the cubic Hermite of the step, the Python static method stayed 3-point PCHIP. Decision (user): Python follows C++. Cross-check with cython on 448 cases: max relative deviation 2.9e-13. The `method` argument now only selects the fallback in Python (C++ has no `method`). OPEN QUESTION for the user: remove `method='linear'` (public parameter, used by tests and by TrajectoryData.interpolate at trajectory_data.py:1256)? Recommendation: keep.
C41   OPEN (2026-11-27) Euler dense get_at velocity/mach differs from the Hermite row (xfail test_dense_get_at_every_attribute_equals_hermite_row, also in pure Python Euler); root cause being investigated (diagnosis agent running).

ABI v3 decisions 2026-12-03 (see docs_todo.md block of the same name and plan_v3/abi_v3_plan_r3.md): baseline bclibc 57bc92f (Q1=A); parity gate = FIX on 57bc92f, OLD cf13f5e informative with a per-row allowlist keyed by the C-ids above (Q2=A); wrappers strip message decoration (Q3); _test_engine.pyx dropped (Q4); search ops' shot-aim overwrite documented only (Q5). The C-ids FIXED above (C0..C14, C17, C26, C37, C38, C40) are the allowlist rows of the OLD-vs-FIX diff.

## ABI v3 header contract decisions (phase 2 close)
- `BCLIBCFFI_get_tolerances` on a non-adaptive engine returns `BCLIBCFFI_ERR_INVALID_ARGUMENT` (symmetric with `set_tolerances`). Decided by the user.
- `BCLIBCFFI_get_version` stays the `git describe` of the build. The "starts with MAJOR.MINOR.PATCH" guarantee holds once the maintainer tags `v3.0.0`; the tag is created only when the maintainer decides (never by an agent). Until then an untagged build reports the describe of the previous tag, and consumers must not rely on the prefix. The numeric ABI version is `BCLIBCFFI_ABI_VERSION_*`. Decided by the user.

## Orchestration decisions (2026-12-07, user)
- Phase 4 starts without waiting for the phase 3 CI result.
- ctypes base for step P3: `feat/ctypes-package@cbf4c80` (plan 2.2 and decision C7 are written for it); the `claude/cabi-cython-prototype` copy is not the base.
- Phase 7 (py exts on v3) stacks on `test/interpolation-spec` (the spec branch of PR #390), not on origin/master.
- C13b (Coriolis once per step in the embedded RK45 methods and tiny adaptive): a known, long-discussed difference; not changed. Allowlist row for the phase 7 parity gate, no re-recording of the FIX goldens.
- SOVERSION becomes `.so.3` when v2 is removed (phase 5), to match the ABI major.
- Until the maintainer tags `v3.0.0`, wrappers skip the version-prefix check when `get_version` is not numeric. Decided by the user, 2026-12-08.
