/*
 * The stock Android kernel as the image carries it: a 64-byte header, then the kernel as Android's boot image has it
 * (an LZ4 legacy frame). The header says how long it is, what the decoded arm64 Image is (length, the size it runs
 * in, its header's flags) and a checksum of each.
 *
 * Original port by Anders Madsen (TheAndersMadsen/ios-on-pixel-10 at 803ec976, shim/chooser.c and chooser.h: the
 * "TGLLNX01" segment, its checksum and its checks); NOTICE has the entry. Split out here, renamed, otherwise his.
 *
 *   0  "TGLLNX01"       8  compressed length      16  Image length       24  Image image_size
 *  32  Image flags     40  checksum of the data   48  checksum of 0..47  56  zero
 */
#ifndef CHOOSER_SEGMENT_H
#define CHOOSER_SEGMENT_H

#include <stdint.h>

#define SEGMENT_MAGIC           "TGLLNX01"
#define SEGMENT_HEADER          64u
#define SEGMENT_MAX_IMAGE       (256ULL << 20)

struct segment {
	uint64_t comp_len, image_len, image_size, image_flags, csum;
	const uint8_t *data;
};

/* FNV-1a over little-endian 64-bit words (the last zero-padded), then the length: against a cut or shifted load, not
 * against an adversary. p is 8-byte aligned. */
uint64_t segment_csum64(const uint8_t *p, uint64_t n);

/* NULL and *out filled, or why not. avail: the bytes from p that are the image's. */
const char *segment_parse(const uint8_t *p, uint64_t avail, struct segment *out);

#endif
