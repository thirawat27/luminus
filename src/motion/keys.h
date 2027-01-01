// The motions that a person makes: where something is, how large and how clear, at some moments of its way.
//   motion leap = 0%: at window, size 100%, clear 0%
//   motion leap = 100%: at goal, size 10%, clear 100%
#ifndef LUMINUS_KEYS_H
#define LUMINUS_KEYS_H

#include "motion/pose.h"

struct course;
struct keys;
struct motion;

void keys_reset(void);
// One moment of a motion. What is wrong is in `wrong`, or it is empty.
void keys_add(const char *name, const char *what, char wrong[]);
// From 0 on, and NULL after the last one.
const struct motion *keys_motion(int at);
// What is seen after this part of the time. Where a moment has no curve of its own it gets this one.
void keys_pose(const struct keys *keys, const struct stage *stage, const struct course *course, double time,
	struct pose *pose);

#endif
