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

## G8. Thread safety (open, Q12)
One engine per thread holds. The wrapper adds no lock, so two threads calling the same Python engine object race on the engine
descriptor (the old exts had the same property with the C++ object). Left open for the maintainer's decision.

## G9. Floating-point contraction is a consumer build requirement (documented)
Bit-identical results with the CMake build need `-ffp-contract=off` on gcc (the CMake build sets it). The exts' `setup.py` now sets it
for gcc/clang. The header does not say so. Suggest one sentence next to the "compile the ffi sources into your module" text.
