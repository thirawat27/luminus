#include "painter.h"

#include <string.h>

#include "cursor-shape-v1-client.h"
#include "program.h"
#include "tablet-unstable-v2-client.h"

static struct zwp_tablet_manager_v2 *tablets;
static struct wp_cursor_shape_manager_v1 *shapes;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, zwp_tablet_manager_v2_interface.name) == 0) {
		tablets = wl_registry_bind(registry, name, &zwp_tablet_manager_v2_interface, 1);
	} else if (strcmp(interface, wp_cursor_shape_manager_v1_interface.name) == 0) {
		shapes = wl_registry_bind(registry, name, &wp_cursor_shape_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

// The tablet

static void on_name(void *data, struct zwp_tablet_v2 *tablet, const char *name) {
}
static void on_id(void *data, struct zwp_tablet_v2 *tablet, uint32_t vendor, uint32_t product) {
}
static void on_path(void *data, struct zwp_tablet_v2 *tablet, const char *path) {
}
static void on_done(void *data, struct zwp_tablet_v2 *tablet) {
}
static void on_removed(void *data, struct zwp_tablet_v2 *tablet) {
	((struct painter *)data)->tablet = NULL;
	zwp_tablet_v2_destroy(tablet);
}
static const struct zwp_tablet_v2_listener tablet_listener = {
	.name = on_name,
	.id = on_id,
	.path = on_path,
	.done = on_done,
	.removed = on_removed,
};

// The pen

static void on_type(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t type) {
	CHECK(type == ZWP_TABLET_TOOL_V2_TYPE_PEN);
}
static void on_number(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t high, uint32_t low) {
}
static void on_capability(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t capability) {
}
static void on_pen_done(void *data, struct zwp_tablet_tool_v2 *pen) {
}
static void on_pen_removed(void *data, struct zwp_tablet_tool_v2 *pen) {
	struct painter *painter = data;
	if (painter->shape != NULL) {
		wp_cursor_shape_device_v1_destroy(painter->shape);
	}
	painter->shape = NULL;
	painter->pen = NULL;
	zwp_tablet_tool_v2_destroy(pen);
}
static void on_near(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t serial, struct zwp_tablet_v2 *tablet,
		struct wl_surface *surface) {
	struct painter *painter = data;
	CHECK(painter->on == NULL && tablet == painter->tablet);
	painter->on = surface;
	painter->nears++;
	if (painter->shape != NULL) {
		wp_cursor_shape_device_v1_set_shape(painter->shape, serial, WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CROSSHAIR);
	}
}
static void on_far(void *data, struct zwp_tablet_tool_v2 *pen) {
	struct painter *painter = data;
	CHECK(painter->on != NULL && !painter->down && !painter->button_down); // It has heard of all that went up.
	painter->on = NULL;
	painter->fars++;
}
static void on_down(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t serial) {
	struct painter *painter = data;
	painter->down = true;
	painter->serial = serial;
	painter->downs++;
}
static void on_up(void *data, struct zwp_tablet_tool_v2 *pen) {
	((struct painter *)data)->down = false;
	((struct painter *)data)->ups++;
}
static void on_motion(void *data, struct zwp_tablet_tool_v2 *pen, wl_fixed_t x, wl_fixed_t y) {
	((struct painter *)data)->x = wl_fixed_to_double(x);
	((struct painter *)data)->y = wl_fixed_to_double(y);
}
static void on_pressure(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t pressure) {
	((struct painter *)data)->pressure = pressure / 65535.0;
}
static void on_distance(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t distance) {
}
static void on_tilt(void *data, struct zwp_tablet_tool_v2 *pen, wl_fixed_t x, wl_fixed_t y) {
	((struct painter *)data)->tilt_x = wl_fixed_to_double(x);
	((struct painter *)data)->tilt_y = wl_fixed_to_double(y);
}
static void on_rotation(void *data, struct zwp_tablet_tool_v2 *pen, wl_fixed_t degrees) {
}
static void on_slider(void *data, struct zwp_tablet_tool_v2 *pen, int32_t place) {
}
static void on_wheel(void *data, struct zwp_tablet_tool_v2 *pen, wl_fixed_t degrees, int32_t clicks) {
}
static void on_button(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t serial, uint32_t button, uint32_t state) {
	struct painter *painter = data;
	painter->button = button;
	painter->button_down = state == ZWP_TABLET_TOOL_V2_BUTTON_STATE_PRESSED;
	painter->serial = serial;
}
static void on_frame(void *data, struct zwp_tablet_tool_v2 *pen, uint32_t time) {
	((struct painter *)data)->frames++;
}
static const struct zwp_tablet_tool_v2_listener pen_listener = {
	.type = on_type,
	.hardware_serial = on_number,
	.hardware_id_wacom = on_number,
	.capability = on_capability,
	.done = on_pen_done,
	.removed = on_pen_removed,
	.proximity_in = on_near,
	.proximity_out = on_far,
	.down = on_down,
	.up = on_up,
	.motion = on_motion,
	.pressure = on_pressure,
	.distance = on_distance,
	.tilt = on_tilt,
	.rotation = on_rotation,
	.slider = on_slider,
	.wheel = on_wheel,
	.button = on_button,
	.frame = on_frame,
};

// The buttons on the tablet

static void on_source(void *data, struct zwp_tablet_pad_ring_v2 *ring, uint32_t source) {
}
static void on_angle(void *data, struct zwp_tablet_pad_ring_v2 *ring, wl_fixed_t degrees) {
	((struct painter *)data)->angle = wl_fixed_to_double(degrees);
}
static void on_stop(void *data, struct zwp_tablet_pad_ring_v2 *ring) {
	((struct painter *)data)->angle = -1;
}
static void on_ring_frame(void *data, struct zwp_tablet_pad_ring_v2 *ring, uint32_t time) {
}
static const struct zwp_tablet_pad_ring_v2_listener ring_listener = {
	.source = on_source,
	.angle = on_angle,
	.stop = on_stop,
	.frame = on_ring_frame,
};

static void on_group_buttons(void *data, struct zwp_tablet_pad_group_v2 *group, struct wl_array *buttons) {
}
static void on_ring(void *data, struct zwp_tablet_pad_group_v2 *group, struct zwp_tablet_pad_ring_v2 *ring) {
	zwp_tablet_pad_ring_v2_add_listener(ring, &ring_listener, data);
}
static void on_strip(void *data, struct zwp_tablet_pad_group_v2 *group, struct zwp_tablet_pad_strip_v2 *strip) {
}
static void on_modes(void *data, struct zwp_tablet_pad_group_v2 *group, uint32_t modes) {
	CHECK(modes == 2);
}
static void on_group_done(void *data, struct zwp_tablet_pad_group_v2 *group) {
}
static void on_mode(void *data, struct zwp_tablet_pad_group_v2 *group, uint32_t time, uint32_t serial, uint32_t mode) {
	((struct painter *)data)->pad_mode = mode;
}
static const struct zwp_tablet_pad_group_v2_listener group_listener = {
	.buttons = on_group_buttons,
	.ring = on_ring,
	.strip = on_strip,
	.modes = on_modes,
	.done = on_group_done,
	.mode_switch = on_mode,
};

static void on_group(void *data, struct zwp_tablet_pad_v2 *pad, struct zwp_tablet_pad_group_v2 *group) {
	zwp_tablet_pad_group_v2_add_listener(group, &group_listener, data);
}
static void on_pad_path(void *data, struct zwp_tablet_pad_v2 *pad, const char *path) {
}
static void on_pad_buttons(void *data, struct zwp_tablet_pad_v2 *pad, uint32_t buttons) {
	((struct painter *)data)->pad_buttons = buttons;
}
static void on_pad_done(void *data, struct zwp_tablet_pad_v2 *pad) {
}
static void on_pad_button(void *data, struct zwp_tablet_pad_v2 *pad, uint32_t time, uint32_t button, uint32_t state) {
	struct painter *painter = data;
	painter->pad_button = button;
	painter->pad_downs += state == ZWP_TABLET_PAD_V2_BUTTON_STATE_PRESSED;
	painter->pad_ups += state == ZWP_TABLET_PAD_V2_BUTTON_STATE_RELEASED;
}
static void on_pad_enter(void *data, struct zwp_tablet_pad_v2 *pad, uint32_t serial, struct zwp_tablet_v2 *tablet,
		struct wl_surface *surface) {
	CHECK(((struct painter *)data)->pad_on == NULL);
	((struct painter *)data)->pad_on = surface;
}
static void on_pad_leave(void *data, struct zwp_tablet_pad_v2 *pad, uint32_t serial, struct wl_surface *surface) {
	((struct painter *)data)->pad_on = NULL;
}
static void on_pad_removed(void *data, struct zwp_tablet_pad_v2 *pad) {
	((struct painter *)data)->pad = NULL;
	((struct painter *)data)->pad_on = NULL;
}
static const struct zwp_tablet_pad_v2_listener pad_listener = {
	.group = on_group,
	.path = on_pad_path,
	.buttons = on_pad_buttons,
	.done = on_pad_done,
	.button = on_pad_button,
	.enter = on_pad_enter,
	.leave = on_pad_leave,
	.removed = on_pad_removed,
};

static void on_new_tablet(void *data, struct zwp_tablet_seat_v2 *seat, struct zwp_tablet_v2 *tablet) {
	((struct painter *)data)->tablet = tablet;
	zwp_tablet_v2_add_listener(tablet, &tablet_listener, data);
}
static void on_new_pen(void *data, struct zwp_tablet_seat_v2 *seat, struct zwp_tablet_tool_v2 *pen) {
	struct painter *painter = data;
	painter->pen = pen;
	painter->shape = wp_cursor_shape_manager_v1_get_tablet_tool_v2(shapes, pen);
	zwp_tablet_tool_v2_add_listener(pen, &pen_listener, data);
}
static void on_new_pad(void *data, struct zwp_tablet_seat_v2 *seat, struct zwp_tablet_pad_v2 *pad) {
	((struct painter *)data)->pad = pad;
	zwp_tablet_pad_v2_add_listener(pad, &pad_listener, data);
}
static const struct zwp_tablet_seat_v2_listener seat_listener = {
	.tablet_added = on_new_tablet,
	.tool_added = on_new_pen,
	.pad_added = on_new_pad,
};

struct painter *painter_start(struct program *program) {
	struct painter *painter = calloc(1, sizeof(*painter));
	CHECK(painter != NULL);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(tablets != NULL && shapes != NULL);
	zwp_tablet_seat_v2_add_listener(zwp_tablet_manager_v2_get_tablet_seat(tablets, program->seat), &seat_listener,
		painter);
	program_settle(program);
	return painter;
}

void painter_show(struct painter *painter, struct wl_surface *picture) {
	zwp_tablet_tool_v2_set_cursor(painter->pen, painter->serial, picture, 0, 0);
}
