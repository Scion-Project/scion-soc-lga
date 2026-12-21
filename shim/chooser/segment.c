/* The stock-kernel segment: its checksum and the checks on its header (segment.h; original port by Anders Madsen). */
#include "segment.h"

#define CSUM_SEED       0xcbf29ce484222325ULL
#define CSUM_MUL        0x00000100000001b3ULL

static uint64_t
le64(const uint8_t *p, uint64_t n)
{
	uint64_t v = 0;
	for (uint64_t i = 0; i < n; i++) {
		v |= (uint64_t)p[i] << (8 * i);
	}
	return v;
}

uint64_t
segment_csum64(const uint8_t *p, uint64_t n)
{
	uint64_t h = CSUM_SEED;
	for (uint64_t i = 0; i < n; i += 8) {
		h ^= n - i >= 8 ? *(const uint64_t *)(const void *)(p + i) : le64(p + i, n - i);
		h *= CSUM_MUL;
	}
	return h ^ n;
}

const char *
segment_parse(const uint8_t *p, uint64_t avail, struct segment *o)
{
	if (((uintptr_t)p & 7) != 0) {
		return "the segment is not 8-byte aligned";
	}
	if (avail < SEGMENT_HEADER) {
		return "no room for a segment header";
	}
	for (int i = 0; i < 8; i++) {
		if (p[i] != (uint8_t)SEGMENT_MAGIC[i]) {
			return "no TGLLNX01 segment";
		}
	}
	o->comp_len = le64(p + 8, 8);
	o->image_len = le64(p + 16, 8);
	o->image_size = le64(p + 24, 8);
	o->image_flags = le64(p + 32, 8);
	o->csum = le64(p + 40, 8);
	if (le64(p + 48, 8) != segment_csum64(p, 48)) {
		return "the segment header's checksum";
	}
	if (le64(p + 56, 8) != 0) {
		return "the segment's reserved word is not zero";
	}
	if (o->comp_len == 0 || o->comp_len > avail - SEGMENT_HEADER) {
		return "the segment runs past the image";
	}
	if (o->image_len == 0 || o->image_len > o->image_size) {
		return "the Image is longer than its image_size";
	}
	if (o->image_size > SEGMENT_MAX_IMAGE) {
		return "the Image's image_size is not believable";
	}
	/* the arm64 Image header's flags: bit 0 big endian, bits 1-2 the page size (1: 4 KB), bit 3 anywhere in RAM */
	if (o->image_flags & 1) {
		return "a big-endian Image";
	}
	if (((o->image_flags >> 1) & 3) != 1) {
		return "the Image is not built for 4 KB pages";
	}
	if (!(o->image_flags & 8)) {
		return "the Image cannot be put at any 2 MB base";
	}
	o->data = p + SEGMENT_HEADER;
	return 0;
}
