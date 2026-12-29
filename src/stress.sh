#!/bin/bash
# usage: stress.sh module fx count    (one process per small group so a crash loses little)
M=$1;rm -f str_$M.txt
seq 0 7 $(($3-1)) | STRESS=1 xargs -P2 -I{} bash -c "timeout 400 qemu-aarch64-static -L /usr/aarch64-linux-gnu ./lvl dist/$M $2 {} \$(({}+7)) 1 2>&1 | grep -E '^(B|S) |Segm|qemu:' >> str_$M.txt"
