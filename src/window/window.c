#include "window/window.h"

#include <stdlib.h>
#include <wlr/util/edges.h>

#include "draw/scene.h"
#include "settings/settings.h"

enum {
	SMALLEST = 32, // so that it can always be seen and grabbed
	LARGEST = 1 << 14, // as wide and as high as a screen can be, and never near the largest number
};

void window_init(struct window *window, struct server *server, const struct window_kind *kind, void *own) {
	*window = (struct window){.owner = OWNER_WINDOW, .server = server, .kind = kind, .own = own};
	window->tree = wlr_scene_tree_create(server->depths[DEPTH_WINDOWS]);
	window->tree->node.data = window;
	wlr_scene_node_set_enabled(&window->tree->node, false);
	wl_list_init(&window->link);
	wl_signal_init(&window->events.change);
	wl_signal_init(&window->events.placed);
	wl_signal_init(&window->events.hidden);
}

void window_finish(struct window *window) {
	free(window->tag);
	wlr_scene_node_destroy(&window->tree->node);
}

static void show_place(struct window *window) {
	const bool moves = window->space != NULL && !window_root(window)->everywhere && !window->carried;
	wlr_scene_node_set_position(&window->tree->node, window->box.x + window->off_x +
		(moves ? window->space->away : 0), window->box.y + window->off_y + (moves ? window->space->down : 0));
}

static void put(struct window *window, int x, int y) {
	window->box.x = x;
	window->box.y = y;
	show_place(window);
	wl_signal_emit_mutable(&window->events.placed, window);
}

static bool same_size(const struct wlr_box *one, const struct wlr_box *other) {
	return one->width == other->width && one->height == other->height;
}

void window_place(struct window *window, struct wlr_box box) {
	window->wanted = box;
	// While it is resized the pointer is faster than the program. It gets the next size once it has shown the last one.
	if (window->resized && window->waiting != 0) {
		return;
	}
	bool only_moves = same_size(&box, &window->box) && window->waiting == 0;
	uint32_t number = window->kind->place(window, &box);
	if (only_moves || number == 0) {
		window->waiting = 0;
		window->box = box;
		put(window, box.x, box.y);
		return;
	}
	window->waiting = number;
}

void window_move(struct window *window, int x, int y) {
	if (window->waiting == 0) {
		window->wanted = window->box;
	}
	window->wanted.x = x;
	window->wanted.y = y;
	window->waiting = 0;
	put(window, x, y);
}

// A program can say that its window is as large as the largest number, or smaller than nothing.
static int real_size(int size) {
	return size < 1 ? 1 : size > LARGEST ? LARGEST : size;
}

void window_begins(struct window *window, int width, int height) {
	window->box.width = real_size(width);
	window->box.height = real_size(height);
}

void window_answered(struct window *window, int width, int height, uint32_t number) {
	width = real_size(width);
	height = real_size(height);
	bool answers = window->waiting != 0 && (int32_t)(number - window->waiting) >= 0;
	if (window->waiting == 0 && !window->resized && (width != window->box.width || height != window->box.height)) {
		// It has chosen this size itself.
		window->wanted = (struct wlr_box){window->box.x, window->box.y, width, height};
	}
	window->box.width = width;
	window->box.height = height;
	if (window->resized || answers) {
		// It may be smaller than asked. The edge that the pointer does not hold stays where it is.
		const struct wlr_box *wanted = &window->wanted;
		put(window, (window->edges & WLR_EDGE_LEFT) != 0 ? wanted->x + wanted->width - width : wanted->x,
			(window->edges & WLR_EDGE_TOP) != 0 ? wanted->y + wanted->height - height : wanted->y);
	} else {
		wl_signal_emit_mutable(&window->events.placed, window);
	}
	if (!answers) {
		return;
	}
	window->waiting = 0;
	if (window->resized && !same_size(&window->wanted, &window->box)) {
		uint32_t next = window->kind->place(window, &window->wanted);
		// A program that never takes a size, such as a terminal with whole letters, is not asked for it again and again.
		window->waiting = next != number ? next : 0;
	}
}

void window_tell(struct window *window) {
	window->kind->tell(window);
	wl_signal_emit_mutable(&window->events.change, window);
}

struct window *window_meant(const struct server *server) {
	return server->meant != NULL ? server->meant : server->active;
}

struct window *window_root(struct window *window) {
	while (window->parent != NULL) {
		window = window->parent;
	}
	return window;
}

bool window_fills(const struct window *window) {
	return window->maximized || window->fullscreen || window->tile.on || window->side != 0;
}

void window_slide(struct window *window) {
	show_place(window);
	wlr_scene_node_set_enabled(&window->tree->node, window_is_drawn(window));
}

bool window_is_minimized(const struct window *window) {
	while (window != NULL && !window->minimized) {
		window = window->parent;
	}
	return window != NULL;
}

bool window_is_drawn(const struct window *window) {
	const bool passes = window->shown && window->space != NULL && window->space->passes && !window_is_minimized(window);
	return (window->seen || passes) && !window->tile.waits && !window->covered;
}

bool window_is_titled(const struct window *window) {
	return window->framed || window->tab != NULL;
}

bool window_can_resize(const struct window *window) {
	const struct limits limits = window->kind->limits(window);
	return limits.most_width == 0 || limits.most_width > limits.least_width || limits.most_height == 0 ||
		limits.most_height > limits.least_height;
}

bool window_is_dialog(const struct window *window) {
	return window->parent != NULL || !window_can_resize(window);
}

bool window_can_roll(const struct window *window) {
	return window_margins(window).top > 0 && !window_fills(window);
}

bool window_is_rolled(const struct window *window) {
	return window->rolled && window_can_roll(window);
}

bool window_has_all_keys(const struct window *window) {
	return window->takes_keys || (window->asks_keys && !window->keeps_no_keys);
}

struct margins window_margins(const struct window *window) {
	int height = window->server->title_height;
	if (!window_is_titled(window) || window->fullscreen || height == 0) {
		return (struct margins){0};
	}
	// With tabs it is needed to go from one to the other.
	if (window->maximized && !settings()->title_filled && window->tab == NULL) {
		return (struct margins){0};
	}
	// The line only goes around a window that does not fill the screen.
	int line = window->maximized ? 0 : settings()->line_width;
	return (struct margins){line, height + line, line, line};
}

struct wlr_box window_outside(const struct window *window, struct wlr_box box) {
	const struct margins margins = window_margins(window);
	return (struct wlr_box){box.x - margins.left, box.y - margins.top, box.width + margins.left + margins.right,
		box.height + margins.top + margins.bottom};
}

// On a small screen the gaps and the title can need more than there is. No program takes a size below nothing.
struct wlr_box window_inside(const struct window *window, struct wlr_box box) {
	const struct margins margins = window_margins(window);
	const int width = box.width - margins.left - margins.right, height = box.height - margins.top - margins.bottom;
	return (struct wlr_box){box.x + margins.left, box.y + margins.top, width > 0 ? width : SMALLEST,
		height > 0 ? height : SMALLEST};
}

static int between(int value, int least, int most) {
	least = least < SMALLEST ? SMALLEST : least > LARGEST ? LARGEST : least;
	if (value < least) {
		return least;
	}
	return most > 0 && value > most ? most : value;
}

struct wlr_box window_within_limits(const struct window *window, struct wlr_box box, uint32_t edges) {
	struct limits limits = window->kind->limits(window);
	int width = between(box.width, limits.least_width, limits.most_width);
	int height = between(box.height, limits.least_height, limits.most_height);
	if ((edges & WLR_EDGE_LEFT) != 0) {
		box.x += box.width - width;
	}
	if ((edges & WLR_EDGE_TOP) != 0) {
		box.y += box.height - height;
	}
	box.width = width;
	box.height = height;
	return box;
}

struct where where_window(const struct window *window) {
	struct where where = where_space(window->space);
	where.window = window;
	return where;
}
