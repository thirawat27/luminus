// The motions that there are: how something comes, goes, or gets from one place to another. A new one is one line in the
// table of motions.c and one function there. Nobody else knows any of them by its name.
#ifndef LUMINUS_MOTIONS_H
#define LUMINUS_MOTIONS_H

#include <stdbool.h>

#include "motion/events.h"
#include "motion/pose.h"

struct keys;

enum option_type {
	OPTION_PERCENT, // is 0.92 for "92%"
	OPTION_POINTS,
	OPTION_YES, // 0 or 1
	OPTION_WAY, // enum heading
};

enum heading {
	HEADING_USUAL, // as the event says
	HEADING_UP,
	HEADING_DOWN,
	HEADING_LEFT,
	HEADING_RIGHT,
	HEADING_SIDEWAYS, // left or right, as the event says
	HEADING_UPRIGHT, // up or down
	HEADINGS,
};

struct option {
	const char *name; // NULL behind the last one
	enum option_type type;
	double least, most; // as somebody writes them
	const char *usual; // as well
	const char *help;
};

enum { MOTION_OPTIONS = 3, MOTION_NAME = 32 };

struct motion {
	const char *name;
	unsigned flows; // all that it can do
	// Changes the pose, which is where the thing belongs, to the other end of its way. NULL is no motion at all.
	void (*far)(const struct stage *stage, const double options[], struct pose *pose);
	struct option options[MOTION_OPTIONS];
	const char *help;
	bool plain; // it is easy to draw and to look at, so that it can be done many times at once
	const struct keys *keys; // of one that a person has made, instead of a function
};

// From 0 on, and NULL after the last one. Those of a person come behind the others.
const struct motion *motions_at(int at);
// Or NULL, and `wrong` says so.
const struct motion *motions_find(const char *name, char wrong[]);

// Whether it does all that happens with this event.
bool motion_can(const struct motion *motion, enum event event);

extern const char *const motion_headings[HEADINGS];
// "percent", "points", "yes or no" or "way".
const char *option_type(const struct option *option);
// "92%", "12", "yes" or "up", without the name. What is wrong is in `wrong`, or it is empty.
void option_read(const struct option *option, const char *text, double *value, char wrong[]);
// As it can be written. The room is for at least 32 letters.
void option_print(const struct option *option, double value, char text[]);

#endif
