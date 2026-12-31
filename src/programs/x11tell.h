// What a program for X11 hears of how its window is: in front of the others, behind them, or on all workspaces.
#ifndef LUMINUS_X11TELL_H
#define LUMINUS_X11TELL_H

struct window;
struct wlr_xwayland_surface;

void x11_tell(struct wlr_xwayland_surface *surface, const struct window *window);

#endif
