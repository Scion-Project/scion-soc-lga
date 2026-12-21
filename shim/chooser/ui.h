/*
 * The chooser's screen: a title, the two entries with a mark on the one selected, the countdown, a line of note. Text
 * in the shim's 8 x 8 font, scaled to the panel, on the boot loader's framebuffer; only what changed is drawn again.
 */
#ifndef CHOOSER_UI_H
#define CHOOSER_UI_H

#include <stdint.h>
#include "../dpu.h"

struct ui {
	struct dpu_fb fb;
	uint32_t scale, x0, y0;         /* a glyph is 8 * scale pixels; the block's top left */
	int sel, secs;                  /* as last drawn; -1: not yet */
};

/* 0, or -1: a framebuffer too small for the menu (then nothing is drawn, ever) */
int ui_init(struct ui *u, const struct dpu_fb *fb);
void ui_draw(struct ui *u, int sel, int secs, const char *note);    /* draws what differs from the last call */

#endif
