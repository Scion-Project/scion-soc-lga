/* Where the decoded stock kernel goes (place.h). */
#include "place.h"

const char *
place_image(const struct memmap *m, uint64_t size, const struct fdt_range *live, int nlive, uint64_t *base)
{
	if (size == 0) {
		return "nothing to place";
	}
	for (int r = 0; r < m->nfree; r++) {            /* sorted, whole 2 MB blocks */
		uint64_t lo = m->free[r].base, hi = lo + m->free[r].size;
		for (uint64_t c = (lo + BLOCK - 1) & ~(BLOCK - 1); c >= lo && c + size > c && c + size <= hi; c += BLOCK) {
			int clear = 1;
			for (int l = 0; l < nlive; l++) {
				if (live[l].size && c < live[l].base + live[l].size && live[l].base < c + size) {
					clear = 0;
				}
			}
			if (clear) {
				*base = c;
				return 0;
			}
		}
	}
	return "no free RAM takes the stock kernel";
}
