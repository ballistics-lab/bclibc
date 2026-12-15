# After ABI v3: what remains (summary of existing decisions)

This page only collects what is already decided in `plan.md` (5.2, 5.3), `abi_v3_roadmap.md`
and `decisions/docs_todo.md`. Nothing new is decided here. "ABI v3" means roadmap phases 0-9,
including the py Cython exts wrapper (phase 7), which is the first consumer and the old-vs-new gate.
`py_ballisticcalc.exts` stays Cython; it moves from calling the C++ core to calling the C ABI v3.
A separate Python `cffi` backend is not planned.

## 1. Merges and tag (maintainer)
- PR #53 (bclibc) and PR #390 (py) are merged only after the wrappers are done (user decision 2026-11-25).
- Prefer a merge commit: the py submodule pin is a commit of `fix/ridder-zero-fixes`, and a squash merge would
  orphan it. Alternative: repin on main after the merge. Remind the maintainer before merging.
- The `v3.0.0` tag is created by the maintainer when he decides, never by an agent. Consumers then repin from the SHA to the tag.
  `get_version` stays the git describe of the build; the "MAJOR.MINOR.PATCH" prefix holds from that tag on.

## 2. Wrappers, one repository at a time (plan 5.2, 5.3)
Each on branch `abi-v3/bclibc-pin`, pinned to the bclibc SHA; no default branch is touched.
Acceptance of every wrapper: the Python spec suite (EngineProtocol, interpolation, zero edge cases, vacuum, cant/zero,
error messages) green through a Python driver, plus a clean differential run. Not smoke tests only.
Every wrapper strips the "Value error (" / "Runtime error (" message prefixes itself (messages are verbatim in the ABI).
1. py ctypes (`py_ballisticcalc.ctypes`, plan step P3): only what the ABI forces; spec on `ctypes+*`, parity with exts at 1e-9.
2. tiny ctypes driver (plan P4, `docs_todo.md`): moves from py `examples/tiny_bclibc_ctypes` into bclibc; binds both
   `tiny_bclibc_find_zero_angle` (Newton first, Ridder fallback) and the Ridder-only entries; also bind
   `integrate_at`, `find_apex`, `find_max_range` so the tiny skips can be removed (`integrate_raw_at` is `NotImplementedError` today).
3. dart-bclibc (plan 5.3 item 1; local commit 4b3c8a9 `Unit.fps = 0.3048`, unpushed). Not started until the maintainer says so.
4. js-ballistics (wasm; Python driver through a wasm runtime plus a Node subprocess).
5. tiny-bclibc-wasm-py and micropython-bclibc (through tiny only).
6. Rust later.
7. Convergence: cross-repo table of the same shots (C test, exts, ctypes, dart, js, tiny-wasm, micropython), equal within tolerance;
   documentation audit; then the maintainer decides the merge order.
Speed: every wrapper is checked A/A against its previous build (no performance loss).

## 3. Documentation (`decisions/docs_todo.md`, roadmap phase 9)
- mkdocs notes of `docs_todo.md`; `mkdocs build` has not been verified (not installed).
- CHANGELOG `[3.0.0]` (unreleased, no tag), README, header docs.

- py-ballisticcalc: when all stages are finished, update every document that became outdated (user decision): `docs/`
  (concepts, engines, benchmarks, units, API pages), README, CHANGELOG, docstrings and `.pyi`/type stubs, `EngineProtocol` docs,
  the exts/ctypes/tiny READMEs, and the pinned-submodule notes. Check each page against the final behaviour (exact constants,
  Hermite interpolation, cant model and max-range bracket, protocol with 8 methods, ABI v3 exts, message prefixes), then `mkdocs build`.

## 4. Open tails (non-blocking for v3.0.0)
Small items left over after the v3 core. None changes the ABI or the behaviour. Each line: what; why it is left; where it lives;
suggested owner/phase; **before the tag** or **after**. "Only if the maintainer asks" applies to every item.

Core (bclibc):
1. ctest lists `bclibc_test_ffi_engine` and `bclibc_test_ffi_traj_seq` as "Disabled". Intentional: the aggregates are replaced by per-suite
   entries (`bclibc_test_ffi_engine_{matrix,chain,cases}`, `bclibc_test_ffi_traj_seq_{cases,dense,golden}`; commits f63d575 and a39106d).
   Optional cosmetic fix: skip `add_test` for these two in the `foreach` loop and drop the two `DISABLED` properties
   (`tests/CMakeLists.txt` lines ~173-209); the target list near line ~617 names executables, not ctest entries, and stays valid.
   Owner: bclibc maintainer, phase 8 cleanup. After the tag.
2. C41: Euler dense `get_at` velocity/mach differs from the Hermite row (2 xfail, also in pure Python Euler). Root cause not closed.
   Lives in `decisions/c_register.md` (C41) and the py spec tests. Owner: core/py, phase 7 follow-up. After the tag.
3. Lofted bracket: Python clips the bracket to the reachable elevation, the core does not (no result difference; the core uses the
   lofted upper bound 89.9 deg, 7b32633). Left as is because results are equal. See `gap_audit.md` G11 and `plan.md` (find_zero); no
   dedicated note on the clip itself, details in the phase7 notes (`phase7_gaps.md`). Owner: core, phase 7. After the tag.
4. Float tolerance margins are 1.6-4x (tiny and ABI tests); ARM and MSVC may need tuning. The Win32 MSVC x86 job is informational
   (`continue-on-error`) until it has several green runs. Bit-exact consumers may differ by libm (like G11 on i386, `phase7_gaps.md`).
   MSVC x64/ARM64 has no `-ffp-contract=off` equivalent (G9, `phase7_gaps.md`). Owner: CI, phase 8. After the tag (tuning on demand).
5. macOS Mach-O export check: `check_ffi_exports.cmake` has a `macho` mode (`nm -gU`: the 45 present, no other `BCLIBCFFI_` name), but the
   `tests` matrix of `pr-check.yml` has no macOS and the check has never been seen to run there (only `make test` of the Packaging job).
   Lives in `abi_v3_roadmap.md` (phase 8). Owner: CI, phase 8. After the tag.
6. `bclibc-config.cmake` takes the version from `git describe` until the `v3.0.0` tag exists (same cause as section 1). Owner: maintainer
   (tag). Resolves itself at the tag; **before the tag** only to re-check the produced version string.
7. Rounded physical constants in docs: the located instances are the rounded unit entries of `decisions/c_register.md` C39 and
   `decisions/docs_todo.md` (e) (py `unit.py`), plus EngineProtocol docs and `.pyx` docstrings. Unlocated: rounded physical constants in
   docs, to be compared with the code (the core m/s to ft/s constant is 4e-12 off exact, C39, untouched). Owner: docs, phase 9. **Before the tag** if the docs ship with it,
   otherwise after.
8. Phase 8 leftovers: Windows and macOS sanitizers are not run in CI (open question of the roadmap); ARM32 can become a required check
   after about 10 green runs; Win32 stays informational. Lives in `abi_v3_roadmap.md` (phase 8) and `pr-check.yml`. Owner: maintainer/CI.
   After the tag.

py-ballisticcalc (o-murphy/py-ballisticcalc), tracked here for visibility only:
9. `InterceptionError.last_data` annotation says `BaseTrajData` (not true for cython); `.pyx` docstrings lack Raises sections.
   Owner: py, phase 9. After the tag.
10. `docs/concepts/engines.md` still lacks notes for the cant model (C37/C38) and the unit-constant list (`decisions/docs_todo.md`).
    Owner: py docs, phase 9. **Before the tag** (part of the documentation refresh of section 3).
11. 20 pre-existing `mkdocs --strict` warnings (the maintainer builds non-strict); `pre-commit.yml:72` uses `github.head_ref` inline
    (actionlint finding, not ours). Owner: py maintainer. After.
12. Unverified: other py CI jobs that install `autopxd2` (test groups) may also lack libclang, so `py_ballisticcalc.exts/tests/test_bindings.py`
    could silently misbehave there; `exts-bindings.yml` now installs `libclang==18.1.1` (fix c440900, PR #396). Owner: py CI, phase 8.
    **Before the tag** (a quick check of the workflows).

Wrappers not started yet (section 2): ctypes (and moving the tiny ctypes driver into bclibc), js, tiny-wasm-py, micropython, Rust later.
13. A per-wrapper conformance matrix is needed before the `v3.0.0` tag (section 2, item 7); the maintainer tags. Owner: maintainer, phases 7-9.
    **Before the tag**.
