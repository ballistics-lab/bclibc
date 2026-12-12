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

## 4. Open tails (only if the maintainer asks)
- C41: Euler dense `get_at` velocity/mach differs from the Hermite row (2 xfail).
- Lofted bracket: Python clips to the reachable elevation, the core does not (no result difference).
- Other rounded constants (EngineProtocol docs, `.pyx` docstrings).
- `InterceptionError.last_data` annotation says `BaseTrajData` (not true for cython); `.pyx` docstrings lack Raises sections.
- tiny float tolerance margins are 1.6-4x; ARM or MSVC may need tuning.
