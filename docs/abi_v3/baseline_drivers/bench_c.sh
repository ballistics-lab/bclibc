#!/bin/bash
# usage: bench_c.sh <out.txt>; one run of bench2 pinned to one core
B=$(cd $(dirname $0)/.. && pwd)
taskset -c ${CORE:-3} $B/driver/bench2 > $1
