# tiny_bclibc *(experimental)*

> [!WARNING]
> `tiny_bclibc` is an **experimental** feature. The API, CMake interface, and binary layout
> may change without notice until stabilised. Validate thoroughly before production use.

Pure C99 ballistics engine — header-only by default, or compiled as a shared/static library.

Implements Tsitouras 5(4) adaptive RK45 integration (`tiny_bclibc_integrate`/`_stream`/`_raw`;
formerly Cash-Karp, see [Adaptive integration](#adaptive-integration-tsitouras) below), fixed-step
RK4 (used internally for zero-angle and apex finding), PCHIP drag curves, Coriolis, spin drift,
CIPM-2007 atmosphere, and Ridder's method for zero-finding. Designed for embedded targets
(MicroPython natmod, bare-metal MCUs) as well as desktop use.

Tsitouras uses the same default local-error policy as the C++ engine: `atol = rtol = 1e-6`,
each position and relative-velocity component is scaled by
`atol + rtol * max(abs(y), abs(y_new))`, and the six scaled errors are combined with an RMS norm.

## Usage modes

| Mode | How | When |
|------|-----|-------|
| **Header-only** | `#include "tiny_bclibc/engine.h"` | app controls compilation; one TU or LTO |
| **Shared library** | `TINY_BCLIBC_BUILD_SHARED` when building, `TINY_BCLIBC_USE_SHARED` when consuming | FFI, plugins, runtime loading |
| **Static library** | `TINY_BCLIBC_BUILD_SHARED` off, link `tiny_bclibc_impl.c` | embedding without header pollution |

### Header-only

```c
#include "tiny_bclibc/engine.h"   // pulls in all headers; every function is static inline
```

All logic lives in `engine.h` (and the headers it includes). No separate compilation needed.

### Shared / static library

One translation unit does all the work:

```bash
gcc -O2 -shared -fPIC -DTINY_BCLIBC_BUILD_SHARED \
    -Iinclude src/tiny_bclibc_impl.c -o libtiny_bclibc.so
```

Consumers add `-DTINY_BCLIBC_USE_SHARED` and link against the library:

```c
#define TINY_BCLIBC_USE_SHARED
#include "tiny_bclibc/engine.h"
```

## CMake

```cmake
add_subdirectory(tiny_bclibc)

# Header-only (no compiled library needed)
target_link_libraries(my_target PRIVATE tiny_bclibc::headers)

# Or with a compiled library
target_link_libraries(my_target PRIVATE tiny_bclibc::shared)  # or tiny_bclibc::static
```

### Options

| Option | Default | Description |
|--------|---------|-------------|
| `TINY_BCLIBC_SINGLE_PRECISION` | `OFF` | Use `float` instead of `double` for `real_t` |
| `TINY_BCLIBC_BUILD_SHARED` | `OFF` | Build shared library |
| `TINY_BCLIBC_BUILD_STATIC` | `OFF` | Build static library |
| `TINY_BCLIBC_INSTALL` | `ON` | Install targets and headers |
| `TINY_BCLIBC_BUILD_IDENTITY_TEST` | `OFF` | Build bclibc↔tiny_bclibc identity test |

### Tests

`-DTINY_BCLIBC_BUILD_IDENTITY_TEST=ON` builds the six tests of `tests/` (identity against bclibc, min velocity, cant max-range bracket,
gravity validation, and the two that build against patched copies of the headers) and registers them with CTest:
`ctest --test-dir <build> --output-on-failure`. They build and run in both precisions; CI runs them in single precision on every
platform (job "tiny_bclibc (single precision)"). The reference is bclibc in double, so in single precision the comparisons use float
bounds (`identity::by_precision` in `tests/compare.hpp`, each with its measured error): a relative `1e-4` for trajectory values, the
height at the stopping point of the zero search (1e-3 ft, hence an angle of 1e-3 ft / distance), and about `1e-2` rad for the angle of a
maximum range (the range is flat there). `test_continuous_root` skips in single precision (ctest: skipped): the Ridder exits of its cases
are chaotic in float. `ridder_unconverged` (iteration cap lowered to 2) is chaotic in float as well: a float search can land within acc of the zero by luck, so which cases exit unconverged depends on the compiler and on FMA contraction. In float it runs each case at seven target-distance perturbations and requires, for every outcome, either OK with a hit (`|miss| < 6.56e-3` ft) or `TINY_BCLIBC_ERR_ZERO_FINDING` with the text "not converged" and the angle untouched, and at least one unconverged exit per case; double stays strict.

### Performance tuning macros

These are compiler defines, not CMake options — pass via `-D` flag or CFLAGS:

| Define | Description |
|--------|-------------|
| `TINY_BCLIBC_FAST_ZERO_FIND` | Reduce `find_zero_angle` computation on resource-constrained targets. Uses an 8× coarser RK4 step during the GSS bracket search and relaxed convergence tolerances (`h < 1e-2 rad`). Ridder's height-error tolerance is relaxed to `0.01 ft` (vs `0.001 ft`); angle-bracket convergence always uses `1e-5 rad`. The final angle is computed by Ridder's at full `calc_step`; output accuracy is unchanged. Enabled automatically by the natmod Makefile when `PRECISION=single`. |

```bash
cmake -B build -DTINY_BCLIBC_BUILD_SHARED=ON -DTINY_BCLIBC_SINGLE_PRECISION=OFF
cmake --build build
```

## Precision

`real_t` is `double` by default. Define `TINY_BCLIBC_SINGLE_PRECISION` before including any header
(or pass `-DTINY_BCLIBC_SINGLE_PRECISION` to the compiler) to switch to `float`.
`TINY_BCLIBC_VERSION_FULL` contains the version string with precision suffix: `"1.1.3-dp"` or `"1.1.3-sp"`.

All math macros (`TINY_BCLIBC_SIN`, `TINY_BCLIBC_SQRT`, etc.) resolve to the matching
single- or double-precision libc functions automatically.

### Float32 vs Float64 accumulated deviation

Measured via the precision comparison tool in
[micropython-bclibc](https://github.com/ballistics-lab/micropython-bclibc) (`tests/precision_compare.py`).

**Test conditions:**
- Shot: G7, BC=0.310, 168 gr, dia=0.308", mv=2750 fps, sight=0.125 ft (1.5"), twist=11"
- Atmosphere: T=15°C, P=1013.25 hPa, RH=0.5, alt=0 ft
- Range: 0–3000 m, output step=25 m (120 sample points)
- Internal RK4 step: controlled by `step_multiplier=0.5` (independent of output step)
- Host: MicroPython v1.26 unix port, x64, Python float=64-bit

| Metric | Max deviation | At distance |
|--------|--------------|-------------|
| Vertical drop (height) | **0.108 cm** | 2975 m |
| Velocity | **0.0015 fps** (0.0005 m/s) | — |
| Mach number | **1.32 × 10⁻⁶** | — |
| `find_zero_angle` (300 m zero) | **5 × 10⁻¹⁰ rad** (<0.001 mrad) | — |

**Conclusion:** float32 accumulates ≈ 0.1 cm of drop error at 3000 m relative to float64.
This is negligible compared to any practical uncertainty source (wind, BC variance, MV
spread) and float32 is sufficient for all supported embedded targets.

### Python driver benchmark (ctypes, `tiny_bclibc_integrate_stream`)

Measured via
[py-ballisticcalc's `examples/tiny_bclibc`](https://github.com/o-murphy/py-ballisticcalc/tree/master/examples/tiny_bclibc)
(`scripts/benchmark.py`, `Trajectory`/`Zero` cases, 2000 repeats + 100 warmup), driving
`tiny_bclibc_integrate_stream` — now backed by the Tsitouras 5(4) adaptive core, not fixed-step
RK4 (see [Adaptive integration](#adaptive-integration-tsitouras) below) — from Python via
`ctypes` and comparing against `py_ballisticcalc.exts`' `cythonized_rk4_engine` (a genuine
C-extension binding to bclibc's C++ engine, still fixed-step RK4 — no FFI marshalling per call).

| Case | Engine | Mean | Min | Max |
|---|---|---|---|---|
| Trajectory | `cythonized_rk4_engine` | 0.88 ms | 0.82 ms | 1.46 ms |
| Trajectory | `tiny_bclibc` (single precision, ctypes) | 0.45 ms | 0.41 ms | 0.72 ms |
| Trajectory | `tiny_bclibc` (double precision, ctypes) | 0.46 ms | 0.41 ms | 0.73 ms |
| Zero | `cythonized_rk4_engine` | 2.15 ms | 2.05 ms | 4.17 ms |
| Zero | `tiny_bclibc` (single precision, ctypes) | 0.34 ms | 0.31 ms | 0.57 ms |
| Zero | `tiny_bclibc` (double precision, ctypes) | 0.45 ms | 0.37 ms | 0.68 ms |

**Conclusion:** streaming filtered output rows (one Python callback per emitted row, not per
accepted step) puts a `ctypes` driver within noise of a real C-extension binding, or faster —
the earlier, since-abandoned approach of streaming every *raw* step to Python
(`tiny_bclibc_integrate_raw`, still available as a small primitive for other uses) was
~20–34x slower on the same benchmark, confirming the per-step Python↔C transition — not the
physics itself — was the actual bottleneck; this holds regardless of which adaptive core drives
the streaming. Measured directly against the *previous* Cash-Karp-backed build on this same
host (same shot, same repeat/warmup counts, both processes launched independently to rule out
cross-run interference): Tsitouras came out within ±2% of Cash-Karp on every case above — a wash,
not a regression or a win. Accepted+rejected step counts across a small sweep of shot profiles
(the C++ engines' `get_step_stats()`, `rtol=atol=1e-6`) confirm why: for smooth, well-conditioned
ballistic trajectories at this tolerance, Cash-Karp, Dormand-Prince, and Tsitouras all converge to
essentially the same number of accepted steps (typically within 1-2 of each other) despite
Tsitouras's smaller leading truncation-error coefficient — that theoretical edge doesn't
translate into fewer steps for *this* class of problem. Tsitouras was still switched in per the
FSAL/step-controller structural fit with Dormand-Prince (see below) and because it is a
well-regarded, actively-used modern default elsewhere (e.g. `Tsit5` in Julia's
OrdinaryDiffEq.jl/SciML) — not because it measurably speeds up this library's benchmark shot.

## Adaptive integration (Tsitouras)

`tiny_bclibc_integrate()`/`tiny_bclibc_integrate_stream()`/`tiny_bclibc_integrate_raw()`/
`integrate_at()` run `tiny_bclibc__run_tsitouras` (`engine.h`) — a hand-unrolled, FSAL
(First-Same-As-Last) 7-stage port of the same Tsitouras 5(4) pair as the C++ engine's
`BCLIBC_integrateTsitouras` (see [the top-level README](../README.md#adaptive-integration) for
the tableau itself, per-stage drag/atmosphere recompute, and the event/row interpolation fix
this class of integrator required). Being FSAL, it caches the first stage's derivative across
accepted steps (invalidated on a wind-zone change; Coriolis is evaluated in every stage derivative, so the cached stage carries it at the end velocity) and limits
`dt` so a step never overshoots the next wind-zone boundary — both needed for the same reason
they're needed in the C++ core's `ScipyRKController`: a stale cached derivative or a step that
silently crosses into the wrong wind zone. `find_apex()` (via `integrate_at()`) and
`find_zero_angle()` (via its golden-section/Ridder's bracket search, `range_for_angle()`) also
run through this same adaptive core — every one of `tiny_bclibc`'s 5 public entry points that
integrates a trajectory does, all the way back to Cash-Karp before this change (despite some
older docs/comments in this codebase still saying "RK4" here — those predate Cash-Karp and were
never updated; `tiny_bclibc__run_rk4` does not exist). Cash-Karp itself is still available in
the full C++ engine (`BCLIBC_integrateCashKarp`) for callers who want it; `tiny_bclibc`'s lean C
API only ever bakes in one adaptive method at a time.

## Usage

### 1. Basic trajectory

```c
#include "tiny_bclibc/engine.h"

// Fill user-facing shot (natural units)
TINY_BCLIBC_Shot shot = {0};
shot.bc                  = 0.310;
shot.drag_type           = TINY_BCLIBC_DRAG_G7;
shot.muzzle_velocity_fps = 2750.0;
shot.weight_grain        = 168.0;
shot.diameter_inch       = 0.308;
shot.twist_inch          = 11.0;
shot.sight_height_ft     = 0.125;   // 1.5 inch
shot.barrel_elevation_rad = 0.0;    // set after find_zero_angle
// atmosphere: leave zeroed for ICAO standard

// Build physics (PCHIP drag curve + atmosphere + Coriolis)
TINY_BCLIBC_CurvePoint curve[82];
TINY_BCLIBC_ShotProps  props;
if (tiny_bclibc_build_shot_props(&shot, curve, &props) != TINY_BCLIBC_OK) {
    fprintf(stderr, "%s\n", tiny_bclibc_last_error());
    return 1;
}

// Integrate to 1000 m in 100 m steps
TINY_BCLIBC_TrajectoryRequest req = {0};
req.range_limit_ft = 3280.84;  // 1000 m
req.range_step_ft  = 328.084;  // 100 m
req.filter_flags   = TINY_BCLIBC_TRAJ_FLAG_RANGE;

TINY_BCLIBC_TrajectoryData rows[32];
int32_t written, total, reason;
tiny_bclibc_integrate(&props, &req, rows, 32, &written, &total, &reason);

for (int i = 0; i < written; i++)
    printf("%.0f ft  %.1f fps  %.3f ft\n",
           rows[i].distance_ft, rows[i].velocity_fps, rows[i].height_ft);
```

A flight that stops on a limit before the range limit (`reason` is `TINY_BCLIBC_TERM_MIN_VELOCITY_REACHED`,
`_MAX_DROP_REACHED` or `_MIN_ALTITUDE_REACHED`) ends with a terminal row (flag 0) at the state of its last step, which lies on
the limit, as bclibc's `BCLIBC_TrajectoryDataFilter::finalize` and the Python spec: `total` counts it, so the sizing call
(`buf = NULL`) gives the room it needs. A flight that reaches the range limit has none. An event row (ZERO / MACH / APEX) on
the last instant does not stand for it: the terminal row follows it. `tiny_bclibc_integrate_stream` hands out the same rows
(the terminal row is the last callback, unless the callback asked to stop) and `out_final_raw` is its state. The start row is
always the first row (a RANGE row when a range or time step is requested, else flag 0).

### 2. Zero + corrections

`find_zero_angle` returns the barrel elevation in radians. You must store it in
`shot.barrel_elevation_rad` (or `props.barrel_elevation`) before calling `integrate`.
Without this step the shot flies with 0° elevation.

When the terminal trajectory point is also useful, `tiny_bclibc_find_zero_point`
returns both the lower-arc angle and the point at the requested zero distance. On the two fast paths of the zero
search (a distance below 0.01 ft, or inside the close-target cutoff, twice the larger of the sight height and the
calculation step) no shot is fired and there is no point: `tiny_bclibc_find_zero_point` and
`tiny_bclibc_find_zero_point_ridder` then return `TINY_BCLIBC_ERR_RUNTIME` with the last error "Zero-angle fast path
did not evaluate a trajectory point"; use `tiny_bclibc_find_zero_angle` for the angle there.

```c
// Step 1 — find zero angle at 100 m (328.084 ft)
real_t zero_angle_rad = 0.0;
if (tiny_bclibc_find_zero_angle(&props, 328.084, &zero_angle_rad) != TINY_BCLIBC_OK) {
    fprintf(stderr, "%s\n", tiny_bclibc_last_error());
    return 1;
}

// Step 2 — store in shot and rebuild props (or set directly on props)
shot.barrel_elevation_rad = zero_angle_rad;
tiny_bclibc_build_shot_props(&shot, curve, &props);

// Step 3 — integrate to target distance
req.range_limit_ft = 1640.42;   // 500 m
tiny_bclibc_integrate(&props, &req, rows, 32, &written, &total, &reason);

// Step 4 — read correction at target row
// slant_height_ft: height above/below the look-angle line
// drop_angle_rad:  trajectory angle minus look_angle — the elevation correction to dial
TINY_BCLIBC_TrajectoryData *last = &rows[written - 1];
double corr_mrad = -last->drop_angle_rad * 1000.0;   // positive → aim higher
double wind_mrad = -last->windage_angle_rad * 1000.0; // positive → aim right
printf("Elevation: %.2f mrad  Windage: %.2f mrad\n", corr_mrad, wind_mrad);
```

`drop_angle_rad` (= trajectory angle − look angle) is the ready-to-use angular correction:
negate it to get the hold or dial value. The same field is available as `T_DROP_ANGLE` in the natmod.

### 3. look_angle + hold (uphill / different distance)

`barrel_elevation_rad` is the total absolute angle from horizontal:

```c
// zero_angle_rad was computed for 100 m, flat
double look_angle_rad  = 0.26;   // target is 15° uphill
double hold_rad        = 0.003;  // additional correction for 500 m
shot.look_angle_rad       = look_angle_rad;
shot.barrel_elevation_rad = look_angle_rad + zero_angle_rad + hold_rad;
tiny_bclibc_build_shot_props(&shot, curve, &props);
```

`zero_angle_rad` is the *relative* offset computed at zero — you add it to whatever
look angle is current. This mirrors the `look_angle + zero_elevation + relative_angle`
decomposition used in higher-level wrappers.

### 4. Single interpolated point (`integrate_at`)

Cheaper than a full trajectory when only one distance matters:

```c
TINY_BCLIBC_TrajectoryData point;
tiny_bclibc_integrate_at(&props, TINY_BCLIBC_KEY_POS_X, 1640.42, NULL, &point);
printf("At 500 m: %.1f fps  drop=%.3f mrad\n",
       point.velocity_fps, -point.drop_angle_rad * 1000.0);
```

## API

### Setup

```c
// 1. Fill TINY_BCLIBC_Shot with user-facing values
TINY_BCLIBC_Shot shot = { .bc = 0.310, .muzzle_velocity_fps = 2750.0, ... };

// 2. Build physics (PCHIP drag curve, atmosphere, Coriolis, ...)
TINY_BCLIBC_CurvePoint curve[82];   // >= shot.drag_table_size
TINY_BCLIBC_ShotProps  props;
int32_t rc = tiny_bclibc_build_shot_props(&shot, curve, &props);
```

### Trajectory functions

```c
// Full trajectory, sampled at the requested range/time steps (Cash-Karp adaptive core)
int32_t tiny_bclibc_integrate(
    const TINY_BCLIBC_ShotProps        *props,
    const TINY_BCLIBC_TrajectoryRequest *req,
    TINY_BCLIBC_TrajectoryData          *buf,
    int32_t                              capacity,
    int32_t                             *out_written,
    int32_t                             *out_total,
    int32_t                             *out_reason);

// Single interpolated point
int32_t tiny_bclibc_integrate_at(
    const TINY_BCLIBC_ShotProps *props,
    int32_t                      key,          // TINY_BCLIBC_KEY_*
    real_t                       target_value,
    TINY_BCLIBC_BaseTrajData    *out_raw,
    TINY_BCLIBC_TrajectoryData  *out_full);    // may be NULL

// Barrel elevation to zero at distance
int32_t tiny_bclibc_find_zero_angle(
    const TINY_BCLIBC_ShotProps *props,
    real_t                       distance_ft,
    real_t                      *out_angle_rad);

// Lower-arc zero angle together with the target-range trajectory point
int32_t tiny_bclibc_find_zero_point(
    const TINY_BCLIBC_ShotProps *props,
    real_t                       distance_ft,
    TINY_BCLIBC_ZeroPointResult *out);

// Ridder-only zero (bclibc find_zero_angle_ridder / find_zero_point, Python find_zero_angle / find_zero_point):
// no Newton step; TINY_BCLIBC_ERR_OUT_OF_RANGE for a target beyond the maximum range or a start below cMinimumAltitude
int32_t tiny_bclibc_find_zero_angle_ridder(
    const TINY_BCLIBC_ShotProps *props,
    real_t                       distance_ft,
    real_t                      *out_angle_rad);

int32_t tiny_bclibc_find_zero_point_ridder(
    const TINY_BCLIBC_ShotProps *props,
    real_t                       distance_ft,
    TINY_BCLIBC_ZeroPointResult *out);

// Highest point of trajectory
int32_t tiny_bclibc_find_apex(
    const TINY_BCLIBC_ShotProps *props,
    TINY_BCLIBC_TrajectoryData  *out);

// Maximum range (golden-section search over elevation)
int32_t tiny_bclibc_find_max_range(
    const TINY_BCLIBC_ShotProps *props,
    real_t low_deg, real_t high_deg,
    real_t *out_range_ft, real_t *out_angle_rad);

// Last error string (thread-local; "" if no error)
const char *tiny_bclibc_last_error(void);
```

### Inline helpers

```c
real_t tiny_bclibc_get_correction(real_t distance_ft, real_t offset_ft);   // → angle (rad)
real_t tiny_bclibc_calculate_energy(real_t weight_grain, real_t vel_fps);  // → ft·lbf
real_t tiny_bclibc_calculate_ogw(real_t weight_grain, real_t vel_fps);     // → lb
```

### Key types

| Type | Description |
|------|-------------|
| `TINY_BCLIBC_Shot` | User-facing shot descriptor (natural units) |
| `TINY_BCLIBC_Config` | Integration tuning (step multiplier, limits) |
| `TINY_BCLIBC_Wind` | Single wind layer (`velocity_fps`, `direction_from_rad`, `until_distance_ft`) |
| `TINY_BCLIBC_CurvePoint` | PCHIP segment (a, b, c, d coefficients) |
| `TINY_BCLIBC_ShotProps` | Pre-computed physics (output of `build_shot_props`) |
| `TINY_BCLIBC_Atmosphere` | CIPM-2007 atmosphere state |
| `TINY_BCLIBC_Coriolis` | Coriolis pre-computed sines/cosines |
| `TINY_BCLIBC_TrajectoryRequest` | Step / range / filter config |
| `TINY_BCLIBC_TrajectoryData` | Full output row (16 fields) |
| `TINY_BCLIBC_BaseTrajData` | Raw integrator state (time, position, velocity, `mach` = the local speed of sound in fps, as bclibc's; the Mach number of a point is `TINY_BCLIBC_TrajectoryData.mach`) |

### Interpolation keys (`TINY_BCLIBC_InterpKey`)

`TINY_BCLIBC_KEY_TIME`, `TINY_BCLIBC_KEY_MACH`, `TINY_BCLIBC_KEY_POS_X/Y/Z`,
`TINY_BCLIBC_KEY_VEL_X/Y/Z`

### Trajectory filter flags (`TINY_BCLIBC_TrajFlag`)

`TRAJ_FLAG_RANGE` (8), `TRAJ_FLAG_APEX` (16), `TRAJ_FLAG_ZERO` (3),
`TRAJ_FLAG_MACH` (4), `TRAJ_FLAG_MRT` (32), `TRAJ_FLAG_ALL` (31)

### Termination reasons (`TINY_BCLIBC_TerminationReason`)

| Value | Reason |
|-------|--------|
| 0 | No termination (integration still running) |
| 1 | Target range reached |
| 2 | Minimum velocity reached |
| 3 | Maximum drop reached |
| 4 | Minimum altitude reached |
| 5 | Callback requested stop |

## Compile-time macros

| Macro | Effect |
|-------|--------|
| `TINY_BCLIBC_SINGLE_PRECISION` | `real_t = float`; all math uses `*f` variants |
| `TINY_BCLIBC_BUILD_SHARED` | Emit exported symbols (building `.so`/`.dll`) |
| `TINY_BCLIBC_USE_SHARED` | Import symbols (consuming `.so`/`.dll`) |
| `TINY_BCLIBC_NO_THREAD_LOCAL` | Disable TLS error buffer (bare-metal, RTOS) |
| `TINY_BCLIBC_NO_ERR_BUF` | No error string at all (natmod / BSS=0 targets) |

## Deliberate differences from bclibc

tiny_bclibc is an embedded subset; it matches bclibc's results (the identity test checks it) but not its configurability:

| Aspect | bclibc | tiny_bclibc |
|--------|--------|-------------|
| `cMaxIterations` | Limits the iterations of the zero search (Ridder, Newton) and of the golden-section maximum-range search (which stops at a bracket of 1e-6 rad, as the Python reference) | Stored in the config but **not read**: fixed limits of 50 (Ridder), 40 (Newton) and 100 iterations with a 1e-5 rad bracket (maximum range), so it needs no per-call state |
| Ridder angle tolerance | 1e-7 rad (as the Python reference) | 1e-5 rad: a 1e-7 bracket cannot be resolved by single-precision floats above 1 rad |
| Lofted zero search | `lofted` argument, upper bound 89.9 deg | Low (non-lofted) zero only |
| Zero search entry points | `zero_angle_with_fallback` / `zero_point_with_fallback` (Newton first, Ridder as fallback) and `find_zero_angle_ridder` / `find_zero_point` (Ridder only, maximum-range search first) | `tiny_bclibc_find_zero_angle` / `_point` are the Newton-first pair: as `zero_angle_with_fallback`, they widen cMinimumAltitude and still return an angle for a start below it. `tiny_bclibc_find_zero_angle_ridder` / `_point_ridder` are the Ridder-only pair: as `find_zero_angle_ridder`, they report `TINY_BCLIBC_ERR_OUT_OF_RANGE` for a start below cMinimumAltitude or a target beyond the maximum range |
| Single precision (float32) time grid | Time-grid rows are exact to double rounding | Time-grid rows are exact to float32 rounding (about 1 ulp, relative 1.2e-7 per row) and the schedule accumulates `time_of_last += time_step` in `real_t`, so on long trajectories with a small `time_step` the error grows (about 1.7e-4 s at dt = 0.01 s over 6000 m); double builds are exact to about 1e-13 |
| Errors | `BCLIBC_Error` with payload | Integer codes (`TINY_BCLIBC_ERR_*`) and an optional error string |

When the iterations run out, both fail with a zero-finding error (`TINY_BCLIBC_ERR_ZERO_FINDING` here); neither accepts an unconverged bracket.

## Compiler flags

`-ffast-math`, `-Ofast` and `-ffinite-math-only` (MSVC: `/fp:fast`) are not supported or tested. They let the compiler assume that no value is
NaN or Inf, so the NaN-as-"not set" checks (latitude and azimuth defaults, gravity, non-finite state) can be removed, and sane shots may then
fail with a zero-finding error; results are not bit-identical to a normal build. The compiler flags are the consumer's choice and
responsibility: the headers only warn at compile time (GCC/Clang, when `__FINITE_MATH_ONLY__` is set; MSVC has no such macro, so `/fp:fast`
is not detected) and change nothing else. None of the shipped builds (CMake, MicroPython, WebAssembly) uses the flags.

## Error handling

All public functions return `int32_t` (`TINY_BCLIBC_OK = 0` on success).
On failure, `tiny_bclibc_last_error()` returns a thread-local string describing the problem.
When `TINY_BCLIBC_NO_ERR_BUF` is defined (natmod builds), `last_error()` always returns
a generic string — use the return code instead.

## MicroPython integration

`tiny_bclibc` is wrapped for MicroPython as a native `.mpy` module (natmod), a firmware
built-in (usermod), and an FFI shim (`libtiny_bclibc.so`). All three modes are maintained in
**[micropython-bclibc](https://github.com/ballistics-lab/micropython-bclibc)**.

## WebAssembly

`build_wasm.sh` builds tiny_bclibc into two WebAssembly modules that **import nothing**: no WASI,
no Emscripten runtime. So any bare WebAssembly host can instantiate them with
`new WebAssembly.Instance(module, {})`: JavaScriptCore's `JSContext` (e.g. from Pythonista on
iOS), a browser, or Node.

```bash
pip install ziglang          # or: zig on PATH, or CC="clang --sysroot=<wasi-sysroot>"
tiny_bclibc/build_wasm.sh    # -> build/wasm/tiny_bclibc_dp.wasm (~64 KB), tiny_bclibc_sp.wasm (~52 KB)
```

A bare JS host can pass only numbers, so `wasm/tiny_bclibc_wasm.c` flattens the C API into a
few exports (`tbw_input`, `tbw_integrate`, `tbw_find_zero_point`, `tbw_find_zero_angle_ridder`, `tbw_output`, ...) that
exchange two `double` buffers in linear memory: one serialized shot in, and the result header plus
rows out. `tbw_integrate` runs `tiny_bclibc_integrate_stream` and collects the rows inside the
module, so one call is one host round trip. I/O is `double` in both precisions. The buffer
layouts are documented at the top of that file. For a Python consumer, see py-ballisticcalc's
`examples/tiny_bclibc_wasm` (a py_ballisticcalc engine that runs these modules in JSContext,
WebKitGTK's JavaScriptCore or Node).

`tests/wasm/test_wasm_exports.mjs` (Node, run after `build_wasm.sh`) smoke-tests the modules: no imports, the whole export
list including the Ridder-only zero searches (`tbw_find_zero_angle_ridder`, `tbw_find_zero_point_ridder`, laid out as the
Newton-first pair), and the raw `mach` of `tbw_integrate_at` (the speed of sound in fps) with and without a wind.

## Project structure

```
tiny_bclibc/
├── include/tiny_bclibc/
│   ├── platform.h      # real_t, macros, visibility
│   ├── v3d.h           # 3-component vector helpers
│   ├── interp.h        # 3-point PCHIP + 2-point exact-derivative Hermite interpolation
│   ├── base_types.h    # Shot, ShotProps, Wind, Config, Atmosphere, Coriolis
│   ├── traj_data.h     # TrajectoryData, BaseTrajData, TrajectoryRequest
│   └── engine.h        # Public API + RK4 and Cash-Karp implementations
├── src/
│   └── tiny_bclibc_impl.c   # Single-file library entry point
├── wasm/
│   └── tiny_bclibc_wasm.c   # Flat numbers-only ABI for bare WebAssembly hosts
├── tests/
│   └── test_identity.cpp    # bclibc↔tiny_bclibc result comparison
├── CMakeLists.txt
├── build_wasm.sh            # Import-free .wasm builds (dp + sp)
└── version.h.in
```
