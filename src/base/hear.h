// Be told of what happens.
#ifndef LUMINUS_HEAR_H
#define LUMINUS_HEAR_H

#include <wayland-server-core.h>

// Whoever does this takes the listener away again with wl_list_remove(&listener->link).
void hear(struct wl_signal *signal, struct wl_listener *listener, wl_notify_func_t notify);

#endif
