# Phase 7: gaps found by the first consumer (the py Cython exts on ABI v3)

Branch `abi-v3/py-consumer` (from `fix/ridder-zero-fixes` 5516ce4). Only additive changes live here: no existing signature, struct or
layout of the header changed. Each entry says whether the gap was fixed in bclibc (a `gap:` commit) or left as a wrapper workaround.
The consumer-side list (with the workarounds) is in the py repository, `feat/exts-cabi-v3`, and in the phase 7 report.

## G1. A unit compiled into a consumer's own module needs `bclibc/version.h`, which only CMake writes (fixed here)
`src/ffi/bclibc_ffi.cpp` included the generated `bclibc/version.h` unconditionally. A consumer that compiles the ABI unit into its
own module (the header documents this case: `BCLIBC_FFI_EXPORT` "for every module that COMPILES the ffi sources into itself") and does
not run CMake, as the Python extension build does, had to generate that file itself from `version.h.in`. Fix: `__has_include`, and
without the file `BCLIBC_VERSION` is the ABI version `MAJOR.MINOR.PATCH` of the header. Behaviour with CMake is unchanged.

The entries below were left as wrapper workarounds: none needs a change of the header, and none was worth a new function.

## G2. `BCLIBCFFI_get_version()` before the first v3.0.0 tag is the previous major (workaround)
A build from a checkout returns `git describe` ("2.2.1-74-g6a17dfc"), whose numeric prefix is the old tag, not the ABI version. A naive
"same major" check rejects every untagged build. The wrapper (`check_abi_version`): no numeric prefix -> skip; same major -> ok (error
for a lower minor); a smaller major with a `-N-gHASH` tail -> skip (a pre-tag dev build); anything else -> ImportError. The rule
disappears once `v3.0.0` is tagged. Suggestion for the header text: say that the version is the build's, and that the ABI version
is the `BCLIBCFFI_ABI_VERSION_*` macros (a consumer that wants a tripwire needs both).

## G3. The version and layout checks are vacuous for an embedding consumer (documented, no change)
The exts compile the ABI unit into their own modules, so the library version always equals the header they were built with. The check is
kept as a tripwire against a broken build tree only. Nothing in the v3 header lets an embedding consumer detect a *stale generated
binding* (`_bcffi.pxd` against the header); the consumer solves it with a regeneration script and a freshness test.

## G4. Indices are `int32_t`, Python's are 64 bit (workaround)
`traj_seq_get` / `interpolate_at` take `int32_t`. The wrapper clamps a Python index to +-INT32_MAX, so a huge index gives the
OUT_OF_BOUNDS status (IndexError) like the old `Py_ssize_t` path. Works because the library normalises the index once (A22).

## G5. `engine_integrate` records are borrowed (workaround)
The records are valid until the next integrate on that engine. The wrapper memcpy's them inside `nogil` right after the call and
converts later. Cost: one malloc + memcpy per integrate (measured in the benchmark section of the report).

## G6. Step statistics need a second call (workaround)
`integration_step_count` and the adaptive accepted/rejected counts come from `engine_get_step_stats`, one call after each integrate.
Fine; no gap, noted because the old code read the fields of the engine directly.

## G7. A `set_shot` error text differs from the old core text (accepted)
A drag table of fewer than two points failed in the old exts with the core's text from inside the integrate call; the ABI reports it
from `set_shot` as INVALID_ARGUMENT (ValueError). The Python exception class is the same family; the spec suite does not pin the text.

## G8. Thread safety (closed in the wrapper, Q12)
One engine per thread holds for the C ABI. The wrapper now serialises every operation of one Python engine object with a per-engine
OS lock (`PyThread_type_lock`: held across the `nogil` C call; a waiting thread releases the GIL first, so it cannot deadlock
the holder). It covers the config and shot upload, the C call, the copy-out of the borrowed rows, the step statistics, and the
wrapper's scratch buffers. A test with two threads on one engine (`test_two_threads_one_engine_give_single_thread_results`)
fails without the lock (the shared buffers are corrupted) and passes with it. Not reentrant by design. Nothing changed in the
header; a consumer that wants the same property in another language needs its own lock, the header only says "one engine per thread".

## G9. Floating-point contraction is a consumer build requirement (documented)
Bit-identical results with the CMake build need `-ffp-contract=off` on gcc (the CMake build sets it). The exts' `setup.py` now sets it
for gcc/clang. The header does not say so. Suggest one sentence next to the "compile the ffi sources into your module" text.

Added after the phase 7 review:

Extension of G9. The exts' `setup.py` sets `-ffp-contract=off` for gcc, clang, macOS clang and the iOS clang (the iOS branch was
missing it). Not verified: MSVC (x64 and ARM64) has no equivalent flag in the exts build and none in bclibc's CMake either; the
exts add `/fp:precise` on ARM64 only, which does not by itself forbid contraction (`/fp:contract` is the switch that allows it).
No Windows or ARM64 build or golden comparison was run, so bit-identical results on those targets are unproven. Emscripten/wasm
has no FMA instruction, so the flag is not needed there. The header now has a comment-only paragraph ("Bit-identical results across builds", approved by the user): `-ffp-contract=off`
for gcc/clang, MSVC unverified. No declaration was touched.

## G10. A `calc_step <= 0` is resolved by `set_shot` (wrapper rejects it)
`BCLIBCFFI_Shot.calc_step <= 0` means "the method's default step" in `engine_set_shot`. The old exts passed `DEFAULT_TIME_STEP`
through unchanged: NaN stopped the integration with "Non-finite integration state ...", and 0 or a negative value gave an empty
trajectory (no error, 0 steps). With the ABI, 0, a negative value and NaN all silently became the default step, which hides a bad
setting. The wrapper now rejects the setting before `set_shot`: NaN raises `SolverRuntimeError` with the old text; 0 or negative
raises `ValueError` (a deliberate change: the old empty result was a silent failure). +inf behaves as before (non-finite state).
The header already documents a NaN `calc_step` as "the method default"; it does not say that 0 and negative values are resolved the same way, which is what hid the problem.

## G11. The core row is 124 bytes on SysV i386, and the ABI unit did not compile there (fixed here; found by the py i686 wheel CI)
`BCLIBC_TrajectoryData` (15 doubles and a 4-byte flag, no tail padding) is 128 bytes where a double in a struct is 8-aligned
(x86_64, aarch64, ARM32 EABI, wasm32, MSVC x86) and 124 bytes on SysV i386 (Linux i686, Android x86), where it is 4-aligned.
`bclibc_ffi_detail.hpp` asserted `sizeof(core row) == sizeof(ABI row) == 128`, so the unit failed to compile for i686 ("124 == 128").
Nothing copies the core row as a whole (`to_c` and `from_c` copy the bytes up to the flag and set `flag` and `reserved`), so the
assert was stricter than the code: it now asserts the ABI row is 128 bytes and the core row fits in it, with the flag after the
15 doubles. No header declaration changed: the hand padding already made every ABI struct's size and member offsets target
independent, with one documented exception (a struct that holds pointers: `BCLIBCFFI_Shot` is 176 / 168 / 164 bytes, see the header).
Compiled and measured with g++ -m32 (SysV i386; `-m32 -malign-double` stands in for the 8-aligned 32-bit targets, armv7, wasm32 and
win32 were not compiled; since phase 8 ARM32 under qemu and wasm32 are compiled in CI, and the MSVC x86 job is informational/unverified): core row 128/124/128, ABI row 128 everywhere, Error 744, Config 56, Shot 176/164/168. The whole ctest suite
(93 tests, `-m32 -msse2 -mfpmath=sse -ffp-contract=off`) passes. Without `-msse2 -mfpmath=sse` the x87 FPU is used (the i686 default) and
`bclibc_test_ffi_c99_consumer` and `bclibc_test_ffi_helpers` fail on bit-exact comparisons: results on i686 are not bit-identical to
x86_64 unless the consumer builds with SSE2 (the same class of requirement as G9). The CMake build now adds `-msse2 -mfpmath=sse` for 32-bit x86 gcc/clang
targets (Linux, Android, BSD; not MSVC, which defaults to SSE2, nor wasm or ARM): with them 94/94 ctest entries pass at `-m32` and the recorded dense streams of the
golden test are bit-identical to x86_64 in 1775 of 1782 cases (without them 1 of 1782); the other 7, all adaptive methods, differ in the last bits and stay within the
tolerance (probably the 32-bit glibc libm, not the compiler flags: not investigated). `tiny_bclibc/CMakeLists.txt` (a separate CMake project, not inherited) adds the same flags, on its `tiny_bclibc_headers` interface target too. A consumer that does not use this CMake file adds the flags itself (py exts: `setup.py`). New ctest `bclibc_ffi_layout_i386` compiles the
ABI unit with `-m32 -fsyntax-only` (registered when the compiler takes -m32; CI requires it on ubuntu-latest).
