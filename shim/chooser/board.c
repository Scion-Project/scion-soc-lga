/*
 * The chooser's per-phone table (board.h).
 *
 * blazer (Pixel 10 Pro): from Anders Madsen's port (TheAndersMadsen/ios-on-pixel-10 at 803ec976, shim/keys_laguna.h),
 * who read them from that phone's own device tree and pin-control module and saw volume presses on the phone:
 * /gpio_keys button-voldn = <cpm_pinctrl 0x33 ACTIVE_LOW>, button-volup = <cpm_pinctrl 0x34 ACTIVE_LOW>;
 * cpm_pinctrl = pinctrl@5280000, 0x1000 a pin, the level in bit 0 of the word at +0x10.
 *
 * frankel (Pixel 10): the same, read from the device tree overlays of Google's factory image for frankel
 * (CP3A.261005.005, dtbo entries with board id 0x703xx, all revisions): /gpio_keys button-voldn = <cpm_pinctrl 0x33 1>,
 * button-volup = <cpm_pinctrl 0x34 1>, button-power = <cpm_pinctrl 0x30 1>, and in the base tree cpm_pinctrl =
 * pinctrl@5280000, "google,lga-cpm-pinctrl", 0x39000 long (57 pads of 0x1000). The pad word's layout (+0x10, bit 0) is
 * the SoC's, as on blazer. NOT YET SEEN ON A FRANKEL: the reads are read-only, and a pad that does not hold still is a
 * fault the keys module turns into "keys off".
 */
#include "board.h"

static const struct board boards[] = {
	{ "google,lga-blazer",  0x05280000ULL, 0x1000, 0x10, 52, 51, 1 },
	{ "google,lga-frankel", 0x05280000ULL, 0x1000, 0x10, 52, 51, 1 },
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
