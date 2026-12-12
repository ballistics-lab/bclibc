#!/bin/bash
# usage: bench_py.sh <outdir> <label> <warmup> <repeats> <engines...>; pinned to one core; json to <outdir>/<label>.json
B=$(cd $(dirname $0)/.. && pwd); O=$1; L=$2; W=$3; R=$4; shift 4
mkdir -p $O; cd $O
PYTHONHASHSEED=0 OMP_NUM_THREADS=1 taskset -c ${CORE:-3} $B/venv_fix/bin/python -I $B/src_pbc/scripts/benchmark.py -e "$@" -w $W -r $R -f json > $O/$L.json 2> $O/$L.err
