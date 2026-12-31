#include "input/ghost.h"

#include <wlr/interfaces/wlr_pointer.h>
#include <wlr/types/wlr_cursor.h>

#include "base/server.h"

static struct wlr_pointer ghost;

void ghost_start(struct server *server) {
	static const struct wlr_pointer_impl impl = {.name = "luminus"};
	wlr_pointer_init(&ghost, &impl, "Luminus");
	wlr_cursor_attach_input_device(server->cursor, &ghost.base);
}

void ghost_finish(struct server *server) {
	wlr_pointer_finish(&ghost);
}

void ghost_move(double across, double down, uint32_t time) {
	struct wlr_pointer_motion_event event = {
		.pointer = &ghost,
		.time_msec = time,
		.delta_x = across,
		.delta_y = down,
		.unaccel_dx = across,
		.unaccel_dy = down,
	};
	wl_signal_emit_mutable(&ghost.events.motion, &event);
	wl_signal_emit_mutable(&ghost.events.frame, &ghost);
}

void ghost_press(uint32_t button, bool down, uint32_t time) {
	struct wlr_pointer_button_event event = {
		.pointer = &ghost,
		.time_msec = time,
		.button = button,
		.state = down ? WL_POINTER_BUTTON_STATE_PRESSED : WL_POINTER_BUTTON_STATE_RELEASED,
	};
	wlr_pointer_notify_button(&ghost, &event);
	wl_signal_emit_mutable(&ghost.events.frame, &ghost);
}

bool ghost_is(const struct wlr_pointer *pointer) {
	return pointer == &ghost;
}
