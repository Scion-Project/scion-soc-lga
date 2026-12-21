/*
 * The chooser's menu as a state machine, with no hardware in it: two entries, Android (0) and iOS (1); volume up and
 * down move between them; the one selected when the countdown ends is started. A key pressed late extends the
 * countdown; two keys at once are ignored; the menu ends by MENU_MAX_MS whatever is pressed.
 *
 * Original port by Anders Madsen (TheAndersMadsen/ios-on-pixel-10 at 803ec976, shim/chooser.c: tgl_chooser_menu_*);
 * NOTICE has the entry. The hard end (MENU_MAX_MS) was in his loop; it is the machine's here.
 */
#ifndef CHOOSER_MENU_H
#define CHOOSER_MENU_H

#include <stdint.h>

#define MENU_TIMEOUT_MS         5000u
#define MENU_KEY_GRACE_MS       3000u   /* the countdown after the last key */
#define MENU_MAX_MS             15000u  /* the boot loader's watchdogs still count: the menu never outlasts this */

enum { MENU_PENDING = 0, MENU_ANDROID = 1, MENU_IOS = 2 };
enum { MENU_WHY_NONE = 0, MENU_WHY_TIMEOUT = 1, MENU_WHY_KEYS = 2, MENU_WHY_NO_IOS = 3, MENU_WHY_MAX = 4 };
#define MENU_KEY_UP     1u
#define MENU_KEY_DOWN   2u

struct menu {
	unsigned sel, ios_available, result, why, presses;
	uint64_t start_ms, deadline_ms, last_key_ms;
	unsigned prev_keys;
};

void menu_init(struct menu *s, uint64_t now_ms, unsigned ios_available);
/* keys: the bits held now; the edges are found here. Returns MENU_*. */
unsigned menu_step(struct menu *s, uint64_t now_ms, unsigned keys);
/* as menu_step, with seen: the bits held at any sample since the last call (taken while the screen was drawn). A key
 * pressed and let go between two calls counts as one press. */
unsigned menu_feed(struct menu *s, uint64_t now_ms, unsigned keys, unsigned seen);
/* whole seconds left of the countdown, rounded up, for the screen */
unsigned menu_seconds_left(const struct menu *s, uint64_t now_ms);

#endif
