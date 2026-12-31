// Drawing pens. A program that knows of tablets gets them as they are, with their pressure and all. Everywhere else, and
// on titles and frames, they do what a mouse does: the tip is the left button.
#ifndef LUMINUS_PEN_H
#define LUMINUS_PEN_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct wlr_surface;

void pens_start(struct server *server);
void pens_finish(struct server *server);
// Whether a pen is down on this window or one of its parts, and this number is what its program was told then.
bool pens_hold(const struct wlr_surface *surface, uint32_t serial);

#endif
