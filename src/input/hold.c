#include "input/hold.h"

#include <float.h>
#include <math.h>
#include <pixman.h>
#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_pointer_constraints_v1.h>
#include <wlr/types/wlr_relative_pointer_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/box.h>
#include <wlr/util/region.h>

#include "base/hear.h"
#include "base/server.h"
#include "input/below.h"
#include "input/grab.h"
#include "input/point.h"
#include "window/choice.h"
#include "window/window.h"

static struct {
	struct server *server;
	struct wlr_pointer_constraints_v1 *wishes;
	struct wlr_relative_pointer_manager_v1 *ways;
	struct wl_event_source *later; // looks again once the library is done, or NULL

	struct wlr_pointer_constraint_v1 *held; // what counts now, or NULL
	const struct window *window; // that it belongs to, or NULL for a layer
	double x, y; // where the pointer stands in the surface
	double beside_x, beside_y; // from the place of the window to that of the surface. That of a layer is 0,0

	struct wl_listener new_wish;
	struct wl_listener pointer_change;
	struct wl_listener keyboard_change;
	struct wl_listener choice_change;
	struct wl_listener pointer_grab;
	struct wl_listener pointer_grab_end;
	struct wl_listener keyboard_grab_end;
	struct wl_listener destroy; // of the one that counts
	struct wl_listener placed; // of its window
} parts;

static bool is_locked(const struct wlr_pointer_constraint_v1 *wish) {
	return wish->type == WLR_POINTER_CONSTRAINT_V1_LOCKED;
}

bool hold_is_on(void) {
	return parts.held != NULL;
}

bool hold_is_still(void) {
	return parts.held != NULL && is_locked(parts.held);
}

// The wish that counts where the pointer and the keyboard are now, or NULL.
static struct wlr_pointer_constraint_v1 *find(void) {
	const struct server *server = parts.server;
	struct wlr_seat *seat = server->seat;
	const struct wlr_seat_pointer_state *state = &seat->pointer_state;
	const struct window *window = server->active;
	if (state->focused_surface == NULL || server->locked || grab_is_on() || choice_is_open() ||
			wlr_seat_pointer_has_grab(seat) || wlr_seat_keyboard_has_grab(seat)) {
		return NULL;
	}
	// A layer that has the keyboard may do the same, such as one that gives the mouse to another computer.
	const struct wlr_surface *surface = server->holder != NULL ? server->holder :
		window != NULL ? window->kind->surface(window) : NULL;
	if (surface == NULL || seat->keyboard_state.focused_surface != surface ||
			wlr_surface_get_root_surface(state->focused_surface) != surface) {
		return NULL;
	}
	struct wlr_pointer_constraint_v1 *wish =
		wlr_pointer_constraints_v1_constraint_for_surface(parts.wishes, state->focused_surface, seat);
	if (wish == NULL || wish == parts.held ||
			pixman_region32_contains_point(&wish->region, (int)floor(state->sx), (int)floor(state->sy), NULL)) {
		return wish;
	}
	return NULL;
}

// The pointer may be on something else by now, and that may want to hold it.
static void look_again(void *data) {
	parts.later = NULL;
	if (parts.server->seat->pointer_state.focused_surface != NULL) {
		wl_signal_emit_mutable(&parts.server->events.let_go, NULL);
	}
	hold_look();
}

static void look_later(void) {
	if (parts.later == NULL) {
		parts.later = wl_event_loop_add_idle(parts.server->loop, look_again, NULL);
	}
}

// A place in the surface.
static void go_to(double x, double y) {
	const struct window *window = parts.window;
	wlr_cursor_warp_closest(parts.server->cursor, NULL, (window != NULL ? window->box.x : 0) + parts.beside_x + x,
		(window != NULL ? window->box.y : 0) + parts.beside_y + y);
}

// A game that opens its menu says where its own pointer is, and there ours comes out.
static void come_out(const struct wlr_pointer_constraint_v1 *wish) {
	const double x = wish->current.cursor_hint.x, y = wish->current.cursor_hint.y;
	const struct wlr_surface *surface = wish->surface;
	// Never outside of it, where it could be on something that no program may click.
	if (wish->current.cursor_hint.enabled && !grab_is_on() && x >= 0 && y >= 0 && x < surface->current.width &&
			y < surface->current.height) {
		go_to(x, y);
	}
}

static void end(bool tell) {
	struct wlr_pointer_constraint_v1 *wish = parts.held;
	if (wish == NULL) {
		return;
	}
	parts.held = NULL;
	wl_list_remove(&parts.destroy.link);
	wl_list_remove(&parts.placed.link);
	if (is_locked(wish)) {
		point_nail(false);
		come_out(wish);
	}
	if (tell) {
		wlr_pointer_constraint_v1_send_deactivated(wish); // One that is good for one time is gone with it.
	}
	look_later();
}

static void on_destroy(struct wl_listener *listener, void *data) {
	end(false);
}

// The window has moved, and the pointer that it holds comes along.
static void on_placed(struct wl_listener *listener, void *data) {
	const struct wlr_surface_state *now = &parts.held->surface->current;
	if (is_locked(parts.held) && now->width > 0 && now->height > 0) {
		parts.x = fmin(parts.x, now->width - 1);
		parts.y = fmin(parts.y, now->height - 1);
		go_to(parts.x, parts.y);
	}
}

static void begin(struct wlr_pointer_constraint_v1 *wish) {
	const struct wlr_seat_pointer_state *state = &parts.server->seat->pointer_state;
	struct window *window = parts.server->holder == NULL ? parts.server->active : NULL;
	parts.held = wish;
	parts.window = window;
	parts.x = state->sx;
	parts.y = state->sy;
	parts.beside_x = parts.server->cursor->x - state->sx - (window != NULL ? window->box.x : 0);
	parts.beside_y = parts.server->cursor->y - state->sy - (window != NULL ? window->box.y : 0);
	wl_signal_add(&wish->events.destroy, &parts.destroy);
	wl_list_init(&parts.placed.link);
	if (window != NULL) {
		wl_signal_add(&window->events.placed, &parts.placed);
	}
	if (is_locked(wish)) {
		point_nail(true);
	}
	wlr_pointer_constraint_v1_send_activated(wish);
}

void hold_look(void) {
	struct wlr_pointer_constraint_v1 *wish = find();
	if (wish != parts.held) {
		end(true);
		if (wish != NULL) {
			begin(wish);
		}
	}
}

static void on_change(struct wl_listener *listener, void *data) {
	hold_look();
}

static void on_grab_end(struct wl_listener *listener, void *data) {
	look_later(); // The library is in the middle of it now.
}

void hold_tell(uint32_t time, double across, double down, double plain_across, double plain_down) {
	if (across != 0 || down != 0 || plain_across != 0 || plain_down != 0) {
		wlr_relative_pointer_manager_v1_send_relative_motion(parts.ways, parts.server->seat, (uint64_t)time * 1000,
			across, down, plain_across, plain_down);
	}
}

// The part of the surface that is nearest, for a pointer that is outside of all of them.
static void come_in(const pixman_region32_t *region, double *x, double *y) {
	const double from_x = *x, from_y = *y;
	double least = DBL_MAX;
	int count;
	const pixman_box32_t *boxes = pixman_region32_rectangles(region, &count);
	for (int at = 0; at < count; at++) {
		const double near_x = fmax(boxes[at].x1, fmin(boxes[at].x2 - 1, from_x));
		const double near_y = fmax(boxes[at].y1, fmin(boxes[at].y2 - 1, from_y));
		const double away = hypot(near_x - from_x, near_y - from_y);
		if (away < least) {
			least = away;
			*x = near_x;
			*y = near_y;
		}
	}
}

bool hold_allows(double *x, double *y) {
	hold_look();
	if (parts.held == NULL) {
		return true;
	}
	if (is_locked(parts.held)) {
		return false;
	}
	const struct wlr_cursor *cursor = parts.server->cursor;
	const struct wlr_surface *surface = parts.held->surface;
	const struct below below = below_at(parts.server, cursor->x, cursor->y);
	if (below.surface != surface) {
		return true; // Something else came over it, and the program hears of that with the next step.
	}
	// Without a wish for a part of it the region has no end.
	pixman_region32_t region;
	pixman_region32_init(&region);
	pixman_region32_intersect_rect(&region, &parts.held->region, 0, 0, (unsigned)surface->current.width,
		(unsigned)surface->current.height);
	if (!pixman_region32_empty(&region)) {
		const double left = cursor->x - below.x, top = cursor->y - below.y;
		double in_x = *x - left, in_y = *y - top;
		if (!wlr_region_confine(&region, below.x, below.y, in_x, in_y, &in_x, &in_y)) {
			come_in(&region, &in_x, &in_y);
		}
		*x = left + in_x;
		*y = top + in_y;
	}
	pixman_region32_fini(&region);
	return true;
}

void hold_start(struct server *server) {
	struct wlr_seat *seat = server->seat;
	parts.server = server;
	parts.wishes = wlr_pointer_constraints_v1_create(server->display);
	parts.ways = wlr_relative_pointer_manager_v1_create(server->display);
	if (parts.wishes == NULL || parts.ways == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	parts.destroy.notify = on_destroy;
	parts.placed.notify = on_placed;
	hear(&parts.wishes->events.new_constraint, &parts.new_wish, on_change);
	hear(&seat->pointer_state.events.focus_change, &parts.pointer_change, on_change);
	hear(&seat->keyboard_state.events.focus_change, &parts.keyboard_change, on_change);
	hear(&server->events.choice_change, &parts.choice_change, on_change);
	hear(&seat->events.pointer_grab_begin, &parts.pointer_grab, on_change);
	hear(&seat->events.pointer_grab_end, &parts.pointer_grab_end, on_grab_end);
	hear(&seat->events.keyboard_grab_end, &parts.keyboard_grab_end, on_grab_end);
}

void hold_finish(struct server *server) {
	end(false);
	if (parts.later != NULL) {
		wl_event_source_remove(parts.later);
	}
	wl_list_remove(&parts.new_wish.link);
	wl_list_remove(&parts.pointer_change.link);
	wl_list_remove(&parts.keyboard_change.link);
	wl_list_remove(&parts.choice_change.link);
	wl_list_remove(&parts.pointer_grab.link);
	wl_list_remove(&parts.pointer_grab_end.link);
	wl_list_remove(&parts.keyboard_grab_end.link);
}
