# Documentation pass (after all C items are closed) - py-ballisticcalc mkdocs (docs/, mkdocs.yml) + docstrings + bclibc docs

Decision (user, 2026-11-24): C15 stays as is and is documented in the texts; the texts may need a mkdocs review: do it at the end, after all C.

Items to document (each: where + what to say)
- C15  negative target distance in the zero search is not supported: Python and C++ both raise ZeroFindingError (use the look angle to aim backwards). docstrings of zero_angle / find_zero_angle / find_zero_point + docs engines page.
- C12  (when decided) the difference of error texts/units between pure-Python and native engines, or the harmonised text.
- C16  (when decided) integrate_raw_at is a native-engine extra: no pure-Python counterpart; InterceptionError semantics; key list (velocity.y exists only native).
- C3   find_max_range returns 0 ft when the bracket never crosses the line of sight; find_zero_angle/find_zero_point then raise OutOfRangeError with max_range 0 (docstrings already updated in b4e1e33; check docs/).
- C8b  one interpolation convention for step queries: cubic Hermite of the step (positions + velocities at both ends); 3-point PCHIP only as fallback; Euler's apex inaccuracy (first-order step) is a documented property. docs/concepts/engines.md, internals.
- C5   cMaxIterations also limits the maximum-range search (golden section, stop at 1e-6 rad); tiny uses fixed limits.
- C10  vacuum: Vacuum() or Atmo(pressure=Pressure.hPa(0)) or Atmo(pressure=0) = drag-free flight; non-finite integration state is an error (SolverRuntimeError), not a hang. docs/concepts/conditions/atmo.md.
- Atmo/Ammo plain zero values are values (pressure 0 = vacuum, temperature 0, powder_t 0, powder_temp 0), None = default. docs atmo.md, ammo.md.
- C11  integrate(time_step) of the Cython engines is a double (no doc change, changelog only).
- C9/C17/gate/C14/C4  behaviours: lofted bound 89.9 deg; start outside a limit keeps a terminal row; range limit waits for three steps; Ridder fails (ZeroFindingError) instead of accepting an unconverged bracket; failed Newton restores the config.
- tiny_bclibc  README 'Deliberate differences from bclibc' table (already in the bclibc repo): cMaxIterations not read, Ridder tolerance 1e-5, no lofted search, integer error codes, Newton-first entries vs the new Ridder-only entries, cMinimumAltitude/Ridder behaviour, min-velocity edge cases in find_max_range/find_zero_point (undecided).
- bclibc  CHANGELOG/README/header docs already updated per fix; check bclibc_ffi.h wording for dense queries (Hermite).

## Added 2026-11-24
- C7 (decision: accept): pure-Python find_max_range at a near-vertical downhill look (-89.9 deg) takes ~194 s (about 30 probes never cross the line of sight and each flies the 600 s bound); -45 deg ~22 s. Cython/scipy engines are fast (0.77 s / <0.4 s). Ratio python/cython ~100-250x is the usual pure-Python slowness (docs/concepts/benchmarks.md: Trajectory ~144x, Zero ~205x; our run scripts/benchmark.py -w 100 -r 500: ~99x and ~177x). Document as a known slowness of pure-Python engines on near-vertical downhill shots; the tests skip -89.9 on pure-Python engines.
- C6 (done): range limit is decided before altitude/drop/velocity limits in a step (all Python integrators, scipy): no RangeError when the range limit is reached in the same step.

## Wrappers must be tested against the spec (user decision)
When the wrappers are updated (dart, js, wasm, tiny-wasm-py, micropython, ctypes, later Rust), each must run the
conformance suite against the Python spec (tests/EngineProtocol, interpolation spec, zero edge cases, vacuum,
cant/zero, error messages), not just smoke tests: many bugs can hide in the wrappers. Reuse the differential
harness (scratchpad diff_core_py) as the cross-check. Acceptance of a wrapper = spec tests green + differential run clean.

## Drivers for wrappers (user decisions)
- Each non-Python wrapper (js, dart, micropython, wasm, later Rust) needs a Python driver implementing EngineProtocol so the spec tests
  run against it unchanged. js: (1) wasm via a Python wasm runtime as the main driver, (2) a Node subprocess+JSON to cover the real JS layer.
- The tiny ctypes driver (py-ballisticcalc examples/tiny_bclibc_ctypes) must MOVE to the bclibc repo (bclibc owns tiny and its binding;
  py-ballisticcalc then consumes it as a test driver, not as an example). To do after PR #53 is merged: move, fix imports/paths,
  bind BOTH tiny_bclibc_find_zero_angle (Newton first, Ridder fallback) and the Ridder-only entries (see item (a) of 2026-11-27) and keep the conformance run in bclibc CI.

## Order change (user decision, 2026-11-25)
PR #53 (bclibc) and PR #390 (py) are merged ONLY AFTER the wrappers are done (not before the repin). Consequences:
- repin of the py submodule pins a commit of bclibc branch fix/ridder-zero-fixes (not main); if #53 is squash-merged that SHA disappears:
  prefer a merge commit, or re-pin on main after the merge (remind the user before merging).
- ABI v3 and the wrapper work in bclibc continue in the SAME branch fix/ridder-zero-fixes (same PR #53); no new branches.
- Sequence: close C (C37 left, C29 closes at repin) -> repin to branch head + repin_patch -> EngineProtocol additions -> tiny ctypes binding (Newton-first AND Ridder-only entries) and
  driver move into bclibc -> ABI v3 -> wrappers (dart, js, wasm, tiny-wasm-py, micropython) with Python drivers + spec tests -> docs -> user merges #53 and #390.

## Added 2026-11-27
(a) tiny ctypes driver must bind BOTH tiny_bclibc_find_zero_angle (Newton first, Ridder fallback; Ridder is slow on microcontrollers, so Newton first is the design) and tiny_bclibc_find_zero_angle_ridder / tiny_bclibc_find_zero_point_ridder (Ridder-only; used for lofted checks). The earlier note "Ridder-only tiny" was wrong (fixed in the two sentences above).
(b) Exact cant model (C37): document the model, the reachable limit asin(R), the clamp in set_aim, the ValueError in the setter, and the magnitudes of the behaviour changes. Max-range bracket above the reachable elevation: C38.
(c) BaseTrajData.interpolate convention change (C40): cubic Hermite of the step like C++ (3-point PCHIP only as fallback; `method` selects the fallback only). Example: velocity 15 instead of 0.
(d) Wheel CI test step: "not slow" now applied to all engines (e70987e), wheel job 6 h -> ~40 min; CIBW_RUN_SLOW=1 is the opt-in; slow tests run in the test (cython+...) jobs.
(e) Exact m/s-ft/s constant (C39): 1/0.3048 = 3.280839895013123 (py d0dfbaf; bclibc 3.280839895 is 4e-12 off, untouched; dart unit.dart:364 pending). List of other rounded units to make exact: MPH 2.23693629, KT 1.94384449, Grain/Gram 15.4323584, Kilogram 15432.3584, Newton 1573.662597, NauticalMile 72913.3858, Bar 750.061683 / hPa, PSI 51.714924102396. Document in the units page and changelog.
(f) ABI v3 plan: audit result in plan_v3/gap_audit.md. User decision: ABI v3 work comes LATER. 5 open questions to answer then: baseline 8c0b16b; parity gate FIX vs OLD; message prefix stripping in ABI vs wrappers; _test_engine.pyx harness; aim overwrite by search ops. Plan sections to refresh: X5 (already fixed in v2), Hermite convention, parity oracles, ZeroFindingError message, check_gravity, vacuum/non-finite, tiny line refs, set_aim/aim_elevation not reset by set_shot (document in descriptor docs), -ffast-math note.
(g) Stop-hook false alarm explained and RESOLVED: bclibc-comb remote.origin.fetch now tracks all heads (set on 2026-11-27 by the orchestrator).

## ABI v3 decisions 2026-12-03 (orchestrator, under the user's delegation; details in plan_v3/abi_v3_plan_r3.md and plan_v3/abi_v3_roadmap.md)
Resolves item (f) of 2026-11-27 (the five open questions of plan_v3/gap_audit.md section 6):
- Q1 = A: baseline for goldens, parity and spike is bclibc 57bc92fbde7d49a4560709b53434de3dcd230a94 (fix/ridder-zero-fixes HEAD at that time); re-record at the implementation start if the branch moved; v3 commits are stacked in the same branch / PR #53 (order change of 2026-11-25 stays).
- Q2 = A: parity gate is FIX on 57bc92f (cant==0 bit-identical, other diffs only per-row justified); OLD cf13f5e is an informative diff with a per-row allowlist citing C1..C42 (c_register.md). Benchmark gate: FIX vs v3 on the same core.
- Q3 = wrappers strip: the ABI returns the core message verbatim; each wrapper strips "Value error (" / "Runtime error (" (pbc-c8b strip_core_decoration rule).
- Q4 = drop _test_engine.pyx (CythonEngineTestHarness); test_python_parity.py and test_memory_leak.py re-expressed through stateless helpers and the public engine API; per-Mach C_d and atmosphere density checks move to bclibc C++ tests; symbol count stays 45. Consequence: _test_helpers.pyx shrinks to make_base_traj_data (same _this.shot dependency; confirm).
- Q5 = document only: search ops overwrite the engine's shot aim (barrel_elevation, plus barrel_azimuth with a cant), as C++; no save/restore in the ABI.

## Added (user decision)
After all stages are finished, py-ballisticcalc needs a full pass over every outdated document (docs/, README, CHANGELOG, docstrings, stubs, EngineProtocol docs, exts/ctypes/tiny READMEs, submodule pin notes), then mkdocs build. See after_abi_v3.md section 3.
