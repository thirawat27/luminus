// How a screen shows the next picture of a game: at once, also in the middle of the one before, or as soon as it is ready.
#ifndef LUMINUS_PACE_H
#define LUMINUS_PACE_H

#include <stdbool.h>

struct meter;
struct wlr_scene_output;

struct pace {
	// What somebody wants now
	bool minds; // whether the screen adapts depends on what is shown
	bool adapts;
	bool tears;
	bool whole; // the next picture counts as new everywhere
	// What came of it
	bool torn; // the last picture did not wait
	bool refused; // the screen cannot change whether it adapts
};

// Draws the screen, if there is something new. What it cannot do is left out.
void pace_draw(struct wlr_scene_output *scene_output, struct pace *pace, struct meter *meter);

#endif
