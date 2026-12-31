// The lines for one device, such as "device Logitech* = speed -20, natural yes": how a mouse or a touchpad feels, and which
// part of which screen a touchscreen or a pen reaches.
#ifndef LUMINUS_GEAR_H
#define LUMINUS_GEAR_H

#include <stdbool.h>

#include "settings/settings.h"

enum gear_turn {
	GEAR_UPRIGHT,
	GEAR_LEFT,
	GEAR_OVER,
	GEAR_RIGHT,
};

struct gear {
	struct feel feel;
	bool off;
	char screen[64]; // or empty
	double matrix[6]; // as libinput calibrates: two rows that make a place out of one, both as parts of the whole
	enum gear_turn turn; // that the device itself lies
	double area[4]; // the left, upper, right and lower end of the part that is used, once it is turned
	double lightest, hardest; // the pressure of a pen that counts as none, and as all
};

// No line is there any more.
void gears_reset(void);
// What is wrong is in `wrong`, or it is empty.
void gears_add(const char *which, const char *what, char wrong[]);
// What the lines say about the device with this name, and otherwise the settings for all of its kind.
struct gear gear_of(const char *name, const struct feel *usual);
// A place on it, as the device tells it, becomes one on the screen. Both are parts of the whole.
void gear_place(const struct gear *gear, double *x, double *y);
double gear_pressure(const struct gear *gear, double pressure);

#endif
