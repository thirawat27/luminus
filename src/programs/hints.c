#include "programs/hints.h"

#include <stdlib.h>
#include <string.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_xdg_dialog_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_xdg_system_bell_v1.h>
#include <wlr/types/wlr_xdg_toplevel_tag_v1.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "window/attention.h"
#include "window/window.h"

static struct {
	struct wl_listener ring;
	struct wl_listener set_tag;
} parts;

// The one that is used does not call: whoever looks at it sees why it rings.
static void on_ring(struct wl_listener *listener, void *data) {
	const struct wlr_xdg_system_bell_v1_ring_event *event = data;
	const struct wlr_xdg_toplevel *toplevel = event->surface != NULL ?
		wlr_xdg_toplevel_try_from_wlr_surface(wlr_surface_get_root_surface(event->surface)) : NULL;
	struct window *window = toplevel != NULL ? toplevel->base->data : NULL;
	if (window != NULL && window->shown) {
		attention_call(window, true);
	}
}

static void on_set_tag(struct wl_listener *listener, void *data) {
	const struct wlr_xdg_toplevel_tag_manager_v1_set_tag_event *event = data;
	struct window *window = event->toplevel->base->data;
	char *tag = window != NULL ? strdup(event->tag) : NULL;
	if (tag != NULL) {
		free(window->tag);
		window->tag = tag;
		wl_signal_emit_mutable(&window->events.change, window);
	}
}

void hints_start(struct server *server) {
	wlr_xdg_wm_dialog_v1_create(server->display, 1); // Each kind of window asks whether it is such a dialog.
	struct wlr_xdg_system_bell_v1 *bell = wlr_xdg_system_bell_v1_create(server->display, 1);
	struct wlr_xdg_toplevel_tag_manager_v1 *tags = wlr_xdg_toplevel_tag_manager_v1_create(server->display, 1);
	wl_list_init(&parts.ring.link);
	wl_list_init(&parts.set_tag.link);
	if (bell == NULL || tags == NULL) {
		wlr_log(WLR_ERROR, "Programs cannot ring, or say which of their windows one is");
		return;
	}
	parts.ring.notify = on_ring;
	wl_signal_add(&bell->events.ring, &parts.ring);
	parts.set_tag.notify = on_set_tag;
	wl_signal_add(&tags->events.set_tag, &parts.set_tag);
}

void hints_finish(struct server *server) {
	wl_list_remove(&parts.ring.link);
	wl_list_remove(&parts.set_tag.link);
}
