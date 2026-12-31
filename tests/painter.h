// A program that knows of drawing tablets, for the tests: what it hears of the pen and of the buttons on the tablet.
#ifndef LUMINUS_TEST_PAINTER_H
#define LUMINUS_TEST_PAINTER_H

#include <stdbool.h>
#include <stdint.h>

struct program;
struct wl_surface;

struct painter {
	struct zwp_tablet_v2 *tablet; // or NULL once it is gone, as with all that follows
	struct zwp_tablet_tool_v2 *pen;
	struct zwp_tablet_pad_v2 *pad;
	struct wp_cursor_shape_device_v1 *shape; // of the pointer that is where the pen is

	struct wl_surface *on; // that the pen is above, or NULL
	double x, y, pressure, tilt_x, tilt_y;
	bool down;
	uint32_t button, serial; // of the last button, and of whatever went down last
	bool button_down;
	unsigned nears, fars, downs, ups, frames;

	struct wl_surface *pad_on; // that hears of the buttons, or NULL
	uint32_t pad_buttons, pad_button, pad_mode;
	unsigned pad_downs, pad_ups;
	double angle; // of the finger on the ring, or -1
};

struct painter *painter_start(struct program *program);
// The pen looks like this picture above its windows, if it may.
void painter_show(struct painter *painter, struct wl_surface *picture);

#endif
