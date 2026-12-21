/* The volume keys, debounced (keys.h; original port by Anders Madsen). */
#include "keys.h"

static uint64_t
pad_pa(const struct board *b, unsigned i)
{
	unsigned pad = i == 0 ? b->pad_vol_down : b->pad_vol_up;
	return b->pad_base + (uint64_t)pad * b->pad_stride + b->pad_rxdata;
}

void
keys_init(struct keys *s, keys_read_fn rd, const struct board *board, uint64_t now_ms)
{
	s->rd = rd;
	s->board = board;
	s->stable = KEYS_UNKNOWN;       /* the first steady sample is taken, whatever it is */
	s->live = 0;
	s->cand = KEYS_UNKNOWN;
	s->fault = rd == 0 || board == 0 || !board->keys_verified;
	s->bad = 0;
	s->samples = 0;
	for (unsigned i = 0; i < KEYS_N; i++) {
		s->raw[i] = KEYS_UNREADABLE;
	}
	s->cand_ms = now_ms;
}

unsigned
keys_poll(struct keys *s, uint64_t now_ms)
{
	if (s->fault) {
		return KEYS_FAULT;
	}
	unsigned pressed = 0, nlow = 0, garbage = 0;
	for (unsigned i = 0; i < KEYS_N; i++) {
		uint32_t v = s->rd(pad_pa(s->board, i));
		s->raw[i] = v;
		if (v == KEYS_UNREADABLE) {
			garbage = 1;
		}
		if (!(v & 1)) {                 /* active low */
			pressed |= i == 0 ? KEYS_VOL_DOWN : KEYS_VOL_UP;
			nlow++;
		}
	}
	/* a block with no clock or no power reads all ones or all zeros; both keys low at once looks the same, and
	 * as a chord the menu would ignore it anyway */
	if (nlow == KEYS_N) {
		garbage = 1;
	}
	if (garbage) {
		s->cand_ms = now_ms;            /* garbage interrupts a debounce under way */
		if (++s->bad >= KEYS_BAD_LIMIT) {
			s->fault = 1;
			s->stable = 0;
			return KEYS_FAULT;
		}
		return s->stable & s->live & KEYS_HELD_MASK;
	}
	s->bad = 0;
	s->samples++;
	if (pressed != s->cand) {
		s->cand = pressed;
		s->cand_ms = now_ms;
	} else if (pressed != s->stable && now_ms - s->cand_ms >= KEYS_DEBOUNCE_MS) {
		s->stable = pressed;
		s->live |= ~pressed & KEYS_HELD_MASK;    /* released and steady: believed from here on */
	}
	return s->stable & s->live & KEYS_HELD_MASK;
}
