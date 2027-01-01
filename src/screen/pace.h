// How a screen shows the next picture of a game: at once, also in the middle of the one before, or as soon as it is ready.
#ifndef LUMINUS_PACE_H
#define LUMINUS_PACE_H

#include <stdbool.h>

struct meter;
struct wlr_color_transform;
struct wlr_output;
struct wlr_scene_output;

struct pace {
	// What somebody wants now
	bool minds; // whether the screen adapts depends on what is shown
	bool adapts;
	bool tears;
	bool whole; // the next picture counts as new everywhere
	struct wlr_color_transform *profile; // of the colors of the screen, or NULL
	// What came of it
	bool torn; // the last picture did not wait
	bool refused; // the screen cannot change whether it adapts
};

// Draws the screen, if there is something new. What it cannot do is left out.
void pace_draw(struct wlr_scene_output *scene_output, struct pace *pace, struct meter *meter);

// How the colors of the finished picture are changed, or NULL. A screen with HDR has its own way for that.
struct wlr_color_transform *pace_colors(const struct wlr_output *output, const struct pace *pace);
// A color that is drawn on the finished picture of this screen looks as it does on the others.
void pace_fit(const struct wlr_output *output, float color[3]);
// Every dot of it changes, and whoever takes pictures of this screen hears of it.
void pace_again(struct wlr_output *output);

#endif
