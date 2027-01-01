#include "window/moves.h"

#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#include "base/hear.h"
#include "base/server.h"
#include "draw/scene.h"
#include "motion/act.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/goal.h"
#include "window/window.h"

enum { PATIENCE = 500 }; // milliseconds in which the program has to show its new size

// A window that is about to have another place.
struct move {
	struct wl_list link; // all
	struct window *window;
	enum event event;
	bool asked; // and by now somebody wants it
	struct wlr_box before;
	int64_t since;
	struct wl_listener placed;
	struct wl_listener hidden;
};

static struct wl_list all = {&all, &all};
static struct wl_listener window_opens;

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

static struct wlr_box box_of(const struct window *window) {
	struct wlr_box box = window_outside(window, window->box);
	box.height -= window_is_rolled(window) ? window->box.height : 0;
	return box;
}

static enum depth depth_of(const struct window *window) {
	for (int depth = 0; depth < DEPTH_COUNT; depth++) {
		if (window->tree->node.parent == window->server->depths[depth]) {
			return (enum depth)depth;
		}
	}
	return DEPTH_WINDOWS;
}

// It, and then the dialogs of it, from the back to the front.
static void each_window(void *data, void (*add)(struct copy *copy, struct wlr_scene_node *node), struct copy *copy) {
	struct window *window = data, *other;
	if (window_is_drawn(window)) {
		add(copy, &window->tree->node);
	}
	wl_list_for_each_reverse(other, &window->server->windows, link) {
		const struct window *of = other->parent;
		while (of != NULL && of != window) {
			of = of->parent;
		}
		if (of == window && window_is_drawn(other)) {
			add(copy, &other->tree->node);
		}
	}
}

static void each_inside(void *data, void (*add)(struct copy *copy, struct wlr_scene_node *node), struct copy *copy) {
	const struct window *window = data;
	if (window_is_drawn(window) && window->inside != NULL) {
		add(copy, &window->inside->node);
	}
}

static void shift(void *data, int x, int y) {
	struct window *window = data;
	window->off_x = x;
	window->off_y = y;
	window_slide(window);
}

static void on_land(void *data) {
	struct window *window = data;
	if (window->space != NULL) {
		goal_land(window, window->space->screen);
	}
}

static struct subject subject_of(struct window *window) {
	const bool round = window_is_titled(window) && !window->maximized && !window->fullscreen;
	struct subject subject = {.key = window, .where = where_window(window), .depth = depth_of(window),
		.here = box_of(window), .corners = round ? settings()->corners : 0, .down = -1, .each = each_window,
		.shift = shift, .data = window};
	// What goes to a bar is seen to go behind it.
	subject.depth = subject.depth > DEPTH_WINDOWS_ON_TOP ? DEPTH_WINDOWS_ON_TOP : subject.depth;
	if (window->space != NULL) {
		subject.goal = goal_of(window_root(window), window->space->screen);
	}
	return subject;
}

static bool can_be_seen(const struct window *window) {
	return window->seen && window_is_drawn(window) && window->space != NULL;
}

// Its dialogs go with it, and not in a way of their own.
static void end_dialogs(const struct window *window) {
	struct window *other;
	wl_list_for_each(other, &window->server->windows, link) {
		if (other != window && window_root(other) == window) {
			act_end(other);
		}
	}
}

// From one place to another

static void forget(struct move *move) {
	wl_list_remove(&move->link);
	wl_list_remove(&move->placed.link);
	wl_list_remove(&move->hidden.link);
	free(move);
}

static void go(struct move *move) {
	struct window *window = move->window;
	struct subject subject = subject_of(window);
	const bool other_size = move->before.width != subject.here.width || move->before.height != subject.here.height;
	const enum event event = move->event == EVENT_MOVE && other_size ? EVENT_RESIZE : move->event;
	subject.before = move->before;
	move->asked = false;
	if (can_be_seen(window)) {
		act(window->server, event, FLOW_BETWEEN, &subject);
	}
}

static void on_placed(struct wl_listener *listener, void *data) {
	struct move *move = wl_container_of(listener, move, placed);
	struct window *window = move->window;
	const struct wlr_box box = box_of(window);
	if (wlr_box_equal(&box, &move->before)) {
		return;
	}
	if (move->asked && now() - move->since <= PATIENCE && !window->carried && !window->resized) {
		go(move);
		move->before = box;
		return;
	}
	act_follow(window, box);
	if (!act_is_on(window)) {
		forget(move);
	}
}

static void on_hidden(struct wl_listener *listener, void *data) {
	struct move *move = wl_container_of(listener, move, hidden);
	forget(move);
}

static struct move *move_of(struct window *window) {
	struct move *move;
	wl_list_for_each(move, &all, link) {
		if (move->window == window) {
			return move;
		}
	}
	move = calloc(1, sizeof(*move));
	if (move != NULL) {
		move->window = window;
		hear(&window->events.placed, &move->placed, on_placed);
		hear(&window->events.hidden, &move->hidden, on_hidden);
		wl_list_insert(&all, &move->link);
	}
	return move;
}

void move_begin(struct window *window, enum event event) {
	if (!settings_animated() || !window->opened || !can_be_seen(window) || window->carried || window->resized ||
			window->server->locked) {
		return;
	}
	struct move *move = move_of(window);
	if (move != NULL) {
		move->event = event;
		move->asked = true;
		move->before = box_of(window);
		move->since = now();
	}
}

// Coming and going

void move_in(struct window *window, enum event event) {
	if (can_be_seen(window)) {
		const struct subject subject = subject_of(window);
		end_dialogs(window);
		if (act(window->server, event, FLOW_IN, &subject)) {
			struct move *move = move_of(window); // It may get another place meanwhile.
			if (move != NULL && !move->asked) {
				move->before = box_of(window);
			}
		}
	}
}

void move_out(struct window *window, enum event event, int across) {
	if (can_be_seen(window)) {
		struct subject subject = subject_of(window);
		subject.across = across;
		subject.down = 1;
		subject.lands = on_land;
		end_dialogs(window);
		act(window->server, event, FLOW_OUT, &subject);
	}
}

void move_close(struct window *window) {
	if (can_be_seen(window)) {
		struct subject subject = subject_of(window);
		subject.down = 1;
		act(window->server, window->parent != NULL ? EVENT_DIALOG : EVENT_CLOSE, FLOW_OUT, &subject);
	}
	act_forget(window);
}

void move_roll(struct window *window, bool up) {
	if (can_be_seen(window)) {
		struct subject subject = subject_of(window);
		subject.here = window->box;
		subject.each = each_inside;
		subject.shift = NULL;
		subject.down = up ? -1 : 1;
		act(window->server, EVENT_ROLL, up ? FLOW_OUT : FLOW_IN, &subject);
	}
}

static void on_window_opens(struct wl_listener *listener, void *data) {
	struct window *window = data;
	window->opened = true;
	move_in(window, window->parent != NULL ? EVENT_DIALOG : EVENT_OPEN);
}

// Only to look at

void move_preview(struct window *window, enum event event) {
	const unsigned flows = events_row(event)->flows;
	if (!can_be_seen(window)) {
		return;
	}
	struct subject subject = subject_of(window);
	const enum flow flow = (flows & FLOW_OUT) != 0 ? FLOW_OUT : (flows & FLOW_IN) != 0 ? FLOW_IN : FLOW_BETWEEN;
	subject.before = subject.here;
	subject.before.width /= 2;
	subject.before.height /= 2;
	subject.down = flow == FLOW_OUT ? 1 : -1;
	if (!act_is_on(window)) {
		act_preview(window->server, event, flow, &subject);
	}
}

void moves_start(struct server *server) {
	hear(&server->events.window_opens, &window_opens, on_window_opens);
}

void moves_finish(struct server *server) {
	struct move *move, *next;
	acts_stop();
	wl_list_for_each_safe(move, next, &all, link) {
		forget(move);
	}
	wl_list_remove(&window_opens.link);
}
