# bclibc convergence fixture

`convergence.json` is a shared set of shots with reference numbers. Every wrapper of bclibc (Python ctypes and Cython
extensions, JS/WASM, tiny-wasm-py, MicroPython, ...) runs the same cases through its own binding and compares the
result with these numbers within the tolerance stored next to them. It answers one question: *does this wrapper, built
on this bclibc, still produce what the Python spec produces?*

Authority order: the Python spec (the pure-Python engines and tests of
[py-ballisticcalc](https://github.com/o-murphy/py-ballisticcalc)) -> bclibc ABI v3 (this repository) -> wrappers. The
numbers come from the first link of that chain, never from bclibc or a wrapper; a case a wrapper fails is a
disagreement between the C core and the spec, to be reported and fixed on the side that is wrong, not hidden by a
looser tolerance.

| What | Where |
| --- | --- |
| data (this directory) | `tests/convergence/convergence.json` in bclibc (every wrapper has bclibc as a submodule) |
| generator | `tools/gen_convergence.py` in py-ballisticcalc |
| consumer, Python ctypes | `py_ballisticcalc.ctypes/tests/test_convergence.py` in py-ballisticcalc |
| consumers of the other wrappers | one test per wrapper, in the wrapper's repository |

## Oracle

* **euler, rk4, verlet**: the pure-Python engines `EulerIntegrationEngine`, `RK4IntegrationEngine`,
  `VelocityVerletIntegrationEngine` of `py_ballisticcalc.engines` with their default configuration and step. The
  generator asserts that the engine class comes from `py_ballisticcalc.engines` (never `py_ballisticcalc_ctypes` /
  `py_ballisticcalc_exts`). Tolerance class `fixed`.
* **rkck (Cash-Karp), dopri (Dormand-Prince), tsitouras**: the spec has no pure-Python engine for these. The oracle is the
  pure-Python RK4 with `cStepMultiplier = 0.25` (a 4x finer step; the oracle of the three adaptive methods is
  one computation per case). RK4 is converged to about 2e-5 relative at that step (checked against
  steps down to 0.02: height, time and velocity of a 1000 m shot change by < 3e-5 relative), well below the tolerance class
  `adaptive`. This is a plausibility check of the adaptive engines (units, drag, wind, atmosphere, gravity,
  geometry), not a proof of their convergence order; see the tolerance policy.
* Python used for the committed numbers: recorded in `meta.python_version` (CPython 3.13). The pure-Python engines use
  only `math`, so any CPython/PyPy gives the same numbers up to libm differences (`--check` has `--rtol` for that).
* Coriolis is **excluded**: `latitude` and `azimuth` are never set. The core and the Python spec differ there on
  purpose (known difference C13b); a Coriolis case would only restate it.

## Schema (version 1)

Top-level keys, in this order: `meta`, `field_kinds`, `tolerances`, `shots`, `cases`. Floats are written with `repr`
(shortest round-trip), keys are in a fixed order, no NaN/Infinity. A consumer must reject a `meta.schema_version` it does
not know.

### `meta`

`schema_version`, `generator`, `generator_version`, `py_ballisticcalc_git_sha` (the Python repository the numbers were
generated from; `+dirty` if its working tree was not clean), `bclibc_git_sha` (the bclibc commit that was checked out in
the generator's submodule, i.e. the core the fixture was written next to, not the commit that contains the fixture),
`date` (commit date of that Python checkout, not the wall clock, so that regenerating gives the same file),
`python_version`, `python_implementation`, `platform`, `oracle`, `adaptive_reference_step`, `coriolis`, `units`,
`tolerance_policy`. The keys `py_ballisticcalc_git_sha`, `bclibc_git_sha`, `date`, `python_version`,
`python_implementation` and `platform` are provenance: `--check` ignores them.

### `shots`

Inputs in explicit raw units; **the key suffix is the unit**: `_m` metres, `_mps` metres/second, `_in` inches, `_gr` grains,
`_deg` degrees, `_hpa` hPa, `_c` Celsius, `_pct` percent. Nothing is defaulted: every field is always present, so a
consumer does not need the defaults of any particular implementation (atmosphere is explicit: no ICAO lookup is
needed).

```
id, description
bullet:   drag_model "G1" | "G7" | "custom", drag_table (null, or [[mach, cd], ...] for custom),
          bc, weight_gr, diameter_in, length_in
muzzle_velocity_mps
powder:   use_sensitivity, temp_modifier_per_15c (fraction of the muzzle velocity per 15 C: 0.012 = 1.2 %),
          baseline_powder_temp_c (only when use_sensitivity)
weapon:   sight_height_in, twist_in (negative = left-hand), zero_elevation_deg
atmo:     altitude_m, pressure_hpa (0 = vacuum), temperature_c, humidity_pct (0 or >= 5: percent, never a fraction),
          powder_temp_c
winds:    [{speed_mps, direction_from_deg (0 = from behind the shooter, 90 = from the left), until_m (null = to infinity)}, ...]
look_angle_deg (positive = uphill), relative_angle_deg (a hold), cant_deg
config:   engine config overrides by their core names (cGravityConstant [ft/s^2], cMinimumVelocity [fps], ...); {} = defaults
```

Barrel elevation and azimuth are not inputs of their own: as in the Python `Shot`, the pitch of the bore above the line of
sight in the (canted) sight plane is `zero_elevation_deg + relative_angle_deg`, and the barrel elevation above the
horizon and the azimuth follow from it, the look angle and the cant (exact canted-frame composition, see
`Shot.barrel_elevation` in py-ballisticcalc). Muzzle velocity with powder sensitivity is applied by the wrapper's
`Ammo`/`Shot` layer exactly as in Python (`mv + mv * temp_modifier * (powder_temp - baseline) / 15`).

The 24 shots: standard .308 G7; .223 G1 short range with a crosswind; .338 to 2500 m (transonic/subsonic); the same .308
uphill 30 deg, downhill 30 deg, uphill 60 deg, downhill 45 deg; a 15 m/s crosswind; three wind segments; 3000 m altitude
in the cold; hot and humid sea level; vacuum at 45 deg (parabola); 20 deg at 8000 m altitude; a 10 deg cant; a 30 deg cant
with an uphill look angle and a hold; 9 mm subsonic pistol; a .223 crossing Mach 1; .50 BMG at 40 deg (long flight, apex,
lofted zero); left-hand twist (spin drift); powder sensitivity; a custom drag table; reduced gravity (`config`);
`cMinimumVelocity` that ends the flight early; a 10 m zero (the geometric close-target path).

### `cases`

One per (shot, method, operation); `id` is `<shot>/<method>/<operation>[:<parameter>]`, unique.

```
id, shot (a shots[].id), method (euler|rk4|verlet|rkck|dopri|tsitouras), op, params, oracle, tolerance ("fixed"|"adaptive"), expected
```

| `op` | `params` | what the wrapper calls | `expected` |
| --- | --- | --- | --- |
| `integrate` | `max_range_m`, `step_m`, `time_step_s`, `flags` | `integrate(shot, max_range, dist_step, time_step, filter_flags)` | `rows`: every `TrajectoryData` row, in order |
| `find_apex` | - | `find_apex(shot)` | `row` |
| `find_max_range` | `angle_bracket_deg` | `find_max_range(shot, bracket)` | `max_range` [ft, slant], `max_range_angle` [rad] |
| `zero_angle` | `distance_m` | Newton with Ridder fallback | `zero_angle` [rad] (barrel elevation) |
| `find_zero_angle` | `distance_m`, `lofted` | plain Ridder, low (`lofted` false) or high (true) | `zero_angle` |
| `zero_point` | `distance_m` | Newton with Ridder fallback, angle and terminal point | `zero_angle`, `row` |
| `find_zero_point` | `distance_m`, `lofted` | plain Ridder | `zero_angle`, `row` |
| `integrate_raw_at` | `key` (`time`, `position.x`, `position.y`, `velocity.y`, ...), `value` (s, ft, fps) | `integrate_raw_at(shot, key, value)` | `raw` (`time`, `position` [x, y, z], `velocity` [x, y, z], `mach` = speed of sound, all raw ft/s), `row` |

Distances in `params` are slant distances in metres along the look angle. `flags` is the `TrajFlag` mask (ZERO_UP 1,
ZERO_DOWN 2, MACH 4, RANGE 8, APEX 16, ALL 31). A `row` has `time`, `distance`, `height`, `slant_height`, `drop_angle`,
`windage`, `windage_angle`, `slant_distance`, `angle`, `velocity`, `mach` (Mach number), `energy`, `density_ratio`,
`drag`, `flag`. Units of `expected`: feet, seconds, feet/second, radians, foot-pounds; `mach`, `density_ratio`, `drag`
are dimensionless. A wrapper compares row by row; the number of rows and every `flag` must match exactly. Cant and the
look angle (uphill/downhill) are properties of the shots, covered by every operation on those shots.

Case counts of the committed fixture (24 shots, 1278 cases, 213 per method): `integrate` 240, `zero_angle` 222,
`find_zero_angle` 234 (12 of them lofted), `zero_point` 138, `find_zero_point` 150 (12 lofted), `integrate_raw_at` 168,
`find_apex` 72, `find_max_range` 54. Lofted zeros are only in `vacuum_45` and `bmg_lofted_40`: for a rifle shot the high
solution is almost vertical and ill-conditioned (the pure-Python search warns and takes minutes). Recount with:

```
python3 - <<'PY'
import json, collections
d = json.load(open("convergence.json"))
print(len(d["shots"]), "shots,", len(d["cases"]), "cases")
print(collections.Counter(c["op"] for c in d["cases"]))
PY
```

## Tolerances

A number passes when `|actual - expected| <= abs + rel * |expected|`. `tolerances.<class>.<kind>` gives `abs` and `rel`;
`field_kinds` maps every expected field to its kind (`raw.time` -> `raw_time`, `raw.position` -> `raw_position`,
`raw.velocity` -> `raw_velocity`, `raw.mach` -> `raw_mach`). `flag` is compared exactly.

* **`fixed`** (euler, rk4, verlet): the wrapper runs the same algorithm with the same step as the oracle, in
  double precision; only libm (`exp`, `pow`, `sin`, `cos`) and the rounding order of the iterative zero search can
  differ. Measured against the ctypes wrapper (x86-64 glibc): the largest error is 1.9e-7 ft in a length, 6e-11 s in time, 1e-8 in energy, 6e-13 rad in a zero angle, 3e-9 ft in a
  maximum range; all at least 10x below the tolerance (`rel 1e-7`, with an absolute floor for values near zero:
  windage, a height at a zero crossing). `zero_angle` has an absolute tolerance of 1e-8 rad: the search stops at a slant
  error of 5e-6 ft, about 1e-9 rad over 1000 ft, and another path to the same root may stop a step away.
  `max_range` and `max_range_angle` come from a golden-section search: the range is flat near the optimum, so the angle
  is only determined to ~1e-3 rad and the range to 1 ft + 1e-5; the observed difference is far smaller, the tolerance
  protects another platform's iteration path.
* **`adaptive`** (rkck, dopri, tsitouras): the engines run at their default tolerance (rtol = atol = 1e-6) with their own
  step control and the oracle is a fine-step RK4 (see above), so a difference of up to about 3e-4 relative (time,
  energy) is expected and is not a defect. The class is `rel 1e-3`. It cannot prove convergence, but a wrong unit, drag
  table, wind sign, atmosphere or gravity moves the numbers by percent. The absolute floors (`length` 5e-3 ft, `velocity`
  1e-2 fps) exist for the crosswind components: where a wind segment ends the wind is a step in the ODE, every RK
  method loses order across it and the result differs from the reference by 1-3 mm (observed 2.8e-3 ft, 3.7e-3 fps).
  Measured: zero angle within 3e-6 rad (tolerance 5e-5), maximum range within 0.37 ft (tolerance 5 ft + 1e-3), maximum
  range angle within 4e-4 rad (5e-3).

A tolerance is only widened here with a physical justification written in this file. A wrapper that cannot meet the
`fixed` class on a case has found a disagreement with the spec.

## Known disagreements (state when the fixture was added, bclibc 1795b50, ctypes wrapper)

Found by the first run of the ctypes consumer. The tolerances above were *not* changed for them; the ctypes test lists
them in a registry of strict expected failures, and a consumer of another wrapper should see the same ones (they are core
behaviour, not binding behaviour).

1. **`density_ratio` of a row at a non-zero altitude** (all methods, shots `high_altitude_cold`, `thin_air_8km`,
   `transonic_223_1200`; 3000 m: 1.027 vs 0.7576). `BCLIBC_TrajectoryData` rows evaluate
   `update_density_factor_and_mach_for_altitude(range_vector.y)` (`src/traj_data.cpp`), the launch-relative height, where the
   Python spec (and the integrators in `euler.cpp`: `alt0 + range_vector.y`) use the absolute altitude `alt0 + y`. The
   trajectory itself is right; only this reported field is.
2. **Adaptive engines end a flight at the end of the last big step** when it stops on `cMinimumAltitude` or
   `cMinimumVelocity`: `steep_down_45` (rkck/dopri/tsitouras: last row at 1.19 s, 1615 ft vs the spec's 1.0625 s, 1489 ft)
   and `min_velocity_stop` (rkck, dopri: last row 1.67 s vs 1.589 s; tsitouras emits one more range row, 2953 ft, at 1147
   fps, below the 1200 fps limit).
3. **Cash-Karp (`rkck`) crosswind across wind segments**: `multi_wind` windage 1.54 ft against -0.04 ft at 900 m (and
   1.1 ft vs -0.29 ft at 800 m); dopri and tsitouras are within 3 mm. *Cause: Cash-Karp's `limit_step_at_wind_boundary` was a
   no-op, so a step straddling a segment boundary used the wind it started in. Fixed (it now limits the step like the other
   two); the ctypes registry entry `rkck-wind-segments` has to go (strict xfail).*
4. **Cash-Karp time rows past the range limit**: `pistol_subsonic` with `time_step_s` 0.1 returns a tenth row at 741 ft for a
   656 ft limit (the spec has nine rows). *Cause: `TrajectoryDataFilter::handle_step` emitted the time rows up to the end of
   the step that crosses the limit; any wide adaptive step shows it (dopri and tsitouras on other shots). Fixed: the schedule
   ends at the limit crossing; the registry entry `rkck-time-rows-past-range` has to go.*

## Generating and checking

In py-ballisticcalc, with the package installed (`pip install -e .`; the generator imports only
`py_ballisticcalc` and uses the pure-Python engines):

```
python3 -I tools/gen_convergence.py --out <bclibc>/tests/convergence -j 4   # ~30 min (pure-Python zero searches are slow)
python3 -I tools/gen_convergence.py --check <bclibc>/tests/convergence -j 4 # regenerate in memory, diff
```

`--check` ignores the provenance keys of `meta`, compares everything else byte for byte (or within `--rtol` if another
libm changes the last digits) and exits 1 on a difference. `-j` only parallelises over shots; the output does not depend
on it. Regenerate when the Python spec changes a number on purpose (bump `GENERATOR_VERSION` and note why in the
commit), when a shot or case is added, or when the schema changes (bump `schema_version`).

## Consuming

* **Python ctypes**: `py_ballisticcalc.ctypes/tests/test_convergence.py` reads
  `$PY_BALLISTICCALC_CONVERGENCE_DIR/convergence.json` if the variable is set, else
  `<repo>/bclibc/tests/convergence/convergence.json` (or the same under the extensions package's
  `external/bclibc` while the submodule lives there). A missing fixture skips the test locally and **fails it in CI**
  (`CI=true`). Run: `pytest py_ballisticcalc.ctypes/tests/test_convergence.py`.
* Another wrapper reads the same file from its bclibc submodule, builds each shot from the raw units above (its own
  conversion, no shared code), runs the operations and applies `tolerances`. It should refuse an unknown `schema_version`
  and fail (not skip) in CI when the file is missing.
