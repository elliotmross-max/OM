#!/bin/bash
# usage: measure.sh module fx count
M=$1
(qemu-aarch64-static -L /usr/aarch64-linux-gnu ./lvl dist/$M $2 0 $(($3/2)) 3 > lvl_$M.a 2>&1) &
qemu-aarch64-static -L /usr/aarch64-linux-gnu ./lvl dist/$M $2 $(($3/2)) $3 3 > lvl_$M.b 2>&1
wait
cat lvl_$M.a lvl_$M.b | grep '^R ' > lvl_$M.txt
