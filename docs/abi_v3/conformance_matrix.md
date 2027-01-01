# ABI v3 conformance matrix

One place that shows whether every wrapper of bclibc conforms to the C ABI v3 (`include/bclibc/ffi/bclibc_ffi.h`). It is the
basis for tagging `v3.0.0`: builds before that tag return the `git describe` of their checkout as the library version, and each
wrapper skips the strict major check for them (see [Post-tag TODO](#post-tag-todo)).

Machine-readable copy of the headline facts: [`conformance.json`](conformance.json) (keep it equal to the tables).

Verified on **2027-01-01 (UTC)** against bclibc `main` = `b4d4552` (#69; `git describe`: `v2.2.1-136-gb4d4552`; no `v3.0.0` tag
yet). Every cell below names the file, test or CI job it was read from. Nothing is copied from a summary. The numbers come
from CI logs (`gh api repos/<r>/actions/jobs/<id>/logs`) or from a run made for this page; the cell says which.

Legend: **ok** verified; **n/a** does not apply, with the reason; **gap** verified and incomplete; **not verified** no evidence
was found, the reason is given.

## 1. Summary

| Wrapper | Repo @ branch (head) | Pin | Symbols | SONAME / layout | Version rule | Status mapping | Convergence | Own suite |
|---|---|---|---|---|---|---|---|---|
| py exts (Cython) | py-ballisticcalc @ master (`784d26d`) | ok | ok 45/45 | n/a SONAME, **gap** layout | ok (+pre-tag skip) | ok | ok 1278/1278, **gap** in CI (nightly only) | ok |
| py ctypes | py-ballisticcalc @ master (`784d26d`) | ok | ok 45/45 | ok | ok (+pre-tag skip) | ok | ok 1278/1278 | ok |
| js-ballistics (wasm) | js-ballistics @ master (`0feea8a`) | ok | ok 45/45 | n/a SONAME, ok layout | ok (+pre-tag skip) | ok | ok 1278/1278 | ok |
| dart-bclibc (native + web wasm) | dart-bclibc @ main (`67136d7`) | ok | ok 45/45 | n/a SONAME, ok layout | ok (+pre-tag skip) | ok | ok 1278/1278 (native; web not run) | ok |
| tiny-bclibc-wasm-py | tiny-bclibc-wasm-py @ main (`1e74e03`) | ok | n/a (tiny API) | n/a | n/a | n/a (integer codes) | ok 209 + 1069 skips | ok |
| micropython-bclibc | micropython-bclibc @ main (`f2b8c7a`) | ok | n/a (tiny API) | n/a | n/a | n/a (integer codes) | ok 209 + 1069 skips (double gate only) | ok |

"tiny" wrappers do not consume the C ABI v3: they wrap `tiny_bclibc` (pure C99, `TINY_BCLIBC_*` API, integer status codes).
A search of both repositories for `BCLIBCFFI`, `get_layout` and `abi_version` finds nothing outside the `bclibc` submodule.
Their contract with bclibc is the pinned commit and the convergence fixture.

## 2. Pinned bclibc commit

Read with `gh api repos/<r>/contents/<path>?ref=<branch>` (type `submodule`) and confirmed with `git ls-tree HEAD <path>` in a
clone. `git merge-base --is-ancestor 8b49e3f origin/main` is true (`8b49e3f` is #68; `main` is two commits further, #69 only
touches `.github/workflows/pr-check.yml`, so the code is the same).

| Wrapper | Gitlink path | Pin | In bclibc `main` history | Note |
|---|---|---|---|---|
| py exts, py ctypes | `py_ballisticcalc.exts/py_ballisticcalc_exts/external/bclibc` (py master `784d26d`) | `8b49e3fe0871a230175b729e6f03376d0cfc0d01` | ok | the ctypes wheel builds its library from the same checkout. The commit subject says "Pin bclibc 637e0f3" while the gitlink is `8b49e3f` (the tree is what counts) |
| js-ballistics | `lib/bclibc` (js master `0feea8a`; same at `b31fd36`) | `8b49e3f…` | ok | the subject of `b31fd36` also says `637e0f3` |
| tiny-bclibc-wasm-py | `bclibc` (`1e74e03`) | `8b49e3f…` | ok | |
| micropython-bclibc | `bclibc` (`f2b8c7a`) | `8b49e3f…` | ok | "Pin bclibc 8b49e3f (ABI v3 core)" |
| dart-bclibc | `bclibc` (`67136d7`) | `8b49e3f…` | ok | the embedded web wasm reports `2.2.1-135-g8b49e3f` (decoded from `lib/ffi/bclibc_wasm.g.dart` for this page); CI job "Verify bclibc versions stay in sync" (`scripts/ci/verify-bclibc.sh`) checks that the gitlink and the embedded module agree |

All six pins are the same commit. The fixture `tests/convergence/convergence.json` is unchanged between `8b49e3f` and `main`
(sha256 `84c84cc8…8166fcb`, provenance `meta.bclibc_git_sha` = `1795b50`, the core the numbers were generated next to).

## 3. Exported symbols (45 `BCLIBCFFI_*`)

Reference list: `tests/ffi_symbols.cmake` (45 names, checked exactly by ctest `bclibc_ffi_exports` and by
`bclibc_ffi_v3_header_text`, which passed in bclibc "Tests (ubuntu-latest, Release)", job 161668185919, PR #68 head `4ad58b5`,
same tree `3362ea3` as `8b49e3f`).

| Wrapper | Evidence | Result |
|---|---|---|
| py exts | `py_ballisticcalc_exts/_bcffi.pxd` declares all 45 (checked by name against `ffi_symbols.cmake`); the ABI unit is compiled into the extension modules, no shared library. CI job "_bcffi.pxd is current" (`exts-bindings.yml`, run 52867930168, job 163665775458, `784d26d`, success) keeps the pxd equal to the header | ok 45/45 |
| py ctypes | `py_ballisticcalc_ctypes/_ctypesgen/_native_gen.py` binds all 45. The library built by `setup.py` for this page (from the pinned checkout) exports exactly 45 (`nm -D --defined-only`, 45 `T BCLIBCFFI_*`) | ok 45/45 |
| js | `scripts/check-wasm.mjs` (`EXPECTED_FFI_EXPORTS = 45`) in CI "Jest / test", run 53058316878, job 164296848555, PR head `b4a5a11` (tree `ef7e9d3` = master `0feea8a`): `bclibc 2.2.1-135-g8b49e3f, 45 BCLIBCFFI_* exports, 62 exports in all, 0 imports`. Rebuilt locally for this page: same 45. `src/wasm/*.ts` names 37 of them; the other 8 are exported but not called | ok 45/45 exported |
| dart native | `lib/ffi/bclibc_bindings.g.dart` binds all 45; `hook/build.dart` `_verifyBuiltLibrary` fails the build unless every bound name is provided by the built library. CI "Test (ubuntu-latest)", run 53048428084, job 164264630407 builds and loads it | ok 45/45 |
| dart web | embedded module `lib/ffi/bclibc_wasm.g.dart` decoded and instantiated for this page: 45 `BCLIBCFFI_*` exports, 0 imports. The web binding (`bclibc_ffi_web.dart`) names 27 of them | ok 45 exported |
| tiny-bclibc-wasm-py | wraps `tiny_bclibc`: the module exports `tbw_*` functions (`src/tiny_bclibc/_runner.py`), not `BCLIBCFFI_*` | n/a |
| micropython-bclibc | natmod / usermod / ffimod over `tiny_bclibc` (`src/tiny_bclibc_mp.c`, `ffimod/`) | n/a |

## 4. SONAME and layout check

bclibc side: `libbclibc_ffi.so.3.0.0` with SONAME `libbclibc_ffi.so.3` (`CMakeLists.txt:149-161`;
`objdump -p` of the library built for this page: `SONAME libbclibc_ffi.so.3`); `BCLIBCFFI_get_layout(NULL, 0)` returns 97
(`BCLIBCFFI_LAYOUT_FIELD_COUNT`, header line 522; called on that library: 97; `tests/test_ffi_layout.c`, ctest
`bclibc_test_ffi_layout`, passed in the job above).

| Wrapper | SONAME `libbclibc_ffi.so.3` | `get_layout` 97 int32 compared | Evidence |
|---|---|---|---|
| py exts | n/a (no shared library) | **gap**: not called at run time | `grep get_layout` finds only the declaration `_bcffi.pxd:203`; the ABI unit and the header are the same checkout, so a mismatch would be a broken build tree (`bind.pyx` says the same of the version check) |
| py ctypes | ok | ok | `setup.py:114-115,215` (`-Wl,-soname,libbclibc_ffi.so.3`); library built for this page: `SONAME libbclibc_ffi.so.3`. Tests `tests/test_native_library.py` (2 passed in every `test-ctypes` job) and `tests/test_abi_wrapper.py:74-143` (layout, including "any of the 97 values"). Check: `_native.py:59-71`, `_loader.py:70-94` |
| js | n/a (wasm) | ok | `src/wasm/abi.ts:170` (`LAYOUT_FIELD_COUNT = 97`), `checkLayout` (`abi.ts:231`); `__tests__/layout.test.ts` 149 tests passed in a local run for this page (the whole suite passes in CI) |
| dart native | n/a (bundled native asset built by `hook/build.dart`, no SONAME set there; only a version script) | ok | `lib/ffi/bclibc_ffi.dart:425-450`; `test/abi_test.dart:59` (group "layout (get_layout, 97 values)"), passed in "Test (ubuntu-latest)" |
| dart web | n/a | ok | `lib/ffi/bclibc_ffi_web.dart:459-482`; embedded module answers 97 (run for this page) |
| tiny-bclibc-wasm-py, micropython-bclibc | n/a | n/a | no ABI v3 |

## 5. Version rule

Rule (header, "Versioning and growth"): same MAJOR, library MINOR >= wrapper MINOR, PATCH ignored. Every full wrapper also
skips the check for a pre-tag build (see the TODO below).

| Wrapper | Implementation | Tests | Pre-tag skip |
|---|---|---|---|
| py exts | `py_ballisticcalc_exts/bind.pyx:63-97` (`check_abi_version`, called from `traj_data.pyx:43` and `base_engine.pyx:84`) | `py_ballisticcalc.exts/tests/test_abi_wrapper.py:29-43`; passed in the local run (1381 passed) | yes: `2.2.1-74-g6a17dfc`-style (`_DESCRIBE_TAIL`, `bind.pyx:65,92`); **no** `0.1.0-git-…` / `0.1.0-dev` form, unlike the other wrappers (read from source, not exercised) |
| py ctypes | `py_ballisticcalc_ctypes/_loader.py:35-58`, called from `_native.py:60` | `tests/test_loader.py:54-75`, `tests/test_abi_wrapper.py:154-172`; passed in the six `test-ctypes` jobs (run 52867930706) | yes: `_DESCRIBE_TAIL` (`_loader.py:28`), `_UNTAGGED_BUILD` (`_loader.py:32`), used at `_loader.py:55` |
| js | `src/wasm/abi.ts:190-222` (`checkAbiVersion`), load-time checks `abi.ts:370-390` | `__tests__/layout.test.ts:251-276` | yes: `DESCRIBE_TAIL`, `UNTAGGED_BUILD` (`abi.ts:192,194`), used at `abi.ts:220`. CI shows it is active: the module reports `2.2.1-135-g8b49e3f` |
| dart | `lib/ffi/bclibc_abi.dart:176-215` (`checkAbiVersion`), called at load (`bclibc_ffi.dart:446-450`, web `bclibc_ffi_web.dart:482`) | `test/abi_test.dart:115-156` (group "version rule") | yes: `_describeTail`, `_untaggedBuild` (`bclibc_abi.dart:178,181`), used at `:209` |
| tiny-bclibc-wasm-py | only `tbw_version` (the tiny_bclibc version string, `_runner.py:110`); no compatibility rule | n/a | n/a |
| micropython-bclibc | `tiny_bclibc.version()`; no compatibility rule | n/a | n/a |

## 6. Status to exception mapping

Header: status 0 OK, 1 SOLVER_RUNTIME, 2 OUT_OF_RANGE, 3 ZERO_FINDING, 4 INTERCEPTION, 5 reserved (never returned),
6 DOMAIN, 7 INVALID_ARGUMENT, 8 OUT_OF_BOUNDS, 9 LOGIC, 10 RUNTIME. An unknown status is never success.

Messages: each full wrapper passes the core's text through. The only change is `strip_core_decoration`: for the engine
operations, a leading `Value error (X).` becomes `X.` and `Runtime error (X)` becomes `X` (the exact prefix and the last `)`).
This is the documented rule of the header ("Error messages are verbatim") and is the same code in all four. Other operations
(sequences, interpolation) keep the text unchanged. `OutOfRangeError` is not normalised.

| Wrapper | Mapping | Message handling | Tests |
|---|---|---|---|
| py exts | `exceptions.pxd` (`raise_engine_error`), `result.pxd:20-34` (`raise_std_error`): 1→SolverRuntimeError, 2→OutOfRangeError, 3→ZeroFindingError, 4→InterceptionError, 6,7→ValueError, 8→IndexError, rest→RuntimeError | `strip_core_decoration` (`exceptions.pxd:27`) | `tests/test_abi_wrapper.py:48-115` (termination reasons, payloads, domain, index) |
| py ctypes | `_native.py:196-222` (same table) | `strip_core_decoration` (`_native.py:174`) | `tests/test_abi_wrapper.py:206-361` (every status, payloads, reserved/unknown → RuntimeError, strip vectors, "sequence_call_messages_are_verbatim") |
| js | `src/wasm/abi.ts:514-565` (`errorFromStatus`): own classes for 1-4, DomainError, InvalidArgumentError, OutOfBoundsError, `BclibcError("logic"/"runtime")`, unknown → `Error` | `stripCoreDecoration` (`abi.ts:403`) | `__tests__/exception-types.test.ts`, `__tests__/layout.test.ts:204` |
| dart | `lib/ffi/bclibc_types.dart:566-640` (`BcException.fromStatus`, `BcErrorKind`) | `stripCoreDecoration` for engine operations only (`bclibc_types.dart:576,631`) | `test/abi_test.dart:158-287` (group "status mapping") |
| tiny-bclibc-wasm-py | integer `TINY_BCLIBC_ERR_*` (1 RUNTIME, 2 OUT_OF_RANGE, 3 ZERO_FINDING, 4 INTERCEPTION, 5 INVALID_ARG, 6 BUF_TOO_SMALL); `TbwError` (`_runner.py:49`) re-raised as `ValueError("<what> rc=<status>: <message>")` (`__init__.py:210`) | tiny text, no decoration rule | n/a (not ABI v3) |
| micropython-bclibc | `src/tiny_bclibc_mp.c:52-84`: every failure is a `ValueError` with a fixed text per code | fixed texts | n/a |

## 7. Convergence fixture

`tests/convergence/convergence.json`: schema 1, 24 shots, 1278 cases (213 per method: euler, rk4, verlet, rkck, dopri,
tsitouras). Coriolis is excluded (`meta.coriolis`: latitude and azimuth never set; known difference C13b,
`docs/abi_v3/decisions/c_register.md`). Every consumer refuses another `schema_version` and fails, not skips, when the file is
missing with `CI` set. Full consumers have an empty findings list (strict-xfail mechanism kept), so one parametrized item is
reported as "skipped: got empty parameter set" in the Python consumers: it is not a case.

| Wrapper | Consumer | Result | Where the number comes from |
|---|---|---|---|
| py exts | `py_ballisticcalc.exts/tests/test_convergence.py` | 1279 passed (1 fixture check + 1278 cases), 1 empty-parameter skip, 0 xfail | run for this page (pinned checkout, `CI=true`). In CI it runs only in "Exts ASan + UBSan" (`exts-asan.yml`, schedule/dispatch): run 52955086841, job 163953955007 on `784d26d`, `1398 passed, 2 skipped` for `py_ballisticcalc.exts/tests`, equal to my 1381 + 17 stress tests. **gap**: no PR/push job runs it (`cibw_run_engines.py:115-119` ignores it in wheel tests; `coverage.yml` runs `tests` only) |
| py ctypes | `py_ballisticcalc.ctypes/tests/test_convergence.py` | 1279 passed, 1 empty-parameter skip, 0 xfail, in each of the six `test-ctypes (<method>)` jobs | run 52867930706 on `784d26d` (jobs 163665777995 rk4, …054 euler, …139 tsitouras, …948 verlet, …871 rkck, …765 dopri); dot count of the `test_convergence.py` lines of each log; reproduced locally |
| js | `__tests__/convergence.test.ts` | 1278 case tests + 4 others passed; whole suite `Tests: 6087 passed, 6087 total`, `Test Suites: 39 passed` | "Coverage" push run 53067458323 (job 164326841232, `0feea8a`) and "Jest" PR run 53058316878 (job 164296848555, `b4a5a11`, same tree). Per-file counts: local jest `--json` run for this page (1282 in the file, 1278 named `<shot>/<method>/<op>`) |
| dart | `test/convergence_test.dart` (native, `@TestOn('vm')`) | 1279 fixture lines passed (1 availability + 1278 cases) + 4 comparator tests; no failure; `🎉 1586 tests passed.` in total | "Test (ubuntu-latest)", run 53048428084, job 164264630407 on `67136d7` (count of `✅ test/convergence_test.dart` lines). The web backend does not run the fixture (the browser runner cannot read it); `test/web` covers its binding ("Test / web (Chrome)": 41 passed) |
| tiny-bclibc-wasm-py | `tests/test_convergence.py`, asserted matrix `test_support_matrix` (`len(supported) == 209 and len(CASES) == 1278`) | 209 passed, 1069 skipped, each skip with a named reason; tsitouras only; the 4 lofted zero cases are skipped | "Tests" run 52866838654, job 163662101199 (ubuntu-latest / 3.10, `1e74e03`): 209 `PASSED` and 1069 `SKIPPED` `test_convergence[...]` lines per backend (wasmtime and node) |
| micropython-bclibc | `tests/test_convergence.py` | `tsitouras 209 passed, 0 xfailed, 4 skipped, 0 failed`; the other five methods 213 skipped each (1069 skips in all); `=== OK ===` | "natmod" run 52288318354, job 161707176191 "test (x64 / micropython)" on `f2b8c7a`, steps "Convergence with the Python spec": CPython and MicroPython hosts over the double-precision `libtiny_bclibc.so`. Reproduced locally (same table). x64 leg only |

Why the tiny wrappers skip 1069 cases: `tiny_bclibc` has only the Tsitouras adaptive method (no euler, rk4, verlet, rkck,
dopri as selectable methods) and no lofted zero search (the 4 `lofted` tsitouras cases). 5 x 213 + 4 = 1069; 213 - 4 = 209.

## 8. Unit and spec parity, own suites, CI jobs

| Wrapper | Suite | Result | CI job names (sha, run) |
|---|---|---|---|
| py exts | spec suite `tests/` on `--engine=cython+<method>`; `py_ballisticcalc.exts/tests` (includes `test_python_parity.py`) | cython+rk4 `1061 passed, 86 skipped`; euler `1060 passed, 85 skipped, 2 xfailed`; rkck 1062; dopri, tsitouras, verlet 1061 (each 85-86 skipped). Exts tests: `1381 passed, 2 skipped, 17 deselected` locally, `1398 passed, 2 skipped` in ASan | "test (cython+euler|rk4|verlet|rkck|dopri|tsitouras)" (coverage.yml, run 52867930706, `784d26d`); "Exts ASan + UBSan" (run 52955086841); "Linux x86-64 / cibuildwheel linux x86_64" (wheel tests, `cibw_run_engines.py`, 6 engines, `failed 0`). The 2 euler xfails are spec xfails, not convergence |
| py ctypes | `tests/` + `py_ballisticcalc.ctypes/tests` per engine | rk4 `2502 passed, 168 skipped`; euler `2501 passed, 167 skipped, 2 xfailed`; rkck 2503; dopri, tsitouras, verlet 2502 | "test-ctypes (euler|rk4|verlet|rkck|dopri|tsitouras, <Engine>)" (run 52867930706); "Python 3.11 on ubuntu-latest with tiny_bclibc_ctypes" (tiny engine through ctypes, run 52867930187) |
| js | 39 Jest suites incl. ported spec tests (`engine-conformance.test.ts` ports `tests/test_engine_api_conformance.py` and `tests/test_engine_error_messages.py`) | 6087 passed, 0 failed | "Jest / test" and "Jest / smoke-test" (`test.yml`), "Coverage" (`coverage.yml`); "bclibc main (ABI drift)" (`bclibc-main.yml`, weekly, run 52312272460, success on `b31fd36`) builds against bclibc `main` and runs `check-wasm` |
| dart | 14 native test files, py-ballisticcalc's own suite once per method through `tool/py_bridge` | native: 1586 passed; web: 41 passed; py-suite rk4 `964 passed, 183 skipped`; euler `963 passed, 182 skipped, 2 xfailed`; dopri, rkck, tsitouras, verlet 964 passed, 183 skipped | "Test (ubuntu-latest|macos-latest)", "Test / web (Chrome)", "Coverage data (py-ballisticcalc suite, <method>)", "Analyze", "Verify bclibc versions stay in sync", "Flutter linux|android|macos|windows|web", "Android emulator (the library loads and computes)" (run 53048428084 / 53048428136, `67136d7`, all success). "Flutter ios (macos-latest)" was **cancelled** on that commit: not counted as evidence |
| tiny-bclibc-wasm-py | `tests/` (API, hosts, natmod suite from micropython-bclibc, convergence) and py-ballisticcalc's suite on `tiny_bclibc_wasm+tsitouras-dp` | ubuntu/3.15: `239 passed, 1070 skipped` on each of wasmtime, node, wasm3; ubuntu/3.10: `233 passed, 1071 skipped` (wasmtime, node); pybc suite `385 passed, 34 skipped` | "<os> / <python>" jobs of `tests.yml` (run 52866838654, `1e74e03`; jobs 163662101199 = ubuntu/3.10, 163662101159 = ubuntu/3.15), "WebKitGTK JavaScriptCore", "Combine coverage + Codecov" (all 15 success) |
| micropython-bclibc | `tests/test_bclibc.py` (natmod API), `test_ffi.py`, convergence | 29 `PASS` lines, 0 `FAIL` in the x64 natmod run, and 29 in the ffi run | "test (x64 / micropython)" and 5 other `test (...)` jobs, "build (...)", "build + test (unix-...)", "test (windows-...)" (`natmod.yml`, run 52288318354, `f2b8c7a`; all success) |

## 9. Known differences (not defects of a wrapper)

- **Coriolis, C13b**: the core applies Coriolis once per step in the embedded RK45 methods (and in the tiny adaptive); the
  Python spec differs on purpose. The fixture never sets latitude/azimuth, so no wrapper is compared on it. Each wrapper has
  its own Coriolis tests outside the fixture (js: `__tests__/coriolis.test.ts`); this page did not check the others.
- **tiny subset**: only the Tsitouras adaptive core; euler, rk4 (internal to the searches only), verlet, rkck and dopri are not
  selectable; no lofted zero; `cMaxIterations` is not read; Ridder angle tolerance 1e-5 rad (`tiny_bclibc/README.md`,
  "Deliberate differences from bclibc"); errors are integer codes. tiny-wasm-py and micropython run 209 of 1278 cases and skip
  1069 explicitly.
- **Single-precision tiny**: the natmod `.mpy` is always float32. The convergence test gates only the double build: float32
  cannot meet the absolute floors of the `adaptive` class (header of `micropython-bclibc/tests/test_convergence.py`: observed
  `1.3e-6 .. 8e-6` rad). The failing count of a float32 run is **not verified** here (a local attempt used the double-only FFI
  wrapper against a float library and is not usable). bclibc's own tiny float tests run in "tiny_bclibc (single precision, <os>,
  <type>)" (green on PR #68 head `4ad58b5`).
- **Message decoration**: the four full wrappers strip the core's `Value error (`/`Runtime error (` prefix for engine
  operations (section 6).

## 10. Gaps found by this verification

1. py exts: `get_layout` is never called at run time (section 4).
2. py exts: convergence is gated only by the scheduled "Exts ASan + UBSan" job, not by a PR or push job.
3. py exts: the pre-tag skip has no `0.1.0-git-…` / `0.1.0-dev` form (ctypes, js and dart have it).
4. dart: web wasm is not run against the fixture; "Flutter ios (macos-latest)" was cancelled on the cited commit.
5. js: the "Jest" job runs on pull requests only, so master `0feea8a` itself has "Coverage" (same 6087 tests, no `check-wasm`
   step); the `check-wasm` evidence is from the PR head with an identical tree.
6. Not verified: SONAME of the dart native library (none is set by the hook); float32 convergence numbers; Coriolis tests of
   wrappers other than js; PyPy/GraalPy/Pyodide/iOS/Android wheel results of py-ballisticcalc beyond job success.

## Post-tag TODO

When `v3.0.0` is tagged the library reports `3.0.0...`, and the pre-tag skip of the strict major check can go. Remove it and
its tests in each repository (the tests above that feed `2.2.1-N-g<hash>` or `0.1.0-…` must then expect a refusal):

| Repo | Code | Tests |
|---|---|---|
| py-ballisticcalc | `py_ballisticcalc.ctypes/py_ballisticcalc_ctypes/_loader.py:26-32,54-55` (`_DESCRIBE_TAIL`, `_UNTAGGED_BUILD`, the second branch of `check_abi_version`; also the FOLLOW-UP comment there); `py_ballisticcalc.exts/py_ballisticcalc_exts/bind.pyx:63-65,92-93` | `py_ballisticcalc.ctypes/tests/test_loader.py:28-49`, `tests/test_abi_wrapper.py:167`; `py_ballisticcalc.exts/tests/test_abi_wrapper.py:29-36` |
| js-ballistics | `src/wasm/abi.ts:190-194,219-222` | `__tests__/layout.test.ts:39,54,257` |
| dart-bclibc | `lib/ffi/bclibc_abi.dart:176-181,207-212`; `hook/build.dart` writes the `0.1.0-git-…` fallback (`_describe`, `_versionHeader`) | `test/abi_test.dart:138` |
| bclibc | `docs/abi_v3/phase7_gaps.md` G2 (the workaround description) | none |

The tiny wrappers need nothing.

## How to update this matrix

1. Pick the bclibc commit (`git rev-parse origin/main` of `ballistics-lab/bclibc`). For each repo read the gitlink:
   `gh api repos/<r>/contents/<path>?ref=<branch> --jq .sha` (paths: py `py_ballisticcalc.exts/py_ballisticcalc_exts/external/bclibc`,
   js `lib/bclibc`, the others `bclibc`), and check `git merge-base --is-ancestor <pin> origin/main` in a bclibc clone.
2. For each repo take the head of the default branch and list its CI: `gh api repos/<r>/commits/<sha>/check-runs --paginate`.
   If the head has no test job (a dependency bump), use the last PR or push run with an identical tree
   (`gh api repos/<r>/commits/<sha> --jq .commit.tree.sha`).
3. Read the counts from the job logs: `gh api repos/<r>/actions/jobs/<job id>/logs`. Python: the `test_convergence.py` progress
   dots (1 check + 1278 cases + 1 empty-parameter skip). js: `Tests:` line. dart: `🎉 N tests passed.` and the
   `✅ test/convergence_test.dart` lines. tiny: `PASSED`/`SKIPPED` lines of `test_convergence[`. micropython: the
   `method passed xfailed skipped failed` table.
4. Symbols, SONAME and layout need no wrapper: build the library (`cmake -B build && cmake --build build --target bclibc_ffi`),
   then `objdump -p ... | grep SONAME`, `nm -D --defined-only ... | grep -c ' T BCLIBCFFI_'` (45), and call
   `BCLIBCFFI_get_layout(NULL, 0)` (97). For wasm, instantiate the module and count the `BCLIBCFFI_` exports
   (`node scripts/check-wasm.mjs` in js).
5. When a cell cannot be checked, write **not verified** and the reason; do not carry the old value over. Update the date and
   the `main` sha at the top, the `head` shas in the tables, and `conformance.json` (its numbers must equal the tables).
