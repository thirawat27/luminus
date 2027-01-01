#include "input/press.h"

#include <linux/input-event-codes.h>
#include <math.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_seat.h>

#include "input/below.h"
#include "input/grab.h"
#include "input/hold.h"
#include "programs/layer.h"
#include "settings/settings.h"
#include "settings/trigger.h"
#include "window/adjust.h"
#include "window/board.h"
#include "window/choice.h"
#include "window/desk.h"
#include "window/frame.h"
#include "window/glide.h"
#include "window/window.h"

enum {
	TURN = 120, // that a wheel says for each of its steps
	FINGERS = 30, // points that two fingers move for the same
	STEPS = 10, // at once at most, whatever a device says
	ROOM = 4, // points between both clicks of a double one
};

static double scrolled[2]; // the part of a step that is left, for each direction

struct click {
	uint32_t button, time;
	const struct window *window; // only to compare it
	enum trigger_place place;
	double x, y;
};

void press_use(struct server *server, const struct below *below) {
	struct window *window = below_window(below);
	struct screen *screen = screens_at(server, server->cursor->x, server->cursor->y);
	server->screen = screen != NULL ? screen : server->screen;
	adjust_end();
	if (window != NULL || below->surface == NULL) {
		choice_cancel();
	}
	layers_clicked(server, window == NULL ? below->surface : NULL);
	if (window != NULL && server->active != window) {
		desk_use(server, window);
	}
}

static void press_frame(struct window *window, uint32_t button, bool twice) {
	const double x = window->server->cursor->x, y = window->server->cursor->y;
	struct window *tab = frame_tab_at(window, x, y);
	if (button == BTN_MIDDLE && tab != NULL) {
		tab->kind->close(tab);
	}
	if (button == BTN_RIGHT) {
		frame_ask_menu(window, x, y);
	}
	struct grip grip = button == BTN_LEFT ? frame_press(twice) : (struct grip){0};
	if (grip.kind == GRIP_MOVE) {
		grab_move(window);
	} else if (grip.kind == GRIP_RESIZE) {
		grab_resize(window, grip.edges);
	} else if (grip.kind == GRIP_TAB && grip.window != NULL) {
		desk_use(window->server, grip.window);
		grab_tab(grip.window);
	}
}

static uint32_t held_keys(const struct server *server) {
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
	const uint32_t all = WLR_MODIFIER_SHIFT | WLR_MODIFIER_CTRL | WLR_MODIFIER_ALT | WLR_MODIFIER_LOGO;
	return keyboard != NULL ? wlr_keyboard_get_modifiers(keyboard) & all : 0;
}

// Most mice call the buttons at their side by other names than what they are for.
static int name_of(uint32_t button) {
	switch (button) {
	case BTN_LEFT:
		return MOUSE_LEFT;
	case BTN_MIDDLE:
		return MOUSE_MIDDLE;
	case BTN_RIGHT:
		return MOUSE_RIGHT;
	case BTN_SIDE:
	case BTN_BACK:
		return MOUSE_BACK;
	case BTN_EXTRA:
	case BTN_FORWARD:
		return MOUSE_FORWARD;
	default:
		return -1;
	}
}

static bool is_free(const struct server *server) {
	return !server->locked && !grab_is_on();
}

// A layer that keeps the keyboard for itself also keeps this, as it does with the keys, and so does a window that has been
// given all of them. Only lines with "always" count then.
static bool is_kept(const struct server *server) {
	return server->holder != NULL || (server->active != NULL && window_has_all_keys(server->active));
}

// Buttons and tabs do what they are for, and only a wheel does the same there as on the title.
static enum trigger_place place_of(const struct server *server, const struct below *below, bool by_wheel) {
	const struct window *window = below_window(below);
	if (below->surface != NULL || (window == NULL && below->owner != NULL)) {
		return PLACE_ANY;
	}
	if (window == NULL) {
		return PLACE_DESKTOP;
	}
	switch (frame_part_at(window, server->cursor->x, server->cursor->y)) {
	case FRAME_BORDER:
		return PLACE_BORDER;
	case FRAME_TITLE:
		return PLACE_TITLE;
	default:
		return by_wheel ? PLACE_TITLE : PLACE_ANY;
	}
}

// Whether this is the second one of two. A third one begins anew.
static bool is_twice(struct click now) {
	static struct click last;
	const bool twice = last.button == now.button && last.window == now.window && last.place == now.place &&
		now.time - last.time < (uint32_t)settings()->double_click && fabs(last.x - now.x) <= ROOM &&
		fabs(last.y - now.y) <= ROOM;
	last = twice ? (struct click){0} : now;
	return twice;
}

static int twice_of(int which) {
	return which == MOUSE_LEFT ? MOUSE_TWICE_LEFT : which == MOUSE_MIDDLE ? MOUSE_TWICE_MIDDLE :
		which == MOUSE_RIGHT ? MOUSE_TWICE_RIGHT : -1;
}

// What is said about this place goes first.
static bool hold(struct server *server, struct trigger trigger, struct window *window) {
	if (trigger.place != PLACE_ANY && trigger_hold(server, trigger, window)) {
		return true;
	}
	trigger.place = PLACE_ANY;
	return trigger_hold(server, trigger, window);
}

bool press(struct server *server, uint32_t button, uint32_t time, bool held) {
	glides_stop(); // so that it hits what it is about
	const double x = server->cursor->x, y = server->cursor->y;
	if (board_click(x, y)) {
		return true;
	}
	struct below below = below_at(server, x, y);
	if (hold_is_still()) {
		// Nobody sees where the pointer is, so what came over it was not meant.
		below.surface = server->seat->pointer_state.focused_surface;
		below.owner = server->holder == NULL ? &server->active->owner : NULL;
	}
	struct window *window = below_window(&below);
	const enum trigger_place place = held ? PLACE_ANY : place_of(server, &below, false);
	press_use(server, &below);
	struct trigger trigger = {TRIGGER_MOUSE, .which = name_of(button), .modifiers = held_keys(server), .place = place,
		.always = is_kept(server)};
	struct trigger second = trigger;
	second.which = twice_of(trigger.which);
	const bool twice = is_twice((struct click){button, time, window, place, x, y});
	if (is_free(server) && ((twice && hold(server, second, window)) || hold(server, trigger, window))) {
		return true;
	}
	if (window == NULL || below.surface != NULL) {
		return false;
	}
	press_frame(window, button, twice);
	return true;
}

bool press_scroll(struct server *server, const struct wlr_pointer_axis_event *event) {
	const bool across = event->orientation == WL_POINTER_AXIS_HORIZONTAL_SCROLL;
	const double steps = event->delta_discrete != 0 ? (double)event->delta_discrete / TURN : event->delta / FINGERS;
	if (board_is_open()) {
		static double turned;
		turned = across ? 0 : turned + fmax(-STEPS, fmin(STEPS, steps));
		board_scroll(server->cursor->x, server->cursor->y, (int)turned);
		turned -= trunc(turned);
		return true;
	}
	const struct below below = below_at(server, server->cursor->x, server->cursor->y);
	struct trigger trigger = {TRIGGER_MOUSE, .modifiers = held_keys(server), .place = place_of(server, &below, true),
		.which = across ? (steps < 0 ? MOUSE_TO_LEFT : MOUSE_TO_RIGHT) : (steps < 0 ? MOUSE_UP : MOUSE_DOWN), .always = is_kept(server)};
	if (trigger.place != PLACE_ANY && !trigger_is_set(trigger)) {
		trigger.place = PLACE_ANY;
	}
	struct window *window = trigger.place != PLACE_ANY ? below_window(&below) : NULL;
	double *left = &scrolled[across ? 1 : 0];
	if (steps == 0 || !is_free(server) || !trigger_is_set(trigger)) {
		*left = 0;
		return false;
	}
	// The other way it begins anew.
	*left = fmax(-STEPS, fmin(STEPS, (*left < 0) == (steps < 0) ? *left + steps : steps));
	for (; fabs(*left) >= 1; *left -= copysign(1, *left)) {
		trigger_do_with(server, trigger, window);
	}
	return true;
}
