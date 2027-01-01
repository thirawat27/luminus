#include "motion/keys.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"
#include "motion/course.h"
#include "motion/motions.h"

enum {
	MOTIONS = 32,
	MOMENTS = 16, // of one motion
	FAR = 10000, // points from a place
};

enum place {
	PLACE_WINDOW,
	PLACE_GOAL,
	PLACE_POINTER,
	PLACE_CENTER,
	PLACE_LEFT,
	PLACE_RIGHT,
	PLACE_TOP,
	PLACE_BOTTOM,
	PLACES,
};

static const char *const places[PLACES] = {
	[PLACE_WINDOW] = "window",
	[PLACE_GOAL] = "goal",
	[PLACE_POINTER] = "pointer",
	[PLACE_CENTER] = "center",
	[PLACE_LEFT] = "left",
	[PLACE_RIGHT] = "right",
	[PLACE_TOP] = "top",
	[PLACE_BOTTOM] = "bottom",
};

struct moment {
	double when; // from 0 to 1
	enum place place;
	double x, y; // from there, in points
	double size; // 1 is that of the window
	double clear, shadow, tint; // from 0 to 1
	double corners; // in points, or less than 0 for those of the window
	unsigned color;
	struct course course; // on the way to here
	bool has_course;
};

struct keys {
	struct motion motion;
	char name[MOTION_NAME];
	struct moment moments[MOMENTS]; // in their order
	int count;
};

static struct keys all[MOTIONS];
static int count;

void keys_reset(void) {
	memset(all, 0, sizeof(all));
	count = 0;
}

const struct motion *keys_motion(int at) {
	return at < count ? &all[at].motion : NULL;
}

// Reading

static bool read_number(const char *text, const char *sign, double least, double most, double *number) {
	char *end;
	*number = strtod(text, &end);
	return end != text && strcmp(end, sign) == 0 && *number >= least && *number <= most;
}

static bool read_part(const char *text, double most, double *part) {
	const bool good = read_number(text, "%", 0, most, part);
	*part /= 100;
	return good;
}

static bool read_at(const char *text, struct moment *moment) {
	const size_t length = strcspn(text, " ");
	for (int place = 0; place < PLACES; place++) {
		if (strlen(places[place]) == length && strncasecmp(places[place], text, length) == 0) {
			moment->place = (enum place)place;
			moment->x = moment->y = 0;
			if (text[length] == '\0') {
				return true;
			}
			char *end;
			moment->x = strtod(text + length + 1, &end);
			return end != text + length + 1 && *end == ' ' && fabs(moment->x) <= FAR &&
				read_number(end + 1, "", -FAR, FAR, &moment->y);
		}
	}
	return false;
}

static bool read_size(const char *text, struct moment *moment) {
	return read_part(text, 400, &moment->size);
}

static bool read_clear(const char *text, struct moment *moment) {
	return read_part(text, 100, &moment->clear);
}

static bool read_shadow(const char *text, struct moment *moment) {
	return read_part(text, 100, &moment->shadow);
}

static bool read_tint(const char *text, struct moment *moment) {
	return read_part(text, 100, &moment->tint);
}

static bool read_corners(const char *text, struct moment *moment) {
	return read_number(text, "", 0, FAR, &moment->corners);
}

static bool read_color(const char *text, struct moment *moment) {
	return words_color(text, &moment->color);
}

static const struct word {
	const char *name;
	bool (*read)(const char *text, struct moment *moment);
	const char *like;
} words[] = {
	{"at", read_at, "window, goal, pointer, center, left, right, top or bottom, and how far from there, such as "
		"\"window 0 -60\""},
	{"size", read_size, "70%, and no more than 400%"},
	{"clear", read_clear, "100%"},
	{"corners", read_corners, "24"},
	{"shadow", read_shadow, "50%"},
	{"tint", read_tint, "30%"},
	{"color", read_color, "#8576ea"},
};

enum { WORDS = sizeof(words) / sizeof(words[0]) };

static void read_word(const char *text, struct moment *moment, char wrong[]) {
	const char *rest;
	if (words_begin(text, "curve", &rest)) {
		moment->has_course = courses_find(rest, &moment->course, wrong);
		return;
	}
	char first[32];
	snprintf(first, sizeof(first), "%.*s", (int)strcspn(text, " "), text);
	struct near near = near_to(first);
	for (int at = 0; at < WORDS; at++) {
		near_try(&near, words[at].name);
		if (words_begin(text, words[at].name, &rest)) {
			if (!words[at].read(rest, moment)) {
				snprintf(wrong, WORDS_MESSAGE, "Behind \"%s\" there has to be something like %s", words[at].name,
					words[at].like);
			}
			return;
		}
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "A motion has no \"%.60s\". Perhaps it is \"%s\"", text, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "A motion has no \"%.60s\", but at, size, clear, corners, shadow, tint, color and "
			"curve", text);
	}
}

static struct keys *keys_of(const char *name, char wrong[]) {
	for (int at = 0; at < count; at++) {
		if (strcasecmp(all[at].name, name) == 0) {
			return &all[at];
		}
	}
	char none[WORDS_MESSAGE];
	if (!course_is_name(name)) {
		snprintf(wrong, WORDS_MESSAGE, "The name of a motion is one word of up to %d letters", COURSE_NAME - 1);
	} else if (motions_find(name, none) != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is already a motion \"%.40s\" that comes with Luminus", name);
	} else if (count == MOTIONS) {
		snprintf(wrong, WORDS_MESSAGE, "There are more than %d motions", MOTIONS);
	} else {
		return &all[count];
	}
	return NULL;
}

void keys_add(const char *name, const char *what, char wrong[]) {
	char *copy = strdup(what), *rest = copy;
	struct keys *keys = keys_of(name, wrong);
	struct moment moment = {.size = 1, .shadow = 1, .corners = -1};
	char *colon = copy != NULL ? strchr(copy, ':') : NULL;
	if (keys == NULL || copy == NULL) {
		free(copy);
		return;
	}
	// What it does not say is as it was at the moment before.
	if (keys->count > 0) {
		moment = keys->moments[keys->count - 1];
		moment.has_course = false;
	}
	const double before = keys->count > 0 ? moment.when : -1;
	if (colon != NULL) {
		*colon = '\0';
		rest = colon + 1;
	}
	if (colon == NULL || !read_part(words_trim(copy), 100, &moment.when)) {
		snprintf(wrong, WORDS_MESSAGE, "It has to begin with a moment from 0%% to 100%%, such as \"40%%: at window\"");
	} else if (moment.when <= before) {
		snprintf(wrong, WORDS_MESSAGE, "The moments of a motion stand in their order, and this is not after %g%%",
			before * 100);
	} else if (keys->count == MOMENTS) {
		snprintf(wrong, WORDS_MESSAGE, "A motion has no more than %d moments", MOMENTS);
	}
	while (wrong[0] == '\0' && rest != NULL) {
		read_word(words_tidy(words_next(&rest)), &moment, wrong);
	}
	free(copy);
	if (wrong[0] != '\0') {
		return;
	}
	if (keys->count == 0) {
		snprintf(keys->name, sizeof(keys->name), "%s", name);
		keys->motion = (struct motion){.name = keys->name, .flows = FLOW_IN | FLOW_OUT, .keys = keys,
			.help = "Made by a person"};
		count++;
	}
	keys->moments[keys->count++] = moment;
}

// Moving

static void put(const struct moment *moment, const struct stage *stage, struct pose *pose) {
	const struct pose here = pose_here(stage);
	const struct wlr_box *screen = &stage->screen, *goal = &stage->goal;
	const double middle_x = here.parts[PART_X], middle_y = here.parts[PART_Y];
	const double points[PLACES][2] = {
		[PLACE_WINDOW] = {middle_x, middle_y},
		[PLACE_GOAL] = {goal->x + goal->width / 2.0, goal->y + goal->height / 2.0},
		[PLACE_POINTER] = {stage->pointer_x, stage->pointer_y},
		[PLACE_CENTER] = {screen->x + screen->width / 2.0, screen->y + screen->height / 2.0},
		[PLACE_LEFT] = {screen->x, middle_y},
		[PLACE_RIGHT] = {(double)screen->x + screen->width, middle_y},
		[PLACE_TOP] = {middle_x, screen->y},
		[PLACE_BOTTOM] = {middle_x, (double)screen->y + screen->height},
	};
	*pose = here;
	pose->parts[PART_X] = points[moment->place][0] + moment->x;
	pose->parts[PART_Y] = points[moment->place][1] + moment->y;
	pose->parts[PART_WIDTH] *= moment->size;
	pose->parts[PART_HEIGHT] *= moment->size;
	pose->parts[PART_CORNERS] = moment->corners >= 0 ? moment->corners : pose->parts[PART_CORNERS] * moment->size;
	pose->parts[PART_CLEAR] = moment->clear;
	pose->parts[PART_SHADOW] = moment->shadow;
	pose->parts[PART_TINT] = moment->tint;
	pose->color = moment->color;
}

void keys_pose(const struct keys *keys, const struct stage *stage, const struct course *course, double time,
		struct pose *pose) {
	int next = 0;
	while (next < keys->count && keys->moments[next].when <= time) {
		next++;
	}
	const struct moment *to = &keys->moments[next < keys->count ? next : keys->count - 1];
	const struct moment *from = &keys->moments[next > 0 ? next - 1 : 0];
	struct pose end;
	put(from, stage, pose);
	if (to != from) {
		put(to, stage, &end);
		pose_mix(pose, &end, course_at(to->has_course ? &to->course : course, (time - from->when) / (to->when - from->when)));
	}
}
