#!/bin/bash
# The chooser's Android branch, without a phone and without Android: QEMU virt at EL2 (as the phone's boot loader
# enters the shim) starts the shim with a payload whose "android-kernel" is fake-kernel.S, wrapped by mksegment.py as
# the stock kernel would be. Passes when that kernel says it was entered at EL2 with the MMU off, x0 at the device
# tree and x1-x3 zero, in each of:
#   1. scion.os=android              no menu
#   2. nothing on the command line   the menu, no keys on this machine, Android when the countdown ends (5 s)
# and when, 3. with scion.os=ios, and 4. with no android-kernel in the payload, the shim goes on to its loader
# (there is none in this payload: "no loader.efi" is the line that shows it got there, as before the chooser).
# Also run at EL1 (QEMU without EL2), where shim_chain goes there itself.
#
#   socs/lga/shim/chooser/tests/qemu-chain-test.sh      needs the common repository around it (xnuloader/mkpayload.py,
#                                                       mkxnuimg.py), LLVM, dtc, qemu-system-aarch64
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SHIM=$(cd "$HERE/../.." && pwd)
TOP=$(cd "$SHIM/../../.." && pwd)
OUT=${OUT:-$SHIM/out-qemu/chain}
LLVM=${LLVM:-$(for d in /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin /usr/lib/llvm-19/bin /usr/lib/llvm-18/bin /usr/bin; do [ -x $d/clang ] && { echo $d; break; }; done)}
LLD=$( [ -x "$LLVM/ld.lld" ] && echo "$LLVM/ld.lld" || command -v ld.lld )
mkdir -p "$OUT"
make -s -C "$SHIM" shim.bin

"$LLVM/clang" --target=aarch64-none-elf -c "$HERE/fake-kernel.S" -o "$OUT/fake-kernel.o"
"$LLD" -Ttext=0 --image-base=0 -o "$OUT/fake-kernel.elf" "$OUT/fake-kernel.o"
"$LLVM/llvm-objcopy" -O binary "$OUT/fake-kernel.elf" "$OUT/fake-kernel.img"
python3 "$HERE/../mksegment.py" --store "$OUT/fake-kernel.img" -o "$OUT/android-kernel.seg" >/dev/null
echo "not a loader" > "$OUT/other"
python3 "$TOP/xnuloader/mkpayload.py" --no-version -o "$OUT/both.bin" other="$OUT/other" android-kernel="$OUT/android-kernel.seg" >/dev/null
python3 "$TOP/xnuloader/mkpayload.py" --no-version -o "$OUT/ios-only.bin" other="$OUT/other" >/dev/null
UEFI_TARGET=frankel python3 "$TOP/mkxnuimg.py" --kernel-only -p "$OUT/both.bin" -o "$OUT/both.Image" >/dev/null
UEFI_TARGET=frankel python3 "$TOP/mkxnuimg.py" --kernel-only -p "$OUT/ios-only.bin" -o "$OUT/ios-only.Image" >/dev/null

fail=0
run() {         # machine, image, command line, the line that must appear, what it shows
	local log="$OUT/$(echo "$5" | tr ' /' '__').log"
	qemu-system-aarch64 -M "$1,dumpdtb=$OUT/virt.dtb" -cpu cortex-a76 -smp 2 -m 4G -display none >/dev/null
	timeout 60 qemu-system-aarch64 -M "$1" -cpu cortex-a76 -smp 2 -m 4G -kernel "$OUT/$2" -dtb "$OUT/virt.dtb" \
		-append "$3" -display none -serial stdio -monitor none -no-reboot > "$log" 2>&1 || true
	if grep -q "$4" "$log"; then
		echo "ok    $5: $(grep -m1 "$4" "$log" | tr -d '\r')"
	else
		echo "FAIL  $5: no \"$4\" (log: $log)"; fail=1
	fi
}
EL2=virt,virtualization=on,gic-version=3
EL1=virt,gic-version=3
OK2='STOCK-KERNEL EL2 mmu=0 fdt=ok regs=ok'
OK1='STOCK-KERNEL EL1 mmu=0 fdt=ok regs=ok'
run $EL2 both.Image     "scion.os=android" "$OK2"                 "EL2 scion.os=android"
run $EL2 both.Image     ""                 "$OK2"                 "EL2 menu, countdown"
run $EL2 both.Image     "scion.os=ios"     "no loader.efi"        "EL2 scion.os=ios goes on to the loader"
run $EL2 ios-only.Image ""                 "no loader.efi"        "EL2 no android-kernel goes on to the loader"
run $EL1 both.Image     "scion.os=android" "$OK1"                 "EL1 scion.os=android"
if grep -q "chooser" "$OUT/EL2_no_android-kernel_goes_on_to_the_loader.log"; then
	echo "FAIL  an image without android-kernel mentions the chooser"; fail=1
fi
[ $fail = 0 ] && echo "qemu-chain-test: all passed" || { echo "qemu-chain-test: FAILED"; exit 1; }
