#include "motion/course.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"

enum {
	MOST = 32, // that a person can add
	STEPS = 24, // halves of the way to a number that is exact enough for the largest screen
	LONGEST = 10, // seconds that a spring may swing
};

static const struct {
	const char *name, *what, *help;
} usual[] = {
	{"calm", "bezier 0.33 1 0.68 1", "Fast at first, and slower towards the end"},
	{"soft", "bezier 0.2 0 0 1", "Slow at both ends, and much slower at the last one"},
	{"linear", "bezier 0 0 1 1", "As fast all the time"},
	{"lively", "spring 300 22 1", "A spring that goes a little too far and comes back"},
};

enum { USUAL = sizeof(usual) / sizeof(usual[0]) };

static struct own {
	char name[COURSE_NAME], what[64];
	struct course course;
} owns[MOST];
static int count;

// A place on one axis of the curve from 0 to 1 with these two points between them.
static double bezier(double one, double other, double at) {
	const double left = 1 - at;
	return 3 * left * left * at * one + 3 * left * at * at * other + at * at * at;
}

static double bezier_at(const double numbers[4], double time) {
	double low = 0, high = 1;
	for (int step = 0; step < STEPS; step++) {
		const double middle = (low + high) / 2;
		if (bezier(numbers[0], numbers[2], middle) < time) {
			low = middle;
		} else {
			high = middle;
		}
	}
	return bezier(numbers[1], numbers[3], (low + high) / 2);
}

// How far a spring is from where it rests, which is 1 at first.
static double spring_left(const double numbers[4], double seconds) {
	const double own = sqrt(numbers[0] / numbers[2]); // as it swings without a brake
	const double brake = numbers[1] / (2 * sqrt(numbers[0] * numbers[2]));
	if (brake < 1) {
		const double swings = own * sqrt(1 - brake * brake);
		return exp(-brake * own * seconds) * (cos(swings * seconds) + brake * own / swings * sin(swings * seconds));
	}
	if (brake == 1) {
		return exp(-own * seconds) * (1 + own * seconds);
	}
	const double root = own * sqrt(brake * brake - 1), slow = -brake * own + root, fast = -brake * own - root;
	return (slow * exp(fast * seconds) - fast * exp(slow * seconds)) / (slow - fast);
}

double course_at(const struct course *course, double time) {
	if (!(time > 0)) {
		return 0;
	}
	if (time >= 1) {
		return 1;
	}
	if (course->kind == COURSE_BEZIER) {
		return bezier_at(course->numbers, time);
	}
	// The little that is left in the end is spread over all of the way, so that it arrives.
	return 1 - spring_left(course->numbers, time * course->rest) + time * spring_left(course->numbers, course->rest);
}

static double rest_of(const double numbers[4]) {
	double last = 0.05;
	for (double seconds = 0; seconds < LONGEST; seconds += 0.01) {
		last = fabs(spring_left(numbers, seconds)) > 0.002 ? seconds + 0.01 : last;
	}
	return last;
}

static bool read_numbers(const char *text, double numbers[], int wanted, double least, double most) {
	for (int at = 0; at < wanted; at++) {
		char *end;
		numbers[at] = strtod(text, &end);
		if (end == text || !(numbers[at] >= least && numbers[at] <= most) || *end != (at + 1 < wanted ? ' ' : '\0')) {
			return false;
		}
		text = end + 1;
	}
	return true;
}

static bool read(const char *what, struct course *course, char wrong[]) {
	const char *rest;
	*course = (struct course){0};
	if (words_begin(what, "bezier", &rest)) {
		course->kind = COURSE_BEZIER;
		const double *numbers = course->numbers;
		if (!read_numbers(rest, course->numbers, 4, -2, 3) || numbers[0] < 0 || numbers[0] > 1 || numbers[2] < 0 ||
				numbers[2] > 1) {
			snprintf(wrong, WORDS_MESSAGE, "Behind \"bezier\" there have to be 4 numbers such as 0.2 0 0 1, the first and "
				"the third from 0 to 1, and the others from -2 to 3");
		}
	} else if (words_begin(what, "spring", &rest)) {
		course->kind = COURSE_SPRING;
		if (!read_numbers(rest, course->numbers, 3, 0.1, 10000)) {
			snprintf(wrong, WORDS_MESSAGE, "Behind \"spring\" there have to be 3 numbers from 0.1 to 10000, such as 300 20 1: "
				"how stiff, how braked and how heavy it is");
		} else {
			course->rest = rest_of(course->numbers);
		}
	} else {
		snprintf(wrong, WORDS_MESSAGE, "A curve is either bezier or spring, such as \"bezier 0.2 0 0 1\"");
	}
	return wrong[0] == '\0';
}

bool course_is_name(const char *name) {
	const size_t length = strlen(name);
	return length > 0 && length < COURSE_NAME && strpbrk(name, " ,:=\"\\") == NULL;
}

void courses_reset(void) {
	count = 0;
}

static struct own *own_of(const char *name) {
	for (int at = 0; at < count; at++) {
		if (strcasecmp(owns[at].name, name) == 0) {
			return &owns[at];
		}
	}
	return NULL;
}

void courses_add(const char *name, const char *what, char wrong[]) {
	struct course course;
	struct own *own = own_of(name);
	wrong[0] = '\0';
	if (!course_is_name(name)) {
		snprintf(wrong, WORDS_MESSAGE, "The name of a curve is one word of up to %d letters", COURSE_NAME - 1);
	} else if (own == NULL && count == MOST) {
		snprintf(wrong, WORDS_MESSAGE, "There are more than %d curves", MOST);
	} else if (strlen(what) >= sizeof(own->what)) {
		snprintf(wrong, WORDS_MESSAGE, "These numbers are too long");
	} else if (read(what, &course, wrong)) {
		own = own != NULL ? own : &owns[count++];
		snprintf(own->name, sizeof(own->name), "%s", name);
		snprintf(own->what, sizeof(own->what), "%s", what);
		own->course = course;
	}
}

bool courses_find(const char *name, struct course *course, char wrong[]) {
	const struct own *own = own_of(name);
	struct near near = near_to(name);
	if (own != NULL) {
		*course = own->course;
		return true;
	}
	for (int at = 0; at < USUAL; at++) {
		if (strcasecmp(usual[at].name, name) == 0) {
			char none[WORDS_MESSAGE] = "";
			return read(usual[at].what, course, none);
		}
		near_try(&near, usual[at].name);
	}
	for (int at = 0; at < count; at++) {
		near_try(&near, owns[at].name);
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is no curve \"%.40s\". Perhaps it is \"%s\"", name, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "There is no curve \"%.40s\". A line such as \"curve %.40s = bezier 0.2 0 0 1\" makes "
			"one", name, name);
	}
	return false;
}

void courses_each(void (*hear)(void *data, const char *name, const char *what, const char *help), void *data) {
	for (int at = 0; at < USUAL; at++) {
		if (own_of(usual[at].name) == NULL) {
			hear(data, usual[at].name, usual[at].what, usual[at].help);
		}
	}
	for (int at = 0; at < count; at++) {
		hear(data, owns[at].name, owns[at].what, "");
	}
}
