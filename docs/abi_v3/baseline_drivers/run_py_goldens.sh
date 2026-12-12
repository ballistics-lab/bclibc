#!/bin/bash
# usage: run_py_goldens.sh <outdir> [engines...]; FIX venv at baseline/venv_fix
D=$1; shift; mkdir -p $D
HERE=$(cd $(dirname $0) && pwd); V=$HERE/../venv_fix
ENGS=${@:-cython+rk4 cython+euler cython+verlet cython+rkck cython+dopri cython+tsitouras python+rk4 python+euler python+verlet scipy+rk45}
cd /
for e in $ENGS; do
  PYTHONHASHSEED=0 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 $V/bin/python -I $HERE/pygolden.py $e $D/$e.txt > $D/$e.stdout 2> $D/$e.stderr
  echo "$e rc=$?"
done
