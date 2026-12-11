# Phase 7: gaps found by the first consumer (the py Cython exts on ABI v3)

Branch `abi-v3/py-consumer` (from `fix/ridder-zero-fixes` 5516ce4). Only additive changes live here: no existing signature, struct or
layout of the header changed. Each entry says whether the gap was fixed in bclibc (a `gap:` commit) or left as a wrapper workaround.
The consumer-side list (with the workarounds) is in the py repository, `feat/exts-cabi-v3`, and in the phase 7 report.

## G1. A unit compiled into a consumer's own module needs `bclibc/version.h`, which only CMake writes (fixed here)
`src/ffi/bclibc_ffi.cpp` included the generated `bclibc/version.h` unconditionally. A consumer that compiles the ABI unit into its
own module (the header documents this case: `BCLIBC_FFI_EXPORT` "for every module that COMPILES the ffi sources into itself") and does
not run CMake, as the Python extension build does, had to generate that file itself from `version.h.in`. Fix: `__has_include`, and
without the file `BCLIBC_VERSION` is the ABI version `MAJOR.MINOR.PATCH` of the header. Behaviour with CMake is unchanged.
