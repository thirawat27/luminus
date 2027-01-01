#include "window/goal.h"

#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>

#include "base/hear.h"
#include "base/server.h"
#include "draw/scene.h"
#include "screen/screen.h"
#include "window/window.h"

enum { MOST = 16 }; // bars that one window can have a button on

struct goal {
	struct wl_list link; // all
	struct window *window;
	struct wlr_surface *surface;
	struct wlr_box box;
	struct wl_listener surface_destroy;
	struct wl_listener hidden;
};

static struct wl_list all = {&all, &all};

static void drop(struct goal *goal) {
	wl_list_remove(&goal->link);
	wl_list_remove(&goal->surface_destroy.link);
	wl_list_remove(&goal->hidden.link);
	free(goal);
}

static void on_surface_destroy(struct wl_listener *listener, void *data) {
	struct goal *goal = wl_container_of(listener, goal, surface_destroy);
	drop(goal);
}

static void on_hidden(struct wl_listener *listener, void *data) {
	struct goal *goal = wl_container_of(listener, goal, hidden);
	drop(goal);
}

bool goal_set(struct window *window, struct wlr_surface *surface, struct wlr_box box) {
	struct goal *goal, *own = NULL;
	int count = 0;
	wl_list_for_each(goal, &all, link) {
		count += goal->window == window;
		own = goal->window == window && goal->surface == surface ? goal : own;
	}
	if (box.width <= 0 || box.height <= 0) {
		if (own != NULL) {
			drop(own);
		}
		return true;
	}
	if (own == NULL) {
		own = count < MOST ? calloc(1, sizeof(*own)) : NULL;
		if (own == NULL) {
			return false;
		}
		own->window = window;
		own->surface = surface;
		hear(&surface->events.destroy, &own->surface_destroy, on_surface_destroy);
		hear(&window->events.hidden, &own->hidden, on_hidden);
		wl_list_insert(&all, &own->link);
	}
	own->box = box;
	return true;
}

struct search {
	const struct wlr_surface *surface;
	int x, y;
	bool found;
};

static void look_at(struct wlr_scene_buffer *buffer, int x, int y, void *data) {
	struct search *search = data;
	const struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(buffer);
	if (!search->found && surface != NULL && surface->surface == search->surface) {
		search->x = x;
		search->y = y;
		search->found = true;
	}
}

static const struct goal *find(const struct window *window, const struct screen *screen, struct wlr_box *box) {
	const struct wlr_box all_of_it = screens_box(window->server, screen);
	const struct goal *goal;
	wl_list_for_each(goal, &all, link) {
		struct search search = {.surface = goal->surface};
		struct wlr_box both;
		if (goal->window != window) {
			continue;
		}
		// Only one that is seen now, wherever its bar is.
		for (int depth = 0; depth < DEPTH_LOCK && !search.found; depth++) {
			wlr_scene_node_for_each_buffer(&window->server->depths[depth]->node, look_at, &search);
		}
		*box = (struct wlr_box){search.x + goal->box.x, search.y + goal->box.y, goal->box.width, goal->box.height};
		if (search.found && wlr_box_intersection(&both, box, &all_of_it)) {
			return goal;
		}
	}
	return NULL;
}

struct wlr_box goal_of(const struct window *window, const struct screen *screen) {
	struct wlr_box box;
	return find(window, screen, &box) != NULL ? box : (struct wlr_box){0};
}

void goal_land(struct window *window, const struct screen *screen) {
	struct wlr_box box;
	const struct goal *goal = find(window, screen, &box);
	if (goal != NULL) {
		struct landing landing = {window, goal->surface};
		wl_signal_emit_mutable(&window->server->events.landed, &landing);
	}
}
