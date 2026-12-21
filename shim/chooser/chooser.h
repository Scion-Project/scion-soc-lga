/*
 * Android or iOS, asked at the start of every boot on a phone that keeps both: the image carries the stock Android
 * kernel beside the shim's payload (the payload's CHOOSER_PAYLOAD_NAME entry, a segment.h segment); the shim shows a
 * menu, reads the volume keys, and either hands the CPU to that kernel, with the boot loader's device tree and
 * ramdisk exactly as they came, or returns and starts iOS as it always did.
 *
 * The design is Anders Madsen's (TheAndersMadsen/ios-on-pixel-10 at 803ec976, docs/DUALBOOT.md and shim/chooser.c:
 * the stock kernel carried in the image, checked, decoded to a free 2 MB base, entered at EL2 with x0 = the tree; the
 * Android branch never stops a watchdog and touches no hardware), and segment.c, menu.c and keys.c are his code,
 * split out. This file, the flow on Scion's shim, is new: his runs at EL2 before anything, on a display he brings up
 * himself; this one runs at EL1 on the shim's map and the boot loader's framebuffer, and reaches EL2 by shim_chain.
 *
 * It is on in every build, and does nothing unless the image has the kernel: without one, chooser_run returns at
 * once and the boot is what it was. The boot loader's command line may decide without a menu:
 *   scion.os=ios        iOS, nothing shown
 *   scion.os=android    the stock kernel, nothing shown
 * Otherwise the menu: Android when the countdown ends untouched (MENU_TIMEOUT_MS), so that a phone left alone, or one
 * whose keys cannot be read (board.h: keys_verified 0), starts Android.
 */
#ifndef CHOOSER_CHOOSER_H
#define CHOOSER_CHOOSER_H

#include <stdint.h>
#include "../dpu.h"
#include "../memmap.h"

#define CHOOSER_PAYLOAD_NAME    "android-kernel"

struct chooser_env {
	const struct memmap *mm;
	const struct fdt_info *fi;
	uint64_t fdt;                   /* the boot loader's tree, where it put it */
	const uint8_t *kernel;          /* the payload's entry, or NULL */
	uint64_t kernel_len;
	const char *os_arg;             /* what follows scion.os= on the command line, or NULL */
	struct dpu_fb fb;
	int have_fb;
};

/* Returns for iOS: NULL when that was chosen or nothing was asked, or why Android could not be started.
 * Does not return when the stock kernel is started. */
const char *chooser_run(const struct chooser_env *e);

#endif
