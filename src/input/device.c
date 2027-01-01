#define _GNU_SOURCE
#include "input/device.h"

#include <fnmatch.h>
#include <libinput.h>
#include <linux/input-event-codes.h>
#include <stdlib.h>
#include <string.h>
#include <wlr/backend/libinput.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_touch.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "base/text.h"
#include "screen/screen.h"
#include "settings/deed.h"
#include "settings/gear.h"
#include "settings/settings.h"

struct device {
	struct wl_list link; // parts.devices
	struct wlr_input_device *device;
	bool is_touchpad;
	struct gear gear; // what the settings say about it
	struct wl_listener destroy;
};

static struct {
	struct server *server;
	struct wl_list devices;
	enum change touchpads; // on or off, when somebody has said that with a key
	struct wl_listener screens_change;
	struct wl_listener settings_change;
} parts;

// Whether a screen is a part of the computer.
static bool is_inner(const struct wlr_output *output) {
	return strncmp(output->name, "eDP", 3) == 0 || strncmp(output->name, "LVDS", 4) == 0 ||
		strncmp(output->name, "DSI", 3) == 0;
}

static struct wlr_output *output_named(const char *name) {
	const struct screen *screen;
	wl_list_for_each(screen, &parts.server->screens, link) {
		if (fnmatch(name, screen->output->name, FNM_CASEFOLD) == 0 || fnmatch(name, screen->name, FNM_CASEFOLD) == 0) {
			return screen->output;
		}
	}
	return NULL;
}

// The screen that the settings name. Else, for a touchscreen or a tablet: the one that the system knows, else that of the
// computer, else the only one. With this the finger or the pen also hits when the screen is turned.
static struct wlr_output *output_of(const struct device *own) {
	struct wlr_input_device *device = own->device;
	struct wlr_output *named = own->gear.screen[0] != '\0' ? output_named(own->gear.screen) : NULL;
	const char *name = NULL;
	if (named != NULL) {
		return named;
	}
	if (device->type == WLR_INPUT_DEVICE_TOUCH) {
		const struct wlr_touch *touch = wl_container_of(device, touch, base);
		name = touch->output_name;
	} else if (device->type != WLR_INPUT_DEVICE_TABLET) {
		return NULL;
	} else if (wlr_input_device_is_libinput(device)) {
		name = libinput_device_get_output_name(wlr_libinput_get_device_handle(device));
	}
	struct wlr_output *inner = NULL, *only = NULL;
	const struct screen *screen;
	wl_list_for_each(screen, &parts.server->screens, link) {
		if (name != NULL && strcmp(name, screen->output->name) == 0) {
			return screen->output;
		}
		inner = inner == NULL && is_inner(screen->output) ? screen->output : inner;
		only = wl_list_length(&parts.server->screens) == 1 ? screen->output : NULL;
	}
	return inner != NULL ? inner : only;
}

static void lay(const struct device *device) {
	wlr_cursor_map_input_to_output(parts.server->cursor, device->device, output_of(device));
}

// Drivers. What a device cannot do is left out: libinput says so, and changes nothing. "usual" is what it does by itself.

static uint32_t button_of(enum scroll_button button) {
	switch (button) {
	case SCROLL_BUTTON_USUAL:
		return 0;
	case SCROLL_BUTTON_MIDDLE:
		return BTN_MIDDLE;
	case SCROLL_BUTTON_RIGHT:
		return BTN_RIGHT;
	case SCROLL_BUTTON_BACK:
		return BTN_SIDE;
	case SCROLL_BUTTON_FORWARD:
		return BTN_EXTRA;
	}
	return 0;
}

static void tune_scrolling(struct libinput_device *device, const struct feel *feel) {
	enum libinput_config_scroll_method way = libinput_device_config_scroll_get_default_method(device);
	switch (feel->scroll_way) {
	case SCROLL_USUAL:
		break;
	case SCROLL_FINGERS:
		way = LIBINPUT_CONFIG_SCROLL_2FG;
		break;
	case SCROLL_EDGE:
		way = LIBINPUT_CONFIG_SCROLL_EDGE;
		break;
	case SCROLL_BUTTON:
		way = LIBINPUT_CONFIG_SCROLL_ON_BUTTON_DOWN;
		break;
	case SCROLL_NEVER:
		way = LIBINPUT_CONFIG_SCROLL_NO_SCROLL;
		break;
	}
	libinput_device_config_scroll_set_method(device, way);
	if ((libinput_device_config_scroll_get_methods(device) & LIBINPUT_CONFIG_SCROLL_ON_BUTTON_DOWN) != 0) {
		const uint32_t button = button_of(feel->scroll_button);
		libinput_device_config_scroll_set_button(device,
			button != 0 ? button : libinput_device_config_scroll_get_default_button(device));
		libinput_device_config_scroll_set_button_lock(device,
			feel->scroll_lock ? LIBINPUT_CONFIG_SCROLL_BUTTON_LOCK_ENABLED : LIBINPUT_CONFIG_SCROLL_BUTTON_LOCK_DISABLED);
	}
	if (libinput_device_config_scroll_has_natural_scroll(device)) {
		libinput_device_config_scroll_set_natural_scroll_enabled(device, feel->natural);
	}
}

static bool bend(struct libinput_config_accel *way, enum libinput_config_accel_type what, const struct curve *curve) {
	double points[sizeof(curve->points) / sizeof(curve->points[0])];
	memcpy(points, curve->points, sizeof(points)); // It wants to be able to change them.
	return curve->count == 0 || libinput_config_accel_set_points(way, what, curve->step, (size_t)curve->count, points) ==
		LIBINPUT_CONFIG_STATUS_SUCCESS;
}

// False when the settings have no curve, or the device cannot follow it.
static bool tune_curves(struct libinput_device *device, const struct feel *feel) {
	if ((feel->curve.count == 0 && feel->scroll_curve.count == 0) ||
			(libinput_device_config_accel_get_profiles(device) & LIBINPUT_CONFIG_ACCEL_PROFILE_CUSTOM) == 0) {
		return false;
	}
	struct libinput_config_accel *way = libinput_config_accel_create(LIBINPUT_CONFIG_ACCEL_PROFILE_CUSTOM);
	const bool done = way != NULL && bend(way, LIBINPUT_ACCEL_TYPE_MOTION, &feel->curve) &&
		bend(way, LIBINPUT_ACCEL_TYPE_SCROLL, &feel->scroll_curve) &&
		libinput_device_config_accel_apply(device, way) == LIBINPUT_CONFIG_STATUS_SUCCESS;
	if (way != NULL) {
		libinput_config_accel_destroy(way);
	}
	return done;
}

static void tune_touchpad(struct libinput_device *device, const struct feel *feel) {
	const bool swapped = feel->tap_order == TAP_MIDDLE_RIGHT;
	libinput_device_config_tap_set_enabled(device,
		feel->tap ? LIBINPUT_CONFIG_TAP_ENABLED : LIBINPUT_CONFIG_TAP_DISABLED);
	libinput_device_config_tap_set_button_map(device,
		swapped ? LIBINPUT_CONFIG_TAP_MAP_LMR : LIBINPUT_CONFIG_TAP_MAP_LRM);
	libinput_device_config_tap_set_drag_enabled(device,
		feel->tap_drag ? LIBINPUT_CONFIG_DRAG_ENABLED : LIBINPUT_CONFIG_DRAG_DISABLED);
	libinput_device_config_tap_set_drag_lock_enabled(device,
		feel->drag_lock == DRAG_LOCK_YES ? LIBINPUT_CONFIG_DRAG_LOCK_ENABLED_STICKY :
		feel->drag_lock == DRAG_LOCK_SHORT ? LIBINPUT_CONFIG_DRAG_LOCK_ENABLED_TIMEOUT :
			LIBINPUT_CONFIG_DRAG_LOCK_DISABLED);
	if (libinput_device_config_3fg_drag_get_finger_count(device) >= 3) {
		libinput_device_config_3fg_drag_set_enabled(device,
			feel->drag_fingers == DRAG_FOUR ? LIBINPUT_CONFIG_3FG_DRAG_ENABLED_4FG :
			feel->drag_fingers == DRAG_THREE ? LIBINPUT_CONFIG_3FG_DRAG_ENABLED_3FG :
				LIBINPUT_CONFIG_3FG_DRAG_DISABLED);
	}
	libinput_device_config_click_set_method(device,
		feel->click == CLICK_AREAS ? LIBINPUT_CONFIG_CLICK_METHOD_BUTTON_AREAS :
		feel->click == CLICK_FINGERS ? LIBINPUT_CONFIG_CLICK_METHOD_CLICKFINGER :
			libinput_device_config_click_get_default_method(device));
	libinput_device_config_click_set_clickfinger_button_map(device,
		swapped ? LIBINPUT_CONFIG_CLICKFINGER_MAP_LMR : LIBINPUT_CONFIG_CLICKFINGER_MAP_LRM);
	libinput_device_config_dwt_set_enabled(device,
		feel->still_while_typing ? LIBINPUT_CONFIG_DWT_ENABLED : LIBINPUT_CONFIG_DWT_DISABLED);
}

static bool is_touchpad(const struct wlr_input_device *device) {
	return device->type == WLR_INPUT_DEVICE_POINTER && wlr_input_device_is_libinput((struct wlr_input_device *)device) &&
		libinput_device_config_tap_get_finger_count(
			wlr_libinput_get_device_handle((struct wlr_input_device *)device)) > 0;
}

static uint32_t rest_of(const struct device *own) {
	enum rest rest = own->gear.off ? REST_ALWAYS : REST_NEVER;
	if (own->is_touchpad && !own->gear.off) {
		rest = parts.touchpads != CHANGE_OTHER ? (parts.touchpads == CHANGE_ON ? REST_NEVER : REST_ALWAYS) :
			own->gear.feel.rest;
	}
	return rest == REST_ALWAYS ? LIBINPUT_CONFIG_SEND_EVENTS_DISABLED :
		rest == REST_MOUSE ? LIBINPUT_CONFIG_SEND_EVENTS_DISABLED_ON_EXTERNAL_MOUSE : LIBINPUT_CONFIG_SEND_EVENTS_ENABLED;
}

static void tune(struct device *own) {
	own->is_touchpad = is_touchpad(own->device);
	own->gear = gear_of(own->device->name, own->is_touchpad ? &settings()->touchpad : &settings()->mouse);
	if (!wlr_input_device_is_libinput(own->device)) {
		return;
	}
	struct libinput_device *device = wlr_libinput_get_device_handle(own->device);
	const struct feel *feel = &own->gear.feel;
	libinput_device_config_send_events_set_mode(device, rest_of(own));
	if (own->device->type != WLR_INPUT_DEVICE_POINTER) {
		return;
	}
	if (libinput_device_config_accel_is_available(device) && !tune_curves(device, feel)) {
		libinput_device_config_accel_set_speed(device, feel->speed / 100.0);
		libinput_device_config_accel_set_profile(device,
			feel->even ? LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT : LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE);
	}
	if (libinput_device_config_rotation_is_available(device)) {
		libinput_device_config_rotation_set_angle(device, (unsigned)feel->angle);
	}
	if (libinput_device_config_left_handed_is_available(device)) {
		libinput_device_config_left_handed_set(device, feel->left);
	}
	tune_scrolling(device, feel);
	if (own->is_touchpad) {
		tune_touchpad(device, feel);
	} else {
		libinput_device_config_middle_emulation_set_enabled(device,
			feel->middle ? LIBINPUT_CONFIG_MIDDLE_EMULATION_ENABLED : LIBINPUT_CONFIG_MIDDLE_EMULATION_DISABLED);
	}
}

static void tune_all(void) {
	struct device *device;
	wl_list_for_each(device, &parts.devices, link) {
		tune(device);
		lay(device);
	}
}

void devices_use_touchpads(struct server *server, uint32_t change) {
	const struct device *device;
	bool any = false; // that does something now
	wl_list_for_each(device, &parts.devices, link) {
		any = any || (device->is_touchpad && rest_of(device) == LIBINPUT_CONFIG_SEND_EVENTS_ENABLED);
	}
	parts.touchpads = change != CHANGE_OTHER ? (enum change)change : any ? CHANGE_OFF : CHANGE_ON;
	tune_all();
}

// What others ask

static const struct device *known(const struct wlr_input_device *input) {
	const struct device *device;
	wl_list_for_each(device, &parts.devices, link) {
		if (device->device == input) {
			return device;
		}
	}
	return NULL;
}

void devices_place(struct wlr_input_device *input, double x, double y, double *across, double *down) {
	const struct device *device = known(input);
	if (device != NULL) {
		gear_place(&device->gear, &x, &y);
	}
	wlr_cursor_absolute_to_layout_coords(parts.server->cursor, input, x, y, across, down);
}

double devices_pressure(const struct wlr_input_device *input, double pressure) {
	const struct device *device = known(input);
	return device != NULL ? gear_pressure(&device->gear, pressure) : pressure;
}

double devices_scroll(const struct wlr_input_device *input, bool by_fingers) {
	const struct device *device = known(input);
	const struct feel *usual = by_fingers ? &settings()->touchpad : &settings()->mouse;
	// A touchpad that no driver tells about, such as that of another Wayland.
	const bool is_own = device != NULL && device->is_touchpad == by_fingers;
	return (is_own ? device->gear.feel.scroll : usual->scroll) / 100.0;
}

void devices_tell(struct text *text) {
	const struct device *device;
	const char *between = "";
	text_add(text, "[");
	wl_list_for_each_reverse(device, &parts.devices, link) {
		const enum wlr_input_device_type type = device->device->type;
		const struct wlr_output *output = output_of(device);
		text_add(text, "%s{\"name\":", between);
		text_add_quoted(text, device->device->name);
		text_add(text, ",\"kind\":\"%s\"", type == WLR_INPUT_DEVICE_TOUCH ? "touchscreen" :
			type == WLR_INPUT_DEVICE_TABLET ? "tablet" : device->is_touchpad ? "touchpad" : "mouse");
		if (output != NULL) {
			text_add(text, ",\"screen\":");
			text_add_quoted(text, output->name);
		}
		text_add(text, "}");
		between = ",";
	}
	text_add(text, "]");
}

// Coming and going

static void on_settings_change(struct wl_listener *listener, void *data) {
	parts.touchpads = CHANGE_OTHER; // What the settings say counts again.
	tune_all();
}

static void on_screens_change(struct wl_listener *listener, void *data) {
	const struct device *device;
	wl_list_for_each(device, &parts.devices, link) {
		lay(device);
	}
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct device *device = wl_container_of(listener, device, destroy);
	wl_list_remove(&device->link);
	wl_list_remove(&device->destroy.link);
	free(device);
}

void devices_start(struct server *server) {
	parts.server = server;
	wl_list_init(&parts.devices);
	parts.screens_change.notify = on_screens_change;
	wl_signal_add(&server->events.screens_change, &parts.screens_change);
	parts.settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
}

void devices_finish(struct server *server) {
	wl_list_remove(&parts.screens_change.link);
	wl_list_remove(&parts.settings_change.link);
}

void devices_add(struct server *server, struct wlr_input_device *input) {
	struct device *device = calloc(1, sizeof(*device));
	if (device == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot use %s", input->name);
		return;
	}
	device->device = input;
	device->destroy.notify = on_destroy;
	wl_signal_add(&input->events.destroy, &device->destroy);
	wl_list_insert(&parts.devices, &device->link);
	wlr_cursor_attach_input_device(server->cursor, input);
	tune(device);
	lay(device);
}
