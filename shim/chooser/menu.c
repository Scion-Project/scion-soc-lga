/* The chooser's menu (menu.h; original port by Anders Madsen). */
#include "menu.h"

void
menu_init(struct menu *s, uint64_t now_ms, unsigned ios_available)
{
	s->sel = 0;
	s->ios_available = ios_available;
	s->result = MENU_PENDING;
	s->why = MENU_WHY_NONE;
	s->presses = 0;
	s->start_ms = now_ms;
	s->deadline_ms = now_ms + MENU_TIMEOUT_MS;
	s->last_key_ms = 0;
	s->prev_keys = 0;
}

unsigned
menu_step(struct menu *s, uint64_t now_ms, unsigned keys)
{
	if (s->result != MENU_PENDING) {
		return s->result;
	}
	unsigned edges = keys & ~s->prev_keys;
	s->prev_keys = keys;
	/* never two keys at once: a chord is ignored, not read as either */
	if (edges == MENU_KEY_UP || edges == MENU_KEY_DOWN) {
		s->sel = edges == MENU_KEY_DOWN ? 1u : 0u;
		s->presses++;
		s->last_key_ms = now_ms;
		uint64_t d = now_ms + MENU_KEY_GRACE_MS;
		if (d > s->deadline_ms) {
			s->deadline_ms = d;
		}
	}
	int at_max = now_ms - s->start_ms >= MENU_MAX_MS;
	if (now_ms < s->deadline_ms && !at_max) {
		return MENU_PENDING;
	}
	if (s->sel == 1 && !s->ios_available) {
		s->result = MENU_ANDROID;
		s->why = MENU_WHY_NO_IOS;
	} else {
		s->result = s->sel ? MENU_IOS : MENU_ANDROID;
		s->why = now_ms < s->deadline_ms ? MENU_WHY_MAX : s->presses ? MENU_WHY_KEYS : MENU_WHY_TIMEOUT;
	}
	return s->result;
}

unsigned
menu_feed(struct menu *s, uint64_t now_ms, unsigned keys, unsigned seen)
{
	unsigned missed = seen & ~s->prev_keys & ~keys;
	if (missed && s->result == MENU_PENDING) {
		unsigned r = menu_step(s, now_ms, s->prev_keys | missed);
		if (r) {
			return r;
		}
	}
	return menu_step(s, now_ms, keys);
}

unsigned
menu_seconds_left(const struct menu *s, uint64_t now_ms)
{
	uint64_t end = s->deadline_ms, max = s->start_ms + MENU_MAX_MS;
	if (end > max) {
		end = max;
	}
	return now_ms >= end ? 0 : (unsigned)((end - now_ms + 999) / 1000);
}
