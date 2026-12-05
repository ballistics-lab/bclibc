#!/bin/bash
# usage: run_c_goldens.sh <outdir>   (the built drivers in baseline/driver, libbclibc_ffi from baseline/build_core)
set -e
D=$1; mkdir -p $D
HERE=$(cd $(dirname $0) && pwd)
$HERE/golden $D 2> $D/golden.stderr
for c in 0 10 45 60; do $HERE/baseline $c > $D/baseline_cant$c.txt 2> $D/baseline_cant$c.stderr; done
