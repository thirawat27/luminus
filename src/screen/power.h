// Screens that are switched off for a while. Everything stays where it is on them, and whoever comes back finds them on.
#ifndef LUMINUS_POWER_H
#define LUMINUS_POWER_H

#include <stdbool.h>
#include <stdint.h>

struct screen;
struct server;

void power_set(struct screen *screen, bool on);
// All of them, with one of enum change: see settings/deed.h.
void power_change(struct server *server, uint32_t change);
// Somebody types, or moves something.
void power_wake(struct server *server);

#endif
