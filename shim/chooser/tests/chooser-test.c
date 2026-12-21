/*
 * Host test of the chooser's parts that have no hardware in them: `make test`.
 *
 * The menu, segment and keys cases are Anders Madsen's (TheAndersMadsen/ios-on-pixel-10 at 803ec976,
 * shim/chooser_test.c and keys_laguna_test.c), carried over to the split files' names; the LZ4, placement and board
 * cases are new.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chooser/board.h"
#include "chooser/keys.h"
#include "chooser/lz4.h"
#include "chooser/menu.h"
#include "chooser/place.h"
#include "chooser/segment.h"

static unsigned fails, checks;
#define CHECK(c, m) do { checks++; if (!(c)) { fails++; printf("FAIL %s\n", m); } } while (0)

static void put64(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }

static uint8_t *
mkseg(uint64_t comp, uint64_t len, uint64_t isz, uint64_t flags, uint64_t *total)
{
	uint64_t pad = (comp + 7) & ~7ull;
	uint8_t *p = aligned_alloc(8, 64 + pad + 64);
	memset(p, 0, 64 + pad + 64);
	memcpy(p, SEGMENT_MAGIC, 8);
	put64(p + 8, comp); put64(p + 16, len); put64(p + 24, isz); put64(p + 32, flags);
	for (uint64_t i = 0; i < comp; i++) p[64 + i] = (uint8_t)(i * 7 + 1);
	put64(p + 40, segment_csum64(p + 64, comp));
	put64(p + 48, segment_csum64(p, 48));
	*total = 64 + pad;
	return p;
}

static void
menu_tests(void)
{
	struct menu s;
	menu_init(&s, 1000, 0);
	CHECK(menu_step(&s, 1000, 0) == MENU_PENDING, "pending at start");
	CHECK(menu_step(&s, 5999, 0) == MENU_PENDING, "pending before 5 s");
	CHECK(menu_step(&s, 6000, 0) == MENU_ANDROID && s.why == MENU_WHY_TIMEOUT, "Android at 5 s untouched");
	CHECK(menu_step(&s, 9000, MENU_KEY_DOWN) == MENU_ANDROID, "the decision is final");
	menu_init(&s, 0, 0);
	menu_step(&s, 100, MENU_KEY_DOWN);
	CHECK(s.sel == 1, "down selects iOS");
	CHECK(menu_step(&s, 3099, MENU_KEY_DOWN) == MENU_PENDING, "a held key is no new edge; the grace runs");
	CHECK(menu_step(&s, 5000, 0) == MENU_ANDROID && s.why == MENU_WHY_NO_IOS, "no iOS to start: Android");
	menu_init(&s, 0, 1);
	menu_step(&s, 4500, MENU_KEY_DOWN);
	CHECK(menu_step(&s, 5000, 0) == MENU_PENDING, "a late key extends the countdown");
	CHECK(menu_seconds_left(&s, 5000) == 3, "2.5 s left shows as 3");
	CHECK(menu_step(&s, 7500, 0) == MENU_IOS && s.why == MENU_WHY_KEYS, "iOS after the grace");
	menu_init(&s, 0, 1);
	menu_step(&s, 10, MENU_KEY_DOWN);
	menu_step(&s, 20, 0);
	menu_step(&s, 30, MENU_KEY_UP);
	CHECK(s.sel == 0 && s.presses == 2, "up returns to Android");
	CHECK(menu_step(&s, 5000, 0) == MENU_ANDROID && s.why == MENU_WHY_KEYS, "Android by the keys");
	menu_init(&s, 0, 1);
	menu_step(&s, 10, MENU_KEY_UP | MENU_KEY_DOWN);
	CHECK(s.sel == 0 && s.presses == 0, "a chord is ignored");
	CHECK(menu_step(&s, 5000, 0) == MENU_ANDROID && s.why == MENU_WHY_TIMEOUT, "a chord, then the countdown");
	/* a press seen only while the screen was drawn counts, once */
	menu_init(&s, 0, 1);
	CHECK(menu_feed(&s, 100, 0, MENU_KEY_DOWN) == MENU_PENDING && s.sel == 1 && s.presses == 1, "a missed press is fed");
	CHECK(menu_feed(&s, 200, 0, 0) == MENU_PENDING && s.presses == 1, "and only once");
	menu_feed(&s, 300, MENU_KEY_UP, MENU_KEY_UP);
	CHECK(s.sel == 0 && s.presses == 2, "a key still held is one press, not two");
	/* the longest wait: a key every 2 s cannot hold the menu past MENU_MAX_MS */
	menu_init(&s, 0, 1);
	unsigned r = MENU_PENDING;
	uint64_t t = 0;
	for (; t < 60000 && r == MENU_PENDING; t += 1000) {
		r = menu_step(&s, t, (t / 1000) % 2 ? MENU_KEY_DOWN : 0);
	}
	CHECK(r != MENU_PENDING && t - 1000 == MENU_MAX_MS && s.why == MENU_WHY_MAX, "the menu ends at its longest wait");
	CHECK(menu_seconds_left(&s, MENU_MAX_MS) == 0, "nothing left at the end");
}

static void
segment_tests(void)
{
	uint64_t total;
	struct segment sg;
	uint8_t *p = mkseg(1000, 4096, 8192, 0xa, &total);
	CHECK(segment_parse(p, total, &sg) == 0, "a good segment parses");
	CHECK(sg.comp_len == 1000 && sg.image_len == 4096 && sg.image_size == 8192 && sg.data == p + 64, "its fields");
	CHECK(segment_csum64(sg.data, sg.comp_len) == sg.csum, "its data checksum");
	CHECK(segment_parse(p + 1, total - 1, &sg) != 0, "unaligned is refused");
	CHECK(segment_parse(p, 63, &sg) != 0, "no room for a header");
	CHECK(segment_parse(p, 64 + 999, &sg) != 0, "data past the image");
	p[20]++;
	CHECK(segment_parse(p, total, &sg) != 0, "a changed header fails its checksum");
	p[20]--;
	p[70] ^= 1;
	CHECK(segment_parse(p, total, &sg) == 0 && segment_csum64(sg.data, sg.comp_len) != sg.csum, "changed data fails its checksum");
	free(p);
	p = mkseg(1000, 9000, 8192, 0xa, &total);
	CHECK(segment_parse(p, total, &sg) != 0, "longer than image_size");
	free(p);
	p = mkseg(1000, 4096, 8192, 0xb, &total);
	CHECK(segment_parse(p, total, &sg) != 0, "big endian");
	free(p);
	p = mkseg(1000, 4096, 8192, 0x2, &total);
	CHECK(segment_parse(p, total, &sg) != 0, "not placeable anywhere");
	free(p);
	p = mkseg(1000, 4096, 8192, 0xc, &total);
	CHECK(segment_parse(p, total, &sg) != 0, "16 KB pages");
	free(p);
	p = mkseg(1000, 4096, (256ull << 20) + 1, 0xa, &total);
	CHECK(segment_parse(p, total, &sg) != 0, "an image_size past belief");
	free(p);
	uint8_t tail[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
	CHECK(segment_csum64(tail, 9) != segment_csum64(tail, 8), "the checksum takes the length and the last bytes");
	/* a known answer, worked out by mksegment.py's own csum64: the two must stay the same function */
	CHECK(segment_csum64(tail, 9) == 0xf70f13fd27f92ed6ULL, "the checksum's known answer");
}

static uint32_t pads[64];
static uint32_t rd_pad(uint64_t pa) { return pads[(pa - 0x05280010) / 0x1000]; }

static void
keys_tests(void)
{
	const char blazer[] = "google,lga-blazer\0google,lga", frankel[] = "google,lga-frankel\0google,lga";
	const struct board *b = board_find(blazer, sizeof(blazer)), *f = board_find(frankel, sizeof(frankel));
	CHECK(b && b->keys_known && b->pad_vol_up == 52 && b->pad_vol_down == 51, "blazer's row");
	CHECK(f && f->keys_known && f->pad_vol_up == 52 && f->pad_vol_down == 51, "frankel's row");
	CHECK(board_find("google,lga\0", 11) == 0 && board_find("google,lga-blazerx\0", 19) == 0, "no row for another phone");
	struct keys s;
	struct board unknown = *b;
	unknown.keys_known = 0;
	keys_init(&s, rd_pad, &unknown, 0);
	CHECK(keys_poll(&s, 0) == KEYS_FAULT, "a row without known pads is never read");
	keys_init(&s, rd_pad, 0, 0);
	CHECK(keys_poll(&s, 0) == KEYS_FAULT, "no row, no keys");

	pads[51] = pads[52] = 1;                        /* both released */
	keys_init(&s, rd_pad, b, 0);
	uint64_t t = 0;
	for (int i = 0; i < 20; i++) CHECK(keys_poll(&s, t += 2) == 0, "idle");
	pads[51] = 0;
	CHECK(keys_poll(&s, t += 2) == 0, "a press is not believed at once");
	CHECK(keys_poll(&s, t += 10) == 0, "nor after 10 ms");
	CHECK(keys_poll(&s, t += 10) == KEYS_VOL_DOWN, "after 20 ms steady it is");
	pads[51] = 1; keys_poll(&s, t += 2);
	pads[51] = 0; keys_poll(&s, t += 2);            /* a bounce */
	CHECK(keys_poll(&s, t += 2) == KEYS_VOL_DOWN, "a bounce does not release it");
	pads[51] = 1;
	keys_poll(&s, t += 2);
	CHECK(keys_poll(&s, t += 30) == 0, "released");
	pads[52] = 0;
	keys_poll(&s, t += 2);
	CHECK(keys_poll(&s, t += 30) == KEYS_VOL_UP, "volume up");
	pads[52] = 1;

	pads[51] = 0;                                   /* held from the start: no press until it has been let go */
	keys_init(&s, rd_pad, b, 0);
	t = 0;
	for (int i = 0; i < 30; i++) CHECK(keys_poll(&s, t += 2) == 0, "a key held at the start is no press");
	pads[51] = 1;
	keys_poll(&s, t += 2); keys_poll(&s, t += 30);
	pads[51] = 0;
	keys_poll(&s, t += 2);
	CHECK(keys_poll(&s, t += 30) == KEYS_VOL_DOWN, "let go and pressed again, it is one");
	pads[51] = 1;

	pads[51] = pads[52] = 0;                        /* an unpowered block: both low */
	keys_init(&s, rd_pad, b, 0);
	t = 0;
	unsigned r = 0;
	for (unsigned i = 0; i < KEYS_BAD_LIMIT - 1; i++) r |= keys_poll(&s, t += 2);
	CHECK(r == 0, "garbage is not a press");
	CHECK(keys_poll(&s, t += 2) == KEYS_FAULT, "and after enough of it the keys are off");
	pads[51] = pads[52] = 1;
	CHECK(keys_poll(&s, t += 100) == KEYS_FAULT, "for good");
	pads[51] = pads[52] = 0xffffffff;
	keys_init(&s, rd_pad, b, 0);
	for (unsigned i = 0; i < KEYS_BAD_LIMIT; i++) r = keys_poll(&s, t += 2);
	CHECK(r == KEYS_FAULT, "all ones is garbage too");
	pads[51] = pads[52] = 1;
}

static uint8_t out[1 << 16], want[1 << 16];

static void
lz4_tests(void)
{
	/* a frame by hand: "abcd" as literals, a match of 8 at offset 4 (running into itself), then "XY" as the last literals */
	const uint8_t one[] = { 0x02, 0x21, 0x4c, 0x18,  11, 0, 0, 0,
	    0x44, 'a', 'b', 'c', 'd', 4, 0,  0x20, 'X', 'Y', 0 };
	uint8_t frame[64];
	memcpy(frame, one, sizeof(one) - 1);
	frame[4] = 10;
	CHECK(lz4_legacy_decode(frame, 4 + 4 + 10, out, sizeof(out)) == 14 && !memcmp(out, "abcdabcdabcdXY", 14), "literals, an overlapping match, last literals");
	CHECK(lz4_legacy_decode(frame, 4 + 4 + 10, out, 13) == -1, "one byte short of room is refused");
	CHECK(lz4_legacy_decode(frame, 4 + 4 + 9, out, sizeof(out)) == -1, "a cut block is refused");
	frame[13] = 5;
	CHECK(lz4_legacy_decode(frame, 4 + 4 + 10, out, sizeof(out)) == -1, "a match from before the start is refused");
	frame[13] = 0;
	CHECK(lz4_legacy_decode(frame, 4 + 4 + 10, out, sizeof(out)) == -1, "offset 0 is refused");
	frame[13] = 4;
	frame[0] = 3;
	CHECK(lz4_legacy_decode(frame, 4 + 4 + 10, out, sizeof(out)) == -1, "another magic is refused");
	frame[0] = 2;
	/* two blocks; long lengths (15 + 255 + 6 literals; a match of 4 + 15 + 255 + 1) */
	uint8_t big[2048];
	uint32_t n = 0, w = 0;
	big[n++] = 0x02, big[n++] = 0x21, big[n++] = 0x4c, big[n++] = 0x18;
	uint32_t size_at = n; n += 4;
	big[n++] = 0xff; big[n++] = 255; big[n++] = 6;
	for (int i = 0; i < 276; i++) { big[n++] = (uint8_t)(i * 13); want[w++] = (uint8_t)(i * 13); }
	big[n++] = 100; big[n++] = 0; big[n++] = 255; big[n++] = 1;
	for (int i = 0; i < 275; i++) { want[w] = want[w - 100]; w++; }
	big[n++] = 0x10; big[n++] = 'z'; want[w++] = 'z';
	uint32_t bs = n - size_at - 4;
	big[size_at] = (uint8_t)bs, big[size_at + 1] = (uint8_t)(bs >> 8), big[size_at + 2] = big[size_at + 3] = 0;
	big[n++] = 3; big[n++] = 0; big[n++] = 0; big[n++] = 0;
	big[n++] = 0x20; big[n++] = 'O'; big[n++] = 'K'; want[w++] = 'O'; want[w++] = 'K';
	CHECK(lz4_legacy_decode(big, n, out, sizeof(out)) == (int64_t)w && !memcmp(out, want, w), "two blocks, long lengths");
	CHECK(lz4_legacy_decode(big, n + 2, out, sizeof(out)) == -1, "bytes after the last block are refused");
	CHECK(lz4_legacy_decode(big, 6, out, sizeof(out)) == -1, "a frame with no block is refused");
}

static void
place_tests(void)
{
	struct memmap m;
	memset(&m, 0, sizeof(m));
	m.free[0] = (struct fdt_range){ 0x80000000, 0x00400000, 0 };
	m.free[1] = (struct fdt_range){ 0x90000000, 0x10000000, 0 };
	m.nfree = 2;
	uint64_t base = 0;
	struct fdt_range none[1] = { { 0, 0, 0 } };
	CHECK(place_image(&m, 0x00300000, none, 1, &base) == 0 && base == 0x80000000, "the lowest free block that fits");
	CHECK(place_image(&m, 0x00500000, none, 1, &base) == 0 && base == 0x90000000, "too big for the first range: the next");
	struct fdt_range initrd[1] = { { 0x90100000, 0x00300000, 0 } };
	CHECK(place_image(&m, 0x00500000, initrd, 1, &base) == 0 && base == 0x90400000, "clear of the ramdisk, at the next 2 MB");
	CHECK(base % BLOCK == 0, "2 MB-aligned");
	CHECK(place_image(&m, 0x20000000, none, 1, &base) != 0, "nothing fits: refused");
	CHECK(place_image(&m, 0, none, 1, &base) != 0, "nothing to place: refused");
	struct fdt_range all[1] = { { 0x80000000, 0x20000000, 0 } };
	CHECK(place_image(&m, 0x00200000, all, 1, &base) != 0, "everything live: refused");
}

int
main(void)
{
	menu_tests();
	segment_tests();
	keys_tests();
	lz4_tests();
	place_tests();
	printf("chooser-test: %u checks, %u failed\n", checks, fails);
	return fails != 0;
}
