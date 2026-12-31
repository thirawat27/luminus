#include "input/claim.h"

#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_keyboard_shortcuts_inhibit_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "settings/settings.h"
#include "window/window.h"

struct claim {
	struct wl_list link;
	struct wlr_keyboard_shortcuts_inhibitor_v1 *wish;
	struct wl_listener destroy;
};

static struct {
	struct server *server;
	struct wl_list all; // struct claim.link
	struct wl_listener new_wish;
	struct wl_listener keyboard_change;
	struct wl_listener settings_change;
} parts;

static bool is_for(const struct claim *claim, const struct window *window) {
	const struct wlr_surface *surface = window->kind->surface(window);
	return surface != NULL && wlr_surface_get_root_surface(claim->wish->surface) == surface;
}

void claims_look(void) {
	struct window *window;
	struct claim *claim;
	wl_list_for_each(window, &parts.server->windows, link) {
		window->asks_keys = false;
		wl_list_for_each(claim, &parts.all, link) {
			window->asks_keys = window->asks_keys || (settings()->programs_take_keys && is_for(claim, window));
		}
	}
	// A layer or the lock may have the keyboard instead of the window that is used.
	const struct window *used = parts.server->active;
	const bool counts = used != NULL && window_has_all_keys(used) &&
		parts.server->seat->keyboard_state.focused_surface == used->kind->surface(used);
	wl_list_for_each(claim, &parts.all, link) {
		if (counts && used->asks_keys && is_for(claim, used)) {
			wlr_keyboard_shortcuts_inhibitor_v1_activate(claim->wish);
		} else {
			wlr_keyboard_shortcuts_inhibitor_v1_deactivate(claim->wish);
		}
	}
}

static void on_change(struct wl_listener *listener, void *data) {
	claims_look();
}

static void drop(struct claim *claim) {
	wl_list_remove(&claim->destroy.link);
	wl_list_remove(&claim->link);
	free(claim);
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct claim *claim = wl_container_of(listener, claim, destroy);
	drop(claim);
	claims_look();
}

static void on_new_wish(struct wl_listener *listener, void *data) {
	struct claim *claim = calloc(1, sizeof(*claim));
	if (claim == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot give all keys to a window");
		return;
	}
	claim->wish = data;
	claim->destroy.notify = on_destroy;
	wl_signal_add(&claim->wish->events.destroy, &claim->destroy);
	wl_list_insert(&parts.all, &claim->link);
	claims_look();
}

void claims_start(struct server *server) {
	parts.server = server;
	wl_list_init(&parts.all);
	struct wlr_keyboard_shortcuts_inhibit_manager_v1 *wishes =
		wlr_keyboard_shortcuts_inhibit_v1_create(server->display);
	if (wishes == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	parts.new_wish.notify = on_new_wish;
	wl_signal_add(&wishes->events.new_inhibitor, &parts.new_wish);
	parts.keyboard_change.notify = on_change;
	wl_signal_add(&server->seat->keyboard_state.events.focus_change, &parts.keyboard_change);
	parts.settings_change.notify = on_change;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
}

void claims_finish(struct server *server) {
	struct claim *claim, *next;
	wl_list_for_each_safe(claim, next, &parts.all, link) {
		drop(claim);
	}
	wl_list_remove(&parts.new_wish.link);
	wl_list_remove(&parts.keyboard_change.link);
	wl_list_remove(&parts.settings_change.link);
}
