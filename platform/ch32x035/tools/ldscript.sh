#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause
#
# Preprocess ch32fun's linker script template for the CH32X035 (LD 4,
# package 1 in ch32fun.mk's terms), with code from .ramfunc sections put
# in with the data, which startup copies to RAM.
#
#     ldscript.sh <output> <ch32fun.ld> <cc> [cc args...]

set -eu

out=$1
in=$2
shift 2

"$@" -E -P -x c -DTARGET_MCU_LD=4 -DMCU_PACKAGE=1 "$in" -o - |
	sed 's/^\( *\)\*(\.data \.data\.\*)$/\1*(.ramfunc .ramfunc.*)\n&/' > "$out"
grep -q '\*(.ramfunc .ramfunc\.\*)' "$out"
