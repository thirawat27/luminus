// What a motion is, and what can be chosen for it. The ones that there are stand in motions.h.
#ifndef LUMINUS_MOTION_H
#define LUMINUS_MOTION_H

#include <stdbool.h>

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

#endif
