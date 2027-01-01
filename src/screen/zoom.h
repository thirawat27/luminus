// How much larger everything is seen near the pointer, and how it gets there. lens.h draws it.
#ifndef LUMINUS_ZOOM_H
#define LUMINUS_ZOOM_H

#include <stdbool.h>
#include <stdint.h>

struct server;

void zoom_start(struct server *server);
void zoom_finish(struct server *server);

bool zoom_is_on(void);
// As large as it was the last time.
void zoom_set(bool on);
// A step nearer, or with 1 a step back, until all is as usual again.
void zoom_step(struct server *server, uint32_t back);

#endif
