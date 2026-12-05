# C8b decision (user, 2026-11-23): interpolation convention

- Single convention for everything that works with integration steps: per-step cubic Hermite from two states with derivatives
  (step start/end positions + velocities). Applies to: filter rows, apex/Mach/zero events, find_apex, integrate_at/integrate_raw_at
  (all keys), dense get_at / C ABI interpolate functions, for ALL methods incl. Euler (as Python; Euler's known inaccuracy
  at apex steps is documented, not special-cased) and the adaptive engines.
- 3-point PCHIP of trajectory data stays only as a FALLBACK when no step with derivatives brackets the query.
- Drag table (Mach -> CD) keeps PCHIP (separate thing, untouched).
- tiny_bclibc follows the same model (changed in lockstep).
- Speed: Hermite solves (40-step bisection) are 1.6-5x slower end to end; replacing the root solver is done ONLY after
  measurements (benchmark first, gate on no loss).
- When: with ABI v3 (dense / interpolate C ABI + header docs saying "3-point PCHIP" change once), not now.
- Evidence: scratchpad/c8b/REPORT.md
