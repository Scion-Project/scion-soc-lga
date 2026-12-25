#!/bin/bash
# What the shim does to the watchdogs, in QEMU with RAM where the two blocks would be: the registers' stores pass the allow
# list, the time and the order are the ones asked for, "keep" touches nothing. RAM is no watchdog: it never answers the key,
# so an armed one cannot be seen here (the block's own model: scion-kernel's tools/google-wdt-test.sh), only what is said and done
# when it does not start, which has to end with both stopped.
#
#   socs/lga/shim/wdt-test.sh              needs qemu-system-aarch64, LLVM (Makefile) and the common repository (ROOT)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${OUT:-$HERE/out-wdt}
DPU=0x1A0000000
WDT=0x1A8000000
mkdir -p "$OUT"
make -s -C "$HERE" clean
make -s -C "$HERE" shim.bin CFLAGS_EXTRA="-DLGA_DPU=${DPU}ULL -DLGA_WDT0=${WDT}ULL" ${ROOT:+ROOT=$ROOT} ${LLVM:+LLVM=$LLVM} >/dev/null
cp "$HERE/shim.bin" "$OUT/shim-test.bin"
make -s -C "$HERE" clean
M=virt,virtualization=on,gic-version=4
qemu-system-aarch64 -M "$M,dumpdtb=$OUT/virt.dtb" -cpu cortex-a76 -smp 1 -m 6G -display none >/dev/null
python3 -I -c "
import sys
b = open(sys.argv[1], 'rb').read()
old = b'linux,dummy-virt\0'
assert old in b
open(sys.argv[2], 'wb').write(b.replace(old, b'google,lga' + b'\0' * 7))" "$OUT/virt.dtb" "$OUT/lga.dtb"
word() { echo "-device loader,addr=$(printf '%#x' $(($1))),data=$2,data-len=4"; }
run() { # run NAME CONTROL-OF-BOTH [WORDS FOR THE SHIM]: its watchdog lines, without the addresses
	# shellcheck disable=SC2046
	timeout 60 qemu-system-aarch64 -M "$M" -cpu cortex-a76 -smp 1 -m 6G -kernel "$OUT/shim-test.bin" -dtb "$OUT/lga.dtb" \
		$(word $WDT 0x574454) $(word $WDT+8 "$2") $(word $WDT+0x1000 0x574454) $(word $WDT+0x1008 "$2") \
		-append "scion.con=0 scion.fb=0x100000000,1080,2424,4320 $3" -display none -serial stdio -monitor none \
		-no-reboot 2>&1 | tr -d '\r' | head -c 40000 > "$OUT/$1.log"
	grep -E 'watchdog|refused' "$OUT/$1.log" | sed 's/ at 0*x*1[aA]8[0-9a-fA-F]*//'
}
bad=0
expect() { # expect NAME CONTROL WORDS TEXT: exactly these lines
	local got
	got=$(run "$1" "$2" "$3")
	if [ "$got" = "$4" ]; then echo "wdt-test: $1: ok"; else echo "wdt-test: $1: FAILED"; printf 'got:\n%s\nexpected:\n%s\n' "$got" "$4"; bad=1; fi
}
W0='shim: watchdog 0: id 0x574454 control'
W1='shim: watchdog 1: id 0x574454 control'
expect stop  0x1 ""             "$W0 0x1 -> 0x0
$W1 0x1 -> 0x0"
expect keep  0x1 scion.wdt=keep "$W0 0x1 (left running)
$W1 0x1 (left running)"
expect time  0x5 scion.wdt=100  "$W0 0x5 -> 0x4
$W1 0x5 (NOT armed: it did not start)"
expect key   0x1 scion.wdt=100  "$W0 0x1 -> 0x0
$W1 0x1 (NOT armed: the key is not taken) -> 0x0"
expect range 0x1 scion.wdt=101  "$W0 0x1 -> 0x0
$W1 0x1 (NOT armed: a time out of bounds) -> 0x0"
exit $bad
