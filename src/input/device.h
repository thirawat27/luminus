// What there is to point with: mice, touchpads, touchscreens and pens. Each has what the settings say about it, and some
// lie on a screen.
#ifndef LUMINUS_DEVICE_H
#define LUMINUS_DEVICE_H

#include <stdbool.h>
#include <stdint.h>

struct server;
struct text;
struct wlr_input_device;

void devices_start(struct server *server);
void devices_finish(struct server *server);
void devices_add(struct server *server, struct wlr_input_device *device);

// All touchpads, on or off: enum change. This counts until the settings are read again.
void devices_use_touchpads(struct server *server, uint32_t change);

// Where on the screens this place on the device is, which it tells as parts of all that it reaches.
void devices_place(struct wlr_input_device *device, double x, double y, double *across, double *down);
double devices_pressure(const struct wlr_input_device *device, double pressure);
// How much further than usual it scrolls: 1 is as usual.
double devices_scroll(const struct wlr_input_device *device, bool by_fingers);
// All of them as JSON.
void devices_tell(struct text *text);

#endif
