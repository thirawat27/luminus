#include "motion/manner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base/near.h"
#include "base/words.h"
#include "motion/keys.h"

// "180 ms" or "180ms"
static bool read_length(const char *text, int *length) {
	char *end;
	const long number = strtol(text, &end, 10);
	end += strspn(end, " ");
	if (end == text || strcmp(end, "ms") != 0) {
		return false;
	}
	*length = number < 0 || number > MANNER_LONGEST ? -1 : (int)number;
	return true;
}

static void complain(const struct motion *motion, const char *text, char wrong[]) {
	struct near near = near_to(text);
	char names[128] = "";
	for (int at = 0; at < MOTION_OPTIONS && motion->options[at].name != NULL; at++) {
		const size_t length = strlen(names);
		near_try(&near, motion->options[at].name);
		snprintf(names + length, sizeof(names) - length, ", %s", motion->options[at].name);
	}
	near_try(&near, "curve");
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "The motion \"%s\" has no \"%.40s\". Perhaps it is \"%s\"", motion->name, text,
			near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "The motion \"%s\" has no \"%.40s\", but a time such as \"180 ms\", curve%s",
			motion->name, text, names);
	}
}

static void read_part(struct manner *manner, const char *text, char wrong[]) {
	const struct motion *motion = manner->motion;
	const char *rest;
	struct course course;
	if (read_length(text, &manner->length)) {
		if (manner->length < 1) {
			snprintf(wrong, WORDS_MESSAGE, "A motion takes from 1 to %d ms", MANNER_LONGEST);
		}
		return;
	}
	if (words_begin(text, "curve", &rest)) {
		if (courses_find(rest, &course, wrong)) {
			snprintf(manner->course, sizeof(manner->course), "%s", rest);
		}
		return;
	}
	for (int at = 0; at < MOTION_OPTIONS && motion->options[at].name != NULL; at++) {
		if (words_begin(text, motion->options[at].name, &rest)) {
			option_read(&motion->options[at], rest, &manner->options[at], wrong);
			return;
		}
	}
	complain(motion, text, wrong);
}

static void read(enum event event, const char *text, struct manner *manner, char wrong[]) {
	char *copy = strdup(text), *rest = copy;
	const char *name = copy != NULL ? words_tidy(words_next(&rest)) : "";
	struct manner next = *manner;
	wrong[0] = '\0';
	next.motion = motions_find(name, wrong);
	if (next.motion != NULL && (next.motion->flows & events_row(event)->flows) != events_row(event)->flows) {
		snprintf(wrong, WORDS_MESSAGE, "The motion \"%s\" cannot be used for \"%s\"", next.motion->name,
			events_row(event)->name);
	}
	for (int at = 0; wrong[0] == '\0' && at < MOTION_OPTIONS && next.motion->options[at].name != NULL; at++) {
		option_read(&next.motion->options[at], next.motion->options[at].usual, &next.options[at], wrong);
	}
	while (wrong[0] == '\0' && rest != NULL) {
		read_part(&next, words_tidy(words_next(&rest)), wrong);
	}
	if (wrong[0] == '\0') {
		*manner = next;
	}
	free(copy);
}

struct manner manner_usual(enum event event) {
	char wrong[WORDS_MESSAGE];
	struct manner manner = {0};
	read(event, events_row(event)->usual, &manner, wrong);
	return manner;
}

void manner_read(enum event event, const char *text, struct manner *manner, char wrong[]) {
	struct manner next = manner_usual(event);
	read(event, text, &next, wrong);
	*manner = wrong[0] == '\0' ? next : *manner;
}

bool manner_goes_on(const char *part) {
	const struct motion *motion;
	const char *rest;
	int length;
	if (read_length(part, &length) || words_begin(part, "curve", &rest)) {
		return true;
	}
	for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
		for (int option = 0; option < MOTION_OPTIONS && motion->options[option].name != NULL; option++) {
			if (words_begin(part, motion->options[option].name, &rest)) {
				return true;
			}
		}
	}
	return false;
}

void manner_print(const struct manner *manner, char text[]) {
	const struct motion *motion = manner->motion;
	size_t length = (size_t)snprintf(text, WORDS_MESSAGE, "%s, %d ms, curve %s", motion->name, manner->length,
		manner->course);
	for (int at = 0; at < MOTION_OPTIONS && motion->options[at].name != NULL; at++) {
		char value[32];
		option_print(&motion->options[at], manner->options[at], value);
		length += (size_t)snprintf(text + length, WORDS_MESSAGE - length, ", %s %s", motion->options[at].name, value);
	}
}

void manner_plain(enum event event, struct manner *manner) {
	const struct motion *motion;
	for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
		if (motion->plain && (motion->flows & events_row(event)->flows) == events_row(event)->flows) {
			manner->motion = motion;
			return;
		}
	}
}

bool manner_moves(const struct manner *manner) {
	return manner->motion != NULL && (manner->motion->far != NULL || manner->motion->keys != NULL);
}

struct pose manner_pose(const struct manner *manner, const struct stage *stage, const struct course *course, double time) {
	struct pose here = pose_here(stage), far = here;
	const bool goes = stage->flow == FLOW_OUT;
	if (manner->motion->keys != NULL) {
		// It is written for something that goes. What comes does the same the other way round.
		keys_pose(manner->motion->keys, stage, course, goes ? time : 1 - time, &here);
		return here;
	}
	manner->motion->far(stage, manner->options, &far);
	pose_mix(goes ? &here : &far, goes ? &far : &here, course_at(course, time));
	return goes ? here : far;
}
