// How fast something goes while it is on its way: evenly, with a soft end, or as if it hung on a spring. A person knows
// it as a curve, and can add some: "curve bounce = spring 300 20 1".
#ifndef LUMINUS_COURSE_H
#define LUMINUS_COURSE_H

#include <stdbool.h>

struct near;
struct text;

struct course {
	enum {
		COURSE_BEZIER,
		COURSE_SPRING,
	} kind;
	double numbers[4]; // both points, or how stiff, how braked and how heavy the spring is
	double rest; // seconds until the spring is still
};

enum { COURSE_NAME = 32 }; // the longest name with its end

// How much of the way is done after this part of the time. Both go from 0 to 1, and a spring may go further for a while.
double course_at(const struct course *course, double time);

// Only those of a person are forgotten.
void courses_reset(void);
// "bezier 0.2 0 0 1" or "spring 300 20 1". What is wrong is in `wrong`, or it is empty.
void courses_add(const char *name, const char *what, char wrong[]);
// False, and `wrong` says so, when there is none of this name.
bool courses_find(const char *name, struct course *course, char wrong[]);
// What a name can be, for a motion as well.
bool course_is_name(const char *name);

// Calls this for each of them: its name, what it is, and what it is for, which is empty for those of a person.
void courses_each(void (*hear)(void *data, const char *name, const char *what, const char *help), void *data);

#endif
