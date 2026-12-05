# Suites at the FIX baseline

bclibc 57bc92f: Release build (cmake -DCMAKE_BUILD_TYPE=Release -DBCLIBC_BUILD_TESTS=ON), pbc-c8b 1b4e21f in venv_fix (exts built on ce9aa77). Logs in baseline/logs/ and baseline/logs/suites/.

| suite | result |
|---|---|
| bclibc Release ctest (ctest -j2) | 27/27 passed, 0 failed (96 s) |
| tiny ctest double (Release, identity test ON) | 6/6 passed (logs/tiny_d.log) |
| tiny ctest float (TINY_BCLIBC_SINGLE_PRECISION=ON) | 6/6 passed, 1 of them skipped (continuous_root, as designed) (logs/tiny_f.log) |
| tests/ --engine=cython+rk4 -m "not stress" | 1036 passed, 86 skipped, 293 warnings in 98.61s (0:01:38) |
| tests/ --engine=cython+euler -m "not stress" | 1035 passed, 85 skipped, 2 xfailed, 293 warnings in 100.80s (0:01:40) |
| tests/ --engine=cython+verlet -m "not stress" | 1036 passed, 86 skipped, 293 warnings in 98.19s (0:01:38) |
| tests/ --engine=cython+rkck -m "not stress" | 1037 passed, 85 skipped, 293 warnings in 92.67s (0:01:32) |
| tests/ --engine=cython+dopri -m "not stress" | 1036 passed, 86 skipped, 293 warnings in 93.61s (0:01:33) |
| tests/ --engine=cython+tsitouras -m "not stress" | 1036 passed, 86 skipped, 293 warnings in 93.54s (0:01:33) |
| tests/ --engine=python+euler -m "not slow" | 751 passed, 333 skipped, 2 xfailed, 188 warnings in 132.37s (0:02:12) |
| tests/ --engine=python+verlet -m "not slow" | 751 passed, 335 skipped, 188 warnings in 163.37s (0:02:43) |
| tests/ --engine=scipy+rk45 -m "not slow" | 956 passed, 121 skipped, 9 xfailed, 96 warnings in 19.09s |
| py_ballisticcalc.exts/tests (run from the repo root, see note) | 39 passed, 1 warning in 1.11s |

Note: the exts tests must be run from the repo root (`pytest py_ballisticcalc.exts/tests`); from inside py_ballisticcalc.exts/ the source dir shadows the installed compiled package (25 collection errors, ModuleNotFoundError py_ballisticcalc_exts.traj_data). No failures anywhere. Skip lines (-rs) are in the logs.
Command: baseline/driver/suites.sh (pytest -n 2, pytest-xdist added to the venv).
