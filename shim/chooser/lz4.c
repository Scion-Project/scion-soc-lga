/* The LZ4 legacy frame's decoder (lz4.h). */
#include "lz4.h"

static uint32_t
le32(const uint8_t *p)
{
	return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* one block: sequences of (token, literals, offset, match); the last has literals only. -1, or the bytes written. */
static int64_t
block(const uint8_t *s, uint64_t n, uint8_t *dst, uint64_t at, uint64_t cap)
{
	uint64_t i = 0, o = at;
	while (i < n) {
		unsigned tok = s[i++];
		uint64_t lit = tok >> 4, len = tok & 15;
		if (lit == 15) {
			unsigned b;
			do {
				if (i >= n) {
					return -1;
				}
				b = s[i++];
				lit += b;
			} while (b == 255);
		}
		if (lit > n - i || lit > cap - o) {
			return -1;
		}
		for (uint64_t k = 0; k < lit; k++) {
			dst[o + k] = s[i + k];
		}
		i += lit;
		o += lit;
		if (i == n) {
			break;                  /* the last sequence: no match */
		}
		if (n - i < 2) {
			return -1;
		}
		uint64_t off = s[i] | (uint64_t)s[i + 1] << 8;
		i += 2;
		if (len == 15) {
			unsigned b;
			do {
				if (i >= n) {
					return -1;
				}
				b = s[i++];
				len += b;
			} while (b == 255);
		}
		len += 4;
		if (off == 0 || off > o || len > cap - o) {
			return -1;
		}
		for (uint64_t k = 0; k < len; k++) {    /* byte by byte: a match may run into itself */
			dst[o + k] = dst[o - off + k];
		}
		o += len;
	}
	return (int64_t)(o - at);
}

int64_t
lz4_legacy_decode(const uint8_t *src, uint64_t n, uint8_t *dst, uint64_t cap)
{
	if (n < 8 || le32(src) != LZ4_LEGACY_MAGIC) {
		return -1;
	}
	uint64_t i = 4, o = 0;
	while (i < n) {
		if (n - i < 4) {
			return -1;
		}
		uint64_t size = le32(src + i);
		i += 4;
		if (size == 0 || size > n - i) {
			return -1;
		}
		int64_t got = block(src + i, size, dst, o, cap);
		if (got < 0 || got > LZ4_LEGACY_BLOCK) {
			return -1;
		}
		i += size;
		o += (uint64_t)got;
	}
	return (int64_t)o;
}
