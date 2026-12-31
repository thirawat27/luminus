#include "input/tablet.h"

#include <libinput.h>
#include <stdlib.h>
#include <wlr/backend/libinput.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_tablet_pad.h>
#include <wlr/types/wlr_tablet_v2.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "base/tap.h"
#include "programs/idle.h"

struct tablet {
	struct wl_list link;
	struct wlr_input_device *device;
	struct wlr_tablet_v2_tablet *known;
	struct wl_listener destroy;
};

// What the buttons do is up to the program that has the keyboard, and programs that know nothing of tablets do not hear
// of them.
struct pad {
	struct wl_list link;
	struct wlr_input_device *device;
	const struct wlr_tablet_pad *pad;
	struct wlr_tablet_v2_tablet_pad *known;
	struct wlr_surface *on; // the surface that hears of it, or NULL
	struct wl_listener destroy;
	struct wl_listener button;
	struct wl_listener ring;
	struct wl_listener strip;
};

static struct {
	struct server *server;
	struct wlr_tablet_manager_v2 *manager;
	struct wl_list tablets, pads;
	struct wl_listener keyboard_change;
} parts;

struct wlr_tablet_manager_v2 *tablets_manager(void) {
	return parts.manager;
}

struct wlr_tablet_v2_tablet *tablets_known(const struct wlr_input_device *device) {
	const struct tablet *tablet;
	wl_list_for_each(tablet, &parts.tablets, link) {
		if (tablet->device == device) {
			return tablet->known;
		}
	}
	return NULL;
}

static void drop(struct tablet *tablet) {
	wl_list_remove(&tablet->link);
	wl_list_remove(&tablet->destroy.link);
	free(tablet);
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct tablet *tablet = wl_container_of(listener, tablet, destroy);
	drop(tablet);
}

void tablets_add(struct wlr_input_device *device) {
	struct tablet *tablet = calloc(1, sizeof(*tablet));
	struct wlr_tablet_v2_tablet *known =
		tablet != NULL ? wlr_tablet_create(parts.manager, parts.server->seat, device) : NULL;
	if (known == NULL) {
		wlr_log_errno(WLR_ERROR, "Programs do not hear of the tablet %s", device->name);
		free(tablet);
		return;
	}
	tablet->device = device;
	tablet->known = known;
	tablet->destroy.notify = on_destroy;
	wl_signal_add(&device->events.destroy, &tablet->destroy);
	wl_list_insert(parts.tablets.prev, &tablet->link);
}

// Pads

static const struct libinput_device_group *group_of(struct wlr_input_device *device) {
	return wlr_input_device_is_libinput(device) ?
		libinput_device_get_device_group(wlr_libinput_get_device_handle(device)) : NULL;
}

// The tablet that these buttons are on. When nobody knows that it is the first one.
static struct wlr_tablet_v2_tablet *tablet_of(const struct pad *pad) {
	struct wlr_tablet_v2_tablet *first = NULL;
	const struct tablet *tablet;
	wl_list_for_each(tablet, &parts.tablets, link) {
		if (group_of(tablet->device) == group_of(pad->device)) {
			return tablet->known;
		}
		first = first == NULL ? tablet->known : first;
	}
	return first;
}

static void leave(struct pad *pad) {
	if (pad->on != NULL) {
		wlr_tablet_v2_tablet_pad_notify_leave(pad->known, pad->on);
		pad->on = NULL;
	}
}

// Whether a program hears of it. One may have asked for that only after it got the keyboard.
static bool enter(struct pad *pad) {
	struct wlr_surface *surface = parts.server->seat->keyboard_state.focused_surface;
	struct wlr_tablet_v2_tablet *tablet = tablet_of(pad);
	if (pad->on == NULL && surface != NULL && tablet != NULL &&
			wlr_tablet_v2_tablet_pad_notify_enter(pad->known, tablet, surface) != 0) {
		pad->on = surface;
	}
	return pad->on != NULL;
}

static void on_keyboard_change(struct wl_listener *listener, void *data) {
	struct pad *pad;
	wl_list_for_each(pad, &parts.pads, link) {
		if (pad->on != parts.server->seat->keyboard_state.focused_surface) {
			leave(pad);
			enter(pad);
		}
	}
}

static void on_button(struct wl_listener *listener, void *data) {
	struct pad *pad = wl_container_of(listener, pad, button);
	const struct wlr_tablet_pad_button_event *event = data;
	idle_end();
	tap_spoil();
	if (enter(pad) && event->button < pad->pad->button_count) {
		if (event->group < pad->known->group_count) {
			wlr_tablet_v2_tablet_pad_notify_mode(pad->known, event->group, event->mode, event->time_msec);
		}
		wlr_tablet_v2_tablet_pad_notify_button(pad->known, event->button, event->time_msec,
			event->state == WLR_BUTTON_PRESSED ? ZWP_TABLET_PAD_V2_BUTTON_STATE_PRESSED :
			ZWP_TABLET_PAD_V2_BUTTON_STATE_RELEASED);
	}
}

static void on_ring(struct wl_listener *listener, void *data) {
	struct pad *pad = wl_container_of(listener, pad, ring);
	const struct wlr_tablet_pad_ring_event *event = data;
	idle_end();
	if (enter(pad) && event->ring < pad->pad->ring_count) {
		wlr_tablet_v2_tablet_pad_notify_ring(pad->known, event->ring, event->position,
			event->source == WLR_TABLET_PAD_RING_SOURCE_FINGER, event->time_msec);
	}
}

static void on_strip(struct wl_listener *listener, void *data) {
	struct pad *pad = wl_container_of(listener, pad, strip);
	const struct wlr_tablet_pad_strip_event *event = data;
	idle_end();
	if (enter(pad) && event->strip < pad->pad->strip_count) {
		wlr_tablet_v2_tablet_pad_notify_strip(pad->known, event->strip, event->position,
			event->source == WLR_TABLET_PAD_STRIP_SOURCE_FINGER, event->time_msec);
	}
}

static void drop_pad(struct pad *pad) {
	wl_list_remove(&pad->link);
	wl_list_remove(&pad->destroy.link);
	wl_list_remove(&pad->button.link);
	wl_list_remove(&pad->ring.link);
	wl_list_remove(&pad->strip.link);
	free(pad);
}

static void on_pad_destroy(struct wl_listener *listener, void *data) {
	struct pad *pad = wl_container_of(listener, pad, destroy);
	leave(pad);
	// wlroots 0.20 forgets to free this. With NULL nothing goes wrong once it does.
	free(pad->known->groups);
	pad->known->groups = NULL;
	pad->known->group_count = 0;
	drop_pad(pad);
}

static void listen(struct wl_signal *signal, struct wl_listener *listener, wl_notify_func_t notify) {
	listener->notify = notify;
	wl_signal_add(signal, listener);
}

void tablets_add_pad(struct wlr_input_device *device) {
	struct pad *pad = calloc(1, sizeof(*pad));
	if (pad == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot use %s", device->name);
		return;
	}
	struct wlr_tablet_pad *wlr = wlr_tablet_pad_from_input_device(device);
	pad->device = device;
	pad->pad = wlr;
	// Before the library hears that it is gone, and forgets it.
	listen(&device->events.destroy, &pad->destroy, on_pad_destroy);
	pad->known = wlr_tablet_pad_create(parts.manager, parts.server->seat, device);
	if (pad->known == NULL) {
		wlr_log(WLR_ERROR, "Programs do not hear of %s", device->name);
		wl_list_remove(&pad->destroy.link);
		free(pad);
		return;
	}
	listen(&wlr->events.button, &pad->button, on_button);
	listen(&wlr->events.ring, &pad->ring, on_ring);
	listen(&wlr->events.strip, &pad->strip, on_strip);
	wl_list_insert(&parts.pads, &pad->link);
}

void tablets_start(struct server *server) {
	parts.server = server;
	parts.manager = wlr_tablet_v2_create(server->display);
	if (parts.manager == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	wl_list_init(&parts.tablets);
	wl_list_init(&parts.pads);
	listen(&server->seat->keyboard_state.events.focus_change, &parts.keyboard_change, on_keyboard_change);
}

void tablets_finish(struct server *server) {
	struct tablet *tablet, *next;
	wl_list_for_each_safe(tablet, next, &parts.tablets, link) {
		drop(tablet);
	}
	struct pad *pad, *next_pad;
	wl_list_for_each_safe(pad, next_pad, &parts.pads, link) {
		drop_pad(pad);
	}
	wl_list_remove(&parts.keyboard_change.link);
}
