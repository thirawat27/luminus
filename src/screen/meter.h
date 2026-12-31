// How long each picture of a screen takes to draw, and whether a window went to the screen without being drawn at all.
#ifndef LUMINUS_METER_H
#define LUMINUS_METER_H

#include <stdbool.h>
#include <stdint.h>

#include "draw/scene.h"

struct wlr_output;
struct wlr_output_state;

enum { METER_KEEPS = 120 }; // pictures, about two seconds of a film

// What a picture needs besides the window that fills the screen, so that this window cannot go there alone.
enum meter_needs {
	METER_PICTURES = 1, // a program takes pictures of the screen
	METER_POINTER = 2, // the pointer is drawn, for the card does not show it
	METER_ZOOM = 4,
};

struct meter {
	struct wlr_scene_timer timer;
	bool blind; // the card cannot tell how long it took
	bool waits; // the card may not be ready with the last picture yet
	bool rested; // nothing was drawn for a while before it
	int64_t began, took; // of the last picture, in nanoseconds, as far as the processor knows
	float times[METER_KEEPS]; // in milliseconds
	uint64_t count; // of all pictures. The next time goes to count % METER_KEEPS
	float last; // that was read
	bool direct; // the last picture was that of the window itself
	uint32_t needs; // enum meter_needs, for the last picture
	float slower; // for the tests: milliseconds that each picture seems to take longer
};

struct meter_sum {
	float room; // from one picture to the next, in milliseconds
	float mean, longest;
	unsigned late; // how many took longer than that
	unsigned pictures; // of which all of this is true
};

// Before a picture is made, and once that has a state. The timer is for the scene, or NULL.
struct wlr_scene_timer *meter_begin(struct meter *meter, const struct wlr_output *output);
void meter_end(struct meter *meter, const struct wlr_output *output, const struct wlr_output_state *state, bool zoomed);
// When the last picture is on the screen, so that the card knows how long it took. True when there is a new time.
bool meter_read(struct meter *meter);
// Before the renderer goes.
void meter_forget(struct meter *meter);

float meter_room(const struct wlr_output *output);
struct meter_sum meter_sum(const struct meter *meter, const struct wlr_output *output);

#endif
