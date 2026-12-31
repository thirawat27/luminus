#include "programs/x11tell.h"

#include <wlr/xwayland/xwayland.h>

void x11_tell(struct wlr_xwayland_surface *surface, const struct window *window) {
	if (surface->above != window->on_top) {
		wlr_xwayland_surface_set_above(surface, window->on_top);
	}
	if (surface->below != window->on_bottom) {
		wlr_xwayland_surface_set_below(surface, window->on_bottom);
	}
	if (surface->sticky != window->everywhere) {
		wlr_xwayland_surface_set_sticky(surface, window->everywhere);
	}
}

enum window_sort x11_sort(const struct wlr_xwayland_surface *surface) {
	return wlr_xwayland_surface_has_window_type(surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_SPLASH) ? WINDOW_SPLASH :
		wlr_xwayland_surface_has_window_type(surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_UTILITY) ? WINDOW_UTILITY :
		wlr_xwayland_surface_has_window_type(surface, WLR_XWAYLAND_NET_WM_WINDOW_TYPE_DIALOG) ? WINDOW_DIALOG :
		WINDOW_USUAL;
}
