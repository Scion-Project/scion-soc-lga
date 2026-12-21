/*
 * The volume keys for the chooser: read-only samples of two pads, debounced. Nothing is written, no pin is
 * configured: the pads are as the boot loader left them.
 *
 * Original port by Anders Madsen (TheAndersMadsen/ios-on-pixel-10 at 803ec976, shim/keys_laguna.c and keys_laguna.h);
 * NOTICE has the entry. His debounce and his rules (a key held at the start is no press; all pads low at once is an
 * unpowered block, not a chord; garbage for long enough turns the keys off for good). The pads' addresses moved to
 * board.h's table, and the power key, which the menu does not use, is not read.
 */
#ifndef CHOOSER_KEYS_H
#define CHOOSER_KEYS_H

#include <stdint.h>
#include "board.h"

#define KEYS_VOL_UP     1u      /* menu.h's MENU_KEY_UP */
#define KEYS_VOL_DOWN   2u      /* menu.h's MENU_KEY_DOWN */
#define KEYS_HELD_MASK  3u
#define KEYS_FAULT      0x200u  /* the pads read as garbage: the keys are off for good */

#define KEYS_UNKNOWN    0x80u   /* no steady sample yet */
#define KEYS_UNREADABLE 0xffffffffu
#define KEYS_DEBOUNCE_MS 20u
#define KEYS_BAD_LIMIT  64u     /* garbage samples in a row before the fault latches */
#define KEYS_N          2u

typedef uint32_t (*keys_read_fn)(uint64_t pa);

struct keys {
	keys_read_fn rd;
	const struct board *board;
	unsigned stable;        /* debounced pressed bits */
	unsigned live;          /* keys seen released at least once */
	unsigned cand;          /* the raw pressed bits being debounced */
	unsigned fault;
	uint32_t bad, samples;
	uint32_t raw[KEYS_N];   /* the last words read: volume down, volume up */
	uint64_t cand_ms;
};

/* a board with keys_verified 0, or none, or no reader: the keys are off (KEYS_FAULT from the first poll) */
void keys_init(struct keys *s, keys_read_fn rd, const struct board *board, uint64_t now_ms);
/* one sample: the debounced held bits, or KEYS_FAULT */
unsigned keys_poll(struct keys *s, uint64_t now_ms);

#endif
