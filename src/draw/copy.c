#include "draw/copy.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/types/wlr_buffer.h>

#include "draw/effects.h"
#include "draw/scene.h"
#include "motion/pose.h"

enum { NEAR = 8 }; // points from the edge of the whole, as far as a line is wide, where a corner is one of the whole

// One node that is copied.
struct piece {
	struct wl_list link;
	struct copy *copy;
	struct wlr_scene_node *from; // NULL when it is gone or left alone
	struct wlr_scene_node *node;
	struct wl_listener destroy; // of `from`
	bool found; // just now
	struct wlr_box box; // in the whole

	// As the real one would be if it were not hidden.
	float color[4]; // or only the last one, which is how strong it is
	struct corners corners;
	int line; // how wide it is, or 0 for what is filled
	int reach; // of a shadow
	const struct wlr_buffer *shown;
};

struct copy {
	struct wlr_scene_tree *tree;
	struct wlr_scene_rect *tint;
	struct wl_list pieces; // from the back to the front
	struct wlr_box box;
	bool kept;
	bool others; // there are other pieces than before
};

struct copy *copy_create(struct server *server, enum depth depth) {
	const float none[4] = {0};
	struct copy *copy = calloc(1, sizeof(*copy));
	if (copy == NULL) {
		return NULL;
	}
	wl_list_init(&copy->pieces);
	// Beside the depths and not in one of them, so that nothing under the pointer is ever looked for in it.
	copy->tree = wlr_scene_tree_create(&server->scene->tree);
	wlr_scene_node_place_above(&copy->tree->node, &server->depths[depth]->node);
	copy->tint = wlr_scene_rect_create(copy->tree, 0, 0, none);
	return copy;
}

// What a node looks like. Hiding it takes its color away and nothing else, so that it stays where it is for the pointer
// and for its program.

static void read_color(struct wlr_scene_node *node, float color[4]) {
	memset(color, 0, 4 * sizeof(color[0]));
	switch (node->type) {
	case WLR_SCENE_NODE_BUFFER:
		color[3] = wlr_scene_buffer_from_node(node)->opacity;
		break;
	case WLR_SCENE_NODE_RECT:
		memcpy(color, wlr_scene_rect_from_node(node)->color, 4 * sizeof(color[0]));
		break;
#if LUMINUS_EFFECTS
	case WLR_SCENE_NODE_SHADOW:
		memcpy(color, wlr_scene_shadow_from_node(node)->color, 4 * sizeof(color[0]));
		break;
	case WLR_SCENE_NODE_BLUR:
		color[3] = wlr_scene_blur_from_node(node)->alpha;
		break;
#endif
	default:
		break;
	}
}

static void put_color(struct wlr_scene_node *node, const float color[4]) {
	switch (node->type) {
	case WLR_SCENE_NODE_BUFFER:
		wlr_scene_buffer_set_opacity(wlr_scene_buffer_from_node(node), color[3]);
		break;
	case WLR_SCENE_NODE_RECT:
		wlr_scene_rect_set_color(wlr_scene_rect_from_node(node), color);
		break;
#if LUMINUS_EFFECTS
	case WLR_SCENE_NODE_SHADOW:
		wlr_scene_shadow_set_color(wlr_scene_shadow_from_node(node), color);
		break;
	case WLR_SCENE_NODE_BLUR:
		wlr_scene_blur_set_alpha(wlr_scene_blur_from_node(node), color[3]);
		break;
#endif
	default:
		break;
	}
}

static struct corners read_corners(struct wlr_scene_node *node) {
#if LUMINUS_EFFECTS
	struct fx_corner_radii radii = {0};
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		radii = wlr_scene_buffer_from_node(node)->corners;
	} else if (node->type == WLR_SCENE_NODE_RECT) {
		radii = wlr_scene_rect_from_node(node)->corners;
	} else if (node->type == WLR_SCENE_NODE_BLUR) {
		radii = wlr_scene_blur_from_node(node)->corners;
	} else if (node->type == WLR_SCENE_NODE_SHADOW) {
		radii = corner_radii_all(wlr_scene_shadow_from_node(node)->corner_radius);
	}
	return (struct corners){radii.top_left, radii.top_right, radii.bottom_right, radii.bottom_left};
#else
	const int none[4] = {0}, *radii = node->type == WLR_SCENE_NODE_BUFFER ? wlr_scene_buffer_from_node(node)->corner_radii :
		node->type == WLR_SCENE_NODE_RECT ? wlr_scene_rect_from_node(node)->corner_radii : none;
	return (struct corners){radii[0], radii[1], radii[2], radii[3]};
#endif
}

static void read_size(struct piece *piece) {
	struct wlr_scene_node *node = piece->from;
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		const struct wlr_scene_buffer *buffer = wlr_scene_buffer_from_node(node);
		piece->box.width = buffer->dst_width > 0 ? buffer->dst_width : buffer->buffer != NULL ? buffer->buffer->width : 0;
		piece->box.height = buffer->dst_height > 0 ? buffer->dst_height : buffer->buffer != NULL ? buffer->buffer->height : 0;
	} else if (node->type == WLR_SCENE_NODE_RECT) {
		const struct wlr_scene_rect *rect = wlr_scene_rect_from_node(node);
		piece->box.width = rect->width;
		piece->box.height = rect->height;
#if LUMINUS_EFFECTS
		piece->line = rect->clipped_region.area.width > 0 ? rect->clipped_region.area.x : 0;
	} else if (node->type == WLR_SCENE_NODE_SHADOW) {
		const struct wlr_scene_shadow *shadow = wlr_scene_shadow_from_node(node);
		piece->reach = (int)shadow->blur_sigma;
		piece->box.x += piece->reach;
		piece->box.y += piece->reach;
		piece->box.width = shadow->width - 2 * piece->reach;
		piece->box.height = shadow->height - 2 * piece->reach;
	} else if (node->type == WLR_SCENE_NODE_BLUR) {
		const struct wlr_scene_blur *blur = wlr_scene_blur_from_node(node);
		piece->box.width = blur->width;
		piece->box.height = blur->height;
#else
		piece->line = rect->border;
#endif
	}
}

static struct wlr_scene_node *create_node(struct wlr_scene_tree *tree, const struct wlr_scene_node *from) {
	const float none[4] = {0};
	struct wlr_scene_buffer *buffer;
	switch (from->type) {
	case WLR_SCENE_NODE_BUFFER:
		buffer = wlr_scene_buffer_create(tree, NULL);
		return buffer != NULL ? &buffer->node : NULL;
	case WLR_SCENE_NODE_RECT:
		return &wlr_scene_rect_create(tree, 0, 0, none)->node;
#if LUMINUS_EFFECTS
	case WLR_SCENE_NODE_SHADOW:
		return &wlr_scene_shadow_create(tree, 0, 0, 0, 1, none)->node;
	case WLR_SCENE_NODE_BLUR:
		return &wlr_scene_blur_create(tree, 0, 0)->node;
#endif
	default:
		return NULL;
	}
}

static void copy_buffer(struct piece *piece) {
	const struct wlr_scene_buffer *from = wlr_scene_buffer_from_node(piece->from);
	struct wlr_scene_buffer *to = wlr_scene_buffer_from_node(piece->node);
	// Without its memory there is only a texture, which nobody can share.
	if (from->buffer != NULL && from->buffer != piece->shown) {
		wlr_scene_buffer_set_buffer(to, from->buffer);
		piece->shown = from->buffer;
	}
	wlr_scene_buffer_set_source_box(to, &from->src_box);
	wlr_scene_buffer_set_transform(to, from->transform);
	wlr_scene_buffer_set_transfer_function(to, from->transfer_function);
	wlr_scene_buffer_set_primaries(to, from->primaries);
	wlr_scene_buffer_set_color_encoding(to, from->color_encoding);
	wlr_scene_buffer_set_color_range(to, from->color_range);
}

// Looking

static void let_go(struct piece *piece, bool is_gone) {
	float color[4];
	if (piece->from == NULL) {
		return;
	}
	if (!is_gone) {
		read_color(piece->from, color);
		if (color[3] == 0) {
			put_color(piece->from, piece->color);
		}
	}
	wl_list_remove(&piece->destroy.link);
	piece->from = NULL;
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct piece *piece = wl_container_of(listener, piece, destroy);
	let_go(piece, true);
}

static void drop(struct piece *piece) {
	let_go(piece, false);
	wl_list_remove(&piece->link);
	wlr_scene_node_destroy(piece->node);
	free(piece);
}

// What is only there to be held by the pointer has never any color.
static bool is_shown(struct wlr_scene_node *node) {
	float color[4];
	read_color(node, color);
	return node->type != WLR_SCENE_NODE_RECT || color[3] > 0;
}

static struct piece *piece_of(struct copy *copy, struct wlr_scene_node *from) {
	struct piece *piece;
	wl_list_for_each(piece, &copy->pieces, link) {
		if (piece->from == from) {
			return piece;
		}
	}
	struct wlr_scene_node *node = is_shown(from) ? create_node(copy->tree, from) : NULL;
	if (node == NULL || (piece = calloc(1, sizeof(*piece))) == NULL) {
		if (node != NULL) {
			wlr_scene_node_destroy(node);
		}
		return NULL;
	}
	piece->copy = copy;
	piece->from = from;
	piece->node = node;
	piece->destroy.notify = on_destroy;
	wl_signal_add(&from->events.destroy, &piece->destroy);
	wl_list_insert(copy->pieces.prev, &piece->link);
	read_color(from, piece->color); // Also when there is none.
	copy->others = true;
	return piece;
}

static void look_at(struct copy *copy, struct wlr_scene_node *node, int x, int y, bool is_first) {
	if (!node->enabled && !is_first) {
		return;
	}
	if (node->type == WLR_SCENE_NODE_TREE) {
		struct wlr_scene_node *child;
		wl_list_for_each(child, &wlr_scene_tree_from_node(node)->children, link) {
			look_at(copy, child, x + child->x, y + child->y, false);
		}
		return;
	}
	struct piece *piece = piece_of(copy, node);
	if (piece == NULL) {
		return;
	}
	float color[4];
	const float none[4] = {0};
	piece->found = true;
	piece->box = (struct wlr_box){.x = x - copy->box.x, .y = y - copy->box.y};
	read_size(piece);
	piece->corners = read_corners(node);
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		copy_buffer(piece);
	}
	// It has its color again after its program has drawn, or after somebody has changed it.
	read_color(node, color);
	if (color[3] > 0) {
		memcpy(piece->color, color, sizeof(color));
		put_color(node, none);
	}
}

static void add(struct copy *copy, struct wlr_scene_node *node) {
	int x = 0, y = 0;
	wlr_scene_node_coords(node, &x, &y);
	look_at(copy, node, x, y, true);
}

void copy_look(struct copy *copy, copy_each each, void *data, struct wlr_box box) {
	struct piece *piece, *next;
	if (copy->kept) {
		return;
	}
	copy->box = box;
	copy->others = false;
	wl_list_for_each(piece, &copy->pieces, link) {
		piece->found = false;
	}
	each(data, add, copy);
	wl_list_for_each_safe(piece, next, &copy->pieces, link) {
		if (!piece->found) {
			drop(piece);
		}
	}
	if (copy->others) {
		wl_list_for_each(piece, &copy->pieces, link) {
			wlr_scene_node_raise_to_top(piece->node);
		}
		wlr_scene_node_raise_to_top(&copy->tint->node);
	}
}

void copy_keep(struct copy *copy) {
	struct piece *piece;
	copy->kept = true;
	wl_list_for_each(piece, &copy->pieces, link) {
		let_go(piece, false);
	}
}

bool copy_is_empty(const struct copy *copy) {
	return wl_list_empty(&copy->pieces);
}

void copy_destroy(struct copy *copy) {
	struct piece *piece, *next;
	wl_list_for_each_safe(piece, next, &copy->pieces, link) {
		drop(piece);
	}
	wlr_scene_node_destroy(&copy->tree->node);
	free(copy);
}

// Showing

// Where the whole is now, and how much larger than the real one.
struct view {
	double x, y, across, down;
	int corners; // of the whole
	float strength, shadow;
};

static int put(double begin, double times, int at) {
	return (int)lround(begin + times * at);
}

static int round_of(const struct view *view, const struct copy *copy, const struct piece *piece, bool right, bool bottom,
		int own) {
	const struct wlr_box *box = &piece->box;
	const int x = right ? copy->box.width - box->x - box->width : box->x;
	const int y = bottom ? copy->box.height - box->y - box->height : box->y;
	const double times = fmin(view->across, view->down);
	if (abs(x) > NEAR || abs(y) > NEAR) {
		return (int)lround(own * times);
	}
	const int inside = (int)lround((x > y ? x : y) * times);
	return view->corners > inside ? view->corners - inside : 0;
}

static void show_piece(const struct copy *copy, const struct piece *piece, const struct view *view) {
	struct wlr_scene_node *node = piece->node;
	const struct wlr_box *from = &piece->box;
	// Both edges are rounded, and not the size, so that what lies side by side has no gap between it.
	struct wlr_box box = {.x = put(view->x, view->across, from->x), .y = put(view->y, view->down, from->y)};
	box.width = put(view->x, view->across, from->x + from->width) - box.x;
	box.height = put(view->y, view->down, from->y + from->height) - box.y;
	const struct corners corners = {
		round_of(view, copy, piece, false, false, piece->corners.top_left),
		round_of(view, copy, piece, true, false, piece->corners.top_right),
		round_of(view, copy, piece, true, true, piece->corners.bottom_right),
		round_of(view, copy, piece, false, true, piece->corners.bottom_left),
	};
	float color[4];
	const bool is_shadow = piece->reach > 0;
	for (int at = 0; at < 4; at++) {
		color[at] = piece->color[at] * (is_shadow && at < 3 ? 1 : view->strength);
	}
	const bool seen = box.width > 0 && box.height > 0 && color[3] > 0;
	wlr_scene_node_set_enabled(node, seen);
	if (!seen) {
		return;
	}
	wlr_scene_node_set_position(node, box.x, box.y);
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		struct wlr_scene_buffer *buffer = wlr_scene_buffer_from_node(node);
		wlr_scene_buffer_set_dest_size(buffer, box.width, box.height);
		effects_round(buffer, corners);
	} else if (is_shadow) {
		color[3] *= view->shadow;
		const int reach = (int)lround(piece->reach * fmin(view->across, view->down));
		effects_shadow_place(node, box, corners.top_left, reach > 0 ? reach : 1, color);
		return;
	} else if (node->type == WLR_SCENE_NODE_RECT && piece->line > 0) {
		const int line = (int)lround(piece->line * fmin(view->across, view->down));
		effects_line_place(node, box, corners.top_left, line > 0 ? line : 1, color);
		return;
	} else if (node->type == WLR_SCENE_NODE_RECT) {
		struct wlr_scene_rect *rect = wlr_scene_rect_from_node(node);
		wlr_scene_rect_set_size(rect, box.width, box.height);
		effects_round_rect(rect, corners);
#if LUMINUS_EFFECTS
	} else if (node->type == WLR_SCENE_NODE_BLUR) {
		struct wlr_scene_blur *blur = wlr_scene_blur_from_node(node);
		wlr_scene_blur_set_size(blur, box.width, box.height);
		wlr_scene_blur_set_corner_radii(blur, corner_radii_new(corners.top_left, corners.top_right, corners.bottom_right,
			corners.bottom_left));
#endif
	}
	put_color(node, color);
}

static double between(double value, double least, double most) {
	return value > least ? (value < most ? value : most) : least; // Also for what is no number.
}

void copy_show(struct copy *copy, const struct pose *pose) {
	enum { LARGEST = 1 << 15 }; // points, so that no number grows beyond what the scene can hold
	const double width = between(pose->parts[PART_WIDTH], 1, LARGEST);
	const double height = between(pose->parts[PART_HEIGHT], 1, LARGEST);
	const double left = between(pose->parts[PART_X], -LARGEST, LARGEST) - width / 2;
	const double top = between(pose->parts[PART_Y], -LARGEST, LARGEST) - height / 2;
	const double tint = between(pose->parts[PART_TINT], 0, 1);
	const struct view view = {
		.x = left, .y = top,
		.across = width / (copy->box.width > 0 ? copy->box.width : 1),
		.down = height / (copy->box.height > 0 ? copy->box.height : 1),
		.corners = (int)lround(between(pose->parts[PART_CORNERS], 0, fmin(width, height) / 2)),
		.strength = (float)(1 - between(pose->parts[PART_CLEAR], 0, 1)),
		.shadow = (float)between(pose->parts[PART_SHADOW], 0, 1),
	};
	const struct piece *piece;
	// Nothing is looked at again after each of the many changes, but once for all of them.
	wlr_scene_node_set_enabled(&copy->tree->node, false);
	wl_list_for_each(piece, &copy->pieces, link) {
		show_piece(copy, piece, &view);
	}
	const float over = (float)tint * view.strength;
	wlr_scene_node_set_enabled(&copy->tint->node, over > 0);
	if (over > 0) {
		const int all = view.corners;
		wlr_scene_node_set_position(&copy->tint->node, (int)lround(left), (int)lround(top));
		wlr_scene_rect_set_size(copy->tint, (int)lround(width), (int)lround(height));
		effects_round_rect(copy->tint, (struct corners){all, all, all, all});
		wlr_scene_rect_set_color(copy->tint, (float[4]){(float)(pose->color >> 16 & 0xff) / 255 * over,
			(float)(pose->color >> 8 & 0xff) / 255 * over, (float)(pose->color & 0xff) / 255 * over, over});
	}
	wlr_scene_node_set_enabled(&copy->tree->node, true);
}
