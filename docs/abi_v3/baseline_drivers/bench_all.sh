#!/bin/bash
# Alternating A/B (same build twice: the A/A control) rounds, all pinned to core 3. usage: bench_all.sh <rounds>
B=$(cd $(dirname $0)/.. && pwd); O=$B/bench; mkdir -p $O
for r in $(seq 1 $1); do
  for s in A B; do
    CORE=3 $B/driver/bench_c.sh $O/c_${s}_$r.txt
    CORE=3 $B/driver/bench_py.sh $O req_${s}_$r 50 300 cython+rk4 cython+dopri
    CORE=3 $B/driver/bench_py.sh $O gate_${s}_$r 200 2000 cython+rk4 cython+euler cython+verlet cython+rkck cython+dopri cython+tsitouras
  done
done
echo done > $O/done
