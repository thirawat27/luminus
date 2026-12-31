#include "programs/play.h"

#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_tearing_control_v1.h>

#include "base/server.h"
#include "draw/scene.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/window.h"

static struct {
	struct server *server;
	struct wlr_tearing_control_manager_v1 *tearing;
	struct wl_listener screen_draws;
} parts;

// The window that fills this screen and lies in front of all others, or NULL.
static struct window *filling(const struct screen *screen) {
	const struct server *server = parts.server;
	struct window *window;
	wl_list_for_each(window, &server->windows, link) {
		if (window->space == screen->space && window->fullscreen && window->seen && !server->locked &&
				window->tree->node.parent == server->depths[DEPTH_FULLSCREEN]) {
			return window;
		}
	}
	return NULL;
}

static bool wants_to_tear(const struct window *window) {
	return parts.tearing != NULL && settings()->tearing == TEARING_FULLSCREEN &&
		wlr_tearing_control_manager_v1_surface_hint_from_surface(parts.tearing, window->kind->surface(window)) ==
			WP_TEARING_CONTROL_V1_PRESENTATION_HINT_ASYNC;
}

static void on_screen_draws(struct wl_listener *listener, void *data) {
	struct screen *screen = data;
	const struct window *window = filling(screen);
	screen->pace.minds = screen->setup.adaptive_fullscreen;
	screen->pace.adapts = window != NULL;
	screen->pace.tears = window != NULL && wants_to_tear(window);
}

void plays_start(struct server *server) {
	parts.server = server;
	parts.tearing = wlr_tearing_control_manager_v1_create(server->display, 1);
	parts.screen_draws.notify = on_screen_draws;
	wl_signal_add(&server->events.screen_draws, &parts.screen_draws);
}

void plays_finish(struct server *server) {
	wl_list_remove(&parts.screen_draws.link);
}

bool plays_hides(const struct wl_client *client, const struct wl_global *global) {
	return parts.tearing != NULL && global == parts.tearing->global && settings()->tearing == TEARING_NO;
}
