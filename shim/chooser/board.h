/*
 * What differs between the phones with a Tensor G5, for the chooser: where the volume keys are read. One row a phone,
 * found by the device tree's root "compatible". A row is on (keys_known 1) when the pads are known for that phone,
 * from a phone or from its own stock device tree; board.c says which. With keys_known 0 the chooser reads no key
 * there, and the menu ends on its countdown.
 */
#ifndef CHOOSER_BOARD_H
#define CHOOSER_BOARD_H

#include <stdint.h>

struct board {
	const char *compatible;         /* the root's, e.g. "google,lga-blazer" */
	uint64_t pad_base;              /* the pin controller the keys hang on */
	uint32_t pad_stride, pad_rxdata;
	uint8_t pad_vol_up, pad_vol_down;
	uint8_t keys_known;          /* the pads are known for this phone (board.c says how) */
};

/* the row for a root "compatible" stringlist, or NULL */
const struct board *board_find(const char *compatible, uint32_t len);

#endif
