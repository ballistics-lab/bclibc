#!/bin/bash
# usage: mk.sh <builddir> <out-exe> <src.cpp>
set -e
B=$1; OUT=$2; SRC=$3
g++ -O1 -std=c++17 -I/home/user/bclibc-comb/include -I$B/generated -I/home/user/bclibc-comb/tests $SRC -L$B -lbclibc_ffi -Wl,-rpath,$B -o $OUT
