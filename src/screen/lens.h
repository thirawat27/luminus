// A glass over the whole screen where the pointer is: what is near the pointer is seen larger, and the pointer moves
// the glass along. zoom.h says how much larger.
#ifndef LUMINUS_LENS_H
#define LUMINUS_LENS_H

#include <stdbool.h>

struct meter;
struct pace;
struct server;
struct wlr_output;
struct wlr_scene_output;

void lens_start(struct server *server);
void lens_finish(struct server *server);

// So many times as large from the next picture on. 1 takes the glass away.
void lens_show(double times);
// The screen that has it, or NULL.
struct wlr_output *lens_output(void);
// It could not be drawn the last time, and is away.
bool lens_is_broken(void);

// Draws this screen in place of the scene. False when it is not the one with the glass.
bool lens_draw(struct wlr_scene_output *scene_output, const struct pace *pace, struct meter *meter);

#endif
