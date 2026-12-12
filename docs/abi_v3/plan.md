# bclibc ABI v3.0.0: plan, revision 3 (engine descriptor that mirrors the C++ exts)

Planning only. Nothing was changed, committed or pushed in any repository.

**Revision 3 (2026-12-03).** The five audit decisions are resolved by the orchestrator under the user's delegation ("do it right, I am tired of fixing discrepancies") and propagated; every edit is marked `[r3]`; the changelog is section 10. The ABI design, the symbol count (45) and the struct layout are unchanged. The baseline is bclibc `57bc92fbde7d49a4560709b53434de3dcd230a94` (branch `fix/ridder-zero-fixes` HEAD when r3 was written; **re-record goldens, benchmarks and the FIX venv at the implementation start if the branch has moved**). r3 also finds three inconsistencies that the decisions expose (section 10, "Found while propagating").

## Revision 2 summary (r2 against r1)

r1 (`abi_v3_plan.md`, 1001 lines) was written against bclibc `origin/main` 409672c. r2 is r1 brought up to the current core: bclibc
`fix/ridder-zero-fixes` HEAD **57bc92f** (worktree `/home/user/bclibc-comb`), using `plan_v3/gap_audit.md` (audited at 8c0b16b) plus the five
commits 8c0b16b..57bc92f and the py-ballisticcalc commits 21191d8..1b4e21f. Labels as r1; every `[V57]` mark means "re-derived by grep or reading
the source at bclibc 57bc92f in this revision"; `[NV]` means a line reference that could not be re-derived. Line references without a mark are r1's
and refer to 409672c.

**The ABI design is unchanged.** No decision of r1 was reopened. The C ABI header of the core did not change in a way that matters (v2 still
has 50 exported functions; the v3 count of 45 is still right). Every r2 change is a correction, a behaviour note for the descriptor docs, a
test or CI addition, or a pending decision.

**Sections touched (r2 marks `[r2]` at the edit):** header (paths, binding decisions), 1.1 (finite-math note), 1.3 (status rows, GENERIC site
lines), 1.4 (Shot rows, line refs, aim and cant note), 1.5 (set_config, integrate, new 1.5.1 behaviour notes, the X6 refactor, new 1.5.2 operation
coverage), 1.7 (message ownership and decoration), 1.8 (line refs), 2.1 (harness, decoration), 2.2 to 2.4 (decoration cross-reference), 2.5 (TB1 line refs and
a new gap), 2.6 (tiny entry choice), 3 (baseline), 4.2 (goldens, parity gate), 4.3 (X5, X6, new cases, CMake rules), 5.1 (base, BC1 gate), 5.2 (pin),
6 (decision numbering), 7 (not verified), **new section 8 "Changes since the audit"**, **new section 9 "Changelog of the r2 edits"**.

**Decisions [r3].** The five audit questions (named "audit Q1..Q5"; this `Qn` is not r1 section 6's Qn) are all **resolved** in r3. The pending-decision markers of r2 are replaced by
`[DECIDED: Qn = X, 2026-12-03, by the orchestrator under the user's delegation]` at each place. Nothing below the header waits for a decision any more.

| Id | Question | Decision [r3] | One-line rationale | What changed |
|---|---|---|---|---|
| Q1 | Baseline for goldens and parity | **A**: bclibc `57bc92f` (HEAD of `fix/ridder-zero-fixes`; re-record at the implementation start if the branch moved) | The Python spec and the py exts repo already assume C37/C38/C18/Hermite/exact constants; a 409672c baseline would make every v3 test fail on behaviour the core no longer has | 5.1 (work on the same branch/PR #53), 5.2 pin, 3 spike clone, X6 golden (4.3), FIX venv and Q13 |
| Q2 | Parity gate | **FIX on 57bc92f** is the gate; OLD cf13f5e is an informative diff with a per-row allowlist (C1..C42, `decisions/c_register.md`) | A v3 build on 57bc92f cannot reproduce OLD (step counts, values); a gate that needs an allowlist as large as the fixes is not a gate | 4.2 goldens, `test_native_parity`, 4.4 allowlist, benchmark gate wording (3, Q13) |
| Q3 | Message decoration | **Wrappers strip**; the ABI returns the core `what()` verbatim | One rule, in each wrapper (Cython already has it); the ABI stays a mirror and the oracle stays bit-for-bit | 1.7, 4.3 `test_ffi_errors`, wrapper error bullets of 2.1-2.4 |
| Q4 | `_test_engine.pyx` harness | **Drop it**; its two users are re-expressed through stateless helpers and the public engine API (4.2); symbol count stays **45** | The opaque descriptor removes `_this.shot`; accessors would be ABI surface for all of v3.x | 2.1 module list and `setup.py`, 4.2 (assertion-by-assertion list) |
| Q5 | Search ops overwrite the shot aim | **Document only** (as C++); no save/restore in the ABI | The ABI mirrors the C++ methods; the wrapper's per-call `set_config` + `set_shot` makes the overwrite invisible | 1.5.1, the cant case in 4.3, BC4 oracle text |

**Decision records [r3].**
- [DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation]. Baseline `57bc92fbde7d49a4560709b53434de3dcd230a94` (`fix/ridder-zero-fixes` HEAD at the time of writing; re-record the X6 golden, the FIX venv, the step table and the benchmarks at the implementation start if the branch has moved). The Python spec in pbc-c8b already asserts C37, C38, C18, the Hermite convention and the exact constants, so a v3 built on 409672c could not pass it; goldens recorded there would be stale by design. Staying put would also leave the X5 fix and the tiny Ridder entries out and make a later merge conflict with every v3 commit. The user's earlier decision (2026-11-25) keeps the work in the same branch and PR #53, so the v3 commits are stacked on 57bc92f rather than branched from a merged main.
- [DECIDED: audit Q2 = A (gate = FIX on 57bc92f), 2026-12-03, by the orchestrator under the user's delegation]. The v3 build runs on the same core as the FIX build, so "old exts vs v3" isolates the ABI and the wrapper; with `cant == 0` the old-API output must be bit-identical and every other difference needs a justified row. OLD cf13f5e cannot be matched on 57bc92f (step counts and values moved by the intended fixes C1..C42), so it is kept as an informative diff whose allowlist rows cite the C-ids of `decisions/c_register.md`; an allowlist the size of the fix list is not a pass/fail gate.
- [DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation]. The core's "Value error (" / "Runtime error (" decoration is removed by each wrapper with the rule pbc-c8b already has (`strip_core_decoration`); the ABI returns `what()` verbatim. This keeps the ABI a mirror of the core (no prefix knowledge in C++, bit-for-bit oracle compare, a new core prefix cannot leak silently through ABI code) and costs one small rule and one test per wrapper. Layout and codes are the same under either option.
- [DECIDED: audit Q4 = drop the harness, 2026-12-03, by the orchestrator under the user's delegation]. `_test_engine.pyx` reads `_this.shot.*`, which the opaque descriptor removes; test-only accessors would be ABI surface for the life of v3.x and keeping the harness would put the core back into the wheel. Its two users are re-expressed through the stateless helpers and the public engine API (4.2); two assertion families that only the core can see (per-Mach C_d, atmosphere density) move to bclibc C++ tests. The symbol count stays 45.
- [DECIDED: audit Q5 = document only, 2026-12-03, by the orchestrator under the user's delegation]. Search operations overwrite the engine's shot aim (`barrel_elevation`, and `barrel_azimuth` with a cant), as in C++; an integrate after a search without a fresh `set_shot` uses the clobbered aim. The wrapper's per-call `set_config + set_shot` makes this invisible, and a save/restore would cost a `BCLIBC_Shot` copy per search and break the one-to-one mirror of the C++ methods. The oracle test asserts the documented clobbering.

**New facts that the plan now carries (section 8):** exact constants (gravity, metre-to-foot, py unit factors), the C38 max-range bracket clip,
the pinned `find_max_range` bracket semantics, the 8-method `EngineProtocol` and its mapping to the v3 symbols (section 1.5.2), the Hermite-step
convention for every step query, the tiny single-precision job and entry points, and the CI facts for the new v3 tests.

**A gap found while mapping the eight operations** (see 1.5.2 and 2.5): TB1 must cover not only `tiny_bclibc_find_zero_point` but also
`tiny_bclibc_find_zero_point_ridder`, because both entries re-integrate after a fast path. r1 named only the first.

**Labels**
- **[V]**: I re-verified it in this session, by opening the file or line or by running a read-only command.
- **[A]**: taken from `audit/abi_parity_audit.md` without re-opening it.
- **[INF]**: my inference.
- **[NC]**: not checked, or cannot be checked here.

**Paths**
- `BC` = bclibc at `origin/main` 409672c (r1 base). [r2] The current core is `fix/ridder-zero-fixes` 57bc92f (`BC57`). My copies of the header, FFI and core in
  `plan_v3/{hdr.h,ffi.cpp,engine.cpp,tiny_engine.h}` are **409672c copies and are stale** (engine.cpp, ffi.cpp, tiny_engine.h changed; hdr.h only in
  comments); line references marked `[V57]` were re-derived against the worktree at 57bc92f. Which of the two is the base of the v3 branches is
  [DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation] [r3]: 57bc92f, see 5.1.
- `OLD` = `origin/master:py_ballisticcalc.exts/py_ballisticcalc_exts/` (the reference).
- `CABI` = `origin/claude/cabi-cython-prototype` (67fc21c).
- `PB` = `/home/user/py-ballisticcalc`. The local clone is **shallow** (`git rev-parse --is-shallow-repository` = true, so `merge-base master cabi` finds none) [V].

**Binding decisions of the maintainer, which this plan implements and does not reopen**
- Breaking change; the release is v3.0.0; the tag is the ABI version.
- `has_point` is a member of `ZeroPointResult`.
- The interception payload lives inside `BCLIBCFFI_Error`.
- `calc_step` is a member of `BCLIBCFFI_Shot`.
- The ABI is an opaque engine descriptor that mirrors `BCLIBC_BaseEngine`, guarded by the old-vs-new benchmark gate.
- tiny gets only the behaviour fixes the spec needs.
- These are bugs to fix: X5 (errors propagate), X6 (no dense copy), X8 (no needless mallocs), X10 (GENERIC removed). The ShotProps family is removed.
  - [r2] X5 is **already fixed in the v2 FFI** on the current core (`integrate_shot` / `integrate_adaptive_shot` return the core status and null the
    out-parameters first, commits 9fc986a and 1c9abba; `opRangeForAngle` returns the error). v3 keeps that behaviour and a test pins it; X5 is no
    longer "a bug to fix" on a base >= 8c0b16b. On the r1 base 409672c it is still open.

---------------------------------------------------------------------------------------------------------------------------
## 0. Summary

- **What v3 is.** v3 replaces about 50 stateless `*_shot` / `*_adaptive_shot` / `*_lofted_*` / ShotProps functions with:
  - one opaque `BCLIBCFFI_Engine` (a heap object holding a `BCLIBC_BaseEngine` and, for an adaptive method, its integrator);
  - one opaque `BCLIBCFFI_TrajSeq` (holding a `BCLIBC_BaseTrajSeq`);
  - stateless helpers.
- **Each engine operation is the C++ method of the same name.** It takes the same arguments: the two constants are passed per call, as the old exts did.
- **A wrapper does what old exts `_init_trajectory` did, then calls the method.** Per call it runs `set_config(...)` and `set_shot(...)` (calc_step included), so parity holds by construction. [r2] "By construction" means parity with the same core: the
  ABI path equals the hand-written C++ oracle path on the same bclibc commit. Parity with the OLD exts (cf13f5e) holds only on the OLD core and is not reachable on
  57bc92f for step counts and some values (section 4.2, [DECIDED: audit Q2 = A, 2026-12-03, by the orchestrator under the user's delegation] [r3]: the gate is FIX on 57bc92f, OLD is informative).
- **Where old exts copied nothing, v3 copies nothing.**
  - Dense output is written straight into the caller's TrajSeq.
  - get_at searches in place.
  - Records land in an engine-owned buffer that is reused across calls. There is one 128-byte conversion per record, which old also did when it built Python objects.
- **About 15 % of the work is in bclibc; the rest is the six consumers.** The risk is concentrated in two places:
  - the exts wrapper (speed gate);
  - the per-call `set_shot` cost for consumers that reuse nothing. That cost equals old's `to_shot_props` and is measured in the spike (§3).

---------------------------------------------------------------------------------------------------------------------------
## 1. C ABI v3 specification (header level)

### Amendments after the phase 2 freeze

The content of the v3 header was frozen at the end of phase 2 (1.1, "Freeze definition"). The wrapper gap analysis (two Python wrappers mapped onto the header, `scratchpad/abi_v3/gap_wrappers/GAPS.md`, section D.1) and the open questions of the phase 3 test writer found passages that were wrong, silent or readable two ways. They are **documented amendments** in the sense of the freeze definition: **text only**. No struct, member, enum value, signature or layout changed; the symbol count is still 45; `test_ffi_layout`, `check_ffi_v3_header.cmake` and the layout table are untouched. Each item says what changed and why; the header (`include/bclibc/ffi/bclibc_ffi_v3.h`) and this plan carry the same words.

| Id | Amendment | Reason (evidence) |
|---|---|---|
| A1 (GH-1) | `traj_seq_get_at` / `traj_get_at`: `start_from_time` does **not** restrict the search. For `start_from_time > 0` and a key other than TIME the core tests only the first step with `time >= start_from_time` (the last step if none) for an exact match of the value (1e-9); otherwise the search covers the whole sequence and may return a step **before** `start_from_time`. The caller filters by time. The header said "restricts the search to the steps with time >= start_from_time". | The header text was wrong. `traj_data.cpp:480-494` (exact check at `find_start_index`, then `find_target_index`), `:891` ("start_idx currently ignored"); the old exts test `test_get_at_with_start_from_time_behaves_like_hitresult` pins the earlier step (x = 15 at t = 1.5 for `start_from_time = 2.0`); `HitResult.get_at` re-checks `data.time >= start_from_time` itself. If the core ever honours the start index that is a behaviour change outside the FIX-on-57bc92f parity gate. |
| A2 (GH-2) | Message strip rule written as an algorithm with vectors: strip only when the **last** `)` lies strictly after the prefix (`close > len(prefix)`), so `"Value error ()"`, `"Value error ()."` and `"Runtime error ()x"` are unchanged. A message truncated at 511 bytes is not special-cased (the rule is applied to the cut text). The rule applies to the `engine_*` messages only; sequence and interpolation messages are not stripped. | Two readings existed at the edges (the header's "only when that `)` lies after the prefix" gave `""` for `"Value error ()"`, the old code `exceptions.pxd:50-54` leaves it unchanged; scratch vectors in GAPS section 6). Old scope: `raise_engine_error` strips, `raise_std_error` (sequence, interpolation) never does (`result.pxd:39-52`). Every prefixed core message today is under 200 bytes (`engine.cpp:113, 365, 389`; the gravity text is 159), so truncation never interacts today; the zero-finding buffer holds 255 characters. |
| A3 (GH-3) | Normative status to exception table, the unknown-status rule, the DOMAIN mapping per function, the `has_point == 0` text, and the termination reason rule: plan 2.1 (table) and 2.2; the header carries a short pointer. | exts and ctypes disagreed for an unknown status (`RuntimeError`, `exceptions.pxd:106`, against `SolverRuntimeError`, ctypes `_native.py:432`); the static `interpolate` needs `ZeroDivisionError` (`traj_data.pyx:230`, `test_interpolation_spec.py:417`) while the sequence needs `ValueError`; `HitResult.get_at` swallows exactly `(ValueError, IndexError, RuntimeError, ArithmeticError)` (`trajectory_data.py:1209`); the `has_point` text exists in `base_engine.py:1049, 1312` and `base_engine.pyx:188, 263`. |
| A4 (GH-4, GH-5) | `get_layout`: the table is append-only within a major version (structs never grow, so a later minor appends a struct after `StepStats` and the library count grows); a consumer compares the first `BCLIBCFFI_LAYOUT_FIELD_COUNT` values it was built for; `out == NULL` is allowed for any `out_len` (one rule). Version rule: a wrapper compares the `BCLIBCFFI_ABI_VERSION_*` macros of its header with the numeric prefix of `get_version()`; compatible = same MAJOR and library MINOR >= wrapper MINOR, PATCH ignored; never the git describe text; the prefix holds from the `v3.0.0` tag on. | The v2 header said "a struct added later is appended, so no offset moves" and v3 dropped it; with the growth policy of 1.1 (structs never grow) the sentence is true again in the form above. The old text said both "nullable only with out_len == 0" and "`out == NULL` and `out_len > 0` still returns the count", and `src/ffi/bclibc_ffi_v3.cpp` tolerates NULL for any length. ctypes `_check_library_version` parsed a git-describe docstring against `get_version()`. `get_version()` today is the git describe (`2.2.1-74-g6a17dfc`, `CMakeLists.txt:55-70`). |
| A5 (GH-6) | `*out_records` lifetime stated for every call: valid until the next `engine_integrate` on the same engine (successful or not) or `engine_destroy`; `set_*`, getters, every other operation and every sequence call leave it intact; the capacity is retained. A wrapper that reads it while another thread calls `integrate` on the same engine has a use-after-free; copy the rows under the caller's lock. | Only "valid until the next `integrate`" was said, and the thread note named "reads of the records pointer" without the consequence. The core never owns the rows: `integrate_filtered` fills a caller-owned `std::vector` (`engine.cpp:132`) and `integrate_filtered` is called only from `engine_integrate`, so only that call touches the buffer. In a GIL build the exts loop that builds Python objects from the pointer can interleave with another thread's `integrate`. |
| A6 (GH-7) | `*out_reason` on `BCLIBCFFI_OK` is 1, 2, 3 or 4; 0 (NO_TERMINATE) and 5 (HANDLER_REQUESTED_STOP) are never returned by `engine_integrate`; a wrapper treats anything else as an error. | The integration loops run `while (reason == NO_TERMINATE)` (`rk4.cpp:177`, `euler.cpp:141`, `velocity_verlet.cpp:136`, `embedded_rk45.hpp:120`), an invalid step ends with 2 (`rk4.cpp:137`, `euler.cpp:88`), an error is a status; 5 is set only by `BCLIBC_SinglePointHandler` / `BCLIBC_ZeroCrossingHandler` (`traj_filter.cpp:737-882`), which the `integrate` path does not use. exts mapped 0 to `RangeError("Unknown")` and 5 to silent success (`base_engine.pyx:54-60, 327`), ctypes mapped 0 to no error (`_native.py:50-56`). |
| A7 | Smaller text items: `OUT_OF_RANGE` (solver, payload) against `OUT_OF_BOUNDS` (index or value outside data) named in both enum comments; DOMAIN payload per function (a degenerate segment: first two key values; fewer than 3 steps: nothing for `get_at`, `(n, 3)` for the slant forms); `integrate_at` added to the calls that read the aim; "no operation changes the stored config" (the `ValueGuard`s at `engine.cpp:371, 692, 696, 972, 980, 986, 1194, 1203, 1206` restore on every exit); alignment for `double` and native byte order of caller arrays; Windows guidance for `BCLIBC_FFI_EXPORT` against `BCLIBC_FFI_PARSE_ONLY` (the ctypes generator flag `-D BCLIBC_API=` makes the preprocessor warn `"BCLIBC_API" redefined` on the v3 header; wrappers use `BCLIBC_FFI_PARSE_ONLY`); the reference constants 0.0003 rad and 0.01 ft documented (as text, no macro: a macro would be new API surface). | GAPS D.1 GH-8 to GH-11. The `-D BCLIBC_API=` warning was reproduced with `cpp` on the v3 header. Python reference: `base_engine.py:631-632`. |
| A8 | `NULL` argument and `LOGIC` message texts documented: `"BCLIBCFFI_<function>: NULL argument"` and `"BCLIBCFFI_<function>: call set_config/set_shot first"` (`<function>` is the exported name without its prefix). | Phase 3 test writer, open question 1 (the tests compare these strings). |
| A9 | `find_max_range`: "(0, 0) and (-5, -1) answer 0 ft" holds for a level or uphill look angle only; for a downhill look the core returns a real range. | Phase 3 test writer, open question 2. Verified on the core: look 0 and 10 deg (cant 0 and 45) give 0 ft; look -5, -10 and -30 deg give 8848, 12372 and 21615 ft for the bracket (0, 0) (RK4, G7 .308 shot of `test_cant_max_range_bracket.cpp`); `range_for_angle_checked` has a downhill branch (`engine.cpp:887-899`). |
| A10 | `INTEGRATION_NONE` gives `LOGIC` only where the core integrates; `init_zero_calculation` for a normal distance or a close target does not integrate and answers OK; `find_apex` checks gravity and the barrel elevation before the integrate function. | Phase 3 test writer, open question 3. `engine.cpp:474-552` (`init_zero_calculation` returns before any integration on its close and normal paths), `:355-366` (`find_apex`). |
| A11 | `ZeroPointResult.point` is all zero bytes when `has_point == 0` (the implementation zeroes it); `angle_rad` is valid. | Phase 3 decision 4 (orchestrator). The core leaves `point` unwritten on a fast path (`engine.cpp:644, 1124`). |
| A12 | The ABI `ZeroFindingError` messages are shorter than 256 bytes (the core buffer holds 255 characters plus the terminator) and so are never cut by the 511-byte limit. | Phase 3 decision 5. `exceptions.hpp:37`. |
| A13 | Status codes per function stated where known. No engine operation returns DOMAIN or OUT_OF_BOUNDS (those belong to the sequence and interpolation functions); RUNTIME comes only from the core's defensive checks and `*_create`. | Phase 3 decision 6. `engine.cpp:279, 292, 395, 444, 456` (RUNTIME); the core's `OutOfRange` errors of `get_last` are turned into SOLVER_RUNTIME / RUNTIME by their callers. The stability-coefficient `DomainError` of `set_shot` is swallowed by the `ShotProps` constructor (`base_types.cpp:136-144`: spin drift off, a warning), so `set_shot` never returns DOMAIN. |
| A14 | `get_tolerances` reads a copy that the engine descriptor keeps (updated with each value the core accepted, reset by `set_method`). | Phase 3 decision 7. The core integrators hold atomics with setters and no getter (`cash_karp.hpp:192-210`, `embedded_rk45.hpp`). |
| A15 | `set_shot` with `calc_step <= 0` or NaN and no config returns LOGIC; an explicit `calc_step > 0` succeeds without a config and the operations then return LOGIC until `set_config` succeeds. | Phase 3 decision 8; the test `case_calc_step` (`test_ffi_engine.cpp:781`). |
| A16 | Library-written `reserved*` members are 0; on `BCLIBCFFI_OK` the whole `Error` struct (message bytes, `reserved*`, `raw_data`, `full_data`) is cleared; on a failure other than INTERCEPTION `raw_data` / `full_data` keep the caller's bytes. | Phase 3 decision 9. Replaces "not cleared on any other code" for the success case: a reused ctypes `Error` no longer carries a stale point after a success. |
| A17 | `interpolate_2pt`: the DOMAIN of a zero-width segment carries **no payload** (f64_0 = f64_1 = f64_2 = 0); the output is untouched. | Phase 4 test writer, question 1. The core `BCLIBC_interpolate2pt` returns only a status (`interp.hpp:67-70`), so there are no key values; the enum comment already said it, the function comment now does too. |
| A18 | A negative `count` on `traj_get_at`, `traj_get_at_slant_height`, `traj_interpolate_at` is `INVALID_ARGUMENT` with the NULL-argument wording "BCLIBCFFI_<function>: NULL argument" (checked before an unknown key); a count below 3 with a non-NULL `steps` is the "fewer than 3 steps" DOMAIN of A7. | Phase 4 question 2. A count is a length: below 0 it is not one, the core would read it as an empty span only by accident; one wording keeps the wrapper's NULL-argument mapping the only rule. |
| A19 | The two reason texts are pinned: "BCLIBCFFI_<function>: unknown key" (key outside its enum: `engine_integrate_at`, `traj_seq_get_at`, `traj_seq_interpolate_at`, `traj_get_at`, `traj_interpolate_at`, `base_traj_interpolate`, `interpolate_trajectory_data`) and "BCLIBCFFI_<function>: unknown method" (`engine_set_method`, `interpolate_trajectory_data`). | Phase 4 question 3. Wrappers and the tests compare them; the phase 3 header only had the generic "<reason>". |
| A20 | `interpolate_trajectory_data`: key 15 (FLAG) is a valid enum value that no interpolation can use and gives **LOGIC** with the core's text "Cannot interpolate by unsupported key"; keys outside 0..15 and methods other than 0 or 1 give INVALID_ARGUMENT; the `flag` argument is masked (`flag & 63`, the rule of `engine_trajectory_data_from_base`) and is the flag of the result; the flags of the three input rows are not read. | Phase 4 question 4. `traj_data.cpp:1118-1124` (the core tests `key >= 15`), v2 `bclibc_ffi.cpp` (`key > FLAG`: INVALID_ARGUMENT only above 15). A flag outside 0..63 converted to the core's enum is undefined behaviour, so it is masked here as in phase 3 (the test grid uses 0, 8, 31). |
| A21 | The slant-height forms give DOMAIN for fewer than 3 steps **with** a payload (f64_0 = the step count, f64_1 = 3); `traj_seq_get_at` / `traj_get_at` give it with none. | Phase 4 question 5; this is A7 stated per function. `traj_data.cpp` (`BCLIBC_span_get_at`: `DomainError{message}`; `BCLIBC_span_get_at_slant_height`: `DomainError{message, n, 3.0}`). |
| A22 | The OUT_OF_BOUNDS payload of `traj_seq_interpolate_at` / `traj_interpolate_at` is f64_0 = the **normalised** index (`idx + count` for a negative idx), f64_1 = 1, f64_2 = count - 2; the library normalises once and a wrapper must not normalise the index again before the call. | Phase 4 question 6. The core normalises inside `interpolate_at` (`traj_data.cpp`), and `traj_seq_get` is the other way (the payload is the index as passed): the difference is real and a double normalisation reads the wrong step. |
| A23 | A failing `engine_integrate` leaves the partial stream it appended to `dense` (no rollback); a second integrate into the same sequence appends again. | Phase 4 question 7; roadmap phase 4 gate addition (1). The core appends each accepted step as the integration proceeds and returns the error without undoing it; pinned by the test `integrate failures` in `test_ffi_traj_seq.cpp`. |
| A24 | `traj_seq_data` of an empty sequence: the pointer is unspecified (count 0); a NULL `out_count` is allowed; `data(NULL)` is NULL with count 0. | Phase 4 question 8. `std::vector::data()` of an empty vector is not required to be non-NULL; the implementation returns NULL, a caller does not rely on it. |
| A25 | `traj_seq_length` and `traj_seq_data` return the count as `int32_t`, cast from the core's `ssize_t` length: a sequence of more than 2^31 - 1 steps (64 bytes each, about 137 GB) is unsupported and its count is not defined (no saturation, no error: there is no status channel on `traj_seq_length`). | Phase 4 review (test gaps). Every count and index of the ABI is `int32_t` (plan 1.1, `int32_t` counts and indices only) so that a 32-bit wrapper and a ctypes / Dart FFI reader agree; the dense stream of one integration is far below the limit (a 1e6-step run is 64 MB). The cast is documented in the header at `traj_seq_length` / `traj_seq_data` rather than guarded, because a guard would need a new failure mode for a function that cannot fail. |

**Not applied, and why.** GAPS GH-11 (the two constants as `#define` macros): documented in prose only, a macro would be new public surface. GAPS C.2 item 11 (which of SOLVER_RUNTIME and RUNTIME a wrapper maps to `SolverRuntimeError`): answered by the table in 2.1 (status 1 is `SolverRuntimeError`, status 10 is `RuntimeError`).

**Corrections to the gap analysis itself.** GAPS C.2 item 6 cites `traj_data.cpp:563` for the slant-height DOMAIN payload `(n, 3.0)`; the line is `:551` at 6a17dfc. GAPS notes `get_at_functions.py:25-31`; the test is at `:27-33`. Neither changes a conclusion.

### 1.1 General rules

- **Header and compile mode.**
  - The header is `include/bclibc/ffi/bclibc_ffi.h` (phases 2 to 4: `bclibc_ffi_v3.h` next to the v2 header, see 1.4). It is C99: `stdint.h` only, no `stddef.h` types in signatures.
  - `BCLIBC_API` and `BCLIBC_FFI_PARSE_ONLY` work as today (hdr.h:1-30 [V]).
- **No C++ type crosses the ABI.** Every scalar in a struct or signature is one of `double`, `int32_t`, `char[]`, a pointer, or an opaque handle.
- **Enum types appear only as `typedef enum` value lists.** Members and parameters that carry them are `int32_t`, because enum size is implementation-defined for ctypes, ffigen and wasm.
  - v2 had `BCLIBCFFI_IntegrationMethod method` as a struct member (hdr.h Shot/ShotProps [V]). That is gone.
- **Counts and indices are `int32_t`, never `int64_t` or `size_t`.**
  - Reason: wasm `i64` parameters become `BigInt` in JS.
  - v2's `int64_t idx` (`base_traj_interpolate_at`, hdr.h [V]) becomes `int32_t`.
- **Struct layout is fixed and the same on every target, except for pointer members.**
  - Every struct is padded by hand with `int32_t reserved*` members, so no compiler-inserted padding exists.
  - In every struct, doubles come first, then `int32_t`, then pointers.
  - So all offsets are identical on x86_64, aarch64, i386 (where a struct double has 4-byte alignment), and wasm32.
  - Only the offsets of pointer members and the `sizeof` of a struct that holds pointers differ (4- versus 8-byte pointers).
  - The rule is checked by `_Static_assert` in a C test file and by `get_layout` (§1.6). This is open question **r1-Q3** (section 6).
- **Status codes.**
  - Every fallible function returns an `int32_t` status, the same value as `err->code`.
  - `err` may be NULL, in which case only the return value reports the failure.
  - Every other pointer parameter is non-NULL unless marked *nullable*. A NULL one gives `BCLIBCFFI_ERR_INVALID_ARGUMENT` with the message `"BCLIBCFFI_<function>: NULL argument"` [amendment A8], where `<function>` is the exported name without its prefix (`"BCLIBCFFI_engine_find_apex: NULL argument"`; the final name, never `v3_`). An operation called before `set_config` and `set_shot` have succeeded gives `BCLIBCFFI_ERR_LOGIC` with `"BCLIBCFFI_<function>: call set_config/set_shot first"`.
  - On entry a function sets `code`, `message[0]` and the numeric members of `err` to 0; on `BCLIBCFFI_OK` the whole struct is cleared (`reserved*`, message bytes, `raw_data`, `full_data`); on a failure other than INTERCEPTION `raw_data` / `full_data` are not touched [amendment A16].
- **Out-parameters are written only on `BCLIBCFFI_OK`.** The exceptions are named per function. Every `reserved*` member that the library writes is 0.
- **Caller arrays** (`steps`, `mach_data`, `cd_data`, `winds`) must be aligned for `double`; numbers are in the native byte order [amendment A7]. Use a ctypes array or `array('d')`, not a byte string, on ARM32.
- **No function aborts or throws** (the `-fno-exceptions -fno-rtti` contract: `cmake/check_no_exceptions.sh` [V]).
  - An allocation failure *inside* `std::vector` growth terminates the process, as it did in the old exts [INF]. Only the two `*_create` functions report out-of-memory (`ERR_RUNTIME`), because they use `new (std::nothrow)`.
- **Finite-math builds only** [r2]. The v3 conventions that use NaN as "not set" (`latitude_deg`, `azimuth_deg`, `calc_step` NaN means the method default) and the core's
  finite checks (gravity, integration state) need a compiler mode that keeps NaN and Inf. `-ffast-math`, `-Ofast` and `-ffinite-math-only` are unsupported:
  the core only emits a compile-time warning (`_Pragma("GCC warning ...")`, `base_types.hpp:10-16` [V57]; the same in tiny `platform.h`), it does not stop the
  build (it was an `#error` until 837a4b7). Consumers' `setup.py` / build files must not pass those flags; the header docs say so. Nothing changes in the ABI.
- **Freeze definition** [phase 2 review 2]. The **content** of the v3 header (types, layouts, enum values, signatures, documented behaviour) is frozen at the end of phase 2. The **symbol binding** is frozen at the end of phase 5: the four colliding names (`get_layout`, `base_traj_interpolate`, `interpolate_2pt`, `interpolate_trajectory_data`) bind to `BCLIBCFFI_v3_*` while v2 exists and take their final names only when `bclibc_ffi_v3.h` is folded into `bclibc_ffi.h`. No consumer may bind (dlsym, ctypes, ffigen, wasm exports) before the end of phase 5; consumers start in phase 7. The header says so in its first comment.
- **Version and growth policy** [phase 2 review 2]. The header defines `BCLIBCFFI_ABI_VERSION_MAJOR/MINOR/PATCH` = 3/0/0. `BCLIBCFFI_get_version()` returns a string that **starts with** `"MAJOR.MINOR.PATCH"` (a build suffix such as a git describe tail may follow); wrappers compare the prefix. The current v2 string is `BCLIBC_VERSION` (git describe, e.g. `2.2.1-67-gcb23007`), which does not start with `3.0.0`: making it do so is a phase 3/5 task (tag the release `v3.0.0` or derive `BCLIBC_VERSION` from the ABI macros), v2 is not changed. Structs **never grow** and have no reserved tails (a layout is unchanged, so `test_ffi_layout` expectations stay): additions arrive as new functions or new structs; new enum values and status codes may be added in a minor version (consumers treat unknown values defensively); a layout change is an ABI major bump.
  - **Compatibility rule** [amendment A4]. A wrapper takes its version from the `BCLIBCFFI_ABI_VERSION_*` macros of the header it was built from (never from a git describe string) and the library's from the numeric prefix of `get_version()`. Compatible = same MAJOR and library MINOR >= wrapper MINOR; PATCH is ignored. The prefix holds from the `v3.0.0` tag on: a development build returns its git describe (`2.2.1-74-g6a17dfc` at 6a17dfc), which does not start with the ABI version, so a wrapper that must run against such a build compares `get_layout` instead. `get_layout` is append-only within a major version: the first `BCLIBCFFI_LAYOUT_FIELD_COUNT` values are compared, a longer table of a newer library is ignored.
- **The library has no global mutable state.**
  - v2 already has none [V: only `static constexpr` and the version string in ffi.cpp].
  - v3 keeps it that way. A reviewer item checks for any `static` non-const in `src/ffi`.

### 1.2 Opaque types

```c
typedef struct BCLIBCFFI_Engine  BCLIBCFFI_Engine;   /* owns: BCLIBC_BaseEngine + integrator (adaptive) + records buffers */
typedef struct BCLIBCFFI_TrajSeq BCLIBCFFI_TrajSeq;  /* owns: BCLIBC_BaseTrajSeq (std::vector<BCLIBC_BaseTrajData>) */
```

Generated bindings handle both:
- autopxd2 gives `ctypedef struct BCLIBCFFI_Engine: pass`;
- ctypesgen gives an empty `Structure`;
- ffigen gives `final class BCLIBCFFI_Engine extends Opaque` [INF: standard behaviour of these tools; to confirm in the spike].

Implementation, which is internal and not part of the ABI:

```cpp
struct BCLIBCFFI_Engine {                     // heap-allocated, never copied or moved:
    BCLIBC_BaseEngine eng;                    // eng.integrate_func may hold std::ref(integrator)
    int32_t method = BCLIBCFFI_INTEGRATION_NONE;
    std::variant<std::monostate, BCLIBC_CashKarpIntegrator,
                 BCLIBC_DormandPrinceIntegrator, BCLIBC_TsitourasIntegrator> integ;  // std::get_if only:
                                              // std::get references bad_variant_access, which check_no_exceptions.sh rejects
    bool has_config = false, has_shot = false;
    std::vector<BCLIBC_TrajectoryData> records;      // reused (clear() keeps capacity)
    std::vector<BCLIBCFFI_TrajectoryData> records_c; // the converted view handed to the caller
};
```

Why both buffers exist:
- The core `BCLIBC_TrajectoryData` is 15 doubles plus a plain `enum BCLIBC_TrajFlag` (base_types.hpp:90 [V57]; r1 said :82).
- That is 128 bytes on x86_64 but 124 bytes on i386, so the core vector cannot be handed out as `BCLIBCFFI_TrajectoryData*` on every target. One `toC` pass per record is the price; it is memcpy-level work [INF].

`std::variant` is my choice. Equivalent alternatives are a `union`, or one engine struct per method behind a function table. Either is acceptable if it needs no RTTI and the integrator never moves after `std::ref`.

### 1.3 Enums (values are frozen; they travel as `int32_t`)

```c
typedef enum BCLIBCFFI_Status {
    BCLIBCFFI_OK = 0,
    BCLIBCFFI_ERR_SOLVER_RUNTIME   = 1,  /* BCLIBC_SolverRuntimeError; [r2] also a non-finite integration state (NaN or Inf in position or
                                            velocity: "Non-finite integration state ...", traj_filter.cpp:656-664 [V57]) -> SolverRuntimeError */
    BCLIBCFFI_ERR_OUT_OF_RANGE     = 2,  /* BCLIBC_SolverOutOfRangeError  f64_0 requested_distance_ft,
                                            f64_1 max_range_ft, f64_2 look_angle_rad                     -> OutOfRangeError */
    BCLIBCFFI_ERR_ZERO_FINDING     = 3,  /* BCLIBC_SolverZeroFindingError f64_0 zero_finding_error (ft),
                                            f64_1 last_barrel_elevation_rad, i32_0 iterations_count      -> ZeroFindingError
                                            [r2] the core error owns its text (256-byte buffer, what() only); the message is carried in
                                            Error.message (512 B, enough). Also the C18 false-root check: "No continuous lofted|low zero: ...",
                                            f64_0 = |f(root)|, f64_1 = angle, i32_0 = iterations, same code 3 (no new code) */
    BCLIBCFFI_ERR_INTERCEPTION     = 4,  /* BCLIBC_SolverInterceptionError raw_data, full_data (1.4)      -> InterceptionError */
    /* 5: reserved (was GENERIC in v2); never returned by v3 */
    BCLIBCFFI_ERR_DOMAIN           = 6,  /* BCLIBC_DomainError f64_0 lhs, f64_1 rhs                       -> ValueError (*) */
    BCLIBCFFI_ERR_INVALID_ARGUMENT = 7,  /* BCLIBC_InvalidArgumentError, and NULL / unknown key / method    -> ValueError
                                            [r2] also check_gravity(): cGravityConstant not finite or not negative, returned by every operation
                                            (engine.cpp:107-115 [V57]), message "Value error (gravity_constant must be negative and ...)" */
    BCLIBCFFI_ERR_OUT_OF_BOUNDS    = 8,  /* BCLIBC_OutOfRangeError f64_0 requested, f64_1 min, f64_2 max   -> IndexError */
    BCLIBCFFI_ERR_LOGIC            = 9,  /* BCLIBC_LogicError (empty integrate_func, no shot/config set)    -> RuntimeError */
    BCLIBCFFI_ERR_RUNTIME          = 10, /* BCLIBC_RuntimeError, out of memory in *_create                 -> RuntimeError */
} BCLIBCFFI_Status;
```

(*) The Python column is old exts `raise_std_error` (Domain and InvalidArgument give ValueError, OutOfRange gives IndexError, anything else gives RuntimeError) [A D11]. Old `CythonizedBaseTrajData.interpolate` turned its failure into ZeroDivisionError [A E4]; that stays a wrapper-side mapping.

[amendments A7, A13] Naming: `OUT_OF_RANGE` (2) is the **solver's** "target beyond the range of the shot" with the payload of 1.3; `OUT_OF_BOUNDS` (8) is the core's out-of-range of a sequence (index or value outside the data). The DOMAIN payload is the first two key values of a degenerate segment; "fewer than 3 steps" carries nothing for `traj_seq_get_at` / `traj_get_at` (f64 = 0) and `(n, 3)` for the slant-height forms (`traj_data.cpp:457, 551`). No engine operation returns DOMAIN or OUT_OF_BOUNDS; the full status to Python exception table is in 2.1.

The v2 GENERIC sites (r1: ffi.cpp:96 default, 464, 508, 528, 743, 816-854, 986, 1067, 1099; [r2, V57]: 96 default, 464, 508, 528, 750, 823-861, 998, 1079, 1111 in `src/ffi/bclibc_ffi.cpp`) map as follows:
- the "adaptive method required" case and the unknown key or method case go to INVALID_ARGUMENT;
- out-of-memory goes to RUNTIME, and disappears altogether because v3 has no mallocs;
- zero division in `interpolate_2pt` goes to DOMAIN;
- the `setEngineError` default becomes unreachable. It is written without a `default:` label, so `-Wswitch` covers every `Kind`.

Keeping the numbering means the mapping tables in the six wrappers change only by removing GENERIC (open question **r1-Q5**).

The other enums keep their v2 values exactly (hdr.h [V]):
- `BCLIBCFFI_TrajFlag` (NONE 0, ZERO_UP 1, ZERO_DOWN 2, ZERO 3, MACH 4, RANGE 8, APEX 16, ALL 31, MRT 32);
- `BCLIBCFFI_TerminationReason` (0..5);
- `BCLIBCFFI_BaseTrajInterpKey` (TIME 0 .. VEL_Z 7);
- `BCLIBCFFI_TrajectoryInterpKey` (0..15);
- `BCLIBCFFI_InterpMethod` (PCHIP 0, LINEAR 1);
- `BCLIBCFFI_ZeroInitStatus` (CONTINUE 0, DONE 1).

A `static_assert` set ties each one to its core enum. That is research_ffi_generation §5.5, which found 23 asserts that all hold today [A].

```c
typedef enum BCLIBCFFI_IntegrationMethod {
    BCLIBCFFI_INTEGRATION_NONE = -1,          /* empty integrate_func: an operation that has to integrate returns ERR_LOGIC with the core message [A10: not one that does not integrate, e.g. init_zero_calculation for a close or normal target]
                                                 (mirrors CythonizedBaseIntegrationEngine, OLD base_engine.pyx:85-94 + audit B11) */
    BCLIBCFFI_INTEGRATION_RK4 = 0, BCLIBCFFI_INTEGRATION_EULER = 1, BCLIBCFFI_INTEGRATION_VELOCITY_VERLET = 2,
    BCLIBCFFI_INTEGRATION_CASH_KARP = 3, BCLIBCFFI_INTEGRATION_DORMAND_PRINCE = 4, BCLIBCFFI_INTEGRATION_TSITOURAS = 5,
} BCLIBCFFI_IntegrationMethod;
```

### 1.4 Structs (every member; offsets for every target, except the pointer tail)

| Struct | Member | Type | Offset | Unit / meaning |
|---|---|---|---|---|
| **BaseTrajData** (64 B, align 8) | `time` | double | 0 | s |
| | `px`, `py`, `pz` | double | 8, 16, 24 | ft: downrange, height, windage |
| | `vx`, `vy`, `vz` | double | 32, 40, 48 | ft/s |
| | `mach` | double | 56 | – |
| **TrajectoryData** (128 B) | `time` | double | 0 | s |
| | `distance_ft` | double | 8 | |
| | `velocity_fps` | double | 16 | |
| | `mach` | double | 24 | |
| | `height_ft` | double | 32 | |
| | `slant_height_ft` | double | 40 | |
| | `drop_angle_rad` | double | 48 | |
| | `windage_ft` | double | 56 | |
| | `windage_angle_rad` | double | 64 | |
| | `slant_distance_ft` | double | 72 | |
| | `angle_rad` | double | 80 | |
| | `density_ratio` | double | 88 | |
| | `drag` | double | 96 | |
| | `energy_ft_lb` | double | 104 | |
| | `ogw_lb` | double | 112 | |
| | `flag` | int32 | 120 | TrajFlag |
| | `reserved` | int32 | 124 | 0. It removes the i386 124/128 difference; ctypes `_TRAJ_FMT "15di0d"` becomes `"15dii"` |
| **Error** (744 B) | `code` | int32 | 0 | Status |
| | `reserved0` | int32 | 4 | |
| | `message` | char[512] | 8 | NUL-terminated (§1.7) |
| | `f64_0`, `f64_1`, `f64_2` | double | 520, 528, 536 | payload per code (§1.3) |
| | `i32_0` | int32 | 544 | |
| | `reserved1` | int32 | 548 | |
| | `raw_data` | BaseTrajData | 552 | **valid only if code == INTERCEPTION**: the last valid point (core payload `BCLIBC_SolverInterceptionError::raw_data`, built at engine.cpp:280-294 [V57]; r1 said :242-253) |
| | `full_data` | TrajectoryData | 616 | ditto (`full_data`) |
| **Config** (56 B) | `cStepMultiplier` | double | 0 | – |
| | `cZeroFindingAccuracy` | double | 8 | ft |
| | `cMinimumVelocity` | double | 16 | ft/s |
| | `cMaximumDrop` | double | 24 | ft |
| | `cMaxIterations` | int32 | 32 | |
| | `reserved` | int32 | 36 | |
| | `cGravityConstant` | double | 40 | ft/s² |
| | `cMinimumAltitude` | double | 48 | ft |
| **Wind** (32 B) | `velocity_fps`, `direction_from_rad`, `until_distance_ft`, `max_distance_ft` | double | 0, 8, 16, 24 | as v2 |
| **Shot** (176 B on 64-bit, 168 B on wasm32, ARM32 and MSVC x86 (4 B tail padding), 164 B on SysV i386 only) | `bc` | double | 0 | |
| | `weight_grain` | double | 8 | |
| | `diameter_inch` | double | 16 | |
| | `length_inch` | double | 24 | |
| | `muzzle_velocity_fps` | double | 32 | |
| | `sight_height_ft` | double | 40 | |
| | `twist_inch` | double | 48 | |
| | `temp_c` | double | 56 | |
| | `pressure_hpa` | double | 64 | `<= 0` = vacuum: density 0, drag-free flight (base_types.cpp:592-593, :646-653 [V57]) [r2]; a NaN pressure is not a vacuum, it gives ERR_SOLVER_RUNTIME |
| | `altitude_ft` | double | 72 | |
| | `humidity` | double | 80 | fraction or percent (core base_types.hpp:502 [V57]; r1 said :482) |
| | `look_angle_rad` | double | 88 | |
| | `barrel_elevation_rad` | double | 96 | the aim read by `integrate` / `find_apex`. **Search ops overwrite it** (see the aim note below) [r2] |
| | `barrel_azimuth_rad` | double | 104 | read by `integrate` / `find_apex`; **ignored by the search ops when `cant_angle_rad != 0`** [r2] |
| | `cant_angle_rad` | double | 112 | `!= 0` selects the exact canted frame (C37) in every search op [r2] |
| | `latitude_deg` | double | 120 | NaN = none (needs a finite-math build, 1.1) |
| | `azimuth_deg` | double | 128 | NaN = none (ditto) |
| | **`calc_step`** | double | 136 | s for RK4, Verlet and the adaptive methods; **ft for Euler** (a distance step, the time step is `calc_step / speed`, where speed is the air-relative speed `|v - wind|` (not the ground speed), clamped to >= 1 ft/s: euler.cpp:20-25, :167). `init_zero_calculation`'s close-shot cutoff compares a distance with `max(|sight height|, calc_step)` (engine.cpp:509-510), a feet/seconds unit mix for the non-Euler methods). `> 0` is used as is; `<= 0` or NaN means the method default (§1.5) [phase 2, V] |
| | `drag_table_size` | int32 | 144 | |
| | `wind_count` | int32 | 148 | |
| | `mach_data` | `const double*` | 152 | borrowed for the duration of `set_shot` only |
| | `cd_data` | `const double*` | 160 / 156 | ditto |
| | `winds` | `const Wind*` | 168 / 160 | ditto; nullable if `wind_count == 0` |
| **MaxRangeResult** (16 B) | `max_range_ft`, `angle_at_max_rad` | double | 0, 8 | |
| **ZeroPointResult** (144 B) | `angle_rad` | double | 0 | |
| | `point` | TrajectoryData | 8 | valid only if `has_point` |
| | **`has_point`** | int32 | 136 | 0 or 1 (C++ `bool has_point`, engine.hpp:71 [V]). It is int32 rather than `bool` because the size of `_Bool` is not fixed for ctypes, ffigen and wasm (same convention as v2 `flat_fire_only`) |
| | `reserved` | int32 | 140 | |
| **ZeroInit** (48 B, mirrors `BCLIBC_ZeroInitialData`) | `status` | int32 | 0 | ZeroInitStatus |
| | `reserved` | int32 | 4 | |
| | `look_angle_rad` | double | 8 | |
| | `slant_range_ft` | double | 16 | |
| | `target_x_ft` | double | 24 | |
| | `target_y_ft` | double | 32 | |
| | `start_height_ft` | double | 40 | |
| **StepStats** (16 B) | `integration_step_count` | int32 | 0 | `eng.integration_step_count`, the last integration of **any** operation (rk4.cpp:105,181; embedded_rk45.hpp:82,122 [V57]; r1 said rk4.cpp:105,179, embedded_rk45.hpp:69,107) |
| | `accepted`, `rejected` | int32 | 4, 8 | adaptive integrator `get_stats` (live); 0 for fixed methods |
| | `reserved` | int32 | 12 | |

Notes on the table:
- In the Error row, `f64_0` is at offset 520 only because `reserved0` comes first. Without it, i386 would put `f64_0` at 516.
- The Shot struct differs from v2 in four ways:
  - it has no `config` and no `method` member (those are engine state);
  - `calc_step` is added;
  - pointers come last;
  - the member names stay those of v2 and of `BCLIBC_Shot`, so a reader can map them one to one.
  - [phase 2, V] there is no `stability_coefficient` member: the old exts also passed 0 (`bind.pyx` `shot.stability_coefficient = 0.0`, as v2 `bclibc_ffi.cpp` does) and the core computes the Miller coefficient in the `BCLIBC_ShotProps` constructor (`update_stability_coefficient`, base_types.cpp:136), so `set_shot` computing it is the old per-call behaviour.
  - [phase 2 review 2] **Freeze:** the header content is frozen at the end of phase 2 but the four exported names below are not frozen until phase 5 (symbol binding), and no consumer binds before then (1.1, Freeze definition).
  - [phase 2] While v2 exists, the v3 declarations are in `include/bclibc/ffi/bclibc_ffi_v3.h` (the two headers declare the same type names and cannot meet in one translation unit; the v3 header refuses to follow the v2 one). Four exported names collide with v2 and are incompatible (`get_layout`, `base_traj_interpolate`, `interpolate_2pt`, `interpolate_trajectory_data`: a different `Error` layout, a different layout table); the v3 header maps them onto `BCLIBCFFI_v3_*` with macros that phase 5 deletes together with v2. Limits of the macros: they do not touch strings, so a `dlsym`/ctypes/wasm-export lookup of the four final names binds to the v2 function (a different `Error` layout); the layout test links the prefixed names; a binding generator that preprocesses emits `BCLIBCFFI_v3_*` names, which change again in phase 5. The v2 header carries an `#ifdef BCLIBC_FFI_V3_H` / `#error` so either include order gives the intended message. Phase 5 steps: the six shared scalar functions below are defined in `bclibc_ffi.cpp` (v2) and must move to the v3 translation unit, and the four colliders' v3 definitions must be defined under their final names. The other six same-named functions (`get_version`, `get_correction`, `calculate_energy`, `calculate_ogw`, `hermite`, `interpolate_3pt`) are scalar-only with identical semantics: one definition serves both ABIs.

**Aim, cant and the search ops [r2]** (core C37, `set_aim`; engine.cpp:317-339 [V57]; gap-audit G1/section 1). These are behaviour notes for the descriptor docs, no symbol:
- `BCLIBC_BaseEngine::set_aim(E)` and the member `aim_elevation` are internal to C++ (engine.hpp:122); the FFI never calls them and v3 exports nothing for them.
  `set_shot` does not reset `aim_elevation`; none is needed, because every reader writes it first (`error_at_distance` :423, `range_for_angle_checked` :881,
  `zero_angle_newton` :704-853, the Ridder no-bracket payload :1263, `find_max_range` through `range_for_angle_checked`).
- Every search op (`error_at_distance`, `range_for_angle`, `find_max_range`, `zero_angle*`, `find_zero_*`) **overwrites the engine's shot aim**:
  `shot.barrel_elevation` and, when `cant_angle_rad != 0`, `shot.barrel_azimuth` too. `engine_integrate`, `engine_find_apex` and
  `engine_trajectory_data_from_base` after a search **without a fresh `engine_set_shot`** use the clobbered aim. The wrappers of r1 are not affected (they run
  `set_config + set_shot` per call). The ABI does not save or restore the shot: [DECIDED: audit Q5 = document only, 2026-12-03, by the orchestrator under the user's delegation] [r3], section 1.5.1.
- With `cant_angle_rad != 0` the search ops ignore `Shot.barrel_azimuth_rad` and the angle they return is the total elevation E of the vertical plane
  (`aim_elevation`; it equals `shot.barrel_elevation` only up to rounding). Without a cant nothing of this applies (`shot.cant_sine == 0`: only
  `barrel_elevation` is written). `integrate` and `find_apex` receive the final elevation and azimuth and are unchanged.

**Removed from v2:**
- `Atmosphere`, `Coriolis`, `DragPoint`, `ShotProps`: the ShotProps family (audit §2.10). No consumer outside generated code uses it [A]. I found no reason to keep it.
- `TrajectoryRequest`: its fields become the arguments of `integrate`, which mirrors the C++ signature.
- `Interception`: `integrate_at` takes two out-pointers, as C++ does, and the error payload moved into `Error`.
- `DenseStep` (a typedef), `BaseTrajBuf`.

### 1.5 Functions

Ownership and lifetime are stated per group. "eng" always means a `BCLIBCFFI_Engine*` that is non-NULL and not destroyed.

**General**

```c
BCLIBC_API const char *BCLIBCFFI_get_version(void);            /* static string; starts with the ABI "MAJOR.MINOR.PATCH" from the v3.0.0 tag on, a build suffix (git describe tail) may follow; compatibility rule in 1.1 [A4] */
BCLIBC_API int32_t BCLIBCFFI_get_layout(int32_t *out, int32_t out_len);   /* returns the library's table length; writes min(out_len, length); `out` may be NULL (any out_len): nothing written, count returned. Append-only within a major version (structs never grow): a later minor appends a struct after StepStats; a consumer compares its first BCLIBCFFI_LAYOUT_FIELD_COUNT values [A4] */
#define BCLIBCFFI_LAYOUT_FIELD_COUNT 97   /* referenced by v2's header but never defined (audit §2.11) */
```

**Engine lifecycle** (mirrors `__cinit__` and `__dealloc__`, and the assignment of `integrate_func` in each subclass `__cinit__`)

```c
BCLIBC_API int32_t BCLIBCFFI_engine_create(BCLIBCFFI_Engine **out, BCLIBCFFI_Error *err);
    /* new engine: method NONE, no config, no shot, stats 0. *out = NULL on failure (ERR_RUNTIME: out of memory). */
BCLIBC_API void    BCLIBCFFI_engine_destroy(BCLIBCFFI_Engine *eng);
    /* NULL-safe; type void(T*) so it is directly usable by Dart NativeFinalizer, JS FinalizationRegistry, ctypes
       weakref.finalize, Cython __dealloc__. Callable from any thread; never concurrently with another call on eng. */
BCLIBC_API int32_t BCLIBCFFI_engine_set_method(BCLIBCFFI_Engine *eng, int32_t method, BCLIBCFFI_Error *err);
    /* installs integrate_func (fixed) or a fresh integrator held in the engine + std::ref (adaptive, tolerances 1e-6/1e-6 =
       embedded_rk45_detail::default_tolerance [V]); NONE empties it. Unknown value -> ERR_INVALID_ARGUMENT, engine unchanged. */
BCLIBC_API int32_t BCLIBCFFI_engine_get_method(const BCLIBCFFI_Engine *eng);   /* the method value, or NONE for NULL */
```

This is open question **r1-Q1**: create plus set_method, versus `create(method)`.

**Engine state** (mirrors old `_init_trajectory`, base_engine.pyx:413-436 [V], and the tolerance push in engines.pyx:128-138 [V])

```c
BCLIBC_API int32_t BCLIBCFFI_engine_set_config(BCLIBCFFI_Engine *eng, const BCLIBCFFI_Config *cfg, BCLIBCFFI_Error *err);
    /* eng.config = cfg; eng.gravity_vector = (0, cGravityConstant, 0)   (OLD :428-429). No validation (as OLD); [r2] the operations validate
       gravity themselves (`check_gravity`, ERR_INVALID_ARGUMENT, section 1.5.1). */
BCLIBC_API int32_t BCLIBCFFI_engine_get_config(const BCLIBCFFI_Engine *eng, BCLIBCFFI_Config *out, BCLIBCFFI_Error *err);
    /* ERR_LOGIC if never set */
BCLIBC_API int32_t BCLIBCFFI_engine_set_shot(BCLIBCFFI_Engine *eng, const BCLIBCFFI_Shot *shot, BCLIBCFFI_Error *err);
    /* BCLIBC_Shot{...}.to_shot_props() (= OLD bind.pyx:158-238): builds the PCHIP curve, the Mach list, the WindSock; the
       caller's mach_data/cd_data/winds are read during the call only. calc_step: shot->calc_step if > 0, else
       base(method) * eng.config.cStepMultiplier, base = RK4/CK/DP/TS 0.0025, VERLET 0.001, EULER 0.5 (ffi.cpp:171-198 [V]);
       the default needs set_config first (ERR_LOGIC otherwise). On failure the previous shot is kept (OLD assigned
       _this.shot only on success, bind.pyx:235-238). Errors: the kinds of to_shot_props (drag table < 2 points ->
       INVALID_ARGUMENT).
       [phase 2 review] Shot input contract, checked by set_shot BEFORE the core is called (base_types.cpp:532-533 reads
       mach_data/cd_data for drag_table_size elements and :524 silently ignores a bad winds/wind_count, so the core is UB or
       silent otherwise): drag_table_size < 2, NULL mach_data or cd_data, wind_count < 0, or NULL winds with wind_count > 0
       give ERR_INVALID_ARGUMENT, and the previous shot is kept. */
BCLIBC_API int32_t BCLIBCFFI_engine_set_tolerances(BCLIBCFFI_Engine *eng, double rtol, double atol, BCLIBCFFI_Error *err);
    /* adaptive only (else ERR_INVALID_ARGUMENT); rtol first then atol, each with the core's validation and kind
       (cash_karp.hpp:192-204 [V]). The integrator stores atomics (cash_karp.hpp:207-210 [V]). */
BCLIBC_API int32_t BCLIBCFFI_engine_get_tolerances(const BCLIBCFFI_Engine *eng, double *rtol, double *atol, BCLIBCFFI_Error *err);
    /* [phase 2 review 2] adaptive only, like set_tolerances: a fixed method or NONE gives ERR_INVALID_ARGUMENT (the core holds no tolerances there; the plan had left it open). set_method on an adaptive method resets them to 1e-6/1e-6. */
BCLIBC_API int32_t BCLIBCFFI_engine_get_step_stats(const BCLIBCFFI_Engine *eng, BCLIBCFFI_StepStats *out, BCLIBCFFI_Error *err);
    /* live values: integration_step_count of the last integration (any operation), accepted/rejected of the integrator's
       last run. OLD `integration_step_count` read the same field live (base_engine.pyx:108-116 [V]). */
BCLIBC_API int32_t BCLIBCFFI_engine_trajectory_data_from_base(const BCLIBCFFI_Engine *eng, const BCLIBCFFI_BaseTrajData *raw,
                                                              int32_t flag, BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err);
    /* BCLIBC_TrajectoryData::from_base(eng.shot, raw, flag) (OLD base_engine.pyx:531-536); replaces v2
       trajectory_data_from_step_shot. Needs a shot. */
```

**Engine operations.**
- Each is the `BCLIBC_BaseEngine` method of the same name (engine.hpp [V]).
- Each needs `set_config` and `set_shot` to have succeeded; otherwise it returns `ERR_LOGIC` with the message `"BCLIBCFFI_<fn>: call set_config/set_shot first"`.
- Each may run long, and none touches Python, so wrappers call them without the GIL.
- The two constants are parameters, as in C++ and as old exts passed them (base_engine.pyx:183,227,258,456,480,507,559 [V]).

```c
BCLIBC_API int32_t BCLIBCFFI_engine_integrate(BCLIBCFFI_Engine *eng, double range_limit_ft, double range_step_ft,
        double time_step, int32_t filter_flags, BCLIBCFFI_TrajSeq *dense /* nullable */,
        const BCLIBCFFI_TrajectoryData **out_records, int32_t *out_count, int32_t *out_reason, BCLIBCFFI_Error *err);
    /* integrate_filtered (engine.cpp:132-229 [V57]; r1 said :110-160). The core's error is RETURNED, and the out-parameters are written
       defined (null / 0) first, as the v2 FFI now does (X5 is fixed in v2 at bclibc 9fc986a / 1c9abba: `integrate_shot` returns the status,
       ffi.cpp:960-990 [V57]; v3 keeps it). Records: *out_records points into the engine (records_c), valid until the next
       BCLIBCFFI_engine_integrate on eng (successful or not) or its destroy; never freed by the caller; NULL with count 0 on failure or no rows.
       [amendment A5] No other call invalidates it (set_*, getters, the other operations, sequence calls); the engine keeps the vector's capacity;
       a wrapper that reads the rows while another thread calls integrate on the same engine has a use-after-free: copy them under its lock.
       [amendment A6] *out_reason on OK is 1..4 (never 0 or 5).
       dense: the accepted-step stream is APPENDED to the seq in place (the core's BaseTrajSeq handler; OLD passed
       &dense_trajectory._this, base_engine.pyx:319): zero copy. A wrapper passes an empty seq to mirror OLD. On failure
       the seq may hold a partial stream (OLD: the object was discarded with the exception). */
BCLIBC_API int32_t BCLIBCFFI_engine_integrate_at(BCLIBCFFI_Engine *eng, int32_t key, double target_value,
        BCLIBCFFI_BaseTrajData *raw_out, BCLIBCFFI_TrajectoryData *full_out, BCLIBCFFI_Error *err);
    /* on ERR_INTERCEPTION: err->raw_data / err->full_data = the last valid point (decision 3; OLD exceptions.pxd:72-77) */
BCLIBC_API int32_t BCLIBCFFI_engine_find_apex(BCLIBCFFI_Engine *eng, BCLIBCFFI_BaseTrajData *apex_out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_error_at_distance(BCLIBCFFI_Engine *eng, double angle_rad, double target_x_ft,
        double target_y_ft, double *out_error_ft, BCLIBCFFI_BaseTrajData *hit_out /* nullable */, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_init_zero_calculation(BCLIBCFFI_Engine *eng, double distance_ft,
        double apex_is_max_range_rad, double allowed_zero_error_ft, BCLIBCFFI_ZeroInit *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_find_max_range(BCLIBCFFI_Engine *eng, double low_angle_deg, double high_angle_deg,
        double apex_is_max_range_rad, BCLIBCFFI_MaxRangeResult *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_zero_angle_with_fallback(BCLIBCFFI_Engine *eng, double distance_ft,
        double apex_is_max_range_rad, double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_zero_angle(BCLIBCFFI_Engine *eng, double distance_ft,          /* Newton only */
        double apex_is_max_range_rad, double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_find_zero_angle(BCLIBCFFI_Engine *eng, double distance_ft, int32_t lofted, /* Ridder */
        double apex_is_max_range_rad, double allowed_zero_error_ft, double *out_angle_rad, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_zero_point_with_fallback(BCLIBCFFI_Engine *eng, double distance_ft,
        double apex_is_max_range_rad, double allowed_zero_error_ft, BCLIBCFFI_ZeroPointResult *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_engine_find_zero_point(BCLIBCFFI_Engine *eng, double distance_ft, int32_t lofted,
        double apex_is_max_range_rad, double allowed_zero_error_ft, BCLIBCFFI_ZeroPointResult *out, BCLIBCFFI_Error *err);
    /* both: OK with has_point = 0 on a fast path (the C++ result); the WRAPPER raises (decision 2) */
BCLIBC_API int32_t BCLIBCFFI_engine_range_for_angle(BCLIBCFFI_Engine *eng, double angle_rad, double *out_slant_range_ft,
        BCLIBCFFI_Error *err);
```

**1.5.1 Behaviour notes for the operation docs [r2]** (descriptor header comments; none adds a symbol or a field). All line references [V57].
- **Gravity.** Every operation (`integrate`, `integrate_at`, `find_apex`, `error_at_distance`, `range_for_angle`, `find_max_range`, all zero searches) calls
  `check_gravity()` on entry (engine.cpp:107; entry calls at :198, :359, :420, :482, :639, :878, :935, :1109). A `cGravityConstant` that is not finite and
  negative returns `BCLIBCFFI_ERR_INVALID_ARGUMENT`, message `Value error (gravity_constant must be negative and finite ...)`. `engine_set_config` stays
  unvalidated (as OLD); the Python config rejects it at construction (`base_engine.py:139`). Test: one forced case per operation (4.3).
- **Vacuum and non-finite state.** `pressure_hpa <= 0` is a vacuum (zero density, drag-free). A NaN or Inf in position or velocity during an integration
  ends it with `ERR_SOLVER_RUNTIME` ("Non-finite integration state (NaN or Inf in position or velocity) ...", `traj_filter.cpp:656-664`), never a hang. A
  non-finite integration in `range_for_angle` is an error (`range_for_angle_checked`, engine.cpp:874), not a range of 0.
- **Aim.** See the aim note after 1.4: search ops overwrite `shot.barrel_elevation` (and `barrel_azimuth` with a cant); with a cant they ignore
  `Shot.barrel_azimuth_rad` and return the total elevation E.
  [DECIDED: audit Q5 = document only, 2026-12-03, by the orchestrator under the user's delegation] [r3]. The descriptor docs (as C++ documents it) state:
  - every search operation (`error_at_distance`, `range_for_angle`, `find_max_range`, `zero_angle*`, `find_zero_*`) **overwrites the engine's shot aim**: `barrel_elevation` and, when `cant_angle_rad != 0`, `barrel_azimuth` too;
  - an `engine_integrate`, `engine_find_apex` or `engine_trajectory_data_from_base` after a search **without a fresh `engine_set_shot`** uses the clobbered aim; that is not a bug, it is the C++ engine's behaviour, and the ABI does not hide it;
  - the wrappers are unaffected because they run `set_config + set_shot` per call (and `calc_step` with it), so the overwrite is invisible to a wrapper's user; a direct C consumer that reuses an engine must call `engine_set_shot` again before an integrate that follows a search.
  *Why not save and restore:* a `BCLIBC_Shot` copy (drag curve, Mach list, WindSock) on every search op, an ABI that no longer mirrors the C++ methods, and an oracle that would have to restore as well, to protect a pattern (integrate after a search with no `set_shot`) that no wrapper uses.
- **Search results.** `find_zero_*` and `zero_angle*` return an angle that is the last evaluated `next_angle` (as `find_zero_point`; 097ba93).
  `find_max_range` runs `cMaxIterations` golden-section iterations (b3c39ba; 0 gives the bracket centre), stops at a bracket of 1e-6 rad, and the lofted upper
  bound is 89.9 deg (7b32633); Ridder's angle tolerance is 1e-7 rad (e045ae1). Bracket semantics: section 8 (c).
- **ZERO_FINDING text.** The core error owns its message (256-byte buffer, `what()` only; `BCLIBC_SolverZeroFindingError::message_text`,
  `exceptions.hpp:31-64`); the member `message` no longer exists. The message is copied into `Error.message` (512 bytes, enough: no layout change).
  "No low|lofted zero trajectory in elevation range (A, B deg). Errors at bracket: f(low)=X, f(high)=Y"; "Ridder's method failed to converge."; and the C18
  false-root text "No continuous lofted|low zero: ..." all reuse code 3 (`kContinuousRootRatio = 0.45`, engine.cpp:1062-1075). Wrappers must pass the text as the
  `ZeroFindingError` reason (the py exts already do, `exceptions.pxd`). A C++ oracle reads `what()`, not a member.

**Dense trajectory** (mirrors `BCLIBC_BaseTrajSeq` and the old `CythonizedBaseTrajSeq`, traj_data.pyx:27-101 [V])

```c
BCLIBC_API int32_t BCLIBCFFI_traj_seq_create(BCLIBCFFI_TrajSeq **out, BCLIBCFFI_Error *err);
BCLIBC_API void    BCLIBCFFI_traj_seq_destroy(BCLIBCFFI_TrajSeq *seq);            /* NULL-safe, void(T*) */
BCLIBC_API int32_t BCLIBCFFI_traj_seq_append(BCLIBCFFI_TrajSeq *seq, const BCLIBCFFI_BaseTrajData *p, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_traj_seq_length(const BCLIBCFFI_TrajSeq *seq);      /* 0 for NULL */
BCLIBC_API const BCLIBCFFI_BaseTrajData *BCLIBCFFI_traj_seq_data(const BCLIBCFFI_TrajSeq *seq, int32_t *out_count);
    /* borrowed view of the contiguous buffer (zero copy, for ctypes/Dart/JS readers); invalidated by append, by integrate
       into this seq, and by destroy. Needs a core accessor BaseTrajSeq::data() (the buffer is private, traj_data.hpp:384 [V57]; r1 said :376
       [V]) and static_asserts that BCLIBC_BaseTrajData and BCLIBCFFI_BaseTrajData are both 8 doubles at the same offsets. */
BCLIBC_API int32_t BCLIBCFFI_traj_seq_get(const BCLIBCFFI_TrajSeq *seq, int32_t idx, BCLIBCFFI_BaseTrajData *out,
        BCLIBCFFI_Error *err);   /* negative index allowed; ERR_OUT_OF_BOUNDS with the core message ("Index out of bounds", audit F5) */
BCLIBC_API int32_t BCLIBCFFI_traj_seq_get_at(const BCLIBCFFI_TrajSeq *seq, int32_t key, double value,
        double start_from_time, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
    /* [amendment A1] start_from_time does not restrict the search: for > 0 and key != TIME the first step with time >= start_from_time is tried
       for an exact match; otherwise the whole sequence is searched and the answer may be a step before start_from_time (the caller filters). */
BCLIBC_API int32_t BCLIBCFFI_traj_seq_get_at_slant_height(const BCLIBCFFI_TrajSeq *seq, double look_angle_rad,
        double value, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_traj_seq_interpolate_at(const BCLIBCFFI_TrajSeq *seq, int32_t idx, int32_t key,
        double value, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
/* Span forms, for consumers that hold their own copy of the steps (JS arrays, ctypes bytes): same core code, no copy (X6) */
BCLIBC_API int32_t BCLIBCFFI_traj_get_at(const BCLIBCFFI_BaseTrajData *steps, int32_t count, int32_t key, double value,
        double start_from_time, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_traj_get_at_slant_height(const BCLIBCFFI_BaseTrajData *steps, int32_t count,
        double look_angle_rad, double value, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_traj_interpolate_at(const BCLIBCFFI_BaseTrajData *steps, int32_t count, int32_t idx,
        int32_t key, double value, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
```

The X6 core change (class (c)) [r2: rewritten for the Hermite-step convention]:
- Move the bodies of `BaseTrajSeq::get_at`, `get_at_slant_height`, `interpolate_at` and `try_get_exact` (r1: traj_data.cpp:403-632 [A]; now `get_at` :447,
  `get_at_slant_height` :540, `interpolate_at` :615, `try_get_exact` :681 [V57]) into free functions over `(const BCLIBC_BaseTrajData*, ssize_t n)`.
- **The free functions must call the Hermite path**, exactly as the members do now: `hermite_step::at_key` / `at_slant` (new header
  `include/bclibc/hermite_step.hpp`, used at traj_data.cpp:115, :587, :653 [V57]) on the step (idx-1, idx) or (idx, idx+1) that brackets the value, and the
  3-point PCHIP (`interpolate3pt_vectorized`, :591, :657) **only as the fallback** when no step brackets it. A refactor that moves the pre-58c3172 3-point body would change results.
- The member functions delegate to them. Free function and member give **bit-identical** results at the same commit; a test checks it.
- Results are **not** bit-identical to bclibc 409672c: since 58c3172 / 928d35f / 75cf085 every step query (`find_apex`, `integrate_at` for every key, `BaseTrajSeq::get_at`,
  `get_at_slant_height`, `interpolate_at`, `BaseTrajData::interpolate`, the FFI `dense_get_at*` and `base_traj_interpolate*`) uses the cubic Hermite of the step
  (positions and velocities at its ends, velocity = derivative of the position polynomial, Mach linear). The 409672c outputs differ from HEAD by design (the
  audit measured up to 0.008 s / 19 ft for the adaptive methods [A, not re-run]). Any golden made at 409672c is stale (4.3, BC1).
- `BCLIBCFFI_interpolate_trajectory_data` stays a 3-point (PCHIP or linear) interpolation: a trajectory record carries no velocity (header text at bclibc_ffi.h:566-571 [V57]).
- v2's `denseSeq` copy (r1: ffi.cpp:615-620, 1379, 1398; [V57]: definition :617-622, uses :1391 and :1410) is removed.

**Stateless helpers**

The semantics are those of v2. The only changes are the status codes (§1.3) and `int32_t` indices.

```c
BCLIBC_API double  BCLIBCFFI_get_correction(double distance_ft, double offset_ft);
BCLIBC_API double  BCLIBCFFI_calculate_energy(double weight_grain, double velocity_fps);
BCLIBC_API double  BCLIBCFFI_calculate_ogw(double weight_grain, double velocity_fps);
BCLIBC_API double  BCLIBCFFI_hermite(double x, double xk, double xk1, double yk, double yk1, double mk, double mk1);
BCLIBC_API double  BCLIBCFFI_interpolate_3pt(double x, double x0, double x1, double x2, double y0, double y1, double y2);
BCLIBC_API int32_t BCLIBCFFI_interpolate_2pt(double x, double x0, double y0, double x1, double y1, double *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_base_traj_interpolate(int32_t key, double value, const BCLIBCFFI_BaseTrajData *p0,
        const BCLIBCFFI_BaseTrajData *p1, const BCLIBCFFI_BaseTrajData *p2, BCLIBCFFI_BaseTrajData *out, BCLIBCFFI_Error *err);
BCLIBC_API int32_t BCLIBCFFI_interpolate_trajectory_data(int32_t key, double value, const BCLIBCFFI_TrajectoryData *t0,
        const BCLIBCFFI_TrajectoryData *t1, const BCLIBCFFI_TrajectoryData *t2, int32_t flag, int32_t method,
        BCLIBCFFI_TrajectoryData *out, BCLIBCFFI_Error *err);
```

[r2] `BCLIBCFFI_base_traj_interpolate` has **no method argument** (checked in `bclibc_ffi.h:1007` [V57]; it is `key, value, p0, p1, p2, out, err`): it is the
Hermite-step convention of `BCLIBC_BaseTrajData::interpolate` (commit 58c3172: the two steps (p0,p1) and (p1,p2); the step that brackets the value gives the Hermite
cubic, and the 3-point PCHIP interpolates every field only when neither step brackets it; equal key values give `ERR_DOMAIN` with f64_0, f64_1 = the first two key
values). The v2 doc states it at :999-1006. v3 keeps the signature and moves the wording into the v3 header. Python mirrors it (py 6959497).
`BCLIBCFFI_interpolate_trajectory_data` keeps its `method` argument (3-point PCHIP or linear).

**Total: 45 exported symbols** (2 general, 4 lifecycle, 7 state, 12 operations, 9 seq, 3 span, 8 helpers) (v2 has 50 [A]). The set is uniform: one call per C++ method, no fixed/adaptive asymmetry.

**1.5.2 The eight engine operations of the Python spec against the 12 v3 operations [r2]** (`EngineProtocol` in `py_ballisticcalc/generics/engine.py:37`
has eight methods since py 7cb53c3: `integrate`, `zero_angle`, `zero_point`, `find_zero_angle`, `find_zero_point`, `find_apex`, `find_max_range`, `integrate_raw_at`; checked by
`tests/test_engine_api_conformance.py`). [V57 where marked]

| Spec method | v3 symbol(s) | Note |
|---|---|---|
| `integrate(shot, range, dist_step, time_step, filter_flags, dense_output)` | `engine_integrate` (seq for `dense_output`) | covered |
| `zero_angle(shot, distance)` | `engine_zero_angle_with_fallback` (Newton, Ridder fallback; `def zero_angle` of OLD); `engine_zero_angle` is Newton only | covered |
| `zero_point(shot, distance)` | `engine_zero_point_with_fallback` + wrapper `has_point` check | covered |
| `find_zero_angle(shot, distance, lofted)` | `engine_find_zero_angle` (Ridder) | covered |
| `find_zero_point(shot, distance, lofted)` | `engine_find_zero_point` (Ridder) + wrapper `has_point` check | covered |
| `find_apex(shot)` | `engine_find_apex` + `engine_trajectory_data_from_base(flag = APEX)` | covered; the C++ raw point is `BaseTrajData`, the spec returns a `TrajectoryData` |
| `find_max_range(shot, angle_bracket_deg)` | `engine_find_max_range(low_deg, high_deg, ...)` | covered; the wrapper unpacks the tuple (D8); bracket pass-through semantics in section 8 (c) |
| `integrate_raw_at(shot, key_attribute, target_value)` | `engine_integrate_at(key, value, raw_out, full_out)` | covered by the **same** symbol: it returns the raw `BaseTrajData` and the full `TrajectoryData` together; the spec's name `integrate_raw_at` is the wrapper's, no separate `_raw_` symbol is needed |

The other four v3 operations (`error_at_distance`, `init_zero_calculation`, `range_for_angle`, and `engine_zero_angle` Newton-only) are core and solver internals that
the protocol does not list; they stay in the descriptor because the old exts had them as cdef methods (1.9).
**Gaps found:** none in the ABI operation set. Two items outside it: (i) the protocol's `integrate_raw_at` has no extra ABI work, but the wrapper must map code 4 to
`InterceptionError` with `(raw, full)` (2.1); (ii) the tiny side has no engine for `find_apex` / `find_max_range` in the wasm-py driver surface [NC: the driver was not opened]
and TB1 must cover both tiny point entries (2.5).

### 1.6 `get_layout` (an index and self-consistency aid only, per decision 1)

`get_layout` lists, for every struct of §1.4 in header order:
- `sizeof`;
- the `offsetof` of every member.

`BCLIBCFFI_LAYOUT_FIELD_COUNT` is defined in the header.

[phase 2] The table is written once, as a list of `sizeof` / `offsetof` expressions over the header's own types (`src/ffi/bclibc_ffi_v3.cpp`), so it cannot drift from the header; `BCLIBCFFI_LAYOUT_FIELD_COUNT` is a literal in the header, tied to the table by a `static_assert`, and `tests/test_ffi_layout.c` re-derives the whole table from `offsetof` in its own file and compares. A generator (`layout_gen.py`) would add a second source of truth and no check that these do not already give, so it is dropped.

The format question is open question **r1-Q4**. Because the offsets of §1.4 are the same on every target except for pointers, a reader can also hard-code them and treat `get_layout` as the check.

### 1.7 Error and message conventions

- **On entry**, every fallible function sets `code = 0`, `message[0] = 0`, `f64_* = 0` and `i32_0 = 0`.
  - The interception payload is written only on INTERCEPTION. It is not cleared, which saves 192 bytes of stores per call; it is valid only when `code == 4`.
- **`message` is the core `what()` text verbatim** (ASCII), truncated to 511 bytes. [r2] The core puts a kind prefix on some messages ("Value error (...)", "Runtime error (...)";
  for example the gravity message and the `find_apex` barrel <= 0 text); the py exts strip it before raising (`strip_core_decoration`, `exceptions.pxd:38` [V57], pbc-c8b 19f4352)
  to match the pure-Python engines' text.
  - [DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation] [r3]. **The ABI does not strip.** `Error.message` equals `what()` for every code, so the C oracle compares it bit for bit and no C++ code needs to know the core's prefixes.
  - **The rule each wrapper implements** (the pbc-c8b `strip_core_decoration`, `exceptions.pxd:38-55` [V57 read in r3]; exact form [amendment A2]): if the message starts with `"Value error ("` or `"Runtime error ("`, drop that prefix
    and the **last** `)` of the message (`rfind`) and keep the text after it, e.g. `"Value error (X)."` -> `"X."`, `"Runtime error (X)"` -> `"X"`; any other text, including the
    complete messages of the zero-finding errors, passes through unchanged.
    - Condition: `close = message.rfind(")")` must be **strictly greater than `len(prefix)`**. Otherwise (no `)`, or the only `)` is the one directly after the prefix) the message is unchanged: `"Value error ()"`, `"Value error ()."` and `"Runtime error ()x"` stay as they are (the old code, `if close > len(prefix)`; the first wording of this plan would have given `""` / `"x"`).
    - Result: `message[len(prefix):close] + message[close + 1:]`. Vectors: `"Value error (X). Out of range"` -> `"X. Out of range"`; `"Value error (a) b (c)"` -> `"a) b (c"` (the last `)`); `"Value error (no close"`, `"Value error(X)"` unchanged.
    - **Truncation.** A message cut at 511 bytes has lost its closing `)`: the rule runs on the cut text unchanged and removes the last inner `)` if one lies after the prefix (`"Value error (a (b) c"` -> `"a (b c"`), else leaves the text. No prefixed core message is near that length (gravity text 159 bytes, `engine.cpp:113`), so it does not occur; wrappers do not special-case it. The zero-finding texts are at most 255 bytes.
    - **Scope.** Engine operations only (`BCLIBCFFI_engine_*` messages), as the old `raise_engine_error`. `raise_std_error` (the sequence and the interpolation functions: `traj_seq_*`, `traj_*`, `base_traj_interpolate`, `interpolate_*`) never stripped, and the `ZeroDivisionError` of the static `interpolate` carries the core text as it is. OutOfRange text is not normalised on purpose (Python reports the caller's unit, the core feet plus ". Out of range"; documented).
  - Cython already has the rule. ctypes, Dart, JS, the tiny drivers and micropython add it where they show the text to a user who compares it with Python's; each wrapper has one test that pins a decorated input and its stripped output.
  - `test_ffi_errors` (4.3) asserts the **verbatim** text (the prefix is present) for the gravity case and the `find_apex` barrel <= 0 case.
  - The layout, codes and payloads are the same under either choice.
  - ZeroFindingError carries its own text (1.3, 1.5.1); the wrapper passes `err.message` as its `reason`.
  - Messages that originate in the ABI read `"BCLIBCFFI_<function>: <reason>"`.
  - Wrappers that must reproduce Python texts own those texts. The only such text today is the has_point message, `"Zero-angle fast path did not evaluate a trajectory point"`, which is raised by the wrapper (decision 2). It is identical in OLD base_engine.pyx:188,263 and the spec base_engine.py:801,992 [V].
- **Payload fields per code** are as listed in §1.3. v2's `setEngineError` mapping (ffi.cpp:94-165 [V]) is kept, and SolverInterception is added.

### 1.8 Thread safety (header statement)

- The library holds no global mutable state. Distinct engines and seqs may be used concurrently from any threads.
- **One engine must not be used by two threads at once.** That covers any two calls on the same `eng`, including `set_shot` with an operation, and reads of the records pointer.
  - The core's recursive `engine_mutex` (engine.cpp:145-1108 [V57]; r1 said :123-921) stays. It is not an ABI guarantee, because `set_*` and the records buffer are outside it. This is the same as old exts, where `_init_trajectory` wrote outside the mutex [A §2.9].
  - [amendment A5] Reading `*out_records` (for example the exts loop that builds Python objects from it, which allocates and can let another thread run in a GIL build) while another thread calls `integrate` on the same engine is a **use-after-free**, not just a wrong value. The wrapper copies the rows (`memcpy` into its own buffer) while it holds its lock for that engine, then releases the lock. The old code converted a local vector, so this hazard is new with the borrowed pointer.
- A seq allows concurrent `const` calls. `append`, and `integrate` into the seq, need exclusive access.
- Tolerance setters are atomic in the core (cash_karp.hpp:207-210 [V]), but under the rule above they are still "one thread per engine".
- `*_destroy` may run on any thread (Dart NativeFinalizer, JS GC, Python finalizers), but never concurrently with another call on the same handle.

### 1.9 Old C++ exts to ABI v3 (mapping; this table is also the test checklist)

| Old exts (C++ `_this` / Cython) | Evidence | ABI v3 | Per call or per engine (as old) |
|---|---|---|---|
| `BCLIBC_BaseEngine _this` (cdef field) | base_engine.pxd:149-156 [V] | `BCLIBCFFI_Engine *_this` (cdef field; created in `__cinit__`, destroyed in `__dealloc__`) | per engine |
| base `__cinit__`: empty `integrate_func`; ops give LogicError, i.e. RuntimeError | pyx:85-94 [V], audit B11 | `engine_create` (method NONE) | per engine |
| subclass `__cinit__`: `_this.integrate_func = BCLIBC_integrateRK4` / `function_assign_ref(.., self._integrator)` | engines.pyx:32-71 [V] | `engine_set_method(m)` (the integrator lives in the descriptor) | per engine |
| `_DEFAULT_TIME_STEP` cdef (1.0 base; 0.0025 / 0.5 / 0.001) | engines.pyx:33-66 [V] | wrapper cdef field; it reaches the core as `Shot.calc_step = DTS * cStepMultiplier` (pyx:118-120,434 [V]) | read per call |
| `_relative_tolerance` / `_absolute_tolerance`, pushed into the integrator in `_init_trajectory` | engines.pyx:128-138 [V] | wrapper cdef fields with the same Python setters and messages; `engine_set_tolerances` (§2.1 says when) | old: per call |
| `_this.config = BCLIBC_Config_from_pyobject(self._config)`; `gravity_vector` | pyx:427-429 [V] | `engine_set_config` | **per call** |
| `_this.shot = BCLIBC_ShotProps_from_pyobject(shot, get_calc_step())`: drag table read, curve built, winds | pyx:431-434; bind.pyx:158-238 [V] | `engine_set_shot` (drag table read and copied every call; no table cache, per R3) | **per call** |
| `_APEX_IS_MAX_RANGE_RADIANS`, `_ALLOWED_ZERO_ERROR_FEET` (module cdef, read at import) | pyx:51-52 [V] | parameters of every zero/apex/max-range operation (Q6: import-time or per call) | per import (old) |
| `integration_step_count` property, live | pyx:108-116 [V] | `engine_get_step_stats().integration_step_count` | live |
| adaptive `get_step_stats()`: snapshot after a successful `integrate()` only | engines.pyx:140-165,217-225 [V] | `engine_get_step_stats().accepted/rejected`, read by the wrapper right after a successful integrate and stored in `_last_*` | snapshot (wrapper) |
| `integrate_filtered(..., &dense._this or NULL)` + records vector | pyx:311-320 [V] | `engine_integrate(..., seq or NULL, &recs, &n, &reason)` | per call |
| `integrate_at(key, v, raw, full)`; payload in the error | pyx:594-599; exceptions.pxd:72-77 [V] | `engine_integrate_at`; `err.raw_data/full_data` | per call |
| `find_apex(apex)` then `TrajectoryData::from_base(shot, apex, APEX)` | pyx:523-537 [V] | `engine_find_apex` + `engine_trajectory_data_from_base` | per call |
| `error_at_distance` | pyx:404-411 | `engine_error_at_distance` | |
| `init_zero_calculation` | pyx:454-458 | `engine_init_zero_calculation` | |
| `find_max_range(lo, hi, APEX)` | pyx:505-511 | `engine_find_max_range` | |
| `zero_angle_with_fallback` (`def zero_angle`) | pyx:226-231 | `engine_zero_angle_with_fallback` | |
| `zero_angle` (cdef `_zero_angle`, Newton) | pyx:557-563 | `engine_zero_angle` | |
| `find_zero_angle(d, lofted, ..)` | pyx:478-484 | `engine_find_zero_angle` | |
| `zero_point_with_fallback`, then `if not has_point: raise SolverRuntimeError(..)` | pyx:257-264 | `engine_zero_point_with_fallback` + `has_point` check in the wrapper | |
| `find_zero_point(d, lofted, ..)` + `has_point` check | pyx:182-189 | `engine_find_zero_point` + wrapper check | |
| `integrate(range, handler, reason)` (cdef `_integrate` with a C++ handler) | pyx:601-626 | **not mirrored**: a C++ handler cannot cross a C ABI without a callback per step, which would cost speed [INF]. Its one concrete use, the dense `BaseTrajSeq` handler, is `engine_integrate(seq)`. | – |
| `range_for_angle` (core only) | engine.hpp [V] | `engine_range_for_angle` | |
| `CythonizedBaseTrajSeq._this` (`BCLIBC_BaseTrajSeq`): `append`, `[]`, `interpolate_at`, `get_at`, `get_at_slant_height` (in place) | traj_data.pyx:27-101 [V] | `traj_seq_*` on the handle (in place) | |
| `raise_engine_error` / `raise_std_error` kind to exception | exceptions.pxd:39-81 [V] | status codes §1.3 | |

What is per call and what is per engine follows old exactly:
- **Per call:** config, shot, drag table and calc_step.
- **Per engine:** method, integrator and DTS.
- **Per import:** the two constants (unless Q6 says otherwise).
- **Cached nowhere:** the drag-table data. cabi's reuse of the allocation stays allowed, as maintainer rule R3 accepted.

---------------------------------------------------------------------------------------------------------------------------
## 2. Impact per consumer

### 2.1 exts (Cython): `py_ballisticcalc.exts`

**State and early binding.**
- `cdef class CythonizedBaseIntegrationEngine` keeps the old fields:
  - `cdef double _DEFAULT_TIME_STEP`;
  - `cdef public object _config`;
  - `cdef list _table_data`;
  - `cdef BCLIBCFFI_Engine *_this`.
- It adds `cdef BCLIBCFFI_Config _cfg`, the copy that `get_calc_step` reads, as old read `_this.config`.
- Adaptive subclasses keep `_relative_tolerance`, `_absolute_tolerance`, `_last_accepted` and `_last_rejected`.
- A `.pxd` declares the classes, their fields and the old cdef methods for early binding through the vtable:
  - `get_calc_step`, `_init_trajectory` (`except -1`), `_init_zero_calculation`, `_find_zero_angle`, `_zero_angle`, `_find_max_range`, `_find_apex`, `_error_at_distance`, `_integrate_raw_at`;
  - `_integrate` with a v3 signature (seq plus reason).
- Public methods stay `def` over these, with no `cpdef`.
- Which modules and pxd files exist is open question **Q10**.
- [r2, r3] **The test harness** `_test_engine.pyx` (`CythonEngineTestHarness`; built by `setup.py` as `_test_engine`, `CPP_EXTENSION_DEPS` line 208 [V57 in pbc-c8b]) reads `self._this.shot.*`
  (`drag_by_mach`, `atmo.update_density_factor_and_mach_for_altitude`, `spin_drift`, `update_stability_coefficient`, `cant_*`, `muzzle_velocity`, `weight`) and is used by `tests/test_python_parity.py` and `tests/test_memory_leak.py`.
  With `BCLIBCFFI_Engine *_this` opaque there is no `_this.shot`. [DECIDED: audit Q4 = drop the harness, 2026-12-03, by the orchestrator under the user's delegation] [r3]:
  - **`_test_engine.pyx` is dropped**: the file is deleted and the `"_test_engine": _TEST_DEPS` entry leaves `CPP_EXTENSION_DEPS` in `setup.py`. No accessor is added to the ABI: the symbol count stays **45**.
  - Its two users are re-expressed through the stateless helpers and the public engine API; the assertion-by-assertion list is in 4.2.
  - **Derived consequence [r3, found while reading the tests]:** `_test_helpers.pyx` has the same dependency. `shot_props_addr`, `init_shot`, `free_shot`, `drag_eval_current` read `e._this.shot` and every other
    evaluator takes a raw `BCLIBC_ShotProps *` address. `test_memory_leak.py` imports `free_shot`, `shot_props_addr`, `introspect_shot` from it. So `_test_helpers` shrinks to the one function that does not need
    the core's `ShotProps`: `make_base_traj_data` (used by `tests/test_trajectory_data_exts.py`; it builds a `CythonizedBaseTrajData` and is re-implemented over the wrapper's `BCLIBCFFI_BaseTrajData`), and the
    engine and address functions are deleted with the harness. If the orchestrator prefers to keep `_test_helpers` wider, that is a separate decision (it would again include the core in the wheel).

**Per-call path, by the old shape.**
- `_init_trajectory(shot)`:
  - copies `self._config` into `_cfg` with C coercion (`c.cMaxIterations = cfg.cMaxIterations` into `int32_t`), which raises TypeError at the call, as old did (Q7);
  - fills a `BCLIBCFFI_Shot` (the fields of bind.pyx:168-232), with `calc_step = self._DEFAULT_TIME_STEP * _cfg.cStepMultiplier`;
  - calls `engine_set_config` and then `engine_set_shot`.
- The operation runs `with nogil:`, as old did.
- `set_shot` itself can run nogil once the struct is filled. Old held the GIL there, which makes no observable difference.

**Tolerances.**
- The Python setters keep the old validation and messages (engines.pyx:107-126 [V]).
- Old pushed the values into the integrator on every call. v3 calls `engine_set_tolerances` in the setter.
  - Observable behaviour is identical: the Python check runs first and the core accepts the same set.
  - It saves one C call per operation.
- If the maintainer wants it literal, the call goes into `_init_trajectory`; that costs about 0 [INF].

**Results.**
- **Errors** [r2]: ZeroFindingError reason = `err.message`; INVALID_ARGUMENT from `check_gravity` maps to ValueError; non-finite state is SOLVER_RUNTIME; decoration stripping
  is done by the wrapper ([DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation] [r3]; 1.7): the exts keep `strip_core_decoration` in `raise_engine_error`, the ABI returns the core text verbatim.
- **Records:** a loop over the borrowed `recs[i]` builds `TrajectoryData` as cabi does today (`_traj`). Nothing to free.
- **Dense:**
  - `CythonizedBaseTrajSeq` owns a `BCLIBCFFI_TrajSeq*` (`__cinit__` creates it, `__dealloc__` destroys it).
  - `integrate` creates one per call when `dense_output` is set, as old did (pyx:306-307), and passes it in.
  - This deletes cabi's `_adopt` / `_own` / `_lib` copy logic (audit F2, §2.9).
- **`zero_point` / `find_zero_point`:** `if not out.has_point: raise SolverRuntimeError(...)`.
- **`integrate_raw_at`:**
  - On code 4, raise `InterceptionError(msg, (CythonizedBaseTrajData(err.raw_data), TrajectoryData(err.full_data)))`.
  - Other codes use the old mapping.

**Status to Python exception (normative for the exts and the ctypes wrapper) [amendment A3].** `msg` is `err.message` after the strip rule of 1.7 for the `engine_*` calls and the verbatim core text for the sequence, span and interpolation calls. The reading of the old code: `exceptions.pxd:77-106` (`raise_engine_error`), `result.pxd:39-52` (`raise_std_error`), `traj_data.pyx:230`, ctypes `_native.py:413-433`.

| Status | Name | Python exception |
|---|---|---|
| 0 | OK | no exception (but see the reason rule and `has_point` below) |
| 1 | SOLVER_RUNTIME | `SolverRuntimeError(msg)` |
| 2 | OUT_OF_RANGE | `OutOfRangeError(Distance.Foot(f64_0), Distance.Foot(f64_1), Angular.Radian(f64_2), msg)` |
| 3 | ZERO_FINDING | `ZeroFindingError(f64_0, i32_0, Angular.Radian(f64_1), msg)` (`f64_0` is a plain float in ft; the false-root check shares the code) |
| 4 | INTERCEPTION | `InterceptionError(msg, (BaseTrajData(err.raw_data), TrajectoryData(err.full_data)))`; read the payload only when `code == 4` (a reused `Error` keeps stale bytes) |
| 5 | reserved | never returned; handled as unknown |
| 6 | DOMAIN | `ValueError(msg)`; **exception:** the static `BaseTrajData.interpolate` (`base_traj_interpolate`) raises `ZeroDivisionError(msg)` |
| 7 | INVALID_ARGUMENT | `ValueError(msg)` |
| 8 | OUT_OF_BOUNDS | `IndexError(msg)` |
| 9 | LOGIC | `RuntimeError(msg)` |
| 10 | RUNTIME | `RuntimeError(msg)` |
| anything else (5, a code a newer minor adds) | | **`RuntimeError(msg)`** (the exts rule; ctypes returned `SolverRuntimeError` and changes to this, so an `except SolverRuntimeError` handler never swallows an ABI mismatch) |

- `HitResult.get_at` (`trajectory_data.py:1209`) falls back to the Python search when the native `get_at` raises one of `(ValueError, IndexError, RuntimeError, ArithmeticError)`. The mapping is load-bearing: DOMAIN (fewer than 3 steps) must be `ValueError`, OUT_OF_BOUNDS `IndexError`, LOGIC `RuntimeError`. `SolverRuntimeError` is a `RuntimeError`, so the unknown-status choice does not break it.
- **`has_point == 0`** (status OK from `engine_zero_point_with_fallback`, `engine_find_zero_point`; `point` is all zero bytes, `angle_rad` is valid): the wrapper raises `SolverRuntimeError("Zero-angle fast path did not evaluate a trajectory point")`, the text of the Python reference (`base_engine.py:1049, 1312`; the exts `base_engine.pyx:188, 263`), character for character. A `zero_angle` call must use the angle entry points, not these.
- **Termination reason on OK** [amendment A6]: 1 gives no range error; 2, 3, 4 give `RangeError.MinimumVelocityReached`, `MaximumDropReached`, `MinimumAltitudeReached`; 0, 5 or any other value is an error (`RuntimeError`), not a silent success (the exts mapped 0 to `RangeError("Unknown")` and 5 to success, ctypes 0 to success).
- The old `raise_engine_error` applied the strip to every message of an engine call; ZeroFinding and OutOfRange texts do not start with a prefix and pass unchanged (the OutOfRange text keeps the core's feet text on purpose).

**Restore the old surface (wrapper-only items, audit §1 class (a)).**
- Take one config argument in `__cinit__` and `__init__` (B6).
- No config load in `__init__` (B8).
- Docstrings and embedsignature (B10).
- `get_calc_step` and `_init_trajectory` back to cdef (C8, C9).
- No `_METHOD` / `_ADAPTIVE` (C11). The method is set by the subclass `__cinit__` through `set_method`.
- `get_step_stats` only on adaptive engines (C7).
- A `tuple` argument for `find_max_range` (D8).
- `__getitem__(idx: int)` messages (F5).
- An eager import, `__core_version` and `__exts_version` (A4, A5).
- Stubs restored from old `base_engine.pyi`, `engines.pyi`, `traj_data.pyi` (A15).

**Build and files.**
- `setup.py` `CORE_NAMES` follows the new ffi file. `-fno-exceptions -fno-rtti` stays.
- `regenerate_bindings.py` regenerates `_bcffi.pxd` (the declarations stay `nogil`).

**GIL and threads.**
- `freethreading_compatible=True`, as old.
- A shared engine across threads races exactly as old did (§1.8). Whether to add a wrapper lock is open question **Q12**.

### 2.2 ctypes (`py_ballisticcalc.ctypes`, only what the ABI forces; its design is reviewed separately)

**Lifecycle.**
- `_Scratch` (`_native.py:171-196` [A]) gains `engine = create(); set_method(m)`.
- It is freed by `weakref.finalize(engine_obj, lib.BCLIBCFFI_engine_destroy, handle)`. That works on PyPy and GraalPy, which defer finalization but call it eventually [INF].

**Calls.**
- Each call becomes `set_config`, then `set_shot` (the reused `_Curve` arrays and wind array stay valid), then the operation.
- `_fill_shot` loses `config` and `method` and gains `calc_step` (fixes T4: `DEFAULT_TIME_STEP` reaches the step).

**Records.** `string_at(recs, n*128)` plus `iter_unpack("15dii")` over the borrowed pointer: the same single copy as today, and no free.

**Dense.**
- Per integrate: create a seq, then `traj_seq_data`, then copy into `bytes` (today's design: no finalizer dependence), then destroy at once.
- `_DenseSeq.get_at` calls the span function `traj_get_at` over its bytes. Today's v2 call copied the whole array each time (X6), so this is an improvement.

**Errors.**
- [r2] Pass the ZeroFindingError text as the reason; message decoration is the wrapper's ([DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation] [r3]; 1.7): `_raise` strips the "Value error (" / "Runtime error (" prefix.
- `_raise` reads `err.raw_data/full_data` for code 4, giving `(BaseTrajData, TrajectoryData)` (fixes T15).
- `has_point` raises (fixes T16) with the text and exception of the table in 2.1.
- GENERIC is removed from `_ERROR_TYPES`.
- [amendment A3] The mapping is the table of 2.1. Differences from the current `_raise`: an unknown status (and 5) is `RuntimeError` (today `SolverRuntimeError`); a reason of 0 or 5 on OK is an error (today 0 is silent); the static interpolate maps DOMAIN to `ZeroDivisionError`; the message strip of 1.7 is applied to `engine_*` calls only.
- [amendment A4] The version check uses the `BCLIBCFFI_ABI_VERSION_*` macros embedded at generation time against the numeric prefix of `get_version()` (rule in 1.1), not the git describe docstring; regenerate with `-D BCLIBC_FFI_PARSE_ONLY` (not `-D BCLIBC_API=`, which warns on the v3 header).

**Checks.**
- Regenerate ctypesgen.
- Replace the index-43 probe (`_native.py:99-115` [A]) with a layout check that **raises** on mismatch.
- Version check: major.minor as R14, which now means 3.x.

**GIL.** ctypes releases the GIL on every call, as now.

### 2.3 dart-bclibc (native through `@Native` bindings, web through wasm)

**Native.**
- Regenerate `bclibc_bindings.g.dart` with ffigen.
- Generate symbol addresses for the two destroy functions (ffigen `functions: symbol-address: include:`) [NC: exact ffigen option name to confirm].
- Add `class BcEngine implements Finalizable`:
  - `create` + `set_method`;
  - `NativeFinalizer(Native.addressOf(BCLIBCFFI_engine_destroy).cast())`, attached with `externalSize`;
  - an explicit `dispose()` that detaches and destroys.
- `BcTrajSeq` works the same way.
- `AsyncCalculator` runs each call in `Isolate.run` (async_engine_io.dart:3-36 [V]). The engine is created and destroyed inside that isolate: it is never shared, so the thread-safety rule holds.
- `BcCalculator` (sync) keeps one engine per method, lazily.

**Web.**
- `bclibc_ffi_web.dart` `_Layout` (v[0]..v[99], `fieldCount = 100` [A]) is regenerated against the v3 layout.
- Each operation runs `create` + `set_method` once per method per module (cached; JS has a single thread). That needs no FinalizationRegistry for engines; there are at most 6.
- Dense: copy out through `traj_seq_data` and destroy (today's model, `using(arena)`).

**Python driver (`python/src/dart_bclibc/pybc.py`).**
- `zero_angle` must call the native zero-*angle* path, not `zero_point[0]` with a blanket `except SolverRuntimeError` (plan_canon 4.2 [A]). With has_point raising, close targets would otherwise always fall back. That is open question **Q15**.

**Also.**
- `BcException.fromStatus`: drop GENERIC; read the interception payload (optional: Dart has no `integrate_raw_at` API today). [r2] Decoration stripping in `fromStatus` ([DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation] [r3]; rule in 1.7).
- `scripts/ci/verify-bclibc.sh` pin line.

### 2.4 js-ballistics (wasm)

**ABI side.**
- `abi.ts` LAYOUT lists follow §1.4 (the names stay those of the header; only `Config` is renamed, `stepMultiplier`, per research_ffi_generation §2 [A]).
- `LAYOUT_FIELD_COUNT` takes the new count.
- `bclibc.ts` drops `has_point: true` (bclibc.ts:259 [A]) and reads the member.
- `integrate_shot` becomes `engine_integrate`, which fixes the silently ignored error (X5, bclibc.ts:411 [A]).

**Lifecycle.**
- One cached engine per method per module instance, with an explicit `Bclibc.dispose()` that destroys them. JS is single-threaded, there are at most 6 engines, and module lifetime is the page lifetime.
- Dense: copy out and destroy, as today.
- `denseGetAt` becomes `traj_get_at` over its written steps (today the same array is written per query; that cost stays unless the steps move into a kept seq).
- A long-lived seq per `HitResult` would need a FinalizationRegistry plus `dispose()`. I recommend it only if a profile shows the copy-back to matter [INF].

**Errors.** `errorFromStatus` drops GENERIC; `lastData` takes the payload for code 4. [r2] Decoration stripping in `errorFromStatus` ([DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation] [r3]; rule in 1.7).

### 2.5 tiny_bclibc (behaviour only; its own C99 API, error codes and `real_t` stay; decision 6)

**TB1. `tiny_bclibc_find_zero_point` must fail on the fast paths.**
- The fast paths are: target within the allowed zero error, and target inside the close-target cutoff (r1: engine.h:1876-1887; [r2, V57]: `tiny_bclibc_find_zero_angle` :2163-2198, with the two fast paths at :2181-2190, and the same two in `tiny_bclibc__find_zero_angle_ridders` :1805-1812).
- The function must return `TINY_BCLIBC_ERR_RUNTIME` (the "solver runtime" class; base_types.h:31-39 [V57]; the enum values are unchanged) with `last_error` = `"Zero-angle fast path did not evaluate a trajectory point"`.
- Today it re-integrates and always returns a point (r1: engine.h:1890-1925; [r2, V57]: `tiny_bclibc_find_zero_point` :2233-2249 calls `tiny_bclibc_find_zero_angle` and then `tiny_bclibc__zero_point_at_angle` :2202-2230). TB1 is **still needed** on 57bc92f.
- [r2, new gap] The same holds for the new Ridder-only entry `tiny_bclibc_find_zero_point_ridder` (:2268-2285, commit 31f0048): it re-integrates after the fast paths of `_find_zero_angle_ridders`
  and returns a point where the C++ `find_zero_angle_ridder` sets `has_point = false` (engine.cpp:1114). TB1 must make **both** point entries return `TINY_BCLIBC_ERR_RUNTIME` with the same text; r1 named only the first.
  The Python spec `find_zero_point` is the Ridder path, so the Ridder entry is the one the wasm-py driver must call (2.6).
- Needed by the spec test of §4.1 (S1) when it is run through tiny-bclibc-wasm-py, whose `zero_point` and `find_zero_point` call it (pybc.py:181-215 [V]).
- The vertical fast path: [NC] whether tiny has one. The implementer reads `tiny__zero_angle*` and applies the same rule if it does.

**TB2. Only if the DEFAULT_TIME_STEP spec test (S3) runs for tiny engines.**
- tiny's `calc_step = 0.0025 * cStepMultiplier` (r1: engine.h:787; [r2, V57]: engine.h:849).
- The driver can scale `cStepMultiplier`. A tiny `calc_step` input is needed only if the test demands bit equality.
- I recommend the driver-side scaling, because tiny is not bit-compared with Python.

**tiny facts for the descriptor docs [r2, V57 in tiny `README.md` and `engine.h`]:** tiny's `cMaxIterations` is stored but not read (fixed limits 50 Ridder, 40 Newton, 100 for max range, bracket 1e-5 rad);
the Ridder angle tolerance is 1e-5 rad in tiny (1e-7 in bclibc; a 1e-7 bracket cannot be resolved by single-precision floats above 1 rad); `tiny_bclibc_find_zero_angle` / `_point` are the
Newton-first pair (Ridder only as the fallback; Ridder is slow on microcontrollers), `tiny_bclibc_find_zero_angle_ridder` / `_point_ridder` (:2255, :2268) the Ridder-only pair that matches
the Python `find_zero_angle` / `find_zero_point` and reports OUT_OF_RANGE for a start below `cMinimumAltitude`. tiny mirrors C37 (`tiny_bclibc__set_aim`, :1514) and C38
(`tiny_bclibc__clip_bracket_to_reach`, :1765) and ignores the minimum velocity in max range, apex and zero point (646eb13).

**Not needed for the spec gate, so not done:**
- the interception payload (no tiny consumer exposes `integrate_raw_at`);
- status renumbering;
- the constants;
- the close-target fix, which is already on main (1f34a20 [V log]).

### 2.6 tiny-bclibc-wasm-py and micropython-bclibc (through tiny only)

**tiny-bclibc-wasm-py.**
- Bump the bclibc pin (to TB1).
- `find_zero_angle` must call the tiny *angle* solver (`tbw_find_zero_angle` [A]). Today it uses `zero_point[0]` (pybc.py:206-209 [V]) and would start raising at close range.
  [r2] The Python `find_zero_angle` is Ridder-only, so the driver should wrap the **Ridder** entry `tiny_bclibc_find_zero_angle_ridder`, not the Newton-first `tiny_bclibc_find_zero_angle`; its
  `zero_angle` maps to the Newton-first entry. The two new tiny entries must be added to the wasm export list (they are tiny API, outside the C ABI). The Ridder search is slow on microcontrollers: the micropython
  `find_zero_angle` keeps that cost, the Newton-first `zero_angle` does not.
- `zero_angle` drops the blanket fallback, or keeps it per Q15.
- Run the spec with `--engine` on DP, and SP per Q17.

**micropython-bclibc.**
- Bump the pin.
- Rebuild natmod, usermod and ffimod.
- `tiny_bclibc_mp.c` maps the new RUNTIME return of `zero_point` to the existing exception.
- Hand-port the close-target and zero_point-raises cases into `tests/test_bclibc.py`, or use fixtures (Q16).

---------------------------------------------------------------------------------------------------------------------------
## 3. Performance de-risking: the spike, to run BEFORE the header is frozen

**Why.**
- The benchmark gate (`scripts/benchmark.py`: two cases, "Trajectory" and "Zero at 2000 m" via `set_weapon_zero` [V]) is dominated by long integrations, so it cannot see per-call overhead.
- The real per-call costs of v3 are:
  - `create`/`destroy` (only for consumers that do not reuse an engine);
  - `set_config` (a 56-byte copy);
  - `set_shot` (`to_shot_props`: curve, Mach list and WindSock built each call, **the same work old did in `BCLIBC_ShotProps_from_pyobject`**);
  - the `toC` pass over the records.

**Spike, as throw-away code under `scratchpad/plan_v3/spike/`, no repository touched; about 2 days.**
1. bclibc scratch clone at **57bc92f** ([DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation] [r3]; r1 used 409672c; if `fix/ridder-zero-fixes` has moved past 57bc92f at spike time, clone 57bc92f anyway and re-record at the implementation start):
   - add `src/ffi/bclibc_ffi_v3_spike.cpp` with `engine_create/destroy/set_method/set_config/set_shot/set_tolerances/get_step_stats/integrate/zero_angle_with_fallback/find_zero_point` and `traj_seq_create/destroy/get_at`;
   - about 300 lines, reusing the v2 helpers `initEngineFromShot` and `toC`.
2. A copy of cabi `_native.pyx` where `CythonizedRK4IntegrationEngine` and `CythonizedCashKarpIntegrationEngine`:
   - hold `BCLIBCFFI_Engine *_this` created in `__cinit__` (`__dealloc__` destroys);
   - use the old cdef `_init_trajectory` shape and the borrowed records loop;
   - write dense output into a seq.
   Build in its own venv.
3. Measure on one pinned core (`taskset -c N`), GC suppressed as benchmark.py does. The venvs and runs:
   - OLD: `scratchpad/old/.venv`, cf13f5e;
   - OLD again: the A/A control;
   - FIX: `/home/user/pbc-fix2/.venv`, the old architecture on bclibc 409672c. It separates the cost of the zero fixes from the cost of the ABI; [r2] it is **not** the new base: [r3] rebuild FIX on 57bc92f (Q1 = A) (the exts submodule of pbc-c8b is already pinned to ce9aa77 [V57: `git ls-tree`]) so the ABI cost is separated from the zero-fix, Hermite and constant changes;
   - CABI: the current venv;
   - SPIKE.
   The scenarios:
   - S-gate: `benchmark.py -e cython+rk4 cython+rkck -w 200 -r 2000 -f json` (R19). The maintainer's "large warmup" may need more than 200: they decide the number.
   - S-short: a 100 m trajectory with a 10 m step, 2000 repeats. Per-call overhead dominates here.
   - S-dense: `dense_output=True` at 2000 m plus 1000 `HitResult.get_at` queries. This exposes X6 and checks that the seq is written in place.
   - S-raw: `integrate_raw_at('time', 0.5)`; and `find_max_range`; and `find_apex`. These are the extra entry points.
   - S-create: in C, `create + set_method + destroy` × 1e6, and `set_shot` × 1e5 with the G7 table (84 points [NC: count]).
   - S-reuse: in Python, a new `Calculator` per call against a reused one, which models the dart async isolate and JS per-call cases.
4. Expected results [INF; the spike measures them]:
   - create plus destroy about 0.1-0.5 µs;
   - `set_shot` a few µs, the same as old;
   - S-gate SPIKE within A/A of OLD (possibly faster than CABI, which today builds a fresh engine and does two mallocs per call);
   - S-dense SPIKE faster than CABI by O(n) per query.
5. **Exit criteria.**
   - SPIKE median ≤ OLD median + max(A/A spread, 1 %) for every scenario and method measured.
   - The Cython annotation report shows no Python interaction inside `_init_trajectory` beyond old's attribute reads (`cython -a`; `scripts/cythonization-report.py`).
   - If a criterion fails: profile (`perf record`). The candidate remedies are:
     - inline the records `toC` into the core filter;
     - add a `BCLIBCFFI_engine_set_shot_props_only` that keeps the curve when the table pointer and size are unchanged. That is a cache, so it needs a maintainer exception to R3.
   - Then decide **before** BC2 starts.
6. Keep the scripts and the numbers in a spike report. Discard the code.

**The gate for every later step** is R19, [r3] with the baseline of Q2 = A:
- **FIX on 57bc92f vs v3** (the old exts architecture against the v3 wrapper, same core), plus A/A, at 2000 repeats, on all six methods and both scenarios; "within noise" means median NEW <= median FIX + max(A/A spread, 1 %);
- OLD cf13f5e is run as an informative row (a gap to FIX is attributed to the core fixes, not to the ABI);
- plus S-short and S-dense as informative rows (a loss there needs a written reason);
- for ctypes: no regression against its own previous build (R10).

---------------------------------------------------------------------------------------------------------------------------
## 4. Tests first

### 4.1 py-ballisticcalc spec suite (`PB/tests`), engine-agnostic, run with `--engine=<ep>`

Files on master [V]: `test_zero_close_target.py`, `test_zero_downhill.py` (+ `zero_downhill_guard.py`), `test_zeros.py`, `test_exceptions.py`, `test_interface.py`, ...

New: `tests/test_engine_contract.py`. Native-only items are guarded by capability (`hasattr`), never by `isinstance` or a module prefix.

| Id | Test | Oracle | Fails today on | Passes after |
|---|---|---|---|---|
| S1 | `zero_point` and `find_zero_point` at 0.001 ft and inside the close cutoff raise `SolverRuntimeError` with the exact message; `zero_angle` / `find_zero_angle` return a finite angle | Python engines (base_engine.py:801,992 [V]) and OLD | CABI, ctypes (all-zero point [A D5/D7]), tiny-wasm-py (point re-integrated) | exts, ctypes, tiny after TB1 |
| S2 | `Calculator.aim` at 0.001 / 0.05 / 0.5 m raises where Python raises | Python | CABI (24 `calc/aim` diff cases [A]) | all |
| S3 | `DEFAULT_TIME_STEP` set on an instance, and in a subclass body or `__init__`, changes `get_calc_step()` and the trajectory exactly as the same subclass of the Python engine does (drop within 1e-9; Euler, RK4, Verlet) | Python engines of the same method | CABI (read-only [A C3]), ctypes (ignored [A T4]) | exts, ctypes |
| S4 | `integration_step_count` is an int that changes after every call that integrates (zero, apex, max_range, raw_at); exact values live in exts-own tests | weak spec property (the Python engine accumulates) | CABI (stale [A C5]) | exts |
| S5 | `InterceptionError.last_data` is a 2-tuple of non-None values, with `last_data[1].time > 0` and `last_data[0].time == last_data[1].time`, for `integrate_raw_at('mach', 0.0)` | OLD (11.6075 s for RK4 [A §6]) | CABI, ctypes (`(None, None)`) | exts, ctypes |
| S6 | `test_zero_downhill.py::test_unchanged_results` must not skip for a native engine | guard table | a cabi build **silently skips**: `GUARD` is keyed by `f"{__module__}.{__name__}"` (test_zero_downhill.py:246-249 [V]) and has only `py_ballisticcalc_exts.engines.*` keys (zero_downhill_guard.py:9-59 [V]); `_native` does not match | key by `__name__`, or fail when a native engine family has no entry; add ctypes keys |

### 4.2 exts-own and ctypes-own tests (`py_ballisticcalc.exts/tests`, `py_ballisticcalc.ctypes/tests`)

Golden data is recorded from **FIX on bclibc 57bc92f**: the old exts architecture (the pbc-c8b exts as they are, built against 57bc92f) in the FIX venv, and stored in `exts/tests/data/` (R17). OLD (cf13f5e) is not reachable by a v3 build
on 57bc92f for step counts and several values (max-range golden section follows Python with `cMaxIterations` iterations, lofted bound 89.9 deg, Ridder angle tol 1e-7, `find_zero_angle` returns `next_angle`; Hermite step queries; range limit waits for
3 integration steps; time rows before range rows; exact gravity and metre-to-foot constants; audit G4, G5, G11, G12). [DECIDED: audit Q2 = A, 2026-12-03, by the orchestrator under the user's delegation] [r3]:
- **The parity gate is "FIX on 57bc92f".** v3 must reproduce the current core: for `cant == 0` the old-API outputs and the v3 outputs are **bit-identical** (the method of 8 (g): before and after libraries, the same C baseline driver, text dumps diffed);
  for `cant != 0` and anywhere v3 deliberately changes behaviour (has_point raising in the wrapper, interception payload, `calc_step` reaching the step, X6), a difference is allowed only as a **per-row justified** entry that names the intended change; anything else fails.
- **OLD cf13f5e is an informative diff**, run in the same harness and never a pass/fail claim. Each OLD-vs-NEW difference that is explained by an intended core fix (C1..C42 of `decisions/c_register.md`: audit G4, G5, G11, G12 and the constants of section 8) is one allowlist row
  with its C-id; an unexplained OLD difference is reported, investigated, and either becomes a row or a bug. The allowlist is reviewed, committed with the goldens, and each row cites its C-id.
- The benchmark gate follows the same split (section 3): old-vs-new means FIX-on-57bc92f against v3 (same core, so the ABI cost is separated from the core's fixes); OLD cf13f5e is reported alongside as information.
- The FIX build and the v3 build must be on the same core: this is why Q1 = A.

- **`test_public_api.py`**: the API snapshot (audit §5.1). A golden JSON from OLD of `dir`, MRO, `__module__`, signatures, descriptor kinds, `__doc__` presence and constructor arity. Each allowlisted line carries its decision ID.
- **`test_native_parity.py`**: step counts after each call kind for 6 methods. [r3] The table is **re-recorded on FIX at 57bc92f** and is the gate (Q2 = A); the OLD table (audit §6 [A]: RK4 zero 46, max_range 12882, raw_at 200, apex 1323) is kept only as the informative
  column with allowlisted rows (G11, G12: `integration_step_count` after short-range shots changes 2 to 3; `cMaxIterations` is read by max range; `integrate_at(time, 0)` succeeds). The S5 value 11.6075 s (4.1) is an OLD number: re-record it on FIX at 57bc92f too.
- **`test_error_kinds.py`**: one forced case per status code and entry point; the exception type, message and payload as OLD:
  - `cMaxIterations=20.0` gives `TypeError` "'float' object cannot be interpreted as an integer" at the first call;
  - `None` / `'x'` config gives TypeError at the call, not at construction (audit §6 [A]).
- [r3] **`test_python_parity.py` and `test_memory_leak.py`** lose `_test_engine` (`CythonEngineTestHarness`); [DECIDED: audit Q4 = drop the harness, 2026-12-03, by the orchestrator under the user's delegation]. What must be re-expressed, assertion by assertion
  (the replacement for every item is written against the v3 wrapper; tolerances are the existing ones unless stated; items marked [NC] were not run and must be confirmed at implementation):

  `test_python_parity.py` (4 tests, harness methods `prepare`, `drag`, `density_and_mach`, `spin_drift`, `update_stability`, `energy`, `ogw`):

  | Test and assertion | Today (harness) | v3 replacement |
  |---|---|---|
  | `test_energy_and_ogw_parity`: `c_e == py_e`, `c_ogw == py_ogw`, rel 1e-11 | `BCLIBC_calculateEnergy/Ogw(shot.weight, v)` | **1:1**: `BCLIBCFFI_calculate_energy` / `calculate_ogw` (stateless helpers, in the 45) through the wrapper's helper; same tolerance. No loss. |
  | `test_spin_drift_and_stability_parity`: `c_stab` vs `sp.stability_coefficient` (1e-9); `c_val` vs `sp.spin_drift(t)` (1e-9) and monotonic in t | internal `shot.update_stability_coefficient()` and `shot.spin_drift(t)` | Through the public engine: integrate the same shot with `time_step` rows at t = 0.01..0.5 s once with the weapon twist and once with twist 0 (same everything else); the difference of the `windage` of the record at t equals `sp.spin_drift(t)` (converted to the record's unit) to 1e-9 relative [NC: if spin drift is added to the record only and not to the integration state, the difference is exact up to rounding]; monotonic in t kept. The stability coefficient is **not separately observable** through the ABI: it is covered through the spin-drift magnitude (spin drift is a function of it); the direct `c_stab` assertion moves to a **C++ ctest on the core** (`BCLIBC_ShotProps::update_stability_coefficient`, bclibc tests) [NC: whether such a core test exists]. |
  | `test_atmosphere_density_and_mach_parity`: `c_dens`, `c_mach` at 7 altitudes vs `shot.atmo.get_density_and_mach_for_altitude` (1e-6 / 1e-6), density non-increasing, mach > 0 | `shot.atmo.update_density_factor_and_mach_for_altitude(alt)` | Mach: integrate a short trajectory and read the record's `mach` and `velocity` and `height` at several heights/times: speed of sound = velocity / mach vs the Python `get_density_and_mach_for_altitude(altitude + height)[1]` (1e-6). Density is not in a record: the density-ratio assertion and the monotonic check move to the **C++ ctest** (core `BCLIBC_Atmosphere`, vacuum test `test_vacuum.cpp` and a new density table case) [NC]. |
  | `test_drag_curve_parity`: knot equality `c_val == CD * DRAG_CONST / bc` (1e-12) at every table knot, 300 random interpolated points vs `sp.drag_by_mach` (rel 1e-6) | `shot.drag_by_mach(mach)` | The per-Mach C_d is **not observable** through the ABI or the public engine. Moved to a **C++ ctest on the core** (`BCLIBC_ShotProps::drag_by_mach` knots and 300 random points, same tolerances) [NC: confirm an equivalent core test does not already exist]. On the Python side the check becomes a trajectory-level parity: for G1 and G7 and the 2-point table, the cython RK4 engine record sequence equals the pure-Python RK4 engine's for velocity and drop at 5 ranges within the existing engine-parity tolerance (drag error shows up in velocity). The tight 1e-12 knot assertion is lost on the Python side; it lives in C++. |

  `test_memory_leak.py` (`pytestmark = stress`; imports `CythonEngineTestHarness`, and `free_shot`, `shot_props_addr`, `introspect_shot` from `_test_helpers`):

  | Test | Today | v3 replacement |
  |---|---|---|
  | `test_drag_eval_memory_growth` (3 tables G7, G1, MIN2; 1000 warm-up + 5 x 5000 `eng.drag` calls; `tracemalloc` total diff < 1000 B) | 25000 direct drag evaluations | Same three tables and the same `tracemalloc` method over repeated **short integrations** (for example 100 ft, 5 ft range step, new `Shot` each call, `del` results, `gc.collect`) through the public engine; the batch size is smaller (each call is heavier); the 1000 B threshold stays unless CI noise shows it must rise (it measures Python-side retention). MIN2 stays: it exercises the 2-point spline path in `set_shot`. |
  | `test_engine_alloc_free_churn_no_growth_and_struct_zeroing` (2000 engines, random BC/MV, RSS median drift <= 4 %; asserts `curve_len == 0 == mach_len` before `prepare`, `curve_len > 0` and `mach_len == curve_len + 1` after, zero after `free_shot`) | RSS churn plus struct introspection | **Kept:** the RSS churn with `psutil` (create engine, one short integrate with random BC/MV and alternating G1/G7, `del`; sample every 200). **Dropped as obsolete:** the zeroing asserts (the engine owns and destroys its `ShotProps`; there is no address and `free_shot` is already deprecated). **Moved to C++:** the `mach_len == curve_len + 1` invariant (core ctest after `initEngineFromShot`) and the leak check of create/set_shot/destroy loops (ASan/LSan job, plus valgrind, 4.3). |
  | `test_high_volume_reinitialization_randomized_parameters` (1000 re-inits, random BC/MV, drag at random Mach, `update_stability`, zeroing asserts) | no-crash and zeroing | Keep as a no-crash churn: 1000 iterations of `Shot` -> short integrate (and a `spin drift` run when twist > 0); drop the zeroing asserts and the direct `drag`/`update_stability` calls (covered above). |

  Net effect: two direct-C assertion families (the per-Mach C_d and the atmosphere density) leave Python and live in the bclibc C++ tests, where the core is reachable without the ABI; every other assertion stays on the Python side through the ABI.
- **`test_cbase_traj_seq.py`**: `__getitem__` message texts (F5); append after an integrate result; `get_at` result bit-equal to a Python-side oracle; dealloc of a seq that is used and one that is unused.
- **Stubtest**: `python -m mypy.stubtest py_ballisticcalc_exts` and the same for ctypes (§5.2 of the audit).
- **Annotation gate**: the Python-interacting lines in `_init_trajectory` and the ops, against a committed baseline (§5.8).

### 4.3 bclibc (`BC/tests`, C++ and a C TU)

The new v3 tests are written first against the v3 header. "Red" means they do not compile or link. Their oracle half runs today.

- **`test_ffi_engine.cpp`**, the core of the plan: **direct-core oracle**.
  - For every operation of §1.5 and all 6 methods, compare two paths on the same inputs:
    - the ABI path: create, set_method, set_config, set_shot, then the operation;
    - the old exts path, done by hand in C++: `BCLIBC_BaseEngine` filled as bind.pyx does, `integrate_func` or `std::ref(integrator)`, then the method with 0.0003 / 1e-2.
  - The comparison is **bit for bit**, for results, errors, payloads and `integration_step_count`.
  - This is parity by construction, and it is tested.
- **Specific cases:**
  - `has_point == 0` at 0.003 ft and in the close cutoff (status OK);
  - an unreachable `integrate_at` gives code 4 with `err.raw_data.time > 0` and `full_data == from_base(raw)`;
  - `calc_step` ≤ 0 or NaN gives the method default; an explicit `0.01 * mult` gives the same result as the oracle with `calc_step = 0.01 * mult`;
  - a core failure in `integrate` is returned (NONE method gives LOGIC; a drag table of 1 point gives INVALID_ARGUMENT from `set_shot`). [r2] This **pins** the X5 behaviour that the v2 FFI already has on bclibc >= 8c0b16b
    (`integrate_shot` returns the status and nulls the out-parameters, ffi.cpp:960-990 [V57]); the r1 claim "on v2 `integrate_shot` returns OK" is withdrawn (true only at 409672c).
    `engine_range_for_angle` pins the same: a non-finite integration is an error, not 0.
- **`test_ffi_traj_seq.cpp`:**
  - `integrate` into a seq gives the same points as `BaseTrajSeq` in the oracle;
  - `traj_seq_data` is stable between appends;
  - the `get_at` handle, span and member forms are bit-equal;
  - the X6 refactor is pinned by comparing the span free functions with the `BaseTrajSeq` member forms **at the same commit** (bit-equal), and by a golden **re-recorded on the chosen base**
    (57bc92f, [DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation]) [r2, r3]: a 409672c golden is stale by design (Hermite step convention, 4.3 BC1 and 1.5). Add the Hermite cases: a query inside a step, at a step end, with no bracketing step
    (the 3-point PCHIP fallback).
- [r2] **Cases that follow the new core behaviour** (oracle C++ reads `what()`, not a message member). Each is a forced input on the v3 path and on the hand-written path:
  - gravity: `cGravityConstant` = 0, +g, NaN, Inf gives `ERR_INVALID_ARGUMENT` from every operation (integrate, integrate_at, find_apex, error_at_distance, range_for_angle, find_max_range, all zero searches), `set_config` itself OK (engine.cpp:107 [V57]; core test `test_gravity_validation.cpp`);
  - vacuum: `pressure_hpa = 0` is drag-free and finite; NaN pressure, gravity or velocity gives `ERR_SOLVER_RUNTIME` without a hang (core test `test_vacuum.cpp`);
  - cant (C37): `cant_angle_rad != 0` zero, max-range, `error_at_distance`, `range_for_angle`: the result ignores `barrel_azimuth_rad`, returns the total elevation E, and leaves `eng.shot` elevation and azimuth overwritten; an `integrate` after a search without `set_shot` uses it (**asserts the documented clobbering, as C++ does**: after a search with a cant the engine's `barrel_elevation` and `barrel_azimuth` differ from the `set_shot` values, and a following `integrate` is bit-equal to the C++ oracle that also integrates after a search without `set_shot`; with `cant == 0` only `barrel_elevation` is overwritten. [DECIDED: audit Q5 = document only, 2026-12-03, by the orchestrator under the user's delegation] [r3]) (core `test_exact_cant.cpp`, the `cant300` guard row);
  - C38 bracket clip with a cant (`test_cant_max_range_bracket.cpp`) and the `cant = 0` bit-identity (section 8 (g));
  - C18 false root: one forced case gives code 3 with `f64_0 = |f(root)|`, `f64_1 = angle`, `i32_0 = iterations` and the "No continuous ... zero" text (`test_false_root.cpp`); the no-bracket text and "Ridder's method failed to converge." (`test_zero_no_bracket_message.cpp`);
  - `ZeroFindingError` text longer than 255 bytes is cut, not overrun (`message_text[256]`).
- **Build rules for the new `test_ffi_*` targets** [r2, V57 `tests/CMakeLists.txt`]:
  - on Windows a test that links the shared `bclibc_ffi` needs `bclibc_ffi.dll` next to its executable (a missing DLL hangs a CI runner on a system error dialog instead of failing). The single custom target
    `bclibc_ffi_dll_for_tests` (:390-418) copies it once with `copy_if_different`; per-test POST_BUILD copies race under `cmake --build --parallel`. Today the list is `bclibc_test_ffi_adaptive`, `bclibc_test_zero_limits`, `bclibc_test_ffi_fixed_stats`
    (three tests include `bclibc_ffi.h`, not two): add every new v3 test that links `bclibc_ffi` to that list and set its `RUNTIME_OUTPUT_DIRECTORY` as the loop does;
  - a test that compiles `bclibc_ffi.cpp` into its own executable defines `BCLIBC_FFI_EXPORT` (loop at :383-387): new v3 tests of that kind join that list;
  - set `ctest` TIMEOUT explicitly (the new core tests use 300 to 600 s, `set_tests_properties`, :145-357); the ASan and UBSan job needs headroom (job timeout 90 minutes, `pr-check.yml`), so the v3 tests get a TIMEOUT at least as large and do not run the 6-method matrix on every sanitizer pass if it exceeds it.
- **`test_ffi_layout.c`** (C99, not C++):
  - `_Static_assert` for every offset of §1.4 except the pointer tail;
  - `get_layout` against `offsetof`;
  - checks that the header compiles as C99 with `-Wall -Wextra -pedantic`.
- **`test_ffi_errors.cpp`:** [r3, [DECIDED: audit Q3 = wrappers strip, 2026-12-03, by the orchestrator under the user's delegation]] `Error.message` is the core `what()` **verbatim**, including the "Value error (" / "Runtime error (" prefixes (gravity case, `find_apex` barrel <= 0 case); the oracle compares it without any strip; no entry point returns 5 (forced inputs for every function); NULL-argument cases; `err == NULL` cases.
- **Static checks in CI:**
  - the projection check (every core result and error member is read by the FFI; research §5.5 found exactly the 3 losses of v2 [A]);
  - the enum `static_assert`s;
  - `grep -n 'ERR_GENERIC' src include` is empty;
  - the generated layout is fresh.
- **Existing tests:**
  - `test_ffi_adaptive.cpp`, `test_ffi_fixed_stats.cpp` and [r2] `test_zero_limits.cpp` (all three include `bclibc_ffi.h`; v2 API) are rewritten onto v3 or deleted, with their cases folded into `test_ffi_engine.cpp`;
  - `test_zero_close_target.cpp` and `test_zero_downhill.cpp` (core) stay;
  - `tests/wasm_parity/parity.py` is rewritten (it hand-lists argtypes, research §2 [A]).
- **tiny:** `tiny_bclibc/tests/test_identity.cpp` gets the TB1 case (fast path returns an error code) [r2: for both `find_zero_point` and `find_zero_point_ridder`]. It fails today and passes after.
  The tiny tests run in double and in single precision (CI job `tiny-single`, `real_t = float`; `test_continuous_root` is skipped in float and `ridder_unconverged` has float tolerances, tiny `README.md`).
- **Sanitizers** (`pr-check.yml` jobs at lines 40-90 [V]; [r2, V57] the file now has jobs `build` (matrix incl. arm64), `tests` (ubuntu, ubuntu-arm, windows, windows-11-arm; timeout 90 min, :51-55), `tiny-single` (:89), `sanitizers` (ASan + UBSan, :111)): ASan and UBSan over all the above, plus the leak check of create/destroy loops.
  - There is no valgrind job in bclibc [V]. Add a `valgrind --error-exitcode=1` run of `test_ffi_engine` to the ASan job's script, or run it nightly.

### 4.4 The differential harness made deterministic (`scratchpad/diff/diff_exts.py`, 822 lines [V])

**Cause [V].**
- Each case runs in a forked child with a **wall-clock** `TIMEOUT` (diff_exts.py:104-147).
- So a pathological case ends as "ok", "hang >20 s" or "signal 9" depending on machine load.
- That yields 85-107 differing cases between two runs of the same build [A §6].

**Fix.**
1. Split the battery into a **gating set** of bounded cases and a **smoke set**.
   - The smoke set holds the cases whose work is unbounded by construction: `time_step=1e-9`, pathological `config_dict` / `config_mutation` values, NaN or inf configs.
   - Only the outcome class (completed / raised `<type>` / did not finish) is compared, and "did not finish" equals "did not finish".
2. Bound the gating set by **work, not time**.
   - Before running, compute the step bound from the inputs (range / (v_min · calc_step), or reject cases where it exceeds 5e6 steps).
   - Use `RLIMIT_CPU` (CPU seconds, about 60 s), not wall clock, only as a backstop.
3. Make the environment fixed:
   - `PYTHONHASHSEED=0`, one thread (`OMP_NUM_THREADS=1`), cwd outside the repository;
   - the same CPU flags for both builds;
   - x86_64 only for the bit-exact gate, since `-ffp-contract=off` differs old vs cabi (audit §2.16).
4. **A/A self-check.** Each side runs twice. Any case that differs between its own two runs is reported as flaky, and the run **fails**. It is never compared silently.
5. **Fuzz mode:** a seeded `random.Random(seed)` with the seed in the case id (`fuzz/<seed>/<i>`). Nightly runs use a new seed; any failing seed is promoted to a fixed case.
6. **Compare** with `compare.py` plus a reviewed allowlist. Each allowlist entry carries a decision id (Q8 float32, Q10 `__module__`, and so on). CI fails on any differing case not on the list.
7. **OLD wheel:** build it once from cf13f5e and cache it as a CI artifact (audit §5.3).

---------------------------------------------------------------------------------------------------------------------------
## 5. Work breakdown and order (each repository: a new agent; [r3] bclibc: the same branch `fix/ridder-zero-fixes`, no new branch; other repositories: a new branch; no default branch is touched)

### 5.0 Before any code

- The maintainer answers r1 Q1-Q5, which block the header, then Q6-Q13, which block the wrappers. [r3] The five audit decisions are settled (header, section 10).
- The spike (§3) runs in parallel with the questions. **Freeze the header only after the spike passes.**
- The push policy for feature branches must be settled (risk R3 below).

### 5.1 bclibc: ABI v3 commits on `fix/ridder-zero-fixes` (PR #53), on top of 57bc92f [r3]

[DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation] [r3] Baseline for goldens, parity and the spike: bclibc `57bc92fbde7d49a4560709b53434de3dcd230a94`, the HEAD of branch `fix/ridder-zero-fixes` when this plan was written. **If the branch has moved at the implementation start, re-record** the X6 golden, the FIX venv,
the step table and the benchmark baselines at the new HEAD (and say so in the first commit message).
- **Branch.** [r3, reconciles r2 with the user's decision of 2026-11-25 in `decisions/docs_todo.md`, "Order change"] r2 said "merge the fix branch first, branch `abi-v3` from it". The user decided that ABI v3 and the wrapper work in bclibc continue **in the same branch `fix/ridder-zero-fixes`
  (same PR #53), no new branches**, and that PR #53 / PR #390 merge only after the wrappers. So the v3 commits are **stacked on 57bc92f in that branch**; the ABI diff is reviewable as the range `57bc92f..HEAD`; there is no separate merge of the core fixes before v3. Work in a fresh clone or worktree of the branch;
  the local `/home/user/bclibc-comb` is not touched by planning.
- **What the baseline brings.** The exts, tests and goldens (X6 golden, FIX venv, benchmark FIX row, step table) are built on the core the Python spec already assumes (py pbc-c8b pins the exts submodule at ce9aa77, `122abb3`, and dropped its cython C38 xfails, `08e9959` [V57 log]); v3 inherits C37, C38, C18, Hermite and the exact constants;
  no v3 test is written against behaviour the branch lacks. The 409672c copies in `plan_v3/` are discarded (re-copy from the baseline before using line numbers).
- *Rejected (r2 option B, stay at 409672c):* the py spec tests for C37 / C38 / C18, the Hermite convention and the exact constants cannot pass on a v3 build there, the X5 fix is missing, the tiny `_ridder` entries are missing, and merging the fix branch later conflicts in `bclibc_ffi.cpp` / `engine.cpp` with every v3 commit.
- Settles: this branch line, the 5.2 submodule step, the section 3 spike clone, the X6 golden, the FIX venv. It does not block the header text.
- **Irreversible or outward-facing** (the orchestrator asks the user for "пуш" first): any push of this branch (it is PR #53, so a push changes what the reviewers see), a force-push, a tag, a repin of a consumer submodule to a new bclibc SHA, and the merge of #53. Agents never push.


- **Sequencing.** All PRs touch `bclibc_ffi.cpp` and `.h`, so one implementer works them in order. Parallel agents would conflict in these two files.
- **Tests first.** A separate test-writer agent writes the tests of §4.3 before BC2 and keeps one step ahead.
- **Review and docs.** An independent reviewer checks each PR against §1 only. A docs agent works at the end.

| PR | Content | Class | Gate |
|---|---|---|---|
| BC1 | Core: span free functions for `get_at` / `get_at_slant_height` / `interpolate_at` / `try_get_exact` that call the Hermite path (`hermite_step::at_key` / `at_slant`, PCHIP only as the fallback); `BaseTrajSeq::data()`; no behaviour change | (c) | the existing ctest set plus a comparison of free functions against the members and a golden recorded on **57bc92f** (Q1 = A), bit-equal; **not** a 409672c golden [r2, r3]; `check_no_exceptions.sh` |
| BC2 | Header v3 types: enums, structs with explicit padding, `_Static_assert` TU, generated `get_layout` plus macro, enum `static_assert`s; v2 declarations still present | ABI | `test_ffi_layout.c`; C99 `-pedantic` |
| BC3 | Engine descriptor: create / destroy / set_method / set_config / set_shot / set_tolerances / getters / step_stats / trajectory_data_from_base | ABI | the lifecycle part of `test_ffi_engine.cpp`; ASan |
| BC4 | Engine operations (12) with the interception payload, has_point, X5 | ABI | `test_ffi_engine.cpp` oracle bit-equal for 6 methods (including the documented aim clobbering of 1.5.1, Q5 = document); `test_ffi_errors.cpp` (verbatim messages, Q3) |
| BC5 | TrajSeq and span functions, stateless helpers with the new codes; **remove** every v2 function and struct; rewrite `wasm_parity` | ABI | full ctest, sanitizers, `wasm-bare.yml` (zig) [NC: the toolchain is not installed here] |
| BC6 | CI: projection check, no-GENERIC grep, layout freshness, valgrind step; CHANGELOG `[3.0.0]` (unreleased), README / ABI docs (lifetime and thread-safety text of §1.7-1.8), version 3.0.0 in `bclibc.json` / CMake, with **no tag** | docs and CI | docs agent; reviewer |
| TB1 | tiny `find_zero_point` fast path returns an error, plus an identity test (TB2 only if Q-S3 requires it) | tiny | `test_identity` normal and ASan |

**Freeze.** `$BC_SHA` is the head after BC6 and TB1, and it is frozen. Every later bclibc change is a new commit that every consumer repins to (risk R1 below).

### 5.2 py-ballisticcalc: rebase, then tests, then exts, then ctypes

**Step P0. Rebase, on a new branch with a new name. `claude/cabi-cython-prototype` stays untouched.**
- Make a fresh **non-shallow** clone. The local clone is shallow and finds no merge base [V].
- Rebase the six cabi commits (fe79f88..67fc21c [V log]) onto `origin/master`, to a new branch `abi-v3/exts`.
- Expected conflicts and the fixes that belong in this step:
  1. **Submodule path.**
     - master: `py_ballisticcalc.exts/py_ballisticcalc_exts/external/bclibc` @409672c [r2: pbc-c8b already at ce9aa77];
     - cabi: `bclibc` @e0f9da2 (`.gitmodules` of both [V]).
     - Keep `bclibc` at its current gitlink first (later `$BC_SHA`). [r2] r1 said 409672c; on pbc-c8b the gitlink is now **ce9aa77** (`git ls-tree HEAD`, [V57]); [r3] the v3 base is 57bc92f ([DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation]): the py repin target is the head of `fix/ridder-zero-fixes` that holds the v3 work, not ce9aa77. Delete the external path and its `.gitmodules` entry.
     - Fix every reference to it: `examples/tiny_bclibc_ctypes/CMakeLists.txt:12-14` [V] and the setup.py sources.
  2. **CI path filters.**
     - `tests-exts.yml:28,44` uses `"bclibc/**"` [V]. That glob never matches a submodule bump: the changed path is the gitlink `bclibc` itself. Use `"bclibc"`, as `tests-ctypes.yml:29,45` already does [V].
     - `pytest-tiny-engine.yml:10-31` [V] and `coverage.yml:7-23` [V] have no `bclibc` entry. After the move out of `py_ballisticcalc.exts/**`, a bclibc bump (tiny or core) no longer triggers them. Add `"bclibc"`.
  3. **Workflows that master has and cabi replaced.**
     - master `cibuildwheel-tests.yml` vs cabi `tests-exts` / `tests-ctypes` / `tests-pure` (listings [V]). Keep cabi's split and port master's later changes, e.g. the reusable-dispatch timeout fix (26cea0f, bf4876a [V log]).
     - The cibuildwheel cache key is `hashFiles(format('{0}/pyproject.toml', inputs.project))` [V]. It is fine, but it does not include the bclibc sha. Add `hashFiles('.gitmodules')` or the gitlink sha, so a bump does not reuse stale wheels [INF].
  4. **Guard keys** (S6): rekey `tests/zero_downhill_guard.py` and add ctypes keys.
  5. **The generated-bindings stamp** says `2.2.0-3-g0835d4e` against the pin (`_bcffi.pxd:1` [V]). Add a test that the stamp equals `git -C bclibc describe`.
- Gate: CI on the rebased branch is green with v2 still pinned, i.e. no behaviour change from the rebase.

**Step P1. Tests first.**
- Add §4.1 S1-S6 and §4.2. Record the red/green table on Python, OLD, CABI, ctypes and the tiny example.
- Fix the diff harness (§4.4) and generate the OLD goldens.

**Step P2. exts on v3.**
- Bump the gitlink to `$BC_SHA`, regenerate `_bcffi.pxd`, and rewrite the wrapper as in §2.1.
- Gates:
  - G2: the spec with `--engine` for all 6 `cython+*`;
  - G4: parity, golden, diff harness clean except the allowlist;
  - G5: the benchmark gate (§3);
  - G6: `scripts/test-asan.sh` and `test-leaks-engine.sh` **in a separate venv**, because `test-asan.sh` reinstalls the build;
  - G8: an independent reviewer;
  - G9: CI;
  - docs agent.

**Step P3. ctypes on v3 (§2.2).**
- Gates: the spec on 6 `ctypes+*`; exts-vs-ctypes parity at 1e-9 (R9); `test_bindings --check`; its own benchmark against the previous build.

**Step P4. tiny example** (`examples/tiny_bclibc_ctypes`).
- Rebuild; `zero_point` now raises; check the `zero_angle` fallback (Q15).
- Run `pytest-tiny-engine` for DP, and SP per Q17.

### 5.3 Then one repository at a time (R21), each on branch `abi-v3/bclibc-pin`, pinned to `$BC_SHA`

1. **dart-bclibc (§2.3).**
   - `make ffigen && make build-wasm && make test && make py-test`.
   - The `py-ballisticcalc` submodule is pinned to the PB commit that holds P1, so the new spec tests run. `verify-bclibc.sh` must accept a non-tag sha on this branch only.
2. **js-ballistics (§2.4).**
   - `make build-wasm` (zig / wasi-sdk), `tsc`, jest including the layout test.
   - The fixtures of the S1/S5 equivalents per Q16.
3. **tiny-bclibc-wasm-py (§2.6).**
   - The spec with `--engine` on DP (and SP per Q17).
   - The micropython natmod test in its CI is repointed to the micropython branch while the work is in progress [A].
4. **micropython-bclibc (§2.6).** natmod, usermod and ffimod CI; the hand-ported tests.
5. **Convergence.**
   - A cross-repository table of S1, S3, S5 numbers (bclibc C test, exts, ctypes, dart, js, tiny-wasm, micropython), equal within tolerance.
   - A documentation audit.
   - The maintainer decides. Then, and only then, comes the merge order: bclibc, tag v3.0.0, consumers repin from the sha to the tag.

### 5.4 Effort (agent-days, my estimate; reviews and docs add about 30 %)

| Step | Days |
|---|---|
| Spike | 2 |
| bclibc BC1-BC6 | 6-8 |
| TB1 | 0.5-1 |
| PB P0 rebase and CI fixes | 1-2 |
| P1 tests and harness | 3-4 |
| P2 exts | 4-6 |
| P3 ctypes | 2-3 |
| P4 | 0.5 |
| dart | 3-5 |
| js | 2-4 |
| tiny-wasm-py | 1-2 |
| micropython | 1-2 |
| **Total** | **about 27-40, plus about 30 % for reviews and docs: about 35-52 agent-days; 5-7 calendar weeks sequentially** |

### 5.5 Top 10 risks

| # | Risk | L/I | Mitigation |
|---|---|---|---|
| R1 | A late ABI change after consumers have pinned (each costs a regenerate, rebuild and retest in 6 repositories) | M/H | Do the spike and Q1-Q5 before freezing. Run the BC4 oracle test on all methods. Have the reviewer re-derive §1.9 from the old sources. |
| R2 | The exts speed gate fails (per-call `set_shot`, the records `toC` pass, `get_step_stats` calls) | M/H | The spike's exit criteria. The records conversion can move into the core filter. Push tolerances in the setters, not per call. |
| R3 | Consumer CI cannot fetch a branch-only `$BC_SHA` before the bclibc branch is pushed | H/M | The maintainer allows pushing feature branches (not default) early. Otherwise verification stays local, and the reports say so. |
| R4 | The rebase onto master loses master's fixes (downhill, close-target tests, CI timeout fixes) or cabi's CI commits | M/H | P0 gate: master's test files unchanged after the rebase (`git diff origin/master -- tests/` shows only planned edits); a list of master workflow commits ported. |
| R5 | Silent skips hide gaps: guard keys by module (S6), `isinstance` or module-prefix guards (test_zeros.py :150/:241 [A]) | H/M | S6. Per gate, list the skips with a reason for each. A capability-based guard rule in review. |
| R6 | Records buffer retention: an engine keeps its peak capacity (for example a 1e-4 s time-step trajectory) | M/L | Document it. The implementation may `shrink_to_fit` above a threshold. Spike S-short / S-dense watch the memory. |
| R7 | Layout drift in hand-written readers (dart web `_Layout`, js `abi.ts`, ctypes `_TRAJ_FMT`) | M/M | Fixed offsets (§1.4), a generated `get_layout`, each consumer's layout test against the bclibc-emitted JSON (audit §5.4). The ctypes check raises. |
| R8 | Lifecycle bugs in GC languages: use after free from a finalizer racing a call, double destroy | M/H | `destroy` is NULL-safe and void(T*). Wrappers detach on `dispose`. Dart `Finalizable` keeps the object alive across a call. ASan and valgrind jobs for the Cython and ctypes paths. A JS test that calls `dispose` twice. |
| R9 | The has_point raise breaks drivers that get the angle from `zero_point` (dart `pybc.py`, tiny-wasm-py `find_zero_angle`) | H/M | §2.3 and §2.6 driver fixes; Q15; the S1 spec test runs through each driver. |
| R10 | Implementer reports are optimistic, or results are unverified (non-deterministic harness, ASan clobbering the benchmark venv) | M/H | §4.4 determinism. The orchestrator re-runs every gate command. Separate venvs per purpose. The reviewer sees only the diff and the requirements. |

---------------------------------------------------------------------------------------------------------------------------
## 6. Open questions (ordered by dependency; one decision each)

[r2] **Numbering.** r1's Q1-Q18 below are unchanged. The five open decisions of the audit (`gap_audit.md` section 6) were pending-decision markers in r2 and are `[DECIDED: Qn = X, ...]` in r3: they are
**audit Q1 (baseline), Q2 (parity gate), Q3 (message decoration), Q4 (test harness), Q5 (search aim)**, a separate numbering from r1's Q1-Q5 (create/set_method, dense ownership, offsets, get_layout, status numbering), which keep their meaning and recommendations.
Where r1 says "Q1-Q5 block the header", that still means r1's Q1-Q5; audit Q3 blocks the header text, audit Q4 can change the symbol count, audit Q1 and Q2 do not block the header (see the Revision 2 summary table).

Q1-Q5 block the bclibc header. Q6-Q13 block the exts wrapper. Q14 blocks ctypes. Q15-Q17 block the other consumers. Q18 is about the spec.

**Q1. Engine creation: `create()` plus `set_method(m)`, or `create(m)`?**
- Recommendation: `create()` plus `set_method`.
- Why: it is a one-to-one mirror of old `__cinit__`. The base class then has an empty `integrate_func` and gives the same LogicError (B11), with no visible `_METHOD` class attribute (C11).
- Otherwise: `create(m)` saves one call for dart and js, but the Cython base class needs a class-level method constant (cabi's `_METHOD`, an extra public name) or a second create in the subclass.

**Q2. Dense output and records ownership: (a) a library-owned TrajSeq handle that integrate writes in place, plus borrowed views and span searches; records borrowed from the engine until the next integrate. Or (b) caller-provided buffers, or (c) callbacks?**
- Recommendation: (a).
- Why: it is the C++ object model (zero copy, as old) and needs no per-record callback, which would be slow in Dart and JS.
- Otherwise: (b) needs a capacity protocol and a second call when the buffer is too small; (c) costs a trampoline per record in Dart and JS.

**Q3. Fixed, platform-identical struct offsets?**
- The proposal: explicit `int32_t reserved` padding, scalars before pointers, `int32_t` counts and indices only.
- Recommendation: yes.
- Why: hand-written readers (js, dart web, ctypes formats) become correct on every target, the i386 124/128-byte TrajectoryData difference disappears, and there is no BigInt in JS.
- Otherwise: natural order, with `get_layout` as the only source of truth on every target.

**Q4. The `get_layout` format.**
- Options: positional (one int32 list in header order, as v2 but restarted for v3, with the macro defined), or self-describing (per-struct id, size, member count, offsets)?
- Recommendation: positional, generated from the header, with the macro.
- Why: under Q3 it is only a check, and positional keeps all three readers' code shapes.
- Otherwise: self-describing costs one reader rewrite in dart web, js and ctypes. It allows struct reordering without a reader change.

**Q5. Status numbering: keep the v2 values with 5 reserved (never returned), or renumber densely?**
- Recommendation: keep.
- Why: six wrappers only delete one table row.
- Otherwise: every wrapper's code table changes, for no behavioural gain.

**Q6. `APEX_IS_MAX_RANGE_RADIANS` / `ALLOWED_ZERO_ERROR_FEET`: exts and ctypes pass the values read once at import (old exts), or `self.X` read per call (the Python spec allows a subclass override)?**
- The ABI takes them per call either way.
- Recommendation: per call from `self`, if the spike shows no loss (2 attribute reads per zero call); otherwise import-time.
- Otherwise: import-time is exact old parity, and a subclass override is silently ignored, as in old.

**Q7. Config error timing and strictness: mirror old?**
- Old behaviour: errors at the first call, not in `__init__`; `TypeError` for any float `cMaxIterations`, even 20.0 [A §6].
- Recommendation: mirror it.
- Otherwise: errors at construction are stricter and earlier, a visible change, and about 196 differing diff cases.

**Q8. `integrate(time_step)`: float32 as old (`float time_step`, pyx:271 [V]), or double?**
- Recommendation: double, as the spec has it; allowlisted as a deliberate deviation.
- Otherwise: bit parity with old row times (0.10000000149…), but the precision loss is kept.

**Q9. Step statistics: `integration_step_count` live from the engine; adaptive `get_step_stats` a snapshot after a successful `integrate()` only; no `get_step_stats` on fixed engines?**
- That is old in all three points.
- Recommendation: yes.
- Otherwise: cabi's "on every engine, reset per call" semantics, which is a documented deviation.

**Q10. Module layout.**
- (a) One extension `_native` with all cdef classes, a `_native.pxd`, and thin Python re-export modules `engines`, `base_engine`, `traj_data`, giving `__module__ == …_native`.
- (b) Old's three extension modules with their own pxds, each statically linking bclibc, with handles crossing modules (two copies of the core in one process, working through the shared allocator) [INF].
- (c) Old's three modules over one shared `libbclibc_ffi` shipped in the wheel.
- Recommendation: (a). It is cheap and keeps imports working.
- Otherwise: (b) gives exact old `__module__` and cimport paths, at the cost of code duplication and fragile cross-copy handles. (c) gives the same with rpath / delocate / auditwheel work on every platform, including Pyodide, iOS and Android.

**Q11. Should cdef exts engines `register` with the `BaseIntegrationEngine` ABC so that `isinstance` holds?**
- Recommendation: no. Use capability-based tests; `EngineProtocol` is runtime-checkable [A].
- Otherwise: `isinstance` turns `test_zeros.py:150`'s skip into a failure (it monkey-patches `_integrate`, and the class has no `__dict__`) [A], and the registration claims private hooks.

**Q12. Thread safety in exts under free-threading: keep old (no lock; a shared engine races), or add a per-engine lock in the wrapper?**
- Recommendation: keep old, and document it.
- Otherwise: a lock costs about 20-50 ns per call [INF], makes shared engines safe, and goes beyond old.

**Q13. The benchmark baseline for the gate: OLD (cf13f5e, unfixed bclibc; R19), or FIX (the old architecture on 409672c)?** [r3: **FIX on bclibc 57bc92f** ([DECIDED: audit Q2 = A, 2026-12-03, by the orchestrator under the user's delegation] and [DECIDED: audit Q1 = A, 2026-12-03, by the orchestrator under the user's delegation]).]
- Decision [r3]: the gate is FIX-on-57bc92f against v3 (the old exts architecture and the v3 wrapper on the same core), plus the A/A control; OLD cf13f5e is reported alongside as information.
- Why: gating on OLD would charge the ABI with the cost of the zero, Hermite and filter fixes; gating on FIX separates the two. A slowdown the fixes introduced is a separate, reported number (FIX vs OLD), not hidden.

**Q14. ctypes: keep the Python `BaseIntegrationEngine` base class?**
- Recommendation: keep it (PyPy and GraalPy simplicity; its design is reviewed separately). Make `DEFAULT_TIME_STEP` effective through `calc_step`, and give fixed engines `config=None`.
- Otherwise: a plain class without the Python base, a larger rewrite outside the ABI scope.

**Q15. dart and tiny drivers: remove the blanket `except SolverRuntimeError: return super()...` fallback in `zero_angle` and call the native angle solver?**
- Recommendation: yes.
- Why: the catch also swallows OutOfRangeError and ZeroFindingError, and it hides bclibc differences behind Python results.
- Otherwise: S1 passes for the wrong reason in those drivers.

**Q16. js and micropython: how do they reach the spec?**
- Option: a JSON fixture exported from the Python engines and consumed by Jest and the MicroPython tests.
- Recommendation: fixtures.
- Otherwise: hand ports per test, which drift.

**Q17. Single-precision tiny in CI (a second matrix entry with the documented deselect list)?**
- Recommendation: yes, after TB1.
- Otherwise: float32 behaviour of TB1 and of the close cutoff is not gated.

**Q18. Target below `cMinimumAltitude` (old plan Q6).**
- master's Python now widens the drop and altitude limits for zero searches as bclibc does (`_zero_search_limits`, base_engine.py:619-635 [V]; CHANGELOG [Unreleased] [V]). The old divergence may be gone [NC].
- Recommendation: add a spec test (zero of a target below `cMinimumAltitude`, Python as the oracle) in P1, and decide only if it fails on a native engine.
- Otherwise: an unverified divergence stays undocumented.

---------------------------------------------------------------------------------------------------------------------------
## 7. Not verified here

- ffigen, autopxd2 and ctypesgen output for the opaque types: expected, not run.
- zig / wasi-sdk wasm builds and Dart / JS runtimes: not installed.
- Cython's exact TypeError text for float to `int32_t` coercion: to be pinned by a test against OLD.
- The G7 table point count.
- [r2] Not re-run in r2: the Hermite-versus-409672c size of the differences (the audit's 0.008 s / 19 ft is quoted, not reproduced); the CI durations of section 8 (g) (taken from the task statement, no CI log was read);
  whether the `dart`, `js`, `tiny-wasm-py`, `micropython` repos pin or test any changed behaviour (repos not opened; the tiny-wasm-py driver surface for `find_apex` / `find_max_range` in particular);
  no code was built or run in r2, only read and grepped.
- Whether tiny has a vertical-shot fast path.
- The merge base of cabi and master (the clone is shallow).
- Every timing number in §3 is an expectation, not a measurement.

---------------------------------------------------------------------------------------------------------------------------
## 8. Changes since the audit (bclibc 8c0b16b..57bc92f and py 21191d8..1b4e21f) [r2]

The audit (`gap_audit.md`) was made at bclibc 8c0b16b. Five bclibc commits followed (2addefe C38, ce9aa77 exact constants, 5e86775, 4c08412, 57bc92f tiny single precision) and
three py commits (7cb53c3, 6077b20, 1b4e21f; the py constants and unit commits af2fbb8, 2ffc20a, the Hermite commit 6959497 and the C38 commits 9c7a55b, 08e9959, b3688ce are just before that range). The C ABI header has no new symbol,
enum, field or code from any of them. What v3 must expose or document:

**(a) C38: `find_max_range` clips its bracket to the reachable elevation, only with a cant** (2addefe; `src/engine.cpp:984-1000` [V57]).
With `shot.cant_sine != 0` the elevation that `set_aim` can reach is at most asin(R), R = hypot(sin L, cos L cos cant) (L the look angle). The search bracket becomes
`b = min(b, asin R)`, `a = max(a, -asin R)` when R is finite and < 1; without a cant the bounds are untouched (bit-identical, section (g)). Probes above the limit
used to be clamped to one state, so the golden-section search walked towards the upper bound and a close zero with a large cant failed with OutOfRange. tiny mirrors it
(`tiny_bclibc__clip_bracket_to_reach`, engine.h:1765 [V57], also inside the Ridder zero's own golden-section search). v3 consequence: documentation only (1.5.1 and the `engine_find_max_range` header text:
"with a cant the bracket is clipped"); the C++ oracle runs the cant cases (`test_cant_max_range_bracket.cpp`); no symbol.

**(b) Exact constants.** `BCLIBC_cGravityImperial = 9.80665 / 0.3048` (32.17404855643044; was 32.17405) and `BCLIBC_mToFeet = 1.0 / 0.3048` (was 3.280839895)
(`base_types.cpp:59`, `:71` [V57]; commit ce9aa77); tiny the same (`TINY_BCLIBC_M_TO_FEET`, `TINY_BCLIBC_GRAVITY_IMPERIAL`, `tiny_bclibc/base_types.h:23,26` [V57]). Each is one correctly rounded double division of exact
inputs, so py gets the same bits. Consequences for v3: (i) the descriptor docs name the default `cGravityConstant` as `-(9.80665 / 0.3048)` = -32.17404855643044 ft/s^2 (the ABI has no
default config: `BCLIBCFFI_Config` is caller-filled, so the number appears only in the docs and in the wrappers' default config); (ii) pinned guards moved by at most 7.5e-7 relative (the commit's own statement; tolerances unchanged), so any golden older than ce9aa77 is stale; (iii) the Python spec mirrors it:
`py_ballisticcalc/constants.py:23` `cGravityImperial = 9.80665 / 0.3048`; `unit.py` exact unit factors (py 2ffc20a, 1140-1430 [V57]) for **MPH** (1609.344 / 3600), **KT** (1852 / 3600), **Grain**,
**Gram** (7000 / 453.59237 grains per gram), **Kilogram** (7000 / 0.45359237), **Newton** (7000 / (0.45359237 * 9.80665)), **NauticalMile** (1852 / 0.0254 in), **Bar**, **hPa** (100 / mmHg-Pa), **PSI**
(0.45359237 * 9.80665 / 0.0254^2 over the mmHg factor) and **Joule** (1 / (0.3048 * 0.45359237 * 9.80665)). The ABI converts no units (everything crosses in ft, grain, inch, hPa, fps, rad), so only the
wrappers' own unit code (dart, js, ctypes helpers that duplicate factors) must use the same exact values or accept the difference; a test that compares a wrapper's conversion with the py unit table is cheap.

**(c) `find_max_range` bracket semantics, now pinned by the Python spec** (py 1b4e21f; `tests/test_engine_api_conformance.py` [V57 in pbc-c8b]). The ABI passes the bracket through whatever the core does:
it **documents and does not validate**. Verified against the core loop (engine.cpp:925-1049 [V57]): the two golden-section probes `c`, `d` and the final probe at `(a + b) / 2` are all `range_for_angle_checked` calls; the loop runs `cMaxIterations` times and exits at once when `h < 1e-6`.
- *Reversed bracket* (low > high, so `h < 0`): the loop exits at the first test; the result is the range at the mean angle `(a + b) / 2`, `angle_at_max_rad = (a + b) / 2` (for the spec case (30, 10): 20 degrees), no error.
- *Non-finite bound* (NaN or Inf in either bound): the first probe integrates a non-finite state and the core returns `SolverRuntimeError` "Non-finite integration state ..." (code `ERR_SOLVER_RUNTIME`); the spec lists nan_low, nan_high, nan_both, inf_*, ninf_* cases.
- *Degenerate* `(0, 0)` and *below horizon* `(-5, -1)`: return a max range of 0 ft without raising.
- With a cant the bracket is clipped (a) before these rules apply; the `(a + b) / 2` of a clipped bracket is the one reported.
Wrappers and tests rely on this (the wrapper unpacks the tuple only). v3 test: `test_ffi_engine.cpp` gets the five bracket cases through the ABI and compares with the hand-written oracle bit for bit; no ABI validation code is added.

**(d) The Python spec `EngineProtocol` has eight methods** (py 7cb53c3: `find_apex`, `find_max_range`, `integrate_raw_at` added). Mapping to v3 and the coverage check: section 1.5.2. Result: all eight are covered by the
12-operation table with no new symbol; `integrate_raw_at` is `engine_integrate_at`; `find_apex` needs `engine_trajectory_data_from_base`; no gap in the ABI operation set. The one gap found is on the tiny side (TB1 covers two point entries, 2.5).

**(e) `BaseTrajData.interpolate` uses the Hermite step convention** (bclibc 58c3172: the C++ `BCLIBC_BaseTrajData::interpolate`, traj_data.cpp:92-115, and the C ABI `base_traj_interpolate`; py 6959497 mirrors it).
The ABI function has **no method argument** (verified, `bclibc_ffi.h:1007`: `key, value, p0, p1, p2, out, err`); only `BCLIBCFFI_interpolate_trajectory_data` carries `method`. The convention and its fallback are documented in 1.5 (after the stateless helpers) and in the X6 paragraph.

**(f) tiny.**
- *Tests and CI:* the tiny tests build and run in single precision (5e86775) and CI has the job `tiny-single` (4c08412; `pr-check.yml:89` [V57]); `ridder_unconverged` is float-robust (57bc92f); `test_continuous_root` is skipped in float.
- *Entries:* `tiny_bclibc_find_zero_angle` is **Newton first, Ridder as the fallback** (it widens `cMinimumAltitude` and still returns an angle below it; Ridder is slow on microcontrollers); `tiny_bclibc_find_zero_angle_ridder` and
  `tiny_bclibc_find_zero_point_ridder` (31f0048) are the Ridder-only pair that matches the Python `find_zero_angle` / `find_zero_point` and bclibc `find_zero_angle_ridder`. Driver choice: 2.6.
- *Float limits:* the angle bracket tolerance of the Ridder search is 1e-5 rad in tiny (1e-7 in bclibc), `cMaxIterations` is not read, the maximum-range search stops at a 1e-5 rad bracket with 100 iterations (tiny `README.md`, differences table [V57]).
  The tiny comparison against bclibc uses float bounds (`identity::by_precision`).

**(g) CI and gate facts.**
- py wheel jobs now take about 40 minutes (no longer the "slow" selector split) and the bclibc CI matrix includes ASan + UBSan (about 45 to 65 minutes), Windows and ARM runners (ubuntu-arm, windows-11-arm) and the `tiny-single` jobs [durations from the task statement, not read from logs; the jobs themselves
  verified in `pr-check.yml`, job timeout 90 min]. Plan the v3 PR cadence around that: each bclibc PR of 5.1 costs one such run, the py wheel run is the long pole of P2/P3.
- *The `cant = 0` bit-identity gate method (to reuse for the v3 old-vs-new gates):* build the **before** and **after** libraries in two build directories, run the same C baseline driver through the C ABI on both and diff the text dumps. The drivers are in the scratchpad:
  `c37cpp/baseline.cpp` (a `cant = 0` dump through the C ABI over variants, methods and look angles, values printed to be compared as text; built by `c37cpp/mk.sh <builddir> <exe> <src.cpp>`; `c37cpp/tiny_baseline.cpp` for tiny) and `c38/` (`suites.sh tag dir`: the Python
  suites for the 3 pure engines and the 6 cython engines per tag, `compare38.py <tag> <engines>` compares the JSON dumps of two tags value by value and prints mismatching keys; `c38/base_src`, `base_exe`, `new_exe` and the `*_dump.txt` files are the C baseline and the new dumps). For v3 this becomes the "old exts path vs ABI path" bit gate of 4.3 (same core, same inputs) and the cross-commit gate of the Q1 / Q2 decisions
  (before = FIX on the chosen base, after = v3). A difference must be an allowlisted row, never silently compared.

---------------------------------------------------------------------------------------------------------------------------
## 9. Changelog of the r2 edits (against `abi_v3_plan.md`, 1001 lines)

Every edit is marked `[r2]` in the text; `abi_v3_plan.md` is untouched.

| Where | Edit | Source |
|---|---|---|
| Top | Title to "revision 2"; new "Revision 2 summary" with the decision table Q1-Q5 and what each blocks | task, audit section 6 |
| Paths | BC57 added; plan_v3 copies marked stale; Q1 pending | audit section 4 |
| Binding decisions | X5 marked already fixed in v2 on >= 8c0b16b | audit G3; ffi.cpp:960-990 [V57] |
| 0 | "parity by construction" qualified (same core; OLD parity is Q2) | audit G11 |
| 1.1 | Finite-math note (-ffast-math only warns) | audit G10; base_types.hpp:10-16 [V57] |
| 1.3 | SOLVER_RUNTIME (non-finite), ZERO_FINDING (owned message, C18), INVALID_ARGUMENT (gravity) rows; GENERIC site lines re-derived (750, 823-861, 998, 1079, 1111) | audit G2, G6, G7, G8; grep [V57] |
| 1.4 | Shot rows (pressure, aim, azimuth, cant, latitude); aim/cant/search note; line refs base_types.hpp:90/:502, engine.cpp:280-294, rk4.cpp:105,181, embedded_rk45.hpp:82,122 | audit G1, G8; grep [V57] |
| 1.5 | set_config (gravity), integrate (X5 rewrite, engine.cpp:132), new 1.5.1 (gravity, vacuum, aim with Q5, search results, ZERO_FINDING text), X6 rewritten for the Hermite path, traj_data.hpp:384, `base_traj_interpolate` note (no method argument), new 1.5.2 (eight operations) | audit G2-G8; task items (d), (e) |
| 1.7 | Message decoration with Q3 (both options) | audit G15 |
| 1.8 | engine_mutex range 145-1108 | grep [V57] |
| 2.1-2.4 | Q4 harness with three options; error bullets; Q3 cross references | audit G15, G16 |
| 2.5, 2.6 | TB1 line refs (:2163-2198, :2233-2249, :2202, :1805-1812), calc_step :849, base_types.h:31-39; new gap: `find_zero_point_ridder`; tiny facts; driver uses the Ridder entry | audit G13; grep [V57] |
| 3 | Spike clone base (Q1); FIX venv is not the new base | audit section 4 |
| 4.2 | OLD no longer reachable (G11, G12); Q2 with both options; step table stale; harness tests follow Q4 | audit G11, G12, G16 |
| 4.3 | X5 test reworded; X6 golden reworded; new cases (gravity, vacuum, cant, C38, C18, ZeroFinding text); CMake rules (dll-copy target, BCLIBC_FFI_EXPORT, ctest TIMEOUT); `test_zero_limits` as an FFI test; sanitizer jobs; tiny float tests | audit G14; tests/CMakeLists.txt [V57] |
| 5.1, 5.2 | Q1 block with both options; BC1 gate; gitlink is ce9aa77 on pbc-c8b | audit Q1; git ls-tree [V57] |
| 6 | Numbering note (audit Q1-Q5 versus r1 Q1-Q18); Q13 pointer | task |
| 7 | Not verified list extended | |
| 8 | New: changes since the audit, items (a) to (g) | task |

**File:line references re-derived against bclibc 57bc92f in r2 (grep or reading):** engine.cpp:107 (check_gravity), :132 (integrate_filtered), :145 and :1108 (first and last engine_mutex), :254-294 (integrate_at, raw_data :280, :293), :317-339 (set_aim),
:704-853 (zero_angle_newton aim), :874 (range_for_angle_checked), :925-1049 (find_max_range), :984-1000 (C38 clip), :1062-1075 (C18), :1114 (Ridder fast path has_point), :1263 (no-bracket payload); traj_filter.cpp:656-664; traj_data.cpp:92-115, :447, :540, :587, :615, :653, :681;
traj_data.hpp:384; base_types.hpp:10-16, :90, :502; base_types.cpp:59, :71, :592-593, :646-653; ffi `bclibc_ffi.cpp` :94-165, :171-198, GENERIC sites, :584 (opRangeForAngle), :617-622 (denseSeq), :960-990, :1391, :1410; `bclibc_ffi.h` :566-571, :999-1023;
rk4.cpp:105,181; embedded_rk45.hpp:82,122; cash_karp.hpp:192-208; exceptions.hpp:31-64; engine.hpp:71, :122; tests/CMakeLists.txt:145-429; pr-check.yml jobs; tiny engine.h:849, :1514, :1765, :1805-1812, :2163-2285; tiny base_types.h:22-26, :31-39; py `generics/engine.py:37`, `constants.py:23`, `unit.py:1140-1430`, `exceptions.pxd:38`.
**Could not be re-derived (kept as in r1, marked by their original `[V]`/`[A]` labels, not re-checked against 57bc92f):** hdr.h:1-30 and the struct/enum references to "hdr.h" (the header comments changed, the structs did not; the audit diff says so), the research_ffi_generation items, `base_engine.pyx` / `bind.pyx` / `engines.pyx` / `traj_data.pyx` / `exceptions.pxd:72-77`
line references (they are in OLD cf13f5e, which r2 did not open), `cash_karp.hpp:192-204` exactly (the setters are at :192 and :198-204 in the current file, consistent), `test_zero_downhill.py:246-249`, `zero_downhill_guard.py:9-59`, `benchmark.py`, `diff_exts.py:104-147`, and the CI-file line refs in 5.2 (`tests-exts.yml:28,44` and others: py repo, not re-opened).

---------------------------------------------------------------------------------------------------------------------------
## 10. Changelog of the r3 edits (against `abi_v3_plan_r2.md`, 1298 lines) [r3]

Every edit is marked `[r3]`; `abi_v3_plan.md` and `abi_v3_plan_r2.md` are untouched. No pending-decision marker remains. Date of the decisions: 2026-12-03, by the orchestrator under the user's delegation.

| Where | Edit | Decision |
|---|---|---|
| Title, top | "revision 3"; r3 notice with the baseline SHA `57bc92fbde7d49a4560709b53434de3dcd230a94` and the re-record rule | Q1 |
| Revision 2 summary table | Replaced by the decision table (decision, rationale, what changed) | Q1-Q5 |
| Paths | the base is 57bc92f | Q1 |
| 0 | "parity by construction" now cites Q2 = A | Q2 |
| 1.5, 1.5.1 Aim | Search ops overwrite the shot aim; documented as C++, no save/restore; wrapper per-call set_config + set_shot hides it | Q5 |
| 1.7 | Message verbatim from the ABI; the wrapper strip rule specified; `test_ffi_errors` pins verbatim text | Q3 |
| 2.1 | `_test_engine.pyx` dropped, symbol count 45, `setup.py` entry removed; **`_test_helpers.pyx` consequence** | Q4 |
| 2.1-2.4 error bullets | Decoration is stripped by the wrapper | Q3 |
| 3 | Spike clone and FIX venv at 57bc92f; the gate is FIX vs v3 | Q1, Q2 |
| 4.2 | Goldens, `test_native_parity`, S5 re-recorded on FIX at 57bc92f; OLD as informative with a per-row allowlist (C-ids); full assertion-by-assertion replacement list for `test_python_parity.py` and `test_memory_leak.py` | Q2, Q4 |
| 4.3 | X6 golden at 57bc92f; cant case asserts the documented clobbering; `test_ffi_errors` verbatim messages | Q1, Q3, Q5 |
| 5.0, 5.1 | bclibc work stays on `fix/ridder-zero-fixes` (PR #53), v3 commits stacked on 57bc92f; irreversible actions listed | Q1 + user decision of 2026-11-25 |
| 5.1 BC1, BC4 rows | gate and oracle text | Q1, Q5 |
| 5.2 | pin target note | Q1 |
| 6 | numbering note; Q13 rewritten (gate = FIX on 57bc92f) | Q1, Q2 |
| 7, 10 | not-verified items and inconsistencies | |

**Found while propagating the decisions [r3].**
1. `_test_helpers.pyx` has the same `_this.shot` / `BCLIBC_ShotProps *` dependency as `_test_engine.pyx` (`shot_props_addr`, `init_shot`, `free_shot`, `drag_eval_current` and all address-based evaluators) and `test_memory_leak.py` imports three of them; the decision named only `_test_engine.pyx`. r3 shrinks `_test_helpers` to `make_base_traj_data` (2.1); the orchestrator should confirm.
2. r2's 5.1 said "merge `fix/ridder-zero-fixes` first, then branch `abi-v3`", which contradicts the user's 2026-11-25 order change (`decisions/docs_todo.md`: same branch, PR #53, no new branches, merge only after the wrappers). r3 follows the user's decision.
3. r2's 5.2 P0 rebases the cabi prototype onto `origin/master`; the Python spec, the 8-method `EngineProtocol` and the C37/C38/C18 tests live on the pbc-c8b / PR #390 line, and master may not have them. **Not decided here:** which py branch the exts rewrite is stacked on (PR #390 head is the consistent choice). Ask the user before phase 7.
4. Two direct-C assertion families of `test_python_parity.py` (per-Mach C_d, atmosphere density) cannot be observed through the ABI and move to bclibc C++ tests; whether equivalent core tests already exist was not checked.

**Not verified in r3:** nothing was built or run; the spin-drift-by-difference and Mach-from-record re-expressions of 4.2 are designs, tolerances to be confirmed; whether the core has C++ tests for `drag_by_mach`, stability and atmosphere density; whether `fix/ridder-zero-fixes` has moved since 57bc92f (checked at write time only: HEAD `57bc92fbde7d49a4560709b53434de3dcd230a94`).

