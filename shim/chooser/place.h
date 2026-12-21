/*
 * Where the decoded stock kernel goes: the lowest 2 MB-aligned base in the shim's free RAM (memmap.h: the device
 * tree's RAM less every reservation, the shim, its payload's window and the tree itself) whose image_size bytes also
 * keep clear of the ranges the caller names as live (the boot loader's initrd, which the tree's /chosen points at).
 */
#ifndef CHOOSER_PLACE_H
#define CHOOSER_PLACE_H

#include "../memmap.h"

/* NULL and *base set, or why not */
const char *place_image(const struct memmap *m, uint64_t size, const struct fdt_range *live, int nlive, uint64_t *base);

#endif
