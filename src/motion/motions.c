#include "motion/motions.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"
#include "motion/keys.h"

const char *const motion_headings[HEADINGS] = {
	[HEADING_USUAL] = "usual",
	[HEADING_UP] = "up",
	[HEADING_DOWN] = "down",
	[HEADING_LEFT] = "left",
	[HEADING_RIGHT] = "right",
	[HEADING_SIDEWAYS] = "sideways",
	[HEADING_UPRIGHT] = "upright",
};

static void put_middle(struct pose *pose, struct wlr_box box) {
	pose->parts[PART_X] = box.x + box.width / 2.0;
	pose->parts[PART_Y] = box.y + box.height / 2.0;
}

static void size_by(struct pose *pose, double times) {
	pose->parts[PART_WIDTH] *= times;
	pose->parts[PART_HEIGHT] *= times;
	pose->parts[PART_CORNERS] *= times;
}

static void fade(const struct stage *stage, const double options[], struct pose *pose) {
	pose->parts[PART_CLEAR] = 1;
}

static void pop(const struct stage *stage, const double options[], struct pose *pose) {
	size_by(pose, options[0]);
	pose->parts[PART_CLEAR] = 1;
}

// Where it goes, or where it comes from when it comes: then it goes the same way, and begins at the other end.
static void slide(const struct stage *stage, const double options[], struct pose *pose) {
	const struct wlr_box *here = &stage->here, *screen = &stage->screen;
	enum heading way = (enum heading)options[0];
	if (way == HEADING_SIDEWAYS || (way == HEADING_USUAL && stage->across != 0)) {
		way = stage->across < 0 ? HEADING_LEFT : HEADING_RIGHT;
	} else if (way == HEADING_UPRIGHT || way == HEADING_USUAL) {
		way = stage->down < 0 ? HEADING_UP : HEADING_DOWN;
	}
	const bool comes = stage->flow == FLOW_IN;
	const double left = (double)here->x + here->width - screen->x, right = (double)screen->x + screen->width - here->x;
	const double up = (double)here->y + here->height - screen->y, down = (double)screen->y + screen->height - here->y;
	const double points = options[1], part = options[2];
	double by[] = {[HEADING_UP] = comes ? down : up, [HEADING_DOWN] = comes ? up : down, [HEADING_LEFT] = comes ? right : left,
		[HEADING_RIGHT] = comes ? left : right};
	const double far = (points > 0 ? points : by[way]) * (comes ? -1 : 1);
	pose->parts[PART_X] += way == HEADING_RIGHT ? far : way == HEADING_LEFT ? -far : 0;
	pose->parts[PART_Y] += way == HEADING_DOWN ? far : way == HEADING_UP ? -far : 0;
	pose->parts[PART_CLEAR] = part;
}

static void glide(const struct stage *stage, const double options[], struct pose *pose) {
	put_middle(pose, stage->before);
	if (options[0] != 0) {
		pose->parts[PART_WIDTH] = stage->before.width;
		pose->parts[PART_HEIGHT] = stage->before.height;
	}
}

static void shrink(const struct stage *stage, const double options[], struct pose *pose) {
	const struct wlr_box *here = &stage->here, *goal = &stage->goal;
	put_middle(pose, *goal);
	// As large as it can be within the button, and not turned into another shape.
	size_by(pose, fmin(1, fmin((double)goal->width / fmax(1, here->width), (double)goal->height / fmax(1, here->height))));
	pose->parts[PART_CLEAR] = options[0];
	pose->parts[PART_SHADOW] = 0;
}

static void rise(const struct stage *stage, const double options[], struct pose *pose) {
	pose->parts[PART_Y] += options[0];
	pose->parts[PART_CLEAR] = 1;
}

enum { FLOW_ALL = FLOW_IN | FLOW_OUT | FLOW_BETWEEN | FLOW_VALUE };

static const struct motion all[] = {
	{"off", FLOW_ALL, NULL, {{0}}, "No motion: it is there or gone at once",
		false, NULL},
	{"fade", FLOW_IN | FLOW_OUT | FLOW_BETWEEN, fade, {{0}}, "It gets clear until nothing of it is seen, or comes that way",
		true, NULL},
	{"pop", FLOW_IN | FLOW_OUT | FLOW_BETWEEN, pop,
		{{"from", OPTION_PERCENT, 1, 400, "92%", "How large it is at the far end"}},
		"It grows a little as it comes, and gets smaller as it goes",
		false, NULL},
	{"slide", FLOW_IN | FLOW_OUT, slide,
		{{"way", OPTION_WAY, 0, 0, "usual", "Where it goes: up, down, left, right, sideways, upright or usual"},
			{"far", OPTION_POINTS, 0, 10000, "0", "How many points it goes. 0 is beyond the edge of the screen"},
			{"clear", OPTION_PERCENT, 0, 100, "0%", "How clear it is at the far end"}},
		"It comes from beyond an edge of the screen, and goes there",
		false, NULL},
	{"glide", FLOW_BETWEEN | FLOW_VALUE, glide,
		{{"size", OPTION_YES, 0, 0, "no", "Whether it also grows from its last size to the new one"}},
		"It goes from its last place to the new one",
		false, NULL},
	{"shrink", FLOW_IN | FLOW_OUT, shrink,
		{{"clear", OPTION_PERCENT, 0, 100, "100%", "How clear it is when it is there"}},
		"It gets smaller on its way to its button on a bar, and comes out of there",
		false, NULL},
	{"rise", FLOW_IN | FLOW_OUT, rise,
		{{"far", OPTION_POINTS, 1, 10000, "24", "How many points it goes"}},
		"It comes up a little as it gets clear, and sinks as it goes",
		false, NULL},
};

enum { BUILT = sizeof(all) / sizeof(all[0]) };

const struct motion *motions_at(int at) {
	return at < BUILT ? &all[at] : keys_motion(at - BUILT);
}

void motions_add(const char *name, const char *what, char wrong[]) {
	for (int at = 0; at < BUILT; at++) {
		if (strcasecmp(all[at].name, name) == 0) {
			snprintf(wrong, WORDS_MESSAGE, "There is already a motion \"%.40s\" that comes with Luminus", name);
			return;
		}
	}
	keys_add(name, what, wrong);
}

const struct motion *motions_find(const char *name, char wrong[]) {
	struct near near = near_to(name);
	const struct motion *motion;
	for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
		if (strcasecmp(motion->name, name) == 0) {
			return motion;
		}
		near_try(&near, motion->name);
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is no motion \"%.40s\". Perhaps it is \"%s\"", name, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "There is no motion \"%.40s\". \"luminus get animations\" has all of them", name);
	}
	return NULL;
}

bool motion_can(const struct motion *motion, enum event event) {
	const unsigned flows = events_row(event)->flows;
	return (motion->flows & flows) == flows;
}

const char *option_type(const struct option *option) {
	static const char *const names[] = {
		[OPTION_PERCENT] = "percent",
		[OPTION_POINTS] = "points",
		[OPTION_YES] = "yes or no",
		[OPTION_WAY] = "way",
	};
	return names[option->type];
}

static bool read_way(const char *text, double *value) {
	for (int way = 0; way < HEADINGS; way++) {
		if (strcasecmp(text, motion_headings[way]) == 0) {
			*value = way;
			return true;
		}
	}
	return false;
}

void option_read(const struct option *option, const char *text, double *value, char wrong[]) {
	char *end;
	bool yes;
	if (option->type == OPTION_YES) {
		if (!words_yes(text, &yes)) {
			snprintf(wrong, WORDS_MESSAGE, "Behind \"%s\" there has to be yes or no", option->name);
		} else {
			*value = yes;
		}
		return;
	}
	if (option->type == OPTION_WAY) {
		if (!read_way(text, value)) {
			snprintf(wrong, WORDS_MESSAGE, "Behind \"%s\" there has to be up, down, left, right, sideways, upright or usual",
				option->name);
		}
		return;
	}
	const char *sign = option->type == OPTION_PERCENT ? "%" : "";
	const double number = strtod(text, &end);
	if (end == text || strcmp(end, sign) != 0 || !(number >= option->least && number <= option->most)) {
		snprintf(wrong, WORDS_MESSAGE, "Behind \"%s\" there has to be a number from %g%s to %g%s", option->name,
			option->least, sign, option->most, sign);
		return;
	}
	*value = option->type == OPTION_PERCENT ? number / 100 : number;
}

void option_print(const struct option *option, double value, char text[]) {
	switch (option->type) {
	case OPTION_YES:
		snprintf(text, 32, "%s", value != 0 ? "yes" : "no");
		break;
	case OPTION_WAY:
		snprintf(text, 32, "%s", motion_headings[(int)value]);
		break;
	case OPTION_PERCENT:
		snprintf(text, 32, "%g%%", round(value * 1000) / 10);
		break;
	default:
		snprintf(text, 32, "%g", value);
	}
}
