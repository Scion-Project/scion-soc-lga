/*
 * The chooser's per-phone table (board.h).
 *
 * blazer (Pixel 10 Pro): from Anders Madsen's port (TheAndersMadsen/ios-on-pixel-10 at 803ec976, shim/keys_laguna.h),
 * who read them from that phone's own device tree and pin-control module and saw volume presses on the phone:
 * /gpio_keys button-voldn = <cpm_pinctrl 0x33 ACTIVE_LOW>, button-volup = <cpm_pinctrl 0x34 ACTIVE_LOW>;
 * cpm_pinctrl = pinctrl@5280000, 0x1000 a pin, the level in bit 0 of the word at +0x10.
 *
 * frankel (Pixel 10): the same SoC and, in Google's kernel tree, the same common board file, so the same values are
 * the likely ones; nobody has read them on a frankel. UNVERIFIED ON HARDWARE: keys_verified stays 0 until a phone says so.
 */
#include "board.h"

static const struct board boards[] = {
	{ "google,lga-blazer",  0x05280000ULL, 0x1000, 0x10, 52, 51, 1 },
	{ "google,lga-frankel", 0x05280000ULL, 0x1000, 0x10, 52, 51, 0 },
};

static int
list_has(const char *list, uint32_t len, const char *want)
{
	for (uint32_t at = 0; at < len;) {
		uint32_t i = 0;
		while (at + i < len && list[at + i] && want[i] && list[at + i] == want[i]) {
			i++;
		}
		if (at + i < len && list[at + i] == 0 && want[i] == 0) {
			return 1;
		}
		while (at < len && list[at]) {
			at++;
		}
		at++;
	}
	return 0;
}

const struct board *
board_find(const char *compatible, uint32_t len)
{
	for (unsigned i = 0; compatible && i < sizeof(boards) / sizeof(boards[0]); i++) {
		if (list_has(compatible, len, boards[i].compatible)) {
			return &boards[i];
		}
	}
	return 0;
}
