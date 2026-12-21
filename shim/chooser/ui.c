/* The chooser's screen (ui.h). */
#include "ui.h"
#include "../font8x8.h"

#define COLS            20              /* the widest line, in glyphs */
#define ROWS            9               /* lines of the block, blank ones between */
#define FG              0x00ffffffu
#define DIM             0x00808080u

static void
text(const struct ui *u, uint32_t line, const char *s, uint32_t rgb)
{
	uint32_t cell = 8 * u->scale, y0 = u->y0 + line * cell;
	for (uint32_t col = 0; col < COLS; col++) {
		char c = *s ? *s++ : ' ';
		const uint8_t *g = font8x8[(c >= 0x20 && c < 0x7f ? c : '?') - 0x20];
		for (uint32_t y = 0; y < cell; y++) {
			volatile uint32_t *row = (volatile uint32_t *)(uintptr_t)(u->fb.base +
			    (uint64_t)(y0 + y) * u->fb.pixels_per_line * 4);
			uint8_t bits = g[y / u->scale];
			for (uint32_t x = 0; x < cell; x++) {
				row[u->x0 + col * cell + x] = (bits >> (x / u->scale)) & 1 ? rgb : 0;
			}
		}
	}
}

int
ui_init(struct ui *u, const struct dpu_fb *fb)
{
	u->fb = *fb;
	u->scale = fb->width / (8 * COLS);
	u->sel = u->secs = -1;
	if (fb->base == 0 || u->scale == 0 || fb->height < 8 * u->scale * ROWS || fb->pixels_per_line < fb->width) {
		u->scale = 0;
		return -1;
	}
	u->x0 = (fb->width - 8 * u->scale * COLS) / 2;
	u->y0 = (fb->height - 8 * u->scale * ROWS) / 2;
	return 0;
}

void
ui_draw(struct ui *u, int sel, int secs, const char *note)
{
	if (u->scale == 0) {
		return;
	}
	if (u->sel < 0) {
		text(u, 0, "Scion", FG);
		text(u, 1, "", 0);
		text(u, 4, "", 0);
		text(u, 6, "", 0);
		text(u, 7, note ? note : "", DIM);
		text(u, 8, "", 0);
	}
	if (sel != u->sel) {
		text(u, 2, sel == 0 ? "> Android" : "  Android", sel == 0 ? FG : DIM);
		text(u, 3, sel == 1 ? "> iOS" : "  iOS", sel == 1 ? FG : DIM);
		u->sel = sel;
	}
	if (secs != u->secs) {
		char line[COLS + 1] = "starts in    s";
		int n = secs > 99 ? 99 : secs < 0 ? 0 : secs;
		line[10] = n >= 10 ? (char)('0' + n / 10) : ' ';
		line[11] = (char)('0' + n % 10);
		text(u, 5, line, FG);
		u->secs = secs;
	}
}
