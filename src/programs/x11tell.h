// What a program for X11 says about its window, and what it hears of it.
#ifndef LUMINUS_X11TELL_H
#define LUMINUS_X11TELL_H

#include "window/window.h"

struct wlr_xwayland_surface;

// Whether it is in front of the others, behind them, or on all workspaces.
void x11_tell(struct wlr_xwayland_surface *surface, const struct window *window);
enum window_sort x11_sort(const struct wlr_xwayland_surface *surface);

#endif
