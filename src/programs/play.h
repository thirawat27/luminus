// Games and films that fill a screen: they may ask that no picture waits, and the screen may adapt to them.
#ifndef LUMINUS_PLAY_H
#define LUMINUS_PLAY_H

#include <stdbool.h>

struct server;
struct wl_client;
struct wl_global;

void plays_start(struct server *server);
void plays_finish(struct server *server);
// Whether this program must not see that it can ask, as nobody would do what it wants.
bool plays_hides(const struct wl_client *client, const struct wl_global *global);

#endif
