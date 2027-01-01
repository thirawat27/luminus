// What the colors of programs and screens mean: programs say it, and screens may have a profile. For HDR see mode.h.
#ifndef LUMINUS_COLOR_H
#define LUMINUS_COLOR_H

struct server;

void color_start(struct server *server);
void color_finish(struct server *server);

#endif
