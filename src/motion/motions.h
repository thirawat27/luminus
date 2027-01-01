// The motions that there are: how something comes, goes, or gets from one place to another. A new one is one line in the
// table of motions.c and one function there. Nobody else knows any of them by its name.
#ifndef LUMINUS_MOTIONS_H
#define LUMINUS_MOTIONS_H

#include <stdbool.h>

#include "motion/events.h"
#include "motion/motion.h"

// From 0 on, and NULL after the last one. Those of a person come behind the others.
const struct motion *motions_at(int at);
// One moment of a motion that a person makes: see keys.h. What is wrong is in `wrong`, or it is empty.
void motions_add(const char *name, const char *what, char wrong[]);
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
