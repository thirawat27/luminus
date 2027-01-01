#include "programs/frames.h"

#include <wlr/render/dmabuf.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_gamma_control_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/transform.h>

#include "base/server.h"
#include "base/text.h"
#include "draw/background.h"
#include "draw/scene.h"
#include "screen/screen.h"
#include "window/window.h"

// Everything on a screen, from the front to the window that fills it.
struct search {
	struct wlr_box screen;
	const struct wlr_scene_node *window; // its tree
	bool found; // the window, so that what comes now is behind it
	int before; // how much is in front of it
	int parts; // of the window
	const struct wlr_scene_buffer *part; // the last one, or NULL when it is no picture
	struct wlr_box place; // of that one
};

// False when nothing of it is seen, wherever it is.
static bool find_box(struct wlr_scene_node *node, struct wlr_box *box) {
	if (node->type == WLR_SCENE_NODE_RECT) {
		const struct wlr_scene_rect *rect = wlr_scene_rect_from_node(node);
		box->width = rect->width;
		box->height = rect->height;
		return rect->color[3] > 0;
	}
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		const struct wlr_scene_buffer *buffer = wlr_scene_buffer_from_node(node);
		if (buffer->buffer == NULL) {
			return false;
		}
		box->width = buffer->dst_width;
		box->height = buffer->dst_height;
		if (box->width == 0 || box->height == 0) {
			box->width = buffer->buffer->width;
			box->height = buffer->buffer->height;
			wlr_output_transform_coords(buffer->transform, &box->width, &box->height);
		}
		return true;
	}
	// Blur and shadows lie at what they belong to.
	box->width = box->height = 1;
	return true;
}

static void look(struct search *search, struct wlr_scene_node *node, int x, int y, bool inside) {
	if (search->found || !node->enabled) {
		return;
	}
	x += node->x;
	y += node->y;
	if (node->type == WLR_SCENE_NODE_TREE) {
		struct wlr_scene_node *child;
		inside = inside || node == search->window;
		wl_list_for_each_reverse(child, &wlr_scene_tree_from_node(node)->children, link) {
			look(search, child, x, y, inside);
		}
		search->found = search->found || node == search->window;
		return;
	}
	struct wlr_box box = {.x = x, .y = y}, seen;
	if (!find_box(node, &box) || !wlr_box_intersection(&seen, &box, &search->screen)) {
		return;
	}
	if (!inside) {
		search->before++;
		return;
	}
	search->parts++;
	search->part = node->type == WLR_SCENE_NODE_BUFFER ? wlr_scene_buffer_from_node(node) : NULL;
	search->place = box;
}

// Whether each dot of it may have a strength of its own. The name of such a kind of picture begins with an A, or has one
// behind its colors, as in AR24 and RA24.
static bool has_alpha(struct wlr_buffer *buffer) {
	struct wlr_dmabuf_attributes card;
	struct wlr_shm_attributes memory;
	uint32_t kind;
	if (wlr_buffer_get_dmabuf(buffer, &card)) {
		kind = card.format;
	} else if (wlr_buffer_get_shm(buffer, &memory)) {
		kind = memory.format;
	} else {
		return true; // It was copied to the card and is gone, so only what the window says about it counts.
	}
	const char first = (char)(kind & 0xff), second = (char)(kind >> 8 & 0xff);
	return first == 'A' || ((first == 'R' || first == 'B') && second == 'A');
}

static bool shows_through(const struct search *search) {
	const struct wlr_scene_buffer *part = search->part;
	const pixman_box32_t all = {0, 0, search->place.width, search->place.height};
	return part->opacity < 1 || (has_alpha(part->buffer) &&
		pixman_region32_contains_rectangle(&part->opaque_region, &all) != PIXMAN_REGION_IN);
}

static bool is_warmed(const struct server *server, struct wlr_output *output) {
	struct wlr_gamma_control_manager_v1 *manager = server->scene->gamma_control_manager_v1;
	return manager != NULL && wlr_output_get_gamma_size(output) == 0 &&
		wlr_gamma_control_manager_v1_get_control(manager, output) != NULL;
}

const struct window *frames_filling(const struct server *server, const struct screen *screen) {
	const struct window *window;
	wl_list_for_each(window, &server->windows, link) {
		if (window->fullscreen && window->space == screen->space && window_is_drawn(window)) {
			return window;
		}
	}
	return NULL;
}

// The first thing that is in the way. All of this is in the table of docs/scripts.md.
const char *frames_why(struct server *server, struct screen *screen) {
	if (screen->meter.direct) {
		return "";
	}
	const struct window *window = frames_filling(server, screen);
	const uint32_t needs = screen->meter.needs;
	if (window == NULL) {
		return "window";
	}
	if ((needs & METER_ZOOM) != 0) {
		return "zoom";
	}
	struct search search = {.screen = screens_box(server, screen), .window = &window->tree->node};
	look(&search, &server->scene->tree.node, 0, 0, false);
	if (search.before > 0) {
		return "front";
	}
	if ((needs & METER_PICTURES) != 0) {
		return "pictures";
	}
	if ((needs & METER_POINTER) != 0) {
		return "pointer";
	}
	if (search.parts != 1 || search.part == NULL) {
		return "parts";
	}
	struct wlr_box seen;
	if (!wlr_box_intersection(&seen, &search.place, &search.screen) || !wlr_box_equal(&seen, &search.screen)) {
		return "small";
	}
	if (shows_through(&search)) {
		return "clear";
	}
	if (search.part->transform != screen->output->transform) {
		return "turned";
	}
	if (screen->output->image_description != NULL || screen->pace.profile != NULL) {
		return "colors";
	}
	return is_warmed(server, screen->output) ? "light" : "card";
}

void frames_tell(struct text *text, struct server *server) {
	struct screen *screen;
	const char *between = "";
	text_add(text, "[");
	wl_list_for_each(screen, &server->screens, link) {
		const struct meter *meter = &screen->meter;
		const struct meter_sum sum = meter_sum(meter, screen->output);
		text_add(text, "%s{\"name\":", between);
		text_add_quoted(text, screen->output->name);
		text_add(text, ",\"drawn\":%llu,\"room\":%.3f,\"last\":%.3f,\"mean\":%.3f,\"longest\":%.3f,\"late\":%u",
			(unsigned long long)meter->count, (double)sum.room, (double)meter->last, (double)sum.mean,
			(double)sum.longest, sum.late);
		text_add(text, ",\"blur\":%s", background_is_on() ? "true" : "false");
		if (meter->direct) {
			text_add(text, ",\"direct\":true}");
		} else {
			text_add(text, ",\"direct\":false,\"why\":\"%s\"}", frames_why(server, screen));
		}
		between = ",";
	}
	text_add(text, "]");
}
