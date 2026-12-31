// ext-background-effect-v1: programs say behind which part of a surface the background is to be blurred. wlroots 0.20 does
// not have this protocol.
#ifndef LUMINUS_BACKGROUND_H
#define LUMINUS_BACKGROUND_H

#include <stdbool.h>

struct server;
struct wlr_box;
struct wlr_scene_tree;
struct wlr_surface;

void background_start(struct server *server);

// The surface is shown in this tree: from now on the blur behind it follows what the program says.
void background_follow(struct wlr_surface *surface, struct wlr_scene_tree *tree);

// Whether there is blur at all. All programs hear of it, and it is gone or there again at once.
void background_set(bool on);
bool background_is_on(void);
// Whether some of it lies on this screen.
bool background_is_seen(const struct wlr_box *screen);

#endif
