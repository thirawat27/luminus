#include "input/pen.h"

#include <linux/input-event-codes.h>
#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_cursor_shape_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_tablet_tool.h>
#include <wlr/types/wlr_tablet_v2.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "base/tap.h"
#include "input/below.h"
#include "input/corner.h"
#include "input/cursor.h"
#include "input/device.h"
#include "input/follow.h"
#include "input/grab.h"
#include "input/hold.h"
#include "input/pointer.h"
#include "input/press.h"
#include "input/tablet.h"
#include "window/frame.h"

enum { HELD = 8 }; // buttons at once, more than any pen has

enum role {
	ROLE_NONE, // it is away, or nothing that it does means anything until it lets go
	ROLE_PROGRAM, // it belongs to a program that knows of pens
	ROLE_MOUSE,
};

struct held {
	uint32_t button; // 0 is none, and BTN_TOUCH the tip
	bool by_mouse; // a button of the mouse went down for it
};

struct pen {
	struct wl_list link;
	struct wlr_tablet_tool *tool;
	struct wlr_tablet_v2_tablet_tool *known; // as programs know it, or NULL
	struct wlr_input_device *tablet; // where it was last, or NULL
	enum role role;
	struct held held[HELD];
	double x, y;
	double part_x, part_y; // the same as the tablet has told it, as parts of what it reaches
	double origin_x, origin_y; // of the surface that it belongs to
	double tilt_x, tilt_y;
	uint32_t time; // of its last event
	struct wl_listener destroy;
	struct wl_listener tablet_destroy;
	struct wl_listener set_cursor;
};

static struct {
	struct server *server;
	struct wl_list pens;
	struct wl_listener axis;
	struct wl_listener proximity;
	struct wl_listener tip;
	struct wl_listener button;
	struct wl_listener set_shape;
	struct wl_listener let_go;
} parts;

static bool holds(const struct pen *pen) {
	for (int at = 0; at < HELD; at++) {
		if (pen->held[at].button != 0) {
			return true;
		}
	}
	return false;
}

// The button of a mouse that does the same. The mouse that lies on some tablets has those already.
static uint32_t mouse_of(uint32_t button) {
	switch (button) {
	case BTN_TOUCH:
		return BTN_LEFT;
	case BTN_STYLUS:
		return BTN_RIGHT;
	case BTN_STYLUS2:
		return BTN_MIDDLE;
	case BTN_STYLUS3:
		return BTN_SIDE;
	default:
		return button;
	}
}

// Zoom follows, and the program knows that all of it belongs together.
static void end_frame(void) {
	wl_signal_emit_mutable(&parts.server->cursor->events.frame, parts.server->cursor);
}

// The program hears that the pen is gone, and that nothing of it is down any more.
static void leave_program(struct pen *pen) {
	if (pen->role == ROLE_PROGRAM) {
		wlr_send_tablet_v2_tablet_tool_proximity_out(pen->known);
		wlr_send_tablet_v2_tablet_tool_up(pen->known);
		while (pen->known->num_buttons > 0) {
			wlr_send_tablet_v2_tablet_tool_button(pen->known, pen->known->pressed_buttons[0],
				ZWP_TABLET_PAD_V2_BUTTON_STATE_RELEASED);
		}
		pen->role = ROLE_NONE;
	}
}

// Whether the program below gets the pen as it is. A menu that is open closes with a click beside it, and what somebody
// moves with a mouse meanwhile goes on.
static bool is_for_program(const struct pen *pen, const struct below *below) {
	struct wlr_seat *seat = parts.server->seat;
	struct wlr_tablet_v2_tablet *tablet = tablets_known(pen->tablet);
	return below->surface != NULL && pen->known != NULL && tablet != NULL &&
		wlr_surface_accepts_tablet_v2(below->surface, tablet) && !wlr_seat_pointer_has_grab(seat) &&
		seat->pointer_state.button_count == 0 && frame_held() == NULL && !grab_is_on() && !hold_is_on();
}

// It is above something, and nothing of it is down.
static void hover(struct pen *pen) {
	struct server *server = parts.server;
	const struct below below = below_at(server, pen->x, pen->y);
	if (!is_for_program(pen, &below)) {
		leave_program(pen);
		pen->role = ROLE_MOUSE;
		pointer_to(server, pen->tablet, pen->x, pen->y, pen->time);
		end_frame();
		return;
	}
	cursor_reveal(server);
	wlr_cursor_warp_closest(server->cursor, NULL, pen->x, pen->y);
	corners_pointer();
	follow_pointer(server, below_window(&below));
	if (pen->role != ROLE_PROGRAM || pen->known->focused_surface != below.surface) {
		frame_point(NULL, 0, 0);
		wlr_seat_pointer_notify_clear_focus(server->seat);
		cursor_show(server, "default");
		pen->role = ROLE_PROGRAM;
		wlr_send_tablet_v2_tablet_tool_proximity_in(pen->known, tablets_known(pen->tablet), below.surface);
	}
	pen->origin_x = pen->x - below.x;
	pen->origin_y = pen->y - below.y;
	wlr_send_tablet_v2_tablet_tool_motion(pen->known, below.x, below.y);
	end_frame();
}

// It is somewhere else now.
static void go(struct pen *pen) {
	struct server *server = parts.server;
	if (!holds(pen)) {
		hover(pen);
		return;
	}
	if (pen->role == ROLE_PROGRAM && grab_is_on()) {
		// The program has asked to be moved with it.
		leave_program(pen);
		pen->role = ROLE_MOUSE;
		for (int at = 0; at < HELD; at++) {
			pen->held[at].by_mouse = pen->held[at].button != 0;
		}
	}
	if (pen->role == ROLE_PROGRAM) {
		// All of a line belongs to the surface where it began.
		wlr_cursor_warp_closest(server->cursor, NULL, pen->x, pen->y);
		wlr_send_tablet_v2_tablet_tool_motion(pen->known, pen->x - pen->origin_x, pen->y - pen->origin_y);
	} else if (pen->role == ROLE_MOUSE) {
		pointer_to(server, pen->tablet, pen->x, pen->y, pen->time);
	}
	end_frame();
}

static void press_down(struct pen *pen, uint32_t button) {
	struct held *held = NULL;
	for (int at = 0; at < HELD; at++) {
		if (pen->held[at].button == button) {
			return;
		}
		held = held == NULL && pen->held[at].button == 0 ? &pen->held[at] : held;
	}
	if (held == NULL) {
		return;
	}
	if (!holds(pen)) {
		hover(pen); // Something else may be below it by now.
	}
	held->button = button;
	tap_spoil();
	corners_button();
	if (pen->role == ROLE_PROGRAM && press(parts.server, mouse_of(button), pen->time)) {
		// It is for the window manager, such as Super and the tip that move a window.
		leave_program(pen);
		pen->role = ROLE_MOUSE;
		held->by_mouse = true;
	} else if (pen->role == ROLE_PROGRAM && button == BTN_TOUCH) {
		wlr_send_tablet_v2_tablet_tool_down(pen->known);
	} else if (pen->role == ROLE_PROGRAM) {
		wlr_send_tablet_v2_tablet_tool_button(pen->known, button, ZWP_TABLET_PAD_V2_BUTTON_STATE_PRESSED);
	} else if (pen->role == ROLE_MOUSE) {
		held->by_mouse = true;
		pointer_button(parts.server, mouse_of(button), true, pen->time);
	}
	end_frame();
}

static void let_up(struct pen *pen, struct held *held) {
	const struct held last = *held;
	*held = (struct held){0};
	if (last.by_mouse) {
		pointer_button(parts.server, mouse_of(last.button), false, pen->time);
	} else if (pen->role == ROLE_PROGRAM) {
		if (last.button == BTN_TOUCH) {
			wlr_send_tablet_v2_tablet_tool_up(pen->known);
		} else {
			wlr_send_tablet_v2_tablet_tool_button(pen->known, last.button, ZWP_TABLET_PAD_V2_BUTTON_STATE_RELEASED);
		}
		if (grab_is_on()) {
			// The program has asked to be moved, but the pen has not.
			grab_end(parts.server->cursor->x, parts.server->cursor->y);
		}
	}
	end_frame();
}

static void press_up(struct pen *pen, uint32_t button) {
	for (int at = 0; at < HELD; at++) {
		if (pen->held[at].button == button) {
			let_up(pen, &pen->held[at]);
			if (!holds(pen)) {
				hover(pen);
			}
			return;
		}
	}
}

// It is too far away to be seen, or not there any more.
static void leave(struct pen *pen) {
	for (int at = 0; at < HELD; at++) {
		if (pen->held[at].button != 0) {
			let_up(pen, &pen->held[at]);
		}
	}
	const bool was_mouse = pen->role == ROLE_MOUSE, was_there = pen->role != ROLE_NONE;
	leave_program(pen);
	pen->role = ROLE_NONE;
	corners_button(); // It does not rest in a corner either.
	if (was_mouse && parts.server->seat->pointer_state.button_count == 0 && !grab_is_on() && frame_held() == NULL) {
		// No button and no part of a window stays lit where no pointer is.
		frame_point(NULL, 0, 0);
		wlr_seat_pointer_notify_clear_focus(parts.server->seat);
	}
	if (was_there) {
		cursor_show(parts.server, "default");
		end_frame();
	}
}

static void drop(struct pen *pen) {
	wl_list_remove(&pen->link);
	wl_list_remove(&pen->destroy.link);
	wl_list_remove(&pen->tablet_destroy.link);
	wl_list_remove(&pen->set_cursor.link);
	free(pen);
}

static void lie_on(struct pen *pen, struct wlr_input_device *tablet) {
	if (pen->tablet != tablet) {
		pen->tablet = tablet;
		wl_list_remove(&pen->tablet_destroy.link);
		wl_list_init(&pen->tablet_destroy.link);
		if (tablet != NULL) {
			wl_signal_add(&tablet->events.destroy, &pen->tablet_destroy);
		}
	}
}

static void on_pen_destroy(struct wl_listener *listener, void *data) {
	struct pen *pen = wl_container_of(listener, pen, destroy);
	leave(pen);
	drop(pen);
}

static void on_tablet_destroy(struct wl_listener *listener, void *data) {
	struct pen *pen = wl_container_of(listener, pen, tablet_destroy);
	leave(pen);
	lie_on(pen, NULL);
}

static void on_set_cursor(struct wl_listener *listener, void *data) {
	struct pen *pen = wl_container_of(listener, pen, set_cursor);
	const struct wlr_tablet_v2_event_cursor *event = data;
	if (pen->role == ROLE_PROGRAM && !grab_is_on() && pen->known->focused_surface != NULL &&
			wl_resource_get_client(pen->known->focused_surface->resource) == event->seat_client->client) {
		cursor_show_surface(parts.server, event->surface, event->hotspot_x, event->hotspot_y);
	}
}

static void on_set_shape(struct wl_listener *listener, void *data) {
	const struct wlr_cursor_shape_manager_v1_request_set_shape_event *event = data;
	const struct pen *pen;
	wl_list_for_each(pen, &parts.pens, link) {
		if (event->device_type == WLR_CURSOR_SHAPE_MANAGER_V1_DEVICE_TYPE_TABLET_TOOL && pen->role == ROLE_PROGRAM &&
				event->tablet_tool == pen->known && !grab_is_on() && pen->known->focused_surface != NULL &&
				wl_resource_get_client(pen->known->focused_surface->resource) == event->seat_client->client) {
			cursor_show(parts.server, wlr_cursor_shape_v1_name(event->shape));
		}
	}
}

// Nobody says when there is a new one: it is there with its first event.
static struct pen *pen_of(struct wlr_tablet *tablet, struct wlr_tablet_tool *tool, uint32_t time) {
	struct pen *pen;
	wl_list_for_each(pen, &parts.pens, link) {
		if (pen->tool == tool) {
			lie_on(pen, &tablet->base);
			pen->time = time;
			return pen;
		}
	}
	pen = calloc(1, sizeof(*pen));
	if (pen == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot follow a pen");
		return NULL;
	}
	pen->tool = tool;
	pen->time = time;
	pen->tablet_destroy.notify = on_tablet_destroy;
	wl_list_init(&pen->tablet_destroy.link);
	lie_on(pen, &tablet->base);
	pen->x = parts.server->cursor->x;
	pen->y = parts.server->cursor->y;
	// Before the library hears that the pen is gone, and forgets it.
	pen->destroy.notify = on_pen_destroy;
	wl_signal_add(&tool->events.destroy, &pen->destroy);
	pen->known = wlr_tablet_tool_create(tablets_manager(), parts.server->seat, tool);
	wl_list_init(&pen->set_cursor.link);
	if (pen->known != NULL) {
		pen->set_cursor.notify = on_set_cursor;
		wl_signal_add(&pen->known->events.set_cursor, &pen->set_cursor);
	}
	wl_list_insert(&parts.pens, &pen->link);
	return pen;
}

// The devices tell places as parts of what they reach.
static void find_place(struct pen *pen, double x, double y) {
	pen->part_x = x;
	pen->part_y = y;
	devices_place(pen->tablet, x, y, &pen->x, &pen->y);
}

static void on_proximity(struct wl_listener *listener, void *data) {
	const struct wlr_tablet_tool_proximity_event *event = data;
	struct pen *pen = pen_of(event->tablet, event->tool, event->time_msec);
	if (pen == NULL) {
		return;
	}
	if (event->state == WLR_TABLET_TOOL_PROXIMITY_OUT) {
		leave(pen);
	} else {
		find_place(pen, event->x, event->y);
		go(pen);
	}
}

static void tell_axes(struct pen *pen, const struct wlr_tablet_tool_axis_event *event) {
	const uint32_t axes = event->updated_axes;
	if ((axes & WLR_TABLET_TOOL_AXIS_PRESSURE) != 0) {
		wlr_send_tablet_v2_tablet_tool_pressure(pen->known, devices_pressure(pen->tablet, event->pressure));
	}
	if ((axes & WLR_TABLET_TOOL_AXIS_DISTANCE) != 0) {
		wlr_send_tablet_v2_tablet_tool_distance(pen->known, event->distance);
	}
	if ((axes & (WLR_TABLET_TOOL_AXIS_TILT_X | WLR_TABLET_TOOL_AXIS_TILT_Y)) != 0) {
		wlr_send_tablet_v2_tablet_tool_tilt(pen->known, pen->tilt_x, pen->tilt_y);
	}
	if ((axes & WLR_TABLET_TOOL_AXIS_ROTATION) != 0) {
		wlr_send_tablet_v2_tablet_tool_rotation(pen->known, event->rotation);
	}
	if ((axes & WLR_TABLET_TOOL_AXIS_SLIDER) != 0) {
		wlr_send_tablet_v2_tablet_tool_slider(pen->known, event->slider);
	}
	if ((axes & WLR_TABLET_TOOL_AXIS_WHEEL) != 0) {
		wlr_send_tablet_v2_tablet_tool_wheel(pen->known, event->wheel_delta, 0);
	}
}

static void on_axis(struct wl_listener *listener, void *data) {
	const struct wlr_tablet_tool_axis_event *event = data;
	struct pen *pen = pen_of(event->tablet, event->tool, event->time_msec);
	if (pen == NULL) {
		return;
	}
	const uint32_t axes = event->updated_axes;
	pen->tilt_x = (axes & WLR_TABLET_TOOL_AXIS_TILT_X) != 0 ? event->tilt_x : pen->tilt_x;
	pen->tilt_y = (axes & WLR_TABLET_TOOL_AXIS_TILT_Y) != 0 ? event->tilt_y : pen->tilt_y;
	if ((axes & (WLR_TABLET_TOOL_AXIS_X | WLR_TABLET_TOOL_AXIS_Y)) != 0) {
		if (event->tool->type == WLR_TABLET_TOOL_TYPE_MOUSE || event->tool->type == WLR_TABLET_TOOL_TYPE_LENS) {
			// It is put down anywhere, as every mouse.
			pen->x = parts.server->cursor->x + event->dx;
			pen->y = parts.server->cursor->y + event->dy;
		} else {
			find_place(pen, (axes & WLR_TABLET_TOOL_AXIS_X) != 0 ? event->x : pen->part_x,
				(axes & WLR_TABLET_TOOL_AXIS_Y) != 0 ? event->y : pen->part_y);
		}
		go(pen);
	}
	if (pen->role == ROLE_PROGRAM) {
		tell_axes(pen, event);
	}
}

static void on_tip(struct wl_listener *listener, void *data) {
	const struct wlr_tablet_tool_tip_event *event = data;
	struct pen *pen = pen_of(event->tablet, event->tool, event->time_msec);
	if (pen != NULL && event->state == WLR_TABLET_TOOL_TIP_DOWN) {
		press_down(pen, BTN_TOUCH);
	} else if (pen != NULL) {
		press_up(pen, BTN_TOUCH);
	}
}

static void on_button(struct wl_listener *listener, void *data) {
	const struct wlr_tablet_tool_button_event *event = data;
	struct pen *pen = pen_of(event->tablet, event->tool, event->time_msec);
	if (pen != NULL && event->state == WLR_BUTTON_PRESSED) {
		press_down(pen, event->button);
	} else if (pen != NULL) {
		press_up(pen, event->button);
	}
}

// The screens were locked, or something else has come below it. What it does goes on once it lets go.
static void on_let_go(struct wl_listener *listener, void *data) {
	struct pen *pen;
	wl_list_for_each(pen, &parts.pens, link) {
		if (pen->role == ROLE_PROGRAM && parts.server->locked) {
			leave_program(pen);
		}
	}
}

bool pens_hold(const struct wlr_surface *surface, uint32_t serial) {
	const struct pen *pen;
	wl_list_for_each(pen, &parts.pens, link) {
		if (pen->role != ROLE_PROGRAM || pen->known->focused_surface == NULL ||
				wlr_surface_get_root_surface(pen->known->focused_surface) != surface) {
			continue;
		}
		bool is_so = pen->known->is_down && pen->known->down_serial == serial;
		for (size_t at = 0; at < pen->known->num_buttons; at++) {
			is_so = is_so || pen->known->pressed_serials[at] == serial;
		}
		if (is_so) {
			return true;
		}
	}
	return false;
}

static void listen(struct wl_signal *signal, struct wl_listener *listener, wl_notify_func_t notify) {
	listener->notify = notify;
	wl_signal_add(signal, listener);
}

void pens_start(struct server *server) {
	parts.server = server;
	wl_list_init(&parts.pens);
	listen(&server->cursor->events.tablet_tool_axis, &parts.axis, on_axis);
	listen(&server->cursor->events.tablet_tool_proximity, &parts.proximity, on_proximity);
	listen(&server->cursor->events.tablet_tool_tip, &parts.tip, on_tip);
	listen(&server->cursor->events.tablet_tool_button, &parts.button, on_button);
	listen(&server->shapes->events.request_set_shape, &parts.set_shape, on_set_shape);
	listen(&server->events.let_go, &parts.let_go, on_let_go);
}

void pens_finish(struct server *server) {
	struct pen *pen, *next;
	wl_list_for_each_safe(pen, next, &parts.pens, link) {
		drop(pen);
	}
	wl_list_remove(&parts.axis.link);
	wl_list_remove(&parts.proximity.link);
	wl_list_remove(&parts.tip.link);
	wl_list_remove(&parts.button.link);
	wl_list_remove(&parts.set_shape.link);
	wl_list_remove(&parts.let_go.link);
}
