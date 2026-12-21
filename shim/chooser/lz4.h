/*
 * A decoder for the LZ4 legacy frame, which is how Android's boot image carries its arm64 kernel (`lz4 -l`): the magic
 * 0x184C2102, then blocks, each a 32-bit little-endian compressed size and an LZ4 block that decodes to at most 8 MB.
 * Written from the format's description (lz4_Frame_format.md "Legacy frame", lz4_Block_format.md); no code of LZ4's.
 * Every read and every write is bounds-checked; a frame that does not end exactly at its length is refused.
 */
#ifndef CHOOSER_LZ4_H
#define CHOOSER_LZ4_H

#include <stdint.h>

#define LZ4_LEGACY_MAGIC        0x184C2102u
#define LZ4_LEGACY_BLOCK        (8u << 20)

/* decodes src[0..src_len) into dst[0..dst_cap); returns the bytes written, or -1 */
int64_t lz4_legacy_decode(const uint8_t *src, uint64_t src_len, uint8_t *dst, uint64_t dst_cap);

#endif
