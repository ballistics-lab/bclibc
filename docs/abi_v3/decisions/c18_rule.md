# C18 rule: a Ridder/brentq root that is a discontinuity is not a root

Class C18 (user decision A: FIX). Implemented in Python (py_ballisticcalc, local commit on test/interpolation-spec);
the bclibc C++ port must mirror it exactly.

## The rule (exact)

Error function (unchanged): `f(angle) = height_at_target_x - target_y - |distance_reached - target_x|` (feet).

In `_find_zero_ridder` (step 3, right after the two bracket-end evaluations `f_low = f(low_angle)`, `f_high = f(high_angle)`
and after the existing "no sign change" error) keep the INITIAL bracket-end errors:

    bracket_errors = (f_low, f_high)          # initial values, never updated by the Ridder loop

Only the two angle-tolerance exits are checked (the exits on `|f| < cZeroFindingAccuracy` are real roots by construction
and are NOT checked):

* exit 1: `abs(next_angle - mid_angle) < angle_tol`   (before the bracket update)
* exit 2: `abs(high_angle - low_angle) < angle_tol`   (bracket collapse, after the update)

At both, `f_next` is the error at the returned angle `next_angle`. Before returning, evaluate:

    if abs(f_next) > R * min(abs(f_low0), abs(f_high0)):      # R = 0.45, strictly greater
        raise ZeroFindingError(abs(f_next), iterations_count (= loop index + 1), Angular.Radian(next_angle), reason=...)

* `R = CONTINUOUS_ROOT_RATIO = 0.45`
* scale = `min(|f_low0|, |f_high0|)` : the smaller of the errors at the ends of the INITIAL search bracket (both nonzero,
  opposite signs, since the bracket test `f_low*f_high >= 0` already raised).
* error type: `ZeroFindingError` (same class/constructor as the 'No lofted zero trajectory ...' and 'Ridder's method failed to
  converge' errors). `zero_finding_error = |f_next|`, `last_barrel_elevation = next_angle`.
* reason (Python): `No continuous {lofted|low} zero: the error at the returned angle ({deg:.4f} deg), {f:.2f} ft, is comparable
  to the bracket-end errors f(low)={f_low0:.2f}, f(high)={f_high0:.2f} (a discontinuity, not a root)` (the exception then appends
  ". Vertical error ... feet with ... elevation, after N iterations." as for all ZeroFindingError). Tests match "No continuous lofted zero".
* No cZeroFindingAccuracy, no absolute-ft threshold.
* Applies to find_zero_angle / find_zero_point (lofted and low) and to the Ridder fallback of zero_angle / zero_point.
* Newton path: NOT needed (see below).
* SciPy engine (brentq, Python only, not for C++): `_find_zero_brentq` records the error of every evaluated angle; after
  `root_scalar` converges it applies the same helper with `f(last evaluated angle)` and the errors at the two bracket angles
  (the first two evaluations of brentq): `abs(f_last) > 0.45 * min(abs(f(a)), abs(f(b)))` raises.

Why initial bracket ends: at exit 2 the returned f is itself a final-bracket end, so a ratio against the FINAL ends is
always >= 1 for real roots too; the INITIAL ends are the only stable scale. (Final-ends alternative measured too, see below,
but it needs the final bracket and is not usable for brentq.)

## Measurement (instrumented copy, nothing in the repo; /tmp/.../scratchpad/c18m/{fast.py,measure.py,an2.py,scipy_meas.py})

Method: the Python Ridder logic verbatim (bracket, Ridder step, exits), error function integrated with the cythonized twin
(rk4/euler/verlet; 100x faster than pure Python). Checked against real pure-Python runs: wind_tail d=100 lofted gives
88.43619749 deg with both (tol exit), and tail500 gives 86.1982 deg with both (collapse exit); the instrumented pure-Python
Ridder (measure.py) agreed on the exits of the rows it finished (acc exits). All final numbers below are from the mimic.
Grid: harness main_grid + random_grid (all zero ops, incl. all lofted rows,
rnd*, cant*, wind*, look*, sh*, atmo*, G1/custom, step*, acc*) for rk4/euler/verlet, + supplemental lofted/low sweep
(13 shots x d in {25,50,100,200,300,500,1000,1500} m, lofted and low). 1264 Ridder runs (1117 terminated: 130 'no bracket'
and 11 'out of range' skipped). Legit = fire miss (cythonized validator, relaxed limits) < 0.01 ft; false = miss > 100 ft or
target not reached.

Exits seen: acc (|f|<5e-6): 1087 (771 low, 316 lofted) - all legit, not checked. tol/collapse: 30 runs, all lofted
(0 of 772 non-lofted runs end on the angle tolerance; their max miss is 7.7 ft only for a canted case = validator artefact).

Statistic S = |f(returned)| / min(|f_low0|, |f_high0|)   (the rule's ratio)

| group (tol/collapse exits) | n | miss ft | S min | S max |
|---|---|---|---|---|
| (a) legit lofted roots (rk4 14, euler 2, verlet 2; all `collapse` exits) | 18 | 2.9e-7 .. 1.7e-3 | 2.0e-10 | **7.3e-6** |
| (b) false roots (rk4 12; 11 `tol`, 1 `collapse`) | 12 | 558 .. 1.2e4 or not reached | **2.5** | 1.1e3 |
| in between (miss 0.01..100 ft) | 0 | | | |
| (c) acc exits (not checked; reference) lofted / low | 315 / 772 | < 5e-6 | | 1.4e-4 / 27 (low: tiny scale at d~mm) |

Alternative statistics measured (same rows), rejected:
* S2 = |f| / max(|f_lo|,|f_hi|) final ends: legit <= 1.7e-3, false >= 0.136 (gap 80x; needs final bracket, not for brentq).
* S4 = min(final ends) / min(initial ends): legit <= 7.3e-6, false >= 1.23.
* S1 = |f| / min(final ends): 1 for every collapse exit (f is an end) -> useless. S7 = max/min final ends: legit >= 597, false <= 7.4.

SciPy engine (brentq), 624 lofted+low runs of the same grid, check recorded at brentq's last evaluation:
333 checks; passed: S <= 0.098 (max 'sh-0.05 lofted d=1 m'; 11 runs at d <= 10 m have S in 0.0057..0.098, plus 0.0039 d=2 m
sh0.5, 0.0034 rnd020 d=25 m, 0.0016 look30 d=50 m: scipy's adaptive integrator makes f noisy at 0.01-0.5 ft); raised S >= 2.06:
15 runs (all tail wind cases S_tail*/wind_tail, atmo_lowp d=100/600, grav-16 d=100/600 - old scipy results there miss by 1500 ft ..
96000 ft, i.e. were false roots).
=> union of all engines: legit max 0.098 (SciPy), false min 2.06 (SciPy) / 2.5 (Python): empty gap (0.098, 2.06).

## Choice

R = log-midpoint of the union gap = sqrt(0.098 * 2.06) = 0.45  (4.6x above the largest legit ratio of any engine, 4.6x
below the smallest false one; 6e4x above the legit ratio of the Python solvers alone, 5.6x below their false roots).
The Python-only log-midpoint would be 4.3e-3 but leaves SciPy legit runs within 2.5x of the threshold (0.0016..0.0039).
For bclibc (smooth rk4 like the Python solvers) any R in (1e-4, 1) separates the Python data; the later agent must
RE-MEASURE with the C++ Ridder, after register item C1 (Ridder angle tolerance) is fixed there: the old-pin C++ rows
tagged C1 miss legit lofted zeros by 0.06..58 ft (ratio up to ~0.5 vs the Python-mimic initial ends), which would trip any
R <~ 0.5; they are not legit data. Keep R = 0.45 unless the C++ legit maximum exceeds ~0.1.

## Newton path

`_find_zero_newton` (zero_angle / zero_point first attempt, low zero only) cannot return a false root: it succeeds only if,
at the final angle, the integrated slant height error <= cZeroFindingAccuracy AND |slant range error| <= ALLOWED_ZERO_ERROR_FEET
(0.01 ft); a jump cannot satisfy both. Measured: 720 zero_angle + 633 zero_point rows, max fire miss 7.7 ft (cant 25.7 deg
validator artefact, rnd004). No check added. Its Ridder fallback goes through the checked exits.

## Where tests are (Python)
tests/test_false_root.py: false root on rk4/euler/verlet/scipy (python), xfail non-strict 'needs bclibc C18 check (repin)' for
cythonized (tests/repin_xfail.py: new `is_cythonized`, `xfail_until_c18_repin`, C26 helper untouched); helper unit test
(ratio edge, scale free); 7 legit lofted zeros per rk4/scipy (+2 euler/verlet) pinned to 1e-9 rad and fired.
