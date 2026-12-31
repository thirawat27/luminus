#include "input/number.h"

#include <linux/input-event-codes.h>
#include <math.h>
#include <time.h>
#include <wlr/types/wlr_keyboard.h>

#include "base/server.h"
#include "input/ghost.h"
#include "settings/deed.h"
#include "settings/settings.h"

enum {
	STEP = 10, // milliseconds between two moves
	START = 1000, // milliseconds until it is as fast as it gets
};

enum work {
	WORK_MOVE,
	WORK_CLICK,
	WORK_TWICE,
	WORK_HOLD, // the button, for dragging
	WORK_LET_GO,
	WORK_BUTTON, // which one it is from now on
};

static const struct {
	uint32_t key;
	enum work work;
	int across, down;
	uint32_t button;
} keys[] = {
	{KEY_KP7, WORK_MOVE, -1, -1, 0},
	{KEY_KP8, WORK_MOVE, 0, -1, 0},
	{KEY_KP9, WORK_MOVE, 1, -1, 0},
	{KEY_KP4, WORK_MOVE, -1, 0, 0},
	{KEY_KP6, WORK_MOVE, 1, 0, 0},
	{KEY_KP1, WORK_MOVE, -1, 1, 0},
	{KEY_KP2, WORK_MOVE, 0, 1, 0},
	{KEY_KP3, WORK_MOVE, 1, 1, 0},
	{KEY_KP5, WORK_CLICK, 0, 0, 0},
	{KEY_KPPLUS, WORK_TWICE, 0, 0, 0},
	{KEY_KP0, WORK_HOLD, 0, 0, 0},
	{KEY_KPDOT, WORK_LET_GO, 0, 0, 0},
	{KEY_KPSLASH, WORK_BUTTON, 0, 0, BTN_LEFT},
	{KEY_KPASTERISK, WORK_BUTTON, 0, 0, BTN_MIDDLE},
	{KEY_KPMINUS, WORK_BUTTON, 0, 0, BTN_RIGHT},
};

enum { KEYS = sizeof(keys) / sizeof(keys[0]) };

static struct {
	struct server *server;
	bool on, wanted; // now, and what the settings said last
	uint32_t taken; // one bit for each of the keys that is down and went to us
	uint32_t moving; // those of them that move the pointer
	uint32_t button; // for the next click
	uint32_t pressed; // the button that is down, or 0
	uint32_t since; // when the first of them began to move the pointer
	struct wl_event_source *timer; // or NULL

	struct wl_listener settings_change;
	struct wl_listener lock_change;
} parts;

static uint32_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (uint32_t)(time.tv_sec * 1000 + time.tv_nsec / 1000000);
}

static void let_button_go(uint32_t time) {
	if (parts.pressed != 0) {
		const uint32_t button = parts.pressed;
		parts.pressed = 0;
		ghost_press(button, false, time);
	}
}

static void press_button(uint32_t time) {
	let_button_go(time);
	parts.pressed = parts.button;
	ghost_press(parts.button, true, time);
}

// One step of all keys that are held. Slowly at first, so that a tap is a small step. Whether there was any.
static bool move(uint32_t time) {
	int across = 0, down = 0;
	for (int at = 0; at < KEYS; at++) {
		if ((parts.moving & 1u << at) != 0) {
			across += keys[at].across;
			down += keys[at].down;
		}
	}
	const double length = hypot(across, down);
	if (length == 0) {
		return false;
	}
	const double part = fmin((double)(time - parts.since) / START, 1);
	const double way = fmax(settings()->mouse_keys_speed * part * STEP / 1000, 1) / length;
	ghost_move(across * way, down * way, time);
	return true;
}

static int on_step(void *data) {
	if (move(now())) {
		wl_event_source_timer_update(parts.timer, STEP);
	}
	return 0;
}

static void begin(int at, uint32_t time) {
	switch (keys[at].work) {
	case WORK_MOVE:
		parts.moving |= 1u << at;
		parts.since = now();
		if (move(parts.since) && parts.timer != NULL) {
			wl_event_source_timer_update(parts.timer, STEP);
		}
		break;
	case WORK_CLICK:
	case WORK_HOLD:
		press_button(time);
		break;
	case WORK_TWICE:
		for (int click = 0; click < 2; click++) {
			press_button(time);
			let_button_go(time);
		}
		break;
	case WORK_LET_GO:
		let_button_go(time);
		break;
	case WORK_BUTTON:
		parts.button = keys[at].button;
		break;
	}
}

bool numbers_take(struct wlr_keyboard *keyboard, uint32_t key, bool down, uint32_t time) {
	int at = 0;
	while (at < KEYS && keys[at].key != key) {
		at++;
	}
	if (at == KEYS) {
		return false;
	}
	const uint32_t bit = 1u << at;
	if (!down) {
		const bool ours = (parts.taken & bit) != 0;
		parts.taken &= ~bit;
		parts.moving &= ~bit;
		if (ours && keys[at].work == WORK_CLICK) {
			let_button_go(time);
		}
		return ours;
	}
	// On a lock screen somebody may need the numbers, and together with Super they are keys of ours.
	if (!parts.on || parts.server->locked ||
			(wlr_keyboard_get_modifiers(keyboard) & (WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT | WLR_MODIFIER_LOGO)) != 0) {
		return false;
	}
	parts.taken |= bit;
	begin(at, time);
	return true;
}

// The keys are still ours until they go up, but they do nothing more.
static void let_all_go(void) {
	parts.moving = 0;
	let_button_go(now());
}

void numbers_use(struct server *server, uint32_t change) {
	parts.on = change == CHANGE_OTHER ? !parts.on : change == CHANGE_ON;
	parts.button = BTN_LEFT;
	let_all_go();
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	if (parts.wanted != settings()->mouse_keys) {
		parts.wanted = settings()->mouse_keys;
		numbers_use(parts.server, parts.wanted ? CHANGE_ON : CHANGE_OFF);
	}
}

static void on_lock_change(struct wl_listener *listener, void *data) {
	let_all_go();
}

void numbers_start(struct server *server) {
	parts.server = server;
	parts.on = parts.wanted = settings()->mouse_keys;
	parts.button = BTN_LEFT;
	parts.timer = wl_event_loop_add_timer(server->loop, on_step, NULL);
	parts.settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
	parts.lock_change.notify = on_lock_change;
	wl_signal_add(&server->events.lock_change, &parts.lock_change);
}

void numbers_finish(struct server *server) {
	wl_list_remove(&parts.settings_change.link);
	wl_list_remove(&parts.lock_change.link);
	if (parts.timer != NULL) {
		wl_event_source_remove(parts.timer);
	}
}
