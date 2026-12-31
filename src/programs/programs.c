#include "programs/programs.h"

#include <wlr/types/wlr_alpha_modifier_v1.h>
#include <wlr/types/wlr_data_control_v1.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_ext_data_control_v1.h>
#include <wlr/types/wlr_fixes.h>
#include <wlr/types/wlr_fractional_scale_v1.h>
#include <wlr/types/wlr_presentation_time.h>
#include <wlr/types/wlr_primary_selection.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_single_pixel_buffer_v1.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xdg_foreign_registry.h>
#include <wlr/types/wlr_xdg_foreign_v1.h>
#include <wlr/types/wlr_xdg_foreign_v2.h>
#include <wlr/types/wlr_xdg_output_v1.h>

#include "base/server.h"
#include "programs/desktop.h"
#include "programs/idle.h"
#include "programs/lock.h"
#include "programs/play.h"
#include "programs/trust.h"
#include "programs/x11.h"
#include "settings/settings.h"
#include "window/title.h"

static struct {
	struct server *server;
	struct wl_listener request_selection;
	struct wl_listener request_primary;
	struct wl_listener set_primary;
	struct wl_listener settings_change;
	struct wlr_primary_selection_v1_device_manager *pastes;
} parts;

static void on_request_selection(struct wl_listener *listener, void *data) {
	const struct wlr_seat_request_set_selection_event *event = data;
	wlr_seat_set_selection(parts.server->seat, event->source, event->serial);
}

static void on_request_primary(struct wl_listener *listener, void *data) {
	const struct wlr_seat_request_set_primary_selection_event *event = data;
	if (settings()->middle_paste) {
		wlr_seat_set_primary_selection(parts.server->seat, event->source, event->serial);
	} else {
		wlr_primary_selection_source_destroy(event->source); // Its program hears that nobody wants it.
	}
}

// Also when it comes from a program for X11, which does not ask.
static void forget_marked(struct wl_listener *listener, void *data) {
	struct wlr_seat *seat = parts.server->seat;
	if (!settings()->middle_paste && seat->primary_selection_source != NULL) {
		wlr_seat_set_primary_selection(seat, NULL, wl_display_next_serial(parts.server->display));
	}
}

static bool may_see(const struct wl_client *client, const struct wl_global *global, void *data) {
	return !x11_hides(client, global) && !titles_hides(client, global) && !desktop_hides(client, global) &&
		!lock_hides(client, global) && !idle_hides(client, global) && !plays_hides(client, global) &&
		!trust_hides(client, global) &&
		(settings()->middle_paste || parts.pastes == NULL || global != parts.pastes->global);
}

void programs_start(struct server *server) {
	struct wl_display *display = server->display;
	wl_display_set_global_filter(display, may_see, server);
	wlr_subcompositor_create(display);
	wlr_viewporter_create(display);
	wlr_fractional_scale_manager_v1_create(display, 1);
	wlr_single_pixel_buffer_manager_v1_create(display);
	wlr_alpha_modifier_v1_create(display);
	wlr_presentation_create(display, server->backend, 2);
	wlr_xdg_output_manager_v1_create(display, server->layout);
	wlr_fixes_create(display, 1);

	struct wlr_xdg_foreign_registry *registry = wlr_xdg_foreign_registry_create(display);
	wlr_xdg_foreign_v1_create(display, registry);
	wlr_xdg_foreign_v2_create(display, registry);

	wlr_data_device_manager_create(display);
	parts.pastes = wlr_primary_selection_v1_device_manager_create(display);
	wlr_data_control_manager_v1_create(display);
	wlr_ext_data_control_manager_v1_create(display, 1);

	parts.server = server;
	parts.request_selection.notify = on_request_selection;
	wl_signal_add(&server->seat->events.request_set_selection, &parts.request_selection);
	parts.request_primary.notify = on_request_primary;
	wl_signal_add(&server->seat->events.request_set_primary_selection, &parts.request_primary);
	parts.set_primary.notify = forget_marked;
	wl_signal_add(&server->seat->events.set_primary_selection, &parts.set_primary);
	parts.settings_change.notify = forget_marked;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
}

void programs_finish(struct server *server) {
	wl_list_remove(&parts.request_selection.link);
	wl_list_remove(&parts.request_primary.link);
	wl_list_remove(&parts.set_primary.link);
	wl_list_remove(&parts.settings_change.link);
}
