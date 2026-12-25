# The Tensor G5's boot shim (README.md, "The boot shim"): shim.bin, an arm64 Linux Image that starts xnuloader without a UEFI.
# Needs LLVM (clang, ld.lld, llvm-objcopy for an ELF target: Apple's clang compiles, Homebrew's llvm links) and the common
# repository around it (socs/lga in scion-kernel): the UEFI declarations are xnuloader/efi.h, the loader's
# own, and the watchdog's block is the kernel's hakios.google_wdt.h (tested there: tools/google-wdt-test.sh).
#
#   make            shim.bin
#   make test       the host tests: the device tree and memory map (fdt-test, on tests/*.dts), the chooser's parts
#                   (chooser/tests/chooser-test), and that a broken checksum makes that test fail (chooser-broken-test)
#   make audit      audit.py: no write path to storage in what runs before the kernel (shim.bin needs it); chooser/ too
#   make audit-test the audit fails on a store it should refuse
#   make clean

ROOT     ?= $(abspath ../../..)
LLVM     ?= $(firstword $(wildcard /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin /usr/lib/llvm-19/bin /usr/lib/llvm-18/bin) /usr/bin)
CC        = $(LLVM)/clang
LD        = $(firstword $(wildcard $(LLVM)/ld.lld) $(shell command -v ld.lld))
OBJCOPY   = $(firstword $(wildcard $(LLVM)/llvm-objcopy) llvm-objcopy)
HOSTCC   ?= cc
DTC      ?= dtc

CFLAGS    = --target=aarch64-none-elf -ffreestanding -fno-builtin -nostdlib -fPIE -fvisibility=hidden \
            -mgeneral-regs-only -mstrict-align -O2 -Wall -Wextra -Wno-unused-parameter -Wno-pointer-to-int-cast \
            -I$(ROOT)/xnuloader -I$(ROOT)/drivers/soc/lga/watchdog -I. $(CFLAGS_EXTRA)
CHOOSER   = chooser segment menu keys board lz4 place ui
OBJS      = start.o shim.o dpu.o fdt.o memmap.o $(CHOOSER:%=chooser/%.o)
HEADERS   = fdt.h memmap.h dpu.h shim.h font8x8.h $(wildcard chooser/*.h)

all: shim.bin

%.o: %.c $(HEADERS) $(ROOT)/xnuloader/efi.h $(ROOT)/drivers/soc/lga/watchdog/hakios.google_wdt.h
	$(CC) $(CFLAGS) -c $< -o $@

start.o: start.S
	$(CC) $(CFLAGS) -c $< -o $@

shim.elf: $(OBJS) shim.ld audit
	$(LD) -pie --no-dynamic-linker -z norelro -z max-page-size=4096 --hash-style=sysv -T shim.ld $(OBJS) -o $@

# .bss as contents: the payload is appended behind the whole image (shim.ld)
shim.bin: shim.elf
	$(OBJCOPY) --set-section-flags .bss=alloc,load,contents -O binary $< $@
	@size=$$(wc -c < $@ | tr -d ' '); end=$$(($$($(LLVM)/llvm-nm $< | awk '/ __image_end$$/ { print "0x" $$1 }'))); \
	  [ "$$size" -eq "$$end" ] || { echo "shim.bin is $$size bytes, __image_end is $$end"; rm -f $@; exit 1; }; \
	  echo "shim.bin: $$size bytes"

audit:
	python3 -I audit.py .

audit-test:
	@d=$$(mktemp -d) && cp -r *.c *.h *.S chooser $$d && echo 'static void x(void) { *(volatile unsigned *)0x3c400000 = 1; }' >> $$d/dpu.c && \
	  if python3 -I audit.py $$d >/dev/null; then echo "audit-test: the audit took a store to the UFS host"; rm -rf $$d; exit 1; fi; \
	  echo "audit-test: refused, as it should"; rm -rf $$d
	@d=$$(mktemp -d) && cp -r *.c *.h *.S chooser $$d && echo 'static void x(void) { *(volatile unsigned *)0x05280010 = 1; }' >> $$d/chooser/keys.c && \
	  if python3 -I audit.py $$d >/dev/null; then echo "audit-test: the audit took a store in chooser/"; rm -rf $$d; exit 1; fi; \
	  echo "audit-test: a store in chooser/ refused, as it should"; rm -rf $$d

fdt-test: fdt-test.c fdt.c memmap.c fdt.h memmap.h
	$(HOSTCC) -O1 -Wall -Wextra -I. fdt-test.c fdt.c memmap.c -o $@

tests/%.dtb: tests/%.dts
	$(DTC) -q -I dts -O dtb -o $@ $<

CHOOSER_HOST = chooser/segment.c chooser/menu.c chooser/keys.c chooser/board.c chooser/lz4.c chooser/place.c memmap.c fdt.c

chooser/tests/chooser-test: chooser/tests/chooser-test.c $(CHOOSER_HOST) $(HEADERS)
	$(HOSTCC) -O1 -Wall -Wextra -I. chooser/tests/chooser-test.c $(CHOOSER_HOST) -o $@

# the same test against a checksum with one constant wrong: it must fail, or it tests nothing
chooser-broken-test: chooser/tests/chooser-test.c $(CHOOSER_HOST) $(HEADERS)
	@d=$$(mktemp -d) && sed 's/0x00000100000001b3ULL/0x00000100000001b5ULL/' chooser/segment.c > $$d/segment.c && \
	  $(HOSTCC) -O1 -I. -Ichooser chooser/tests/chooser-test.c $$d/segment.c $(filter-out chooser/segment.c,$(CHOOSER_HOST)) -o $$d/t && \
	  if $$d/t >/dev/null; then echo "chooser-broken-test: a wrong checksum passed"; rm -rf $$d; exit 1; fi; \
	  echo "chooser-broken-test: failed, as it should"; rm -rf $$d

test: fdt-test tests/frankel-like.dtb chooser/tests/chooser-test chooser-broken-test
	./fdt-test tests/frankel-like.dtb
	./chooser/tests/chooser-test

clean:
	rm -f *.o chooser/*.o shim.elf shim.bin fdt-test tests/*.dtb chooser/tests/chooser-test

.PHONY: all test audit audit-test chooser-broken-test clean
