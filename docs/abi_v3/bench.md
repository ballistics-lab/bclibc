# Benchmarks at the FIX baseline (bclibc 57bc92f, Release; py exts built on ce9aa77 = identical core)

Machine: Intel Xeon 2.10GHz (4 vCPU), gcc 13.3.0, CPython 3.13.18. Every run pinned with taskset to core 3, GC suppressed by benchmark.py, PYTHONHASHSEED=0.
Design: 6 rounds; each round = A then B (the SAME build twice: A/A control), each = [C bench2] + [py -w 50 -r 300 cython+rk4 cython+dopri] + [py -w 200 -r 2000, six cython engines]. 12 runs per quantity.
Columns: min and median over the 12 runs, spread = (max-min)/median over the 12 runs, A/A diff = |median A - median B| / median.

**Gate numbers (G-bench: median(v3) <= median(FIX) + max(A/A spread, 1 %))**: the per-run **min_ms** is the stable quantity (spread 0.3-2.7 %, A/A diff <= 0.8 %); per-run **mean_ms** is noisy on this machine (spread up to 34 % from outliers, A/A diff up to 4 %). Compare v3 with the same quantity measured the same way (same flags, same pinning), several alternating rounds, and take the larger of 1 % and the A/A spread of that quantity.

Commands: baseline/driver/bench_all.sh 6 (uses bench_c.sh, bench_py.sh; raw outputs in baseline/bench/), stats: python3 baseline/driver/bench_stats.py baseline/bench.

Not recorded: OLD cf13f5e (informative row of the roadmap) - not in the task list.

### C core driver (bench2; per-run value = min over 25 / 9 internal repeats), ms

| quantity | runs A / B | min | median | spread (max-min)/median % | median A | median B | A/A median diff % |
|---|---|---|---|---|---|---|---|
| dopri integrate | 6/6 | 0.0622 | 0.0624 | 1.28 | 0.0625 | 0.0623 | 0.40 |
| dopri zero mode0 | 6/6 | 3.0063 | 3.0238 | 2.45 | 3.0233 | 3.0309 | 0.25 |
| dopri zero mode1 | 6/6 | 3.0132 | 3.0290 | 1.60 | 3.0202 | 3.0320 | 0.39 |
| dopri zero mode2 | 6/6 | 5.2262 | 5.2676 | 2.20 | 5.2784 | 5.2452 | 0.63 |
| rk4 integrate | 6/6 | 0.8698 | 0.8741 | 10.72 | 0.8760 | 0.8733 | 0.30 |
| rk4 zero mode0 | 6/6 | 0.7839 | 0.7875 | 29.84 | 0.7883 | 0.7851 | 0.41 |
| rk4 zero mode1 | 6/6 | 45.5272 | 45.7519 | 1.24 | 45.7519 | 45.7800 | 0.06 |
| rk4 zero mode2 | 6/6 | 78.1325 | 78.4694 | 0.93 | 78.4579 | 78.4848 | 0.03 |

### py benchmark.py, -w 50 -r 300: per-run mean_ms (ms)

| quantity | runs A / B | min | median | spread (max-min)/median % | median A | median B | A/A median diff % |
|---|---|---|---|---|---|---|---|
| Trajectory cython+dopri | 6/6 | 0.2494 | 0.2573 | 9.35 | 0.2556 | 0.2623 | 2.60 |
| Trajectory cython+rk4 | 6/6 | 0.6551 | 0.6748 | 34.12 | 0.6864 | 0.6635 | 3.39 |
| Zero cython+dopri | 6/6 | 0.1583 | 0.1624 | 14.59 | 0.1604 | 0.1669 | 4.00 |
| Zero cython+rk4 | 6/6 | 1.7698 | 1.8044 | 7.97 | 1.8044 | 1.7996 | 0.27 |

### py benchmark.py, -w 50 -r 300: per-run min_ms (ms)

| quantity | runs A / B | min | median | spread (max-min)/median % | median A | median B | A/A median diff % |
|---|---|---|---|---|---|---|---|
| Trajectory cython+dopri | 6/6 | 0.2307 | 0.2329 | 2.71 | 0.2327 | 0.2331 | 0.17 |
| Trajectory cython+rk4 | 6/6 | 0.6281 | 0.6336 | 2.50 | 0.6348 | 0.6332 | 0.24 |
| Zero cython+dopri | 6/6 | 0.1465 | 0.1489 | 2.98 | 0.1483 | 0.1494 | 0.79 |
| Zero cython+rk4 | 6/6 | 1.7235 | 1.7276 | 0.80 | 1.7265 | 1.7282 | 0.10 |

### py benchmark.py, -w 200 -r 2000 (the G-bench setting): per-run mean_ms (ms)

| quantity | runs A / B | min | median | spread (max-min)/median % | median A | median B | A/A median diff % |
|---|---|---|---|---|---|---|---|
| Trajectory cython+dopri | 6/6 | 0.2501 | 0.2555 | 21.96 | 0.2551 | 0.2569 | 0.73 |
| Trajectory cython+euler | 6/6 | 2.0050 | 2.0766 | 7.41 | 2.1107 | 2.0403 | 3.39 |
| Trajectory cython+rk4 | 6/6 | 0.6609 | 0.6833 | 8.48 | 0.6649 | 0.6862 | 3.11 |
| Trajectory cython+rkck | 6/6 | 0.2474 | 0.2575 | 10.31 | 0.2589 | 0.2561 | 1.08 |
| Trajectory cython+tsitouras | 6/6 | 0.2508 | 0.2555 | 11.26 | 0.2532 | 0.2588 | 2.22 |
| Trajectory cython+verlet | 6/6 | 0.9318 | 0.9577 | 6.65 | 0.9627 | 0.9525 | 1.06 |
| Zero cython+dopri | 6/6 | 0.1600 | 0.1626 | 10.84 | 0.1626 | 0.1656 | 1.83 |
| Zero cython+euler | 6/6 | 6.6485 | 6.7574 | 2.60 | 6.7494 | 6.7716 | 0.33 |
| Zero cython+rk4 | 6/6 | 1.7782 | 1.8134 | 4.58 | 1.7919 | 1.8179 | 1.43 |
| Zero cython+rkck | 6/6 | 0.1567 | 0.1612 | 12.34 | 0.1612 | 0.1614 | 0.17 |
| Zero cython+tsitouras | 6/6 | 0.1597 | 0.1616 | 4.96 | 0.1621 | 0.1615 | 0.38 |
| Zero cython+verlet | 6/6 | 2.4498 | 2.5038 | 5.17 | 2.5139 | 2.4933 | 0.82 |

### py benchmark.py, -w 200 -r 2000 (the G-bench setting): per-run min_ms (ms)

| quantity | runs A / B | min | median | spread (max-min)/median % | median A | median B | A/A median diff % |
|---|---|---|---|---|---|---|---|
| Trajectory cython+dopri | 6/6 | 0.2296 | 0.2321 | 2.31 | 0.2317 | 0.2325 | 0.33 |
| Trajectory cython+euler | 6/6 | 1.9571 | 1.9620 | 0.49 | 1.9606 | 1.9634 | 0.14 |
| Trajectory cython+rk4 | 6/6 | 0.6278 | 0.6308 | 1.08 | 0.6303 | 0.6314 | 0.17 |
| Trajectory cython+rkck | 6/6 | 0.2294 | 0.2308 | 1.92 | 0.2308 | 0.2312 | 0.19 |
| Trajectory cython+tsitouras | 6/6 | 0.2310 | 0.2329 | 1.21 | 0.2329 | 0.2328 | 0.07 |
| Trajectory cython+verlet | 6/6 | 0.8684 | 0.8721 | 0.84 | 0.8718 | 0.8727 | 0.10 |
| Zero cython+dopri | 6/6 | 0.1482 | 0.1491 | 0.92 | 0.1489 | 0.1492 | 0.25 |
| Zero cython+euler | 6/6 | 6.4488 | 6.4614 | 0.36 | 6.4649 | 6.4602 | 0.07 |
| Zero cython+rk4 | 6/6 | 1.7210 | 1.7243 | 0.38 | 1.7236 | 1.7251 | 0.09 |
| Zero cython+rkck | 6/6 | 0.1451 | 0.1458 | 1.66 | 0.1456 | 0.1464 | 0.52 |
| Zero cython+tsitouras | 6/6 | 0.1477 | 0.1485 | 1.64 | 0.1484 | 0.1485 | 0.12 |
| Zero cython+verlet | 6/6 | 2.3641 | 2.3658 | 0.29 | 2.3654 | 2.3664 | 0.04 |

