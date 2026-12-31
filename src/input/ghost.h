// A mouse that nobody has plugged in. With it Luminus itself does what a hand would do, and all else is as with a real one.
#ifndef LUMINUS_GHOST_H
#define LUMINUS_GHOST_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct wlr_pointer;

void ghost_start(struct server *server);
void ghost_finish(struct server *server);
void ghost_move(double across, double down, uint32_t time);
void ghost_press(uint32_t button, bool down, uint32_t time);
// Whether something came from it, and not from a hand.
bool ghost_is(const struct wlr_pointer *pointer);

#endif
