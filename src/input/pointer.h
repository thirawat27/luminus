// The mouse, and what lies below it.
#ifndef LUMINUS_POINTER_H
#define LUMINUS_POINTER_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct wlr_input_device;

void pointer_start(struct server *server);
void pointer_finish(struct server *server);
// A device that knows places, such as a pen, is there now, in the coordinates of the layout.
void pointer_to(struct server *server, struct wlr_input_device *device, double x, double y, uint32_t time);
// Something else, such as a finger, does what the button of a mouse would do.
void pointer_button(struct server *server, uint32_t button, bool down, uint32_t time);

#endif
