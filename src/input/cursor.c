#include "input/cursor.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_cursor_shape_v1.h>
#include <wlr/types/wlr_xcursor_manager.h>

#include "base/server.h"
#include "settings/settings.h"

static struct wlr_xcursor_manager *shapes;
static bool hidden;
static struct wl_listener settings_change;
static struct wl_listener renewed;
static struct server *owner;

// Programs draw their own pointer, and take these variables for it.
static struct wlr_xcursor_manager *load(void) {
	const char *theme = settings()->cursor_theme;
	char size[16];
	snprintf(size, sizeof(size), "%d", settings()->cursor_size);
	setenv("XCURSOR_SIZE", size, 1);
	if (theme[0] != '\0') {
		setenv("XCURSOR_THEME", theme, 1);
	}
	return wlr_xcursor_manager_create(getenv("XCURSOR_THEME"), (uint32_t)settings()->cursor_size);
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	struct wlr_xcursor_manager *last = shapes, *next = load();
	if (next != NULL) {
		shapes = next;
		cursor_show(owner, "default");
		wlr_xcursor_manager_destroy(last);
	}
}

// The picture of the arrow is lost. That of a program comes with its next one.
static void on_renewed(struct wl_listener *listener, void *data) {
	wlr_cursor_unset_image(owner->cursor);
	cursor_show(owner, "default");
}

void cursor_start(struct server *server) {
	server->cursor = wlr_cursor_create();
	server->shapes = wlr_cursor_shape_manager_v1_create(server->display, 1);
	if (server->cursor == NULL || server->shapes == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	wlr_cursor_attach_output_layout(server->cursor, server->layout);
	shapes = load();
	owner = server;
	settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &settings_change);
	renewed.notify = on_renewed;
	wl_signal_add(&server->events.renewed, &renewed);
}

void cursor_finish(struct server *server) {
	wl_list_remove(&settings_change.link);
	wl_list_remove(&renewed.link);
	wlr_xcursor_manager_destroy(shapes);
	wlr_cursor_destroy(server->cursor);
	server->cursor = NULL;
}

void cursor_hide(struct server *server) {
	hidden = true;
	wlr_cursor_unset_image(server->cursor);
}

void cursor_reveal(struct server *server) {
	if (hidden) {
		hidden = false;
		cursor_show(server, "default");
	}
}

void cursor_show(struct server *server, const char *name) {
	if (!hidden) {
		wlr_cursor_set_xcursor(server->cursor, shapes, name);
	}
}

void cursor_show_surface(struct server *server, struct wlr_surface *surface, int x, int y) {
	if (!hidden) {
		wlr_cursor_set_surface(server->cursor, surface, x, y);
	}
}

struct wlr_xcursor_image *cursor_default_image(struct server *server) {
	struct wlr_xcursor *shape =
		wlr_xcursor_manager_load(shapes, 1) ? wlr_xcursor_manager_get_xcursor(shapes, "default", 1) : NULL;
	return shape != NULL ? shape->images[0] : NULL;
}
