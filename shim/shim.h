/* What shim.c offers dpu.c: the console and the one way a store reaches a device. */
#ifndef SHIM_SHIM_H
#define SHIM_SHIM_H

#include <stdint.h>

void say(const char *fmt, ...);                         /* %s %x %d, 64-bit arguments */
int mmio_write32(uint64_t addr, uint32_t value);        /* 0 if taken; -1 if the address is not on the allow list */
void ring_flush(void);                                  /* the log so far, to the RAM ring (dpu.h) */

/* What shim.c and start.S offer the chooser (chooser/chooser.h) */
uint32_t mmio_read32(uint64_t addr);                    /* a load from a device; nothing is written */
uint64_t shim_ms(void);                                 /* milliseconds, from the architected counter */
void shim_frame(void);                                  /* starts a frame, where scion.kick=1 asked for that */
void shim_clean_dcache(uint64_t start, uint64_t end);   /* what was written there is in memory, not only in the caches */
/* the CPU to another kernel: entry at the exception level the boot loader entered the shim at (EL2 on the phone), the MMU
 * and the caches off, interrupts masked, x0 = the device tree, x1-x3 = 0 (Linux's arm64 boot protocol). Does not return. */
void shim_chain(uint64_t entry, uint64_t fdt) __attribute__((noreturn));

#endif
