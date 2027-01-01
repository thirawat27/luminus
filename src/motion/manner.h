// How something moves, as a person writes it: "pop, 180 ms, curve soft, from 92%".
#ifndef LUMINUS_MANNER_H
#define LUMINUS_MANNER_H

#include <stdbool.h>

#include "motion/course.h"
#include "motion/events.h"
#include "motion/motions.h"

enum { MANNER_LONGEST = 5000 }; // milliseconds

struct manner {
	const struct motion *motion;
	double options[MOTION_OPTIONS];
	int length; // milliseconds
	char course[COURSE_NAME]; // the name, as somebody may change what it is
};

// What the text does not say is as usual for this event. What is wrong is in `wrong`, or it is empty, and then only the
// manner has changed.
void manner_read(enum event event, const char *text, struct manner *manner, char wrong[]);
// The manner that the event has as long as nobody says anything.
struct manner manner_usual(enum event event);
// Whether this part behind a comma still belongs to the motion before it.
bool manner_goes_on(const char *part);
// As it can be read again. The room is for WORDS_MESSAGE.
void manner_print(const struct manner *manner, char text[]);

// The plainest one that does as much, in the same time, for when there is too much to look at.
void manner_plain(enum event event, struct manner *manner);
bool manner_moves(const struct manner *manner);
// What is seen after this part of the time, from 0 to 1.
struct pose manner_pose(const struct manner *manner, const struct stage *stage, const struct course *course, double time);

#endif
