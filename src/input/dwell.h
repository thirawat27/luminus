// The pointer clicks by itself when it has moved and then rests, for hands that cannot press a button.
#ifndef LUMINUS_DWELL_H
#define LUMINUS_DWELL_H

#include <stdint.h>

struct server;

enum dwell {
	DWELL_LEFT,
	DWELL_RIGHT,
	DWELL_MIDDLE,
	DWELL_DOUBLE,
	DWELL_HOLD, // the next one lets go
};

void dwell_start(struct server *server);
void dwell_finish(struct server *server);
// enum change
void dwell_use(struct server *server, uint32_t change);
// What the next click is, and only that: enum dwell.
void dwell_next(struct server *server, uint32_t kind);

#endif
