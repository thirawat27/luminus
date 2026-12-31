// What the keys of the keyboards mean: their layouts, and which of them is used now. It is the same one on
// all keyboards, and if somebody wants that, each window has its own.
#ifndef LUMINUS_LAYOUT_H
#define LUMINUS_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>
#include <wayland-server-core.h>

struct server;
struct wlr_keyboard;

struct layout {
	struct wl_list link;
	struct wlr_keyboard *keyboard;
};

void layouts_start(struct server *server);
void layouts_finish(struct server *server);
void layout_add(struct layout *layout, struct wlr_keyboard *keyboard);
void layout_remove(struct layout *layout);
// Not one of a program that types. Such a keyboard brings its own layouts.
bool layout_is_real(const struct wlr_keyboard *keyboard);

// The next one, or with 0 the one before.
void layout_go(struct server *server, uint32_t next);

#endif
