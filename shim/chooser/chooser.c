/* Android or iOS: the flow on Scion's shim (chooser.h). */
#include "chooser.h"
#include "board.h"
#include "keys.h"
#include "lz4.h"
#include "menu.h"
#include "place.h"
#include "segment.h"
#include "ui.h"
#include "../shim.h"

#define ARM64_MAGIC_AT  56      /* the arm64 Image header: "ARM\x64" */

static int
starts(const char *s, const char *p)
{
	while (*p && *s == *p) {
		s++, p++;
	}
	return *p == 0;
}

/* MENU_ANDROID or MENU_IOS: the keys and the countdown, on the screen where there is one */
static unsigned
ask(const struct chooser_env *e)
{
	const struct board *board = board_find(e->fi->compatible, e->fi->compatible_len);
	struct keys keys;
	struct menu menu;
	struct ui ui;
	uint64_t now = shim_ms();
	keys_init(&keys, mmio_read32, board, now);
	menu_init(&menu, now, 1);
	int screen = e->have_fb && ui_init(&ui, &e->fb) == 0;
	int keys_off = keys_poll(&keys, now) & KEYS_FAULT;
	say("shim: chooser: menu, %s, volume keys %s\n", screen ? "on the screen" : "no screen",
	    keys_off ? (board && !board->keys_known ? "not read (pads not known for this phone)" : "not read") : "read");
	unsigned seen = 0, result;
	do {
		now = shim_ms();
		unsigned held = keys_poll(&keys, now);
		held = held & KEYS_FAULT ? 0 : held;
		result = menu_feed(&menu, now, held, seen);
		seen = 0;
		int secs = (int)menu_seconds_left(&menu, now);
		if (screen && ((int)menu.sel != ui.sel || secs != ui.secs)) {
			ui_draw(&ui, (int)menu.sel, secs, keys_off ? "volume keys: off" : "volume keys: choose");
			shim_frame();
			seen = keys_poll(&keys, shim_ms());     /* a press that came and went while the screen was drawn */
			seen = seen & KEYS_FAULT ? 0 : seen;
		}
	} while (result == MENU_PENDING);
	say("shim: chooser: %s (%s, %d key presses)\n", result == MENU_IOS ? "iOS" : "Android",
	    menu.why == MENU_WHY_KEYS ? "by the keys" : menu.why == MENU_WHY_MAX ? "the menu's longest wait" : "the countdown",
	    (uint64_t)menu.presses);
	return result;
}

const char *
chooser_run(const struct chooser_env *e)
{
	if (e->kernel == 0) {
		return 0;               /* an image with iOS only: nothing to ask */
	}
	if (e->os_arg && starts(e->os_arg, "ios")) {
		say("shim: chooser: scion.os=ios\n");
		return 0;
	}

	/* everything that can refuse the stock kernel is found out before the menu: no choice is offered that cannot be kept */
	struct segment sg;
	const char *why = segment_parse(e->kernel, e->kernel_len, &sg);
	if (why) {
		return why;
	}
	if (segment_csum64(sg.data, sg.comp_len) != sg.csum) {
		return "the stock kernel's checksum";
	}
	struct fdt_range live[1] = { { e->fi->initrd_start, e->fi->initrd_end > e->fi->initrd_start ?
	    e->fi->initrd_end - e->fi->initrd_start : 0, 0 } };
	uint64_t base = 0;
	why = place_image(e->mm, sg.image_size, live, 1, &base);
	if (why) {
		return why;
	}
	say("shim: chooser: stock kernel, %d bytes packed, %d to run in, would go to %x\n", sg.comp_len, sg.image_size, base);

	if (!(e->os_arg && starts(e->os_arg, "android")) && ask(e) == MENU_IOS) {
		return 0;
	}

	uint64_t t0 = shim_ms();
	int64_t got = lz4_legacy_decode(sg.data, sg.comp_len, (uint8_t *)(uintptr_t)base, sg.image_size);
	if (got < 0 || (uint64_t)got != sg.image_len) {
		return "the stock kernel did not decode to its length";
	}
	const uint8_t *m = (const uint8_t *)(uintptr_t)base + ARM64_MAGIC_AT;
	if (m[0] != 'A' || m[1] != 'R' || m[2] != 'M' || m[3] != 0x64) {
		return "what decoded is not an arm64 Image";
	}
	shim_clean_dcache(base, base + sg.image_len);
	say("shim: chooser: decoded in %d ms; the stock kernel at %x, the tree at %x\n", shim_ms() - t0, base, e->fdt);
	ring_flush();
	shim_chain(base, e->fdt);
}
