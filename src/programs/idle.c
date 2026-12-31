#include "programs/idle.h"

#include <stdint.h>
#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_idle_inhibit_v1.h>
#include <wlr/types/wlr_idle_notify_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_power_management_v1.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "draw/scene.h"
#include "programs/trust.h"
#include "screen/power.h"
#include "screen/screen.h"
#include "settings/absence.h"

enum {
	LOOK = 2000, // milliseconds between two looks at the films that play
	SIGNALS = 13,
};

static struct {
	struct server *server;
	struct wlr_idle_notifier_v1 *notifier;
	struct wlr_idle_inhibit_manager_v1 *inhibitors;
	struct wlr_output_power_manager_v1 *power;
	struct wl_event_source *look;
	bool inhibited;

	struct wl_listener new_inhibitor;
	struct wl_listener set_power;
	struct wl_listener moves[SIGNALS]; // of the pointer, of fingers and of pens
} parts;

bool idle_hides(const struct wl_client *client, const struct wl_global *global) {
	return parts.power != NULL && global == parts.power->global && parts.server->has_desktop &&
		!parts.server->trusts_all && !trust_has(client);
}

// Films

struct look {
	const struct wlr_surface **surfaces; // that play films, in the order of their places in memory
	size_t count;
	bool seen;
};

static int compare(const void *one, const void *other) {
	const uintptr_t first = (uintptr_t)*(const struct wlr_surface *const *)one;
	const uintptr_t second = (uintptr_t)*(const struct wlr_surface *const *)other;
	return (first > second) - (first < second);
}

// Only parts that are shown come here, and one that is covered or beside all screens is on none.
static void look_at(struct wlr_scene_buffer *buffer, int x, int y, void *data) {
	struct look *look = data;
	const struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(buffer);
	look->seen = look->seen || (surface != NULL && buffer->primary_output != NULL &&
		bsearch(&surface->surface, look->surfaces, look->count, sizeof(look->surfaces[0]), compare) != NULL);
}

// One counts as long as a part of its window is seen on a screen. All are looked for at once, since there may be many.
static bool is_inhibited(void) {
	const int count = wl_list_length(&parts.inhibitors->inhibitors);
	if (count == 0) {
		return false;
	}
	struct look look = {.surfaces = calloc((size_t)count, sizeof(look.surfaces[0]))};
	if (look.surfaces == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot look for films");
		return parts.inhibited;
	}
	const struct wlr_idle_inhibitor_v1 *inhibitor;
	wl_list_for_each(inhibitor, &parts.inhibitors->inhibitors, link) {
		look.surfaces[look.count++] = inhibitor->surface;
	}
	qsort(look.surfaces, look.count, sizeof(look.surfaces[0]), compare);
	wlr_scene_node_for_each_buffer(&parts.server->scene->tree.node, look_at, &look);
	free(look.surfaces);
	return look.seen;
}

// Windows are covered and put away in many ways, so it looks from time to time, but only while there is such a program.
static int on_look(void *data) {
	const bool inhibited = is_inhibited();
	if (inhibited != parts.inhibited) {
		parts.inhibited = inhibited;
		wlr_idle_notifier_v1_set_inhibited(parts.notifier, inhibited);
		absences_hold(inhibited);
	}
	wl_event_source_timer_update(parts.look, wl_list_empty(&parts.inhibitors->inhibitors) ? 0 : LOOK);
	return 0;
}

static void on_new_inhibitor(struct wl_listener *listener, void *data) {
	wl_event_source_timer_update(parts.look, 1);
}

// Screens

static void on_set_power(struct wl_listener *listener, void *data) {
	const struct wlr_output_power_v1_set_mode_event *event = data;
	struct screen *screen = screens_of(parts.server, event->output);
	if (screen != NULL) {
		power_set(screen, event->mode == ZWLR_OUTPUT_POWER_V1_MODE_ON);
	}
}

void idle_end(void) {
	wlr_idle_notifier_v1_notify_activity(parts.notifier, parts.server->seat);
	absences_end();
	power_wake(parts.server);
}

static void on_move(struct wl_listener *listener, void *data) {
	idle_end();
}

void idle_start(struct server *server) {
	parts.server = server;
	parts.notifier = wlr_idle_notifier_v1_create(server->display);
	parts.inhibitors = wlr_idle_inhibit_v1_create(server->display);
	parts.power = wlr_output_power_manager_v1_create(server->display);
	parts.look = wl_event_loop_add_timer(server->loop, on_look, NULL);
	if (parts.notifier == NULL || parts.inhibitors == NULL || parts.power == NULL || parts.look == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	parts.new_inhibitor.notify = on_new_inhibitor;
	wl_signal_add(&parts.inhibitors->events.new_inhibitor, &parts.new_inhibitor);
	parts.set_power.notify = on_set_power;
	wl_signal_add(&parts.power->events.set_mode, &parts.set_power);

	struct wlr_cursor *cursor = server->cursor;
	struct wl_signal *signals[SIGNALS] = {&cursor->events.motion, &cursor->events.motion_absolute, &cursor->events.button,
		&cursor->events.axis, &cursor->events.touch_down, &cursor->events.touch_motion, &cursor->events.swipe_begin,
		&cursor->events.pinch_begin, &cursor->events.hold_begin, &cursor->events.tablet_tool_proximity,
		&cursor->events.tablet_tool_axis, &cursor->events.tablet_tool_tip, &cursor->events.tablet_tool_button};
	for (int at = 0; at < SIGNALS; at++) {
		parts.moves[at].notify = on_move;
		wl_signal_add(signals[at], &parts.moves[at]);
	}
}

void idle_finish(struct server *server) {
	wl_event_source_remove(parts.look);
	wl_list_remove(&parts.new_inhibitor.link);
	wl_list_remove(&parts.set_power.link);
	for (int at = 0; at < SIGNALS; at++) {
		wl_list_remove(&parts.moves[at].link);
	}
}
