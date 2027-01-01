// Where the button of a window is on a bar. The program of the bar says so, and a window that is put away goes there.
#ifndef LUMINUS_GOAL_H
#define LUMINUS_GOAL_H

#include <stdbool.h>
#include <wlr/util/box.h>

struct screen;
struct window;
struct wlr_surface;

// What server->events.landed is about.
struct landing {
	struct window *window;
	struct wlr_surface *surface;
};

// The box is in the surface. There is one for each surface of a bar, and without any width there is none any more. False
// when there is no room to keep it.
bool goal_set(struct window *window, struct wlr_surface *surface, struct wlr_box box);
// That on this screen, in the coordinates of the layout, or an empty box.
struct wlr_box goal_of(const struct window *window, const struct screen *screen);
// The window is there. The bar hears of it.
void goal_land(struct window *window, const struct screen *screen);

#endif
