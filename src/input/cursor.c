#include "input/cursor.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_cursor_shape_v1.h>
#include <wlr/types/wlr_xcursor_manager.h>

#include "base/server.h"
#include "settings/settings.h"

static struct wlr_xcursor_manager *shapes;
static struct wl_listener settings_change;
static struct wl_listener renewed;
static struct server *owner;

static bool hidden;
static struct wl_event_source *rest;
static bool rests; // the timer goes
static int64_t moved; // the milliseconds when somebody has used the pointer last

// What it looks like, also while it is hidden: one of the shapes, or a picture of a program.
static struct {
	char name[32]; // or empty
	struct wlr_surface *surface; // or NULL for nothing at all
	int x, y;
	struct wl_listener destroy; // of the surface
} look = {.name = "default"};

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

static void show(void) {
	if (hidden) {
		return;
	}
	if (look.name[0] != '\0') {
		wlr_cursor_set_xcursor(owner->cursor, shapes, look.name);
	} else {
		wlr_cursor_set_surface(owner->cursor, look.surface, look.x, look.y);
	}
}

static void look_like(const char *name, struct wlr_surface *surface, int x, int y) {
	if (surface != look.surface) {
		if (look.surface != NULL) {
			wl_list_remove(&look.destroy.link);
		}
		if (surface != NULL) {
			wl_signal_add(&surface->events.destroy, &look.destroy);
		}
		look.surface = surface;
	}
	snprintf(look.name, sizeof(look.name), "%s", name);
	look.x = x;
	look.y = y;
	show();
}

static void on_look_destroy(struct wl_listener *listener, void *data) {
	look_like("", NULL, 0, 0);
}

// Not set anew with each move, so perhaps somebody was there in the meantime.
static int on_rest(void *data) {
	const int64_t left = moved + (int64_t)settings()->cursor_hide * 1000 - now();
	rests = settings()->cursor_hide > 0 && !hidden && left > 0;
	if (rests) {
		wl_event_source_timer_update(rest, (int)left);
	} else if (settings()->cursor_hide > 0) {
		cursor_hide(owner);
	}
	return 0;
}

static void begin_rest(void) {
	moved = now();
	if (!rests && settings()->cursor_hide > 0) {
		rests = true;
		wl_event_source_timer_update(rest, settings()->cursor_hide * 1000);
	}
}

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
		show(); // with the new shapes
		wlr_xcursor_manager_destroy(last);
	}
	if (rests) {
		wl_event_source_timer_update(rest, 1); // It may be sooner now, or never.
	} else {
		begin_rest();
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
	look.destroy.notify = on_look_destroy;
	rest = wl_event_loop_add_timer(server->loop, on_rest, NULL);
	if (rest == NULL) {
		abort();
	}
	begin_rest();
	settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &settings_change);
	renewed.notify = on_renewed;
	wl_signal_add(&server->events.renewed, &renewed);
}

void cursor_finish(struct server *server) {
	wl_list_remove(&settings_change.link);
	wl_list_remove(&renewed.link);
	wl_event_source_remove(rest);
	look_like("", NULL, 0, 0);
	wlr_xcursor_manager_destroy(shapes);
	wlr_cursor_destroy(server->cursor);
	server->cursor = NULL;
}

void cursor_hide(struct server *server) {
	hidden = true;
	wlr_cursor_unset_image(server->cursor);
}

void cursor_reveal(struct server *server) {
	begin_rest();
	if (hidden) {
		hidden = false;
		show();
	}
}

void cursor_show(struct server *server, const char *name) {
	look_like(name, NULL, 0, 0);
}

void cursor_show_surface(struct server *server, struct wlr_surface *surface, int x, int y) {
	look_like("", surface, x, y);
}

struct wlr_xcursor_image *cursor_default_image(struct server *server) {
	struct wlr_xcursor *shape =
		wlr_xcursor_manager_load(shapes, 1) ? wlr_xcursor_manager_get_xcursor(shapes, "default", 1) : NULL;
	return shape != NULL ? shape->images[0] : NULL;
}
