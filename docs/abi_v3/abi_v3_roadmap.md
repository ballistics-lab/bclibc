# ABI v3 implementation roadmap (extracted from `abi_v3_plan_r3.md`, 2026-12-03)

Baseline: bclibc `57bc92fbde7d49a4560709b53434de3dcd230a94` (`fix/ridder-zero-fixes`, PR #53). Re-record every baseline in phase 0 if the branch has moved.
Work stays in that branch (user decision 2026-11-25); the ABI diff is the range `57bc92f..HEAD`. Plan sections in brackets. Agents never push.

**Standing gates (apply to every phase from 2 on, called G-set):**
- **G-bit**: for `cant == 0`, the old-API outputs are bit-identical to 57bc92f (before/after libraries, same C baseline driver, text dumps diffed; plan 8 (g)). Applies while v2 symbols exist (phases 2 to 4).
- **G-parity**: v3 vs the FIX baseline (old exts architecture on 57bc92f): zero diffs except per-row justified ones; OLD cf13f5e is informative only, with a C-id allowlist (4.2).
- **G-bench**: old-vs-new within noise: median(v3) <= median(FIX) + max(A/A spread, 1 %), 6 methods, "Trajectory" and "Zero at 2000 m", 2000 repeats (3).
- **G-ctest**: full ctest green; ASan + UBSan green; Windows `bclibc_ffi.dll` copy target and `BCLIBC_FFI_EXPORT` rules honoured for new tests (4.3).
- **G-tiny**: tiny ctest (double and float, `tiny-single`) unchanged and green, except the TB1 case of phase 5b.

## Phase 0. Baselines (no code in bclibc or py)
- Goal: freeze every number the later gates compare against.
- Do: record the FIX goldens at 57bc92f (step table, X6 golden, records for 6 methods, cant == 0 baseline dump with `c37cpp/baseline.cpp`); benchmark baselines (FIX, FIX again as A/A, OLD cf13f5e as information) on a pinned core; rebuild the py FIX venv (the old pbc-c8b exts built against 57bc92f; the old `pbc-fix2` is on 409672c and is stale); record the OLD-vs-FIX allowlist rows with their C-ids.
- Files: scratchpad `baselines/`, `exts/tests/data/` candidates (not committed yet), a fresh clone/worktree of the branch.
- Gate: baselines reproduce twice (A/A self-check, no flaky case, 4.4); recorded SHA printed in the report.
- Tests: the existing py spec on the FIX venv (pass/skip table recorded). Agent: implementer, medium (mostly scripting and waiting).
- Risk: **low** (read-only); the only trap is a moved branch (re-record) and a noisy machine (A/A spread decides).

## Phase 1. Spike: cost of the per-call `set_shot` (3)
- Goal: prove, before the header is frozen, that create/set_config/set_shot/records conversion cost nothing measurable against old `_init_trajectory`.
- Do: throw-away `bclibc_ffi_v3_spike.cpp` (~300 lines) in a scratch clone plus a copy of the cabi Cython wrapper holding `BCLIBCFFI_Engine *`; scenarios S-gate, S-short, S-dense, S-raw, S-create, S-reuse. Nothing is committed.
- Gate: exit criteria of section 3: SPIKE <= FIX + max(A/A spread, 1 %) on every scenario/method; no Python interaction in `_init_trajectory` beyond old's (`cython -a`). If it fails: profile and choose a remedy (inline `toC`, or a `set_shot` cache needing a maintainer exception to R3) **before phase 2**.
- Agent: implementer, large (2 days). Risk: **medium**: the only item that can force a header change (R2); the cost is cheap now and expensive after consumers pin (R1).

## Phase 2. Header, types, enums, structs, layout tests (BC2)
- Goal: the v3 header with enums as `int32_t` values, hand-padded structs, `get_layout` plus macro, `_Static_assert` TU; v2 declarations still present.
- Files: `include/bclibc/ffi/bclibc_ffi_v3.h` (the v3 header, next to the v2 header while both exist: the type names collide; phase 5 folds it into `bclibc_ffi.h`), `src/ffi/bclibc_ffi_v3.cpp` (the layout table, written as `sizeof`/`offsetof` expressions; no generator), `tests/test_ffi_layout.c` (C99 `-Wall -Wextra -pedantic`), enum value checks.
- Gate: G-bit (header only, no behaviour), `test_ffi_layout.c`, G-ctest, G-tiny. Header text carries the decided notes: verbatim messages (audit Q3), aim clobbering (audit Q5), finite-math note, default gravity text.
- Tests first: a test-writer agent writes `test_ffi_layout.c` and the oracle skeleton before the implementer. Agent: implementer, medium; independent reviewer on the header against plan 1.
- Risk: **medium**: the header is the contract of six consumers; a late change repeats a regenerate/rebuild/retest in each (R1). Mitigated by the phase 1 result and a reviewer who re-derives 1.9 from the old sources.
- **Freeze point:** the header is frozen only after phase 1 passed and the orchestrator has told the user. No push.
- **Freeze definition (phase 2 review 2):** header *content* is frozen at the end of phase 2; the *symbol binding* (the four names `get_layout`, `base_traj_interpolate`, `interpolate_2pt`, `interpolate_trajectory_data`, which carry a `BCLIBCFFI_v3_` prefix while v2 exists) is frozen at the end of phase 5, when v3 is folded into `bclibc_ffi.h`. No consumer may bind before that; consumers start in phase 7. Versioning: `BCLIBCFFI_ABI_VERSION_*` = 3.0.0, `get_version` starts with `MAJOR.MINOR.PATCH`; structs never grow (new functions or new structs; new enum values and status codes may be added; a layout change is a major bump).

## Phase 3. Engine lifecycle, state, operations in the ffi layer (BC3, BC4)
- Goal: `create/destroy/set_method/set_config/set_shot/set_tolerances/getters/step_stats/trajectory_data_from_base` and the 12 operations, each a one-to-one call of the core method, with the interception payload, `has_point`, and X5 pinned.
- Files: `src/ffi/bclibc_ffi.cpp` (reusing `initEngineFromShot`, `toC`, `setEngineError`), `tests/test_ffi_engine.cpp`, `tests/test_ffi_errors.cpp`.
- Phase 2 review 2 tasks for this phase: `engine_create` value-initialises `integration_step_count` (the core `engine.hpp` member has no initializer, so a fresh engine would report garbage from `get_step_stats`; test: a new engine reads 0); `engine_get_tolerances` on a fixed method or NONE returns `ERR_INVALID_ARGUMENT`; `get_version` must start with the ABI `MAJOR.MINOR.PATCH` (3.0.0): the v2 string is a git describe (`2.2.1-67-g...`), so this is a phase 3/5 task (tag `v3.0.0` or derive the string from `BCLIBCFFI_ABI_VERSION_*`), v2 is not changed.
- Phase 2 review items for this phase: `set_shot` validates the shot before the core (drag_table_size < 2, NULL mach_data/cd_data, wind_count < 0, NULL winds with wind_count > 0 give `BCLIBCFFI_ERR_INVALID_ARGUMENT`; core base_types.cpp:532-533 and :524 are UB/silent otherwise) with a test per case; `static_assert`s tying every enum constant of the header to the core enum (BaseTrajInterpKey, TrajectoryInterpKey, methods, TerminationReason, TrajFlag); `engine_range_for_angle` is `range_for_angle_checked`; wasm bare build: a phase 3 task (decide and build the bare target on v3; the wasm build is not changed before).
- Status after the phase 3 review fixes: the wasm bare build does **not** include the v3 translation unit yet (`wasm-bare.yml` still builds the v2 unit only); the "wasm bare build" item above is therefore **still open** and moves with the phase 5 gate (toolchain not available in this environment, not verified). The core Error -> status mapping lives in the internal, non-installed `src/ffi/bclibc_ffi_v3_detail.hpp` (namespace `bclibcffi::detail`) so that `test_ffi_errors.cpp` calls the real mapping.
- Gate: oracle test **bit-equal** to the hand-written C++ path for all operations and 6 methods (results, errors, payloads, `integration_step_count`), including the documented aim clobbering (Q5) and verbatim messages (Q3); the new core-behaviour cases (gravity, vacuum, cant, C38, C18, ZeroFinding text); G-bit on the still-present v2 API; G-ctest.
- Agent: implementer, large (4-5 days; one implementer, because all PRs touch the same two files); test-writer one step ahead; reviewer per step.
- Risk: **medium**: bit equality is checkable but wide (12 ops x 6 methods x cant); the hazards are error-path and payload ownership, and the engine-owned records buffer lifetime.

## Phase 4. Dense TrajSeq, span functions, stateless helpers (BC1 + start of BC5)
- Goal: `traj_seq_*`, span free functions (X6: no dense copy), stateless helpers with the new codes.
- Core change (class c, no behaviour change): move the bodies of `get_at`, `get_at_slant_height`, `interpolate_at`, `try_get_exact` into free functions that call the **Hermite** path (PCHIP only as fallback); add `BaseTrajSeq::data()`.
- Phase 4 gate additions (phase 3 review): (1) the dense argument of `engine_integrate` has no test in phase 3 (a mutant that drops `dense` survives): phase 4 must add one that integrates with a `TrajSeq`, compares its stream bit for bit with the core's `integrate_filtered(..., &dense)` for all 6 methods, checks that a second integrate APPENDS, and that a failing integrate may leave a partial stream (the header says so). (2) No template instantiation over a type whose name exists in both the v2 and the v3 header (`BCLIBCFFI_BaseTrajData`, `BCLIBCFFI_TrajectoryData`, `BCLIBCFFI_Error`, ...) in the v2 or the v3 translation unit before phase 5, e.g. no `std::vector<BCLIBCFFI_BaseTrajData>`: the two types have different layouts, the instantiations have the same mangled name and the linker would keep one of them (see the symbol-disjointness check of phase 6).
- Gate: a `BCLIBC_FFI_PARSE_ONLY` header test (the v3 header parses with the macro defined, from C and C++); free functions bit-equal to the members at the same commit; golden recorded at 57bc92f bit-equal; Hermite cases (inside a step, at a step end, no bracketing step); the existing ctest set; `check_no_exceptions.sh`; G-bit; G-ctest.
- Agent: implementer, medium. Risk: **medium**: moving the pre-58c3172 3-point body would silently change results; the bit test against the members is the guard.

## Phase 5. Remove v2 symbols and the ShotProps family (rest of BC5); 5b tiny TB1
- Goal: delete every v2 function and struct, `ERR_GENERIC`, the ShotProps family; symbol count exactly 45; rewrite `wasm_parity`; fold `test_ffi_adaptive`, `test_ffi_fixed_stats`, `test_zero_limits` into v3 tests.
- `get_version` stays the git describe of the build; the `v3.0.0` tag is created by the maintainer when he decides (decisions/c_register.md); the prefix guarantee in the header holds from that tag on.
- SOVERSION stays `.so.2` until this phase (v2 removed), then it is bumped. The six shared scalar functions (`get_version`, `get_correction`, `calculate_energy`, `calculate_ogw`, `hermite`, `interpolate_3pt`) are defined in the v2 `bclibc_ffi.cpp` and must move to the v3 unit; the four colliders (`get_layout`, `base_traj_interpolate`, `interpolate_2pt`, `interpolate_trajectory_data`) are defined with their final names and the `BCLIBCFFI_V3_COEXIST` macros go; bindings generated from the prefixed names are regenerated.
- Gate: `grep ERR_GENERIC src include` empty; projection check (every core result/error member read by the FFI); full ctest + sanitizers; `wasm-bare.yml` [toolchain not available here: not verified]. G-bit no longer applies (old API gone): from here the proof is G-parity through the oracle and phase 7.
- 5b (tiny, only the spec-needed behaviour fix): TB1 makes `tiny_bclibc_find_zero_point` and `_ridder` fail on the fast paths. Gate: tiny `test_identity` normal, float and ASan; otherwise G-tiny unchanged.
- Agent: implementer, medium; reviewer. Risk: **high** for the outward effect: removal is breaking for all consumers and is the point of no return for the v2 API in this branch; technically low once phases 3-4 pass.

## Phase 6. C ABI tests, Windows/MSVC portability
- Goal: the ABI usable from a pure C99 consumer and from MSVC; leak checks.
- Do: a compile-fail test for the v2/v3 `#error` include-order guards (both orders); `test_ffi_layout.c` on all CI targets (x86_64, aarch64, Windows, win-arm); `BCLIBC_FFI_EXPORT` and `bclibc_ffi_dll_for_tests` list updated; ctest TIMEOUT headroom; valgrind step for `test_ffi_engine`; create/destroy leak loops under ASan/LSan; the two C++ tests that took over the harness assertions (per-Mach C_d, atmosphere density, `mach_len == curve_len + 1`).
- Do (phase 3 review): a CI check that the weak (inline / template) `BCLIBCFFI_*` symbols of the v2 and the v3 object files are **disjoint**: `nm -C --defined-only` of both objects built with `-fno-lto`, keep the weak entries (`W`, `V`, `u`) whose demangled name contains `BCLIBCFFI_`, `comm -12` of the two sorted lists must be empty. The `-fno-lto` on `bclibc_ffi_v3.cpp` only hides the ODR violation of the same-named types from the LTO type merger; it does not remove it: an instantiation over a same-named type in both TUs (for instance `std::vector<BCLIBCFFI_BaseTrajData>` in phase 4) is emitted as a weak symbol with the same mangled name in both objects, the linker keeps one, and the other TU runs with the wrong layout. Today the two lists are disjoint (v2: 0 entries, v3: `bclibcffi::detail::begin_failure` and `fail_core`, which v2 has no counterpart of). Until phase 5 removes v2, no template over a colliding type may be instantiated in either unit.
- Gate: G-ctest on every runner of `pr-check.yml`; layout offsets equal on all targets. Windows result is only visible on CI: **not verifiable locally**.
- Agent: test-writer + implementer, medium. Risk: **medium**: Windows/ARM cannot be run here; DLL-copy races and the 90 min job timeout (R10).

## Phase 7. py Cython exts wrapper on v3 (P2; the first consumer)
- Status of the user's "wrappers after ABI v3": the **cython exts wrapper is part of ABI v3 validation**: it is the old-vs-new gate (G-parity, G-bench) and the only consumer that proves the ABI; it is done in this roadmap. What comes **after** ABI v3 (user decision) is dart, js, ctypes, tiny-wasm-py, micropython; none of them is started here.
- Goal: rewrite `CythonizedBaseIntegrationEngine` and the adaptive/fixed subclasses on `BCLIBCFFI_Engine *`, `CythonizedBaseTrajSeq` on `BCLIBCFFI_TrajSeq *`; per-call `set_config` + `set_shot`; wrapper-side message strip, has_point raise, `err.raw_data/full_data` for interception.
- Files: `py_ballisticcalc.exts/` (`base_engine.pyx`, `engines.pyx`, `traj_data.pyx`, `bind.pyx`, `exceptions.pxd`, pxd files, `setup.py`: remove `_test_engine`, shrink `_test_helpers`), tests of plan 4.2 (rewritten `test_python_parity.py`, `test_memory_leak.py`), goldens in `exts/tests/data/`, py submodule pin.
- Gate (all must pass before phase 8): spec `--engine` for all 6 `cython+*`; **G-parity** vs the FIX goldens (cant == 0 bit-identical where the old API result is comparable; per-row justified otherwise); **G-bench** old-vs-new within noise (2000 repeats) plus S-short/S-dense informative; ASan and leak scripts in a separate venv; stubtest; annotation gate; diff harness (deterministic, 4.4) clean except the allowlist.
- Agent: implementer, large (4-6 days) + test-writer + independent reviewer. Risk: **high**: the speed gate (R2), the 25000-call memory tests, and the py base branch is open (PR #390 line vs `origin/master`, plan 10 item 3: ask the user first).

## Phase 8. CI changes
- Phase 3 review: the weak-symbol disjointness check of phase 6 (v2 object vs v3 object, `-fno-lto`) runs on every PR as a step of the Linux job, and is removed with the v2 unit in phase 5; the wasm bare job gets the v3 unit as soon as it is in the target (open since phase 3).
- Goal: gates run on every PR; a cross-target CI job (wasm32, ARM32/i386 or an equivalent size check, MSVC x86) that builds the layout test, since `BCLIBCFFI_Shot` is 176/168/164 bytes by target. bclibc: projection check, no-GENERIC grep, layout freshness, valgrind step, ctest TIMEOUTs, v3 tests in the Windows dll list. py: path filters (`"bclibc"` for the gitlink in exts/tiny/coverage workflows), wheel cache key including the bclibc SHA, generated-bindings stamp test, guard-table keys (S6).
- Gate: CI green on the PR branches (about 40 min for py wheels, 45-65 min for bclibc sanitizers [from the task statement]); tiny jobs unaffected.
- Agent: implementer, small-medium. Risk: **medium**: long CI cycles; only outward-facing once pushed.

## Phase 9. Docs
- Goal: ABI header docs (lifetime, thread safety, aim clobbering, verbatim messages, finite-math, default gravity), CHANGELOG `[3.0.0]` (unreleased, no tag), README/ABI docs, version in `bclibc.json`/CMake, mkdocs notes of `decisions/docs_todo.md`, the per-wrapper strip rule.
- Gate: reviewer checks docs against plan 1.7-1.8; links; no tag. Agent: docs agent, small. Risk: **low**.

## What is irreversible or outward-facing (ask the user "пуш" first)
1. Any `git push` of `fix/ridder-zero-fixes` (it is PR #53: reviewers and CI see it); a force-push; creating or moving a tag (including `v3.0.0`); merging #53 or #390 (the user merges, only after the wrappers).
2. Repinning the py submodule (pbc-c8b, PR #390) or any other consumer to a new bclibc SHA: pushes a pin that must stay reachable (a squash merge of #53 would orphan the SHA; prefer a merge commit or repin after the merge, as `docs_todo.md` says).
3. Freezing the header (end of phase 2) and removing v2 (phase 5): consumers depend on both; ask before starting phase 7.
4. Changes to the shared PR #53 description or CI files visible to the reviewers.
Local commits on the working branch are reversible and may be made by an implementer only if the orchestrator asks for them.

## Order summary
0 baselines -> 1 spike (stop if it fails) -> 2 header -> 3 engine + ops -> 4 dense + helpers -> 5 remove v2 (+5b TB1) -> 6 C tests + portability -> 7 py exts (gate) -> 8 CI -> 9 docs. Estimate (plan 5.4): bclibc phases about 8-11 agent-days, py exts about 7-10, plus about 30 % reviews. After phase 9, and not before: dart, js, ctypes, tiny-wasm-py, micropython.
