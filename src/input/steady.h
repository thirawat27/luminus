// Help for hands that find a keyboard hard. Sticky keys: Shift, Ctrl, Alt, Super and AltGr are pressed one after the other
// in the place of all at once. Slow keys: a key counts only once it was held for some time. Bounce keys: the same key
// does not count again at once.
#ifndef LUMINUS_STEADY_H
#define LUMINUS_STEADY_H

#include <stdbool.h>
#include <stdint.h>
#include <wayland-server-core.h>

struct server;
struct wlr_keyboard;

enum {
	REFUSED = 8, // more keys than are held at once
};

// Of one keyboard.
struct steady {
	struct wl_list link;
	struct wlr_keyboard *keyboard;
	// A key counts after all.
	void (*use)(struct steady *steady, uint32_t key, uint32_t time);

	uint32_t refused[REFUSED]; // the keys that are held down and do not count, or 0
	uint32_t waits; // the one that is not held for long enough yet, or 0
	struct wl_event_source *timer; // for that one, or NULL
	uint32_t last, last_time; // the key that went up last, and when

	// These are bits of enum wlr_keyboard_modifier.
	uint32_t tapped; // went down, and nothing else since then
	uint32_t once, held; // count for the next key, or until they are pressed again
	uint32_t given; // both of them, as the keyboard knows it
	uint32_t tapped_time;
	uint32_t spends; // the key that they counted for and that is still down, or 0
	int shifts; // how often Shift was tapped in a row
	uint32_t shift_time; // when that was the last time
};

void steady_start(struct server *server);
void steady_finish(struct server *server);
void steady_add(struct steady *steady, struct wlr_keyboard *keyboard,
	void (*use)(struct steady *steady, uint32_t key, uint32_t time));
void steady_remove(struct steady *steady);

// Whether this key does not count, or not yet.
bool steady_keeps(struct steady *steady, uint32_t key, bool down, uint32_t time);
// Before and after a key that counts.
void steady_before(struct steady *steady, uint32_t key, bool down, uint32_t time);
void steady_after(struct steady *steady, uint32_t key, bool down, uint32_t time);

// A button of the mouse, which is like a key for them.
void steady_click(bool down);

bool steady_is_sticky(void);
// These take one of enum change.
void steady_use_sticky(struct server *server, uint32_t change);
void steady_use_slow(struct server *server, uint32_t change);
void steady_use_bounce(struct server *server, uint32_t change);

#endif
