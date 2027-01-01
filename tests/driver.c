// Loaded into the window manager by the test "devices", as there is no real mouse or touchpad here. It stands before the
// library for those, says that what the test has plugged in is known there, and writes down what it is told to be.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Newer ones take the points as const, and older ones do not. What is below fits both.
#define libinput_config_accel_set_points libinput_config_accel_set_points_of_the_library
#include <libinput.h>
#undef libinput_config_accel_set_points
#include <wlr/backend/libinput.h>
#include <wlr/types/wlr_input_device.h>

// The touchpad and the touchscreen of the trial, and the mouse of the test.
bool wlr_input_device_is_libinput(struct wlr_input_device *device) {
	return device->type == WLR_INPUT_DEVICE_POINTER || device->type == WLR_INPUT_DEVICE_TOUCH;
}

struct libinput_device *wlr_libinput_get_device_handle(struct wlr_input_device *device) {
	return (struct libinput_device *)device;
}

static const char *name_of(struct libinput_device *device) {
	return ((struct wlr_input_device *)device)->name;
}

static bool is_touchpad(struct libinput_device *device) {
	return strstr(name_of(device), "touchpad") != NULL;
}

static enum libinput_config_status hear(struct libinput_device *device, const char *what, double value) {
	FILE *file = fopen(getenv("LUMINUS_TOLD"), "a");
	if (file == NULL) {
		abort();
	}
	fprintf(file, "%s %s %g\n", is_touchpad(device) ? "touchpad" : strstr(name_of(device), "touchscreen") ? "screen" :
		"mouse", what, value);
	fclose(file);
	return LIBINPUT_CONFIG_STATUS_SUCCESS;
}

#define HEAR(function, type, what) \
	enum libinput_config_status function(struct libinput_device *device, type value) { \
		return hear(device, what, (double)value); \
	}
#define ANSWER(function, type, answer) \
	type function(struct libinput_device *device) { \
		return answer; \
	}

HEAR(libinput_device_config_send_events_set_mode, uint32_t, "events")
HEAR(libinput_device_config_accel_set_speed, double, "speed")
HEAR(libinput_device_config_accel_set_profile, enum libinput_config_accel_profile, "profile")
HEAR(libinput_device_config_left_handed_set, int, "left")
HEAR(libinput_device_config_scroll_set_method, enum libinput_config_scroll_method, "scroll")
HEAR(libinput_device_config_scroll_set_button, uint32_t, "button")
HEAR(libinput_device_config_scroll_set_button_lock, enum libinput_config_scroll_button_lock_state, "lock")
HEAR(libinput_device_config_scroll_set_natural_scroll_enabled, int, "natural")
HEAR(libinput_device_config_middle_emulation_set_enabled, enum libinput_config_middle_emulation_state, "middle")
HEAR(libinput_device_config_tap_set_enabled, enum libinput_config_tap_state, "tap")
HEAR(libinput_device_config_tap_set_button_map, enum libinput_config_tap_button_map, "tap-map")
HEAR(libinput_device_config_tap_set_drag_enabled, enum libinput_config_drag_state, "drag")
HEAR(libinput_device_config_tap_set_drag_lock_enabled, enum libinput_config_drag_lock_state, "drag-lock")
HEAR(libinput_device_config_3fg_drag_set_enabled, enum libinput_config_3fg_drag_state, "drag-fingers")
HEAR(libinput_device_config_click_set_method, enum libinput_config_click_method, "click")
HEAR(libinput_device_config_click_set_clickfinger_button_map, enum libinput_config_clickfinger_button_map, "click-map")
HEAR(libinput_device_config_dwt_set_enabled, enum libinput_config_dwt_state, "typing")

HEAR(libinput_device_config_rotation_set_angle, unsigned, "angle")

// Only one is made at a time.
static struct libinput_config_accel {
	enum libinput_config_accel_profile profile;
	double sums[3]; // of the points of each type, and a hundred times the step
} way;
struct libinput_config_accel *libinput_config_accel_create(enum libinput_config_accel_profile profile) {
	way = (struct libinput_config_accel){.profile = profile};
	return &way;
}
void libinput_config_accel_destroy(struct libinput_config_accel *made) {
}
enum libinput_config_status libinput_config_accel_set_points(struct libinput_config_accel *made,
		enum libinput_config_accel_type type, double step, size_t count, const double *points) {
	made->sums[type] = step * 100;
	for (size_t at = 0; at < count; at++) {
		made->sums[type] += points[at];
	}
	return LIBINPUT_CONFIG_STATUS_SUCCESS;
}
enum libinput_config_status libinput_device_config_accel_apply(struct libinput_device *device,
		struct libinput_config_accel *made) {
	hear(device, "profile", made->profile);
	hear(device, "curve", made->sums[LIBINPUT_ACCEL_TYPE_MOTION]);
	return hear(device, "scroll-curve", made->sums[LIBINPUT_ACCEL_TYPE_SCROLL]);
}

ANSWER(libinput_device_config_accel_get_profiles, uint32_t, LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT |
	LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE | LIBINPUT_CONFIG_ACCEL_PROFILE_CUSTOM)
ANSWER(libinput_device_config_rotation_is_available, int, !is_touchpad(device))
ANSWER(libinput_device_config_accel_is_available, int, 1)
ANSWER(libinput_device_config_left_handed_is_available, int, 1)
ANSWER(libinput_device_config_scroll_has_natural_scroll, int, 1)
ANSWER(libinput_device_config_tap_get_finger_count, int, is_touchpad(device) ? 3 : 0)
ANSWER(libinput_device_config_3fg_drag_get_finger_count, int, is_touchpad(device) ? 4 : 0)
ANSWER(libinput_device_config_click_get_default_method, enum libinput_config_click_method,
	LIBINPUT_CONFIG_CLICK_METHOD_BUTTON_AREAS)
ANSWER(libinput_device_config_scroll_get_methods, uint32_t,
	is_touchpad(device) ? LIBINPUT_CONFIG_SCROLL_2FG | LIBINPUT_CONFIG_SCROLL_EDGE : LIBINPUT_CONFIG_SCROLL_ON_BUTTON_DOWN)
ANSWER(libinput_device_config_scroll_get_default_method, enum libinput_config_scroll_method,
	is_touchpad(device) ? LIBINPUT_CONFIG_SCROLL_2FG : LIBINPUT_CONFIG_SCROLL_NO_SCROLL)
ANSWER(libinput_device_config_scroll_get_default_button, uint32_t, 0x112)
