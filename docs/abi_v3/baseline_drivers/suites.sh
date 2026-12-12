#!/bin/bash
# FIX suites; run from the git-archive copy of pbc-c8b with the FIX venv. usage: suites.sh
B=$(cd $(dirname $0)/.. && pwd); V=$B/venv_fix/bin/python; L=$B/logs/suites; mkdir -p $L
cd $B/src_pbc
for e in cython+rk4 cython+euler cython+verlet cython+rkck cython+dopri cython+tsitouras; do
  PYTHONHASHSEED=0 $V -m pytest tests -m "not stress" --engine=$e -q -p no:cacheprovider -n 2 -rs > $L/spec.$e.txt 2>&1
done
for e in python+euler python+verlet scipy+rk45; do
  PYTHONHASHSEED=0 $V -m pytest tests -m "not slow" --engine=$e -q -p no:cacheprovider -n 2 -rs > $L/spec.$e.txt 2>&1
done
cd $B/src_pbc  # NOT inside py_ballisticcalc.exts (the source dir would shadow the installed compiled package)
PYTHONHASHSEED=0 $V -m pytest py_ballisticcalc.exts/tests -q -p no:cacheprovider -n 2 -rs > $L/exts.txt 2>&1
echo done > $L/done
