#include "programs/popup.h"

#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/log.h>

#include "base/hear.h"
#include "base/server.h"
#include "draw/background.h"
#include "draw/scene.h"
#include "motion/act.h"
#include "screen/screen.h"

struct popup {
	struct server *server;
	struct wlr_xdg_popup *popup;
	struct wlr_scene_tree *tree; // or NULL once it is gone, which can be before the menu when a bar goes with it
	struct wlr_scene_tree *origin;

	struct wl_listener tree_destroy;
	struct wl_listener map;
	struct wl_listener unmap;
	struct wl_listener commit;
	struct wl_listener reposition;
	struct wl_listener new_popup;
	struct wl_listener destroy;
};

// Keeps it on the screen where its window begins.
static void keep_on_screen(struct popup *popup) {
	int x, y;
	wlr_scene_node_coords(&popup->origin->node, &x, &y);
	struct screen *screen = screens_at(popup->server, (double)x + popup->popup->scheduled.geometry.x,
		(double)y + popup->popup->scheduled.geometry.y);
	if (screen == NULL) {
		return;
	}
	struct wlr_box box = screens_box(popup->server, screen);
	box.x -= x;
	box.y -= y;
	wlr_xdg_popup_unconstrain_from_box(popup->popup, &box);
}

static void on_commit(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, commit);
	if (popup->popup->base->initial_commit) {
		keep_on_screen(popup);
		wlr_xdg_surface_schedule_configure(popup->popup->base);
	}
}

static void on_reposition(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, reposition);
	keep_on_screen(popup);
}

static void on_new_popup(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, new_popup);
	popup_open(popup->server, data, popup->tree, popup->origin);
}

// Seeing it come and go

static void each_node(void *data, void (*add)(struct copy *copy, struct wlr_scene_node *node), struct copy *copy) {
	const struct popup *popup = data;
	add(copy, &popup->tree->node);
}

static void on_tree_destroy(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, tree_destroy);
	act_forget(popup);
	wl_list_remove(&popup->tree_destroy.link);
	popup->tree = NULL;
}

static void move(struct popup *popup, enum flow flow) {
	if (popup->tree == NULL) {
		return;
	}
	const struct wlr_box *place = &popup->popup->current.geometry;
	struct subject subject = {.key = popup, .depth = DEPTH_POPUPS, .down = flow == FLOW_IN ? 1 : -1, .each = each_node,
		.data = popup};
	int x, y;
	wlr_scene_node_coords(&popup->tree->node.parent->node, &x, &y);
	// A program can say any number here.
	if (__builtin_add_overflow(x, place->x, &subject.here.x) || __builtin_add_overflow(y, place->y, &subject.here.y)) {
		return;
	}
	subject.here.width = place->width;
	subject.here.height = place->height;
	const struct screen *screen = screens_at(popup->server, subject.here.x, subject.here.y);
	if (screen != NULL) {
		subject.where = where_space(screen->space);
		act(popup->server, EVENT_MENU, flow, &subject);
	}
}

static void on_map(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, map);
	move(popup, FLOW_IN);
}

static void on_unmap(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, unmap);
	move(popup, FLOW_OUT);
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct popup *popup = wl_container_of(listener, popup, destroy);
	if (popup->tree != NULL) {
		act_forget(popup);
		wl_list_remove(&popup->tree_destroy.link);
	}
	wl_list_remove(&popup->map.link);
	wl_list_remove(&popup->unmap.link);
	wl_list_remove(&popup->commit.link);
	wl_list_remove(&popup->reposition.link);
	wl_list_remove(&popup->new_popup.link);
	wl_list_remove(&popup->destroy.link);
	free(popup);
}

// Each menu in a menu is moved, drawn and destroyed inside of the one before it, so everything takes longer with each,
// and thousands of them would hold everybody up.
void popup_check(const struct wlr_xdg_popup *popup) {
	const int most = 64;
	int depth = 0;
	for (const struct wlr_xdg_popup *at = popup; at != NULL && at->parent != NULL && depth <= most; depth++) {
		const struct wlr_xdg_surface *parent = wlr_xdg_surface_try_from_wlr_surface(at->parent);
		at = parent != NULL && parent->role == WLR_XDG_SURFACE_ROLE_POPUP ? parent->popup : NULL;
	}
	if (depth > most) {
		wl_client_post_implementation_error(popup->base->client->client, "no more than %d menus in each other", most);
	}
}

void popup_open(struct server *server, struct wlr_xdg_popup *xdg_popup, struct wlr_scene_tree *parent,
		struct wlr_scene_tree *origin) {
	struct popup *popup = calloc(1, sizeof(*popup));
	if (popup == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot keep a menu");
		wlr_xdg_popup_destroy(xdg_popup);
		return;
	}
	popup->server = server;
	popup->popup = xdg_popup;
	popup->origin = origin;
	// Before the scene hears of it and hides everything, so that it can still be seen to go.
	hear(&xdg_popup->base->surface->events.unmap, &popup->unmap, on_unmap);
	// It is gone together with the surface.
	popup->tree = wlr_scene_xdg_surface_create(parent, xdg_popup->base);
	hear(&popup->tree->node.events.destroy, &popup->tree_destroy, on_tree_destroy);
	background_follow(xdg_popup->base->surface, popup->tree);

	hear(&xdg_popup->base->surface->events.map, &popup->map, on_map);
	popup->commit.notify = on_commit;
	wl_signal_add(&xdg_popup->base->surface->events.commit, &popup->commit);
	popup->reposition.notify = on_reposition;
	wl_signal_add(&xdg_popup->events.reposition, &popup->reposition);
	popup->new_popup.notify = on_new_popup;
	wl_signal_add(&xdg_popup->base->events.new_popup, &popup->new_popup);
	popup->destroy.notify = on_destroy;
	wl_signal_add(&xdg_popup->events.destroy, &popup->destroy);
}
