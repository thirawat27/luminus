#include "input/dwell.h"

#include <linux/input-event-codes.h>
#include <math.h>
#include <time.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_seat.h>

#include "base/server.h"
#include "input/ghost.h"
#include "settings/deed.h"
#include "settings/settings.h"

enum {
	USUAL = 1000, // milliseconds, when only a key asks for it
	NEAR = 8, // points that a hand may tremble
};

static struct {
	struct server *server;
	int after, wanted; // milliseconds now, or 0, and what the settings said last
	double x, y; // where it began to rest
	enum dwell next;
	bool holds; // the left button is down because of us
	struct wl_event_source *timer; // or NULL

	struct wl_listener motion;
	struct wl_listener motion_absolute;
	struct wl_listener button;
	struct wl_listener settings_change;
	struct wl_listener lock_change;
} parts;

static void wait_for(int time) {
	if (parts.timer != NULL) {
		wl_event_source_timer_update(parts.timer, time);
	}
}

static void click(uint32_t button, uint32_t time) {
	ghost_press(button, true, time);
	ghost_press(button, false, time);
}

static void let_go(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	if (parts.holds) {
		parts.holds = false;
		ghost_press(BTN_LEFT, false, (uint32_t)(time.tv_sec * 1000 + time.tv_nsec / 1000000));
	}
}

static int on_rest(void *data) {
	if (parts.after == 0) {
		return 0;
	}
	if (parts.holds) {
		let_go();
		return 0;
	}
	if (parts.server->seat->pointer_state.button_count > 0) {
		return 0; // Somebody holds a button.
	}
	struct timespec clock;
	clock_gettime(CLOCK_MONOTONIC, &clock);
	const uint32_t time = (uint32_t)(clock.tv_sec * 1000 + clock.tv_nsec / 1000000);
	const enum dwell kind = parts.next;
	parts.next = DWELL_LEFT; // Before the click, which may be on something that asks for another one.
	switch (kind) {
	case DWELL_DOUBLE:
		click(BTN_LEFT, time);
		// fallthrough
	case DWELL_LEFT:
		click(BTN_LEFT, time);
		break;
	case DWELL_RIGHT:
		click(BTN_RIGHT, time);
		break;
	case DWELL_MIDDLE:
		click(BTN_MIDDLE, time);
		break;
	case DWELL_HOLD:
		parts.holds = true;
		ghost_press(BTN_LEFT, true, time);
		break;
	}
	return 0;
}

// Only a hand does this. A program that moves the pointer does not click with it.
static void rest_here(void) {
	const struct wlr_cursor *cursor = parts.server->cursor;
	if (parts.after > 0 && hypot(cursor->x - parts.x, cursor->y - parts.y) > NEAR) {
		parts.x = cursor->x;
		parts.y = cursor->y;
		wait_for(parts.after);
	}
}

static void on_motion(struct wl_listener *listener, void *data) {
	const struct wlr_pointer_motion_event *event = data;
	if (!ghost_is(event->pointer)) {
		rest_here();
	}
}

static void on_motion_absolute(struct wl_listener *listener, void *data) {
	rest_here();
}

// Somebody can click after all.
static void on_button(struct wl_listener *listener, void *data) {
	const struct wlr_pointer_button_event *event = data;
	if (!ghost_is(event->pointer)) {
		wait_for(0);
		let_go();
	}
}

static void set(int after) {
	parts.after = after;
	parts.next = DWELL_LEFT;
	parts.x = parts.server->cursor->x;
	parts.y = parts.server->cursor->y;
	wait_for(0);
	let_go();
}

void dwell_use(struct server *server, uint32_t change) {
	const bool on = change == CHANGE_OTHER ? parts.after == 0 : change == CHANGE_ON;
	set(!on ? 0 : settings()->rest_click > 0 ? settings()->rest_click : USUAL);
}

void dwell_next(struct server *server, uint32_t kind) {
	parts.next = (enum dwell)kind;
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	if (parts.wanted != settings()->rest_click) {
		parts.wanted = settings()->rest_click;
		set(parts.wanted);
	}
}

// Nothing is dragged onto a lock screen.
static void on_lock_change(struct wl_listener *listener, void *data) {
	parts.next = DWELL_LEFT;
	let_go();
}

static void listen(struct wl_signal *signal, struct wl_listener *listener, wl_notify_func_t notify) {
	listener->notify = notify;
	wl_signal_add(signal, listener);
}

void dwell_start(struct server *server) {
	parts.server = server;
	parts.after = parts.wanted = settings()->rest_click;
	parts.timer = wl_event_loop_add_timer(server->loop, on_rest, NULL);
	// After pointer.c, so that the pointer is there already.
	listen(&server->cursor->events.motion, &parts.motion, on_motion);
	listen(&server->cursor->events.motion_absolute, &parts.motion_absolute, on_motion_absolute);
	listen(&server->cursor->events.button, &parts.button, on_button);
	listen(&server->events.settings_change, &parts.settings_change, on_settings_change);
	listen(&server->events.lock_change, &parts.lock_change, on_lock_change);
}

void dwell_finish(struct server *server) {
	wl_list_remove(&parts.motion.link);
	wl_list_remove(&parts.motion_absolute.link);
	wl_list_remove(&parts.button.link);
	wl_list_remove(&parts.settings_change.link);
	wl_list_remove(&parts.lock_change.link);
	if (parts.timer != NULL) {
		wl_event_source_remove(parts.timer);
	}
}
