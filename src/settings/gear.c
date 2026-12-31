#define _GNU_SOURCE
#include "settings/gear.h"

#include <fnmatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"

enum { MOST = 64 }; // lines

static struct {
	char *which, *what;
} lines[MOST];
static int count;

void gears_reset(void) {
	while (count > 0) {
		count--;
		free(lines[count].which);
		free(lines[count].what);
	}
}

// Reading

// So many numbers with room between them. A % stands for a hundredth.
static bool read_numbers(const char *text, double numbers[], int wanted) {
	for (int at = 0; at < wanted; at++) {
		char *end;
		numbers[at] = strtod(text, &end);
		if (end == text || !(numbers[at] >= -1000 && numbers[at] <= 1000)) {
			return false;
		}
		if (*end == '%') {
			numbers[at] /= 100;
			end++;
		}
		if (*end != (at + 1 < wanted ? ' ' : '\0')) {
			return false;
		}
		text = end + 1;
	}
	return true;
}

static bool is_part(double least, double most) {
	return least >= 0 && most <= 1 && most - least >= 0.01;
}

static bool read_screen(struct gear *gear, const char *text) {
	snprintf(gear->screen, sizeof(gear->screen), "%s", text);
	return text[0] != '\0' && strlen(text) < sizeof(gear->screen);
}

static bool read_area(struct gear *gear, const char *text) {
	const double *area = gear->area;
	return read_numbers(text, gear->area, 4) && is_part(area[0], area[2]) && is_part(area[1], area[3]);
}

static bool read_turn(struct gear *gear, const char *text) {
	static const char *const ways[] = {"none", "left", "over", "right"};
	for (int way = 0; way < 4; way++) {
		if (strcasecmp(text, ways[way]) == 0) {
			gear->turn = (enum gear_turn)way;
			return true;
		}
	}
	return false;
}

static bool read_calibration(struct gear *gear, const char *text) {
	return read_numbers(text, gear->matrix, 6);
}

static bool read_pressure(struct gear *gear, const char *text) {
	double range[2];
	const bool can = read_numbers(text, range, 2) && is_part(range[0], range[1]);
	gear->lightest = can ? range[0] : gear->lightest;
	gear->hardest = can ? range[1] : gear->hardest;
	return can;
}

static const struct {
	const char *name;
	bool (*read)(struct gear *gear, const char *text);
	const char *like;
} words[] = {
	{"screen", read_screen, "the name of a screen"},
	{"area", read_area, "0% 0% 50% 100%, the left, upper, right and lower end"},
	{"turn", read_turn, "left, right, over or none"},
	{"calibrate", read_calibration, "1 0 0 0 1 0"},
	{"pressure", read_pressure, "10% 90%"},
};

enum { WORDS = sizeof(words) / sizeof(words[0]) };

static void read_word(struct gear *gear, const char *text, char wrong[]) {
	bool on;
	if (words_yes(text, &on)) {
		gear->off = !on;
		return;
	}
	struct near near = near_to(text);
	for (int at = 0; at < WORDS; at++) {
		const char *rest;
		if (words_begin(text, words[at].name, &rest)) {
			if (!words[at].read(gear, rest)) {
				snprintf(wrong, WORDS_MESSAGE, "Behind \"%s\" there has to be something like %s", words[at].name,
					words[at].like);
			}
			return;
		}
	}
	if (settings_feel(&gear->feel, text, wrong)) {
		return;
	}
	// Only the name, without what it is to be.
	char name[64];
	snprintf(name, sizeof(name), "%.*s", (int)strcspn(text, " "), text);
	struct near first = near_to(name);
	for (int at = 0; at < WORDS; at++) {
		near_try(&first, words[at].name);
	}
	settings_suggest_feel(&first);
	settings_suggest_feel(&near);
	const char *best = first.best != NULL ? first.best : near.best;
	if (best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "A device has no \"%.60s\". Perhaps it is \"%s\"", text, best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "A device has no \"%.60s\", but off, screen, area, turn, calibrate, pressure, and "
			"what stands behind \"mouse\" and \"touchpad\" in the settings", text);
	}
}

static void read_words(struct gear *gear, const char *what, char wrong[]) {
	char *copy = strdup(what), *rest = copy;
	wrong[0] = '\0';
	while (wrong[0] == '\0' && rest != NULL) {
		read_word(gear, words_tidy(words_next(&rest)), wrong);
	}
	free(copy);
}

void gears_add(const char *which, const char *what, char wrong[]) {
	struct gear try = gear_of("", &settings()->mouse);
	read_words(&try, what, wrong);
	const size_t length = strlen(which);
	const bool quoted = length >= 2 && which[0] == '"' && which[length - 1] == '"';
	if (length <= (quoted ? 2 : 0)) {
		snprintf(wrong, WORDS_MESSAGE, "It does not say which device. \"luminus get devices\" has their names");
	} else if (count == MOST) {
		snprintf(wrong, WORDS_MESSAGE, "These are more than %d lines with \"device\"", MOST);
	}
	if (wrong[0] != '\0') {
		return;
	}
	char *name = quoted ? strndup(which + 1, length - 2) : strdup(which), *copy = strdup(what);
	if (name == NULL || copy == NULL) {
		free(name);
		free(copy);
		return;
	}
	lines[count].which = name;
	lines[count++].what = copy;
}

// Using

static bool fits(const char *which, const char *name) {
	return strcasecmp(which, name) == 0 || fnmatch(which, name, FNM_CASEFOLD) == 0;
}

struct gear gear_of(const char *name, const struct feel *usual) {
	struct gear gear = {.feel = *usual, .matrix = {1, 0, 0, 0, 1, 0}, .area = {0, 0, 1, 1}, .hardest = 1};
	char tidy[128], wrong[WORDS_MESSAGE];
	snprintf(tidy, sizeof(tidy), "%s", name != NULL ? name : ""); // The names in the lines are tidy as well.
	for (int at = 0; at < count; at++) {
		if (fits(lines[at].which, words_tidy(tidy))) {
			read_words(&gear, lines[at].what, wrong);
		}
	}
	return gear;
}

static double within(double value, double least, double most) {
	const double part = (value - least) / (most - least);
	return part < 0 ? 0 : part > 1 ? 1 : part;
}

void gear_place(const struct gear *gear, double *x, double *y) {
	const double *matrix = gear->matrix, *area = gear->area;
	const double across = matrix[0] * *x + matrix[1] * *y + matrix[2];
	const double down = matrix[3] * *x + matrix[4] * *y + matrix[5];
	switch (gear->turn) {
	case GEAR_UPRIGHT:
		*x = across;
		*y = down;
		break;
	case GEAR_LEFT:
		*x = down;
		*y = 1 - across;
		break;
	case GEAR_OVER:
		*x = 1 - across;
		*y = 1 - down;
		break;
	case GEAR_RIGHT:
		*x = 1 - down;
		*y = across;
		break;
	}
	*x = within(*x, area[0], area[2]);
	*y = within(*y, area[1], area[3]);
}

double gear_pressure(const struct gear *gear, double pressure) {
	return within(pressure, gear->lightest, gear->hardest);
}
