#include "window/outline.h"

#include "base/server.h"
#include "base/text.h"
#include "draw/effects.h"
#include "draw/scene.h"
#include "programs/desktop.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/board.h"
#include "window/choice.h"
#include "window/roster.h"
#include "window/window.h"

enum {
	WIDTH = 4,
};

// The violet of the wings. The scene takes colors that are multiplied with their opacity.
static const float violet[4] = {0x85 / 255.0f, 0x76 / 255.0f, 0xea / 255.0f, 1};
static const float glass[4] = {0x85 / 255.0f / 4, 0x76 / 255.0f / 4, 0xea / 255.0f / 4, 0.25f};

static struct {
	struct wlr_scene_tree *tree; // or NULL
	struct window *raised; // or NULL
	struct wlr_scene_tree *mark; // where it was before
	struct wl_listener change;
} outline;

static void clear(void) {
	if (outline.tree != NULL) {
		wlr_scene_node_destroy(&outline.tree->node);
		outline.tree = NULL;
	}
	if (outline.raised != NULL) {
		// It may be somewhere else by now.
		struct wlr_scene_node *node = &outline.raised->tree->node;
		if (node->parent == outline.mark->node.parent) {
			wlr_scene_node_place_above(node, &outline.mark->node);
		}
		wlr_scene_node_destroy(&outline.mark->node);
		outline.raised = NULL;
		outline.mark = NULL;
	}
}

static void lift(struct window *window) {
	struct wlr_scene_node *node = &window->tree->node;
	outline.mark = wlr_scene_tree_create(node->parent);
	if (outline.mark != NULL) {
		wlr_scene_node_place_below(&outline.mark->node, node);
		wlr_scene_node_raise_to_top(node);
		outline.raised = window;
	}
}

static void show(struct window *window) {
	struct server *server = window->server;
	struct wlr_box box = window_outside(window, window->box);
	int radius = settings()->corners + WIDTH;
	if (window->maximized || window->fullscreen) {
		// The line is inside of it, where it can be seen.
		box = (struct wlr_box){box.x + WIDTH, box.y + WIDTH, box.width - 2 * WIDTH, box.height - 2 * WIDTH};
		radius = 0;
	}
	outline.tree = wlr_scene_tree_create(server->depths[DEPTH_OVERLAY]);
	struct wlr_scene_node *line = outline.tree != NULL ? effects_line(outline.tree) : NULL;
	if (line == NULL) {
		return;
	}
	if (window->seen) {
		lift(window);
	} else {
		// One that was put away has only its place to show.
		struct wlr_scene_rect *rect = wlr_scene_rect_create(outline.tree, box.width, box.height, glass);
		if (rect != NULL) {
			wlr_scene_node_set_position(&rect->node, box.x, box.y);
		}
	}
	const struct wlr_box around = {box.x - WIDTH, box.y - WIDTH, box.width + 2 * WIDTH, box.height + 2 * WIDTH};
	effects_line_place(line, around, radius, WIDTH, violet);
}

// The names of all that can be chosen.
static void list(struct server *server, const struct window *chosen) {
	struct text lines = {0};
	struct window *window;
	int count = 0, number = -1;
	wl_list_for_each(window, &server->windows, link) {
		if (count < ROSTER_MOST && window->identifier != NULL && choice_has(window)) {
			number = window == chosen ? count : number;
			roster_add_window(&lines, window);
			count++;
		}
	}
	if (count > 0 && !lines.failed) {
		board_show(server, lines.bytes, number);
	}
	text_finish(&lines);
}

static void on_change(struct wl_listener *listener, void *data) {
	struct window *window = choice_window();
	clear();
	if (!board_is_open()) {
		board_close();
	}
	if (window != NULL && settings()->choice_list && !desktop_is_there()) {
		list(window->server, window);
	}
	if (window != NULL && settings()->choice_outline && !desktop_is_there()) {
		show(window);
	}
}

void outline_start(struct server *server) {
	outline.change.notify = on_change;
	wl_signal_add(&server->events.choice_change, &outline.change);
}

void outline_finish(struct server *server) {
	clear();
	wl_list_remove(&outline.change.link);
}
