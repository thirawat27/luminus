#include "settings/settings.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"
#include "settings/rows.h"

static struct settings now;
static bool rests; // it is too much for the graphics card

const struct settings *settings(void) {
	return &now;
}

static void set_text(char **place, const char *value) {
	char *copy = strdup(value);
	if (copy != NULL) {
		free(*place);
		*place = copy;
	}
}

// "one, other or third"
static void list_words(const struct row *row, char list[], size_t size) {
	list[0] = '\0';
	for (int at = 0; at < MOST_WORDS && row->words[at] != NULL; at++) {
		const bool ends = at + 1 == MOST_WORDS || row->words[at + 1] == NULL;
		const size_t length = strlen(list);
		snprintf(list + length, size - length, "%s%s", at == 0 ? "" : ends ? " or " : ", ", row->words[at]);
	}
}

static const char *const buttons[TITLE_BUTTONS] = {
	[TITLE_HIDE] = "hide",
	[TITLE_FILL] = "fill",
	[TITLE_CLOSE] = "close",
	[TITLE_MENU] = "menu",
	[TITLE_ROLL] = "roll",
	[TITLE_EVERYWHERE] = "everywhere",
	[TITLE_ON_TOP] = "on-top",
};

static void complain_button(const char *name, const char *text, char wrong[]) {
	struct near near = near_to(text);
	for (int button = TITLE_HIDE; button < TITLE_BUTTONS; button++) {
		near_try(&near, buttons[button]);
	}
	if (near.best != NULL && strcasecmp(near.best, text) == 0) {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" has \"%s\" twice", name, near.best);
	} else if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" knows no button \"%.40s\". Perhaps it is \"%s\"", name, text, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" has to be a list of hide, fill, close, menu, roll, everywhere and on-top",
			name);
	}
}

static void set_buttons(const char *name, struct title_end *end, const char *value, char wrong[]) {
	struct title_end next = {0};
	char *copy = strdup(value), *rest = copy != NULL && copy[0] != '\0' ? copy : NULL;
	const char *part;
	while (wrong[0] == '\0' && (part = words_next(&rest)) != NULL) {
		enum title_button button = TITLE_HIDE;
		while (button < TITLE_BUTTONS && strcasecmp(buttons[button], part) != 0) {
			button++;
		}
		for (int at = 0; at < next.count; at++) {
			button = next.buttons[at] == button ? TITLE_BUTTONS : button;
		}
		if (button == TITLE_BUTTONS) {
			complain_button(name, part, wrong);
		} else {
			next.buttons[next.count++] = button;
		}
	}
	free(copy);
	*end = wrong[0] == '\0' ? next : *end;
}

// The step, and then the points.
static bool read_curve(const char *text, struct curve *curve) {
	struct curve next = {.count = -1};
	while (*text != '\0') {
		char *end;
		const double number = strtod(text, &end);
		if (end == text || (*end != ' ' && *end != '\0') || !(number >= 0 && number <= 10000) ||
				next.count == (int)(sizeof(next.points) / sizeof(next.points[0]))) {
			return false;
		}
		*(next.count < 0 ? &next.step : &next.points[next.count]) = number;
		next.count++;
		text = end + strspn(end, " ");
	}
	if (next.count >= 0 && (next.count < 2 || next.step <= 0)) {
		return false;
	}
	next.count = next.count < 0 ? 0 : next.count;
	*curve = next;
	return true;
}

static bool set_word(const struct row *row, int *place, const char *value) {
	bool yes;
	// "on" is the same as "yes" here as well.
	const char *word = words_yes(value, &yes) ? (yes ? "yes" : "no") : value;
	for (int at = 0; at < MOST_WORDS && row->words[at] != NULL; at++) {
		if (strcasecmp(row->words[at], value) == 0 || strcasecmp(row->words[at], word) == 0) {
			*place = at;
			return true;
		}
	}
	return false;
}

static void set(const struct row *row, void *place, const char *value, char wrong[]) {
	char list[96];
	switch (row->type) {
	case TYPE_NUMBER:
		if (!words_number(value, row->least, row->most, place)) {
			snprintf(wrong, WORDS_MESSAGE, "\"%s\" has to be a number from %d to %d", row->name, row->least, row->most);
		}
		break;
	case TYPE_YES:
		if (!words_yes(value, place)) {
			snprintf(wrong, WORDS_MESSAGE, "\"%s\" is either yes or no", row->name);
		}
		break;
	case TYPE_WORD:
		if (set_word(row, place, value)) {
			return;
		}
		list_words(row, list, sizeof(list));
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" is either %s", row->name, list);
		break;
	case TYPE_BUTTONS:
		set_buttons(row->name, place, value, wrong);
		break;
	case TYPE_COLOR:
		if (row->usual[0] == '\0' && value[0] == '\0') {
			*(unsigned *)place = COLOR_SAME;
		} else if (!words_color(value, place)) {
			snprintf(wrong, WORDS_MESSAGE, "\"%s\" has to be a color such as #1e90ff", row->name);
		}
		break;
	case TYPE_TEXT:
		set_text(place, value);
		break;
	case TYPE_CURVE:
		if (!read_curve(value, place)) {
			snprintf(wrong, WORDS_MESSAGE, "\"%s\" has to be a step and 2 to 64 speeds, such as 1 0 1 3 6", row->name);
		}
		break;
	case TYPE_MOTION:
		manner_read((enum event)row->least, value, place, wrong);
		break;
	}
}

bool settings_animate(const struct settings *settings) {
	const char *still = getenv("LUMINUS_STILL");
	// Who wants none at all gets none, whatever is said for a window.
	return now.animations != ANIMATIONS_NO && settings->animations != ANIMATIONS_NO &&
		(settings->animations == ANIMATIONS_YES || !rests) && (still == NULL || strcmp(still, "1") != 0);
}

bool settings_animated(void) {
	return settings_animate(&now);
}

void settings_rest(bool too_much) {
	rests = too_much;
}

void settings_reset(void) {
	char wrong[WORDS_MESSAGE] = "";
	const struct row *row;
	for (int at = 0; (row = rows_at(at)) != NULL; at++) {
		set(row, (char *)&now + row->at, row->usual, wrong);
	}
}

bool settings_set(const char *name, const char *value, char wrong[]) {
	const struct row *row;
	wrong[0] = '\0';
	for (int at = 0; (row = rows_at(at)) != NULL; at++) {
		if (strcasecmp(row->name, name) == 0) {
			set(row, (char *)&now + row->at, value, wrong);
			return true;
		}
	}
	return false;
}

// The name of a row without what it is about, and where it is in struct feel. NULL when it is about something else.
static const char *feel_name(const struct row *row, size_t *at) {
	const char *rest;
	if (words_begin(row->name, "mouse", &rest) && row->at < offsetof(struct settings, mouse) + sizeof(struct feel)) {
		*at = row->at - offsetof(struct settings, mouse);
		return rest;
	}
	if (words_begin(row->name, "touchpad", &rest)) {
		*at = row->at - offsetof(struct settings, touchpad);
		return rest;
	}
	return NULL;
}

bool settings_feel(struct feel *feel, const char *text, char wrong[]) {
	struct row best = {.name = ""};
	const char *value = NULL;
	const struct row *row;
	for (int each = 0; (row = rows_at(each)) != NULL; each++) {
		size_t at;
		const char *rest, *name = feel_name(row, &at);
		// "scroll way" begins with "scroll", so the longest one counts.
		if (name != NULL && words_begin(text, name, &rest) && strlen(name) > strlen(best.name)) {
			best = *row;
			best.name = name;
			best.at = at;
			value = rest;
		}
	}
	if (value != NULL) {
		set(&best, (char *)feel + best.at, value, wrong);
	}
	return value != NULL;
}

void settings_suggest_feel(struct near *near) {
	const struct row *row;
	for (int each = 0; (row = rows_at(each)) != NULL; each++) {
		size_t at;
		const char *name = feel_name(row, &at);
		if (name != NULL) {
			near_try(near, name);
		}
	}
}

void settings_suggest(struct near *near) {
	const struct row *row;
	for (int at = 0; (row = rows_at(at)) != NULL; at++) {
		near_try(near, row->name);
	}
}

void settings_print(FILE *file) {
	const struct row *row;
	for (int at = 0; (row = rows_at(at)) != NULL; at++) {
		fprintf(file, "# %s\n#%s = %s\n\n", row->help, row->name, row->usual);
	}
}

// One setting for less than everything

// The longest name with which the text begins, such as "animation speed" and not "animation".
static const struct row *row_of(const char *text, const char **value) {
	const struct row *row, *best = NULL;
	const char *rest;
	for (int at = 0; (row = rows_at(at)) != NULL; at++) {
		if (words_begin(text, row->name, &rest) && (best == NULL || strlen(row->name) > strlen(best->name))) {
			best = row;
			*value = rest;
		}
	}
	return best;
}

bool settings_put(struct settings *settings, enum level level, const char *text, char wrong[]) {
	const char *value = "", *rest;
	bool yes;
	const struct row *row = row_of(text, &value);
	wrong[0] = '\0';
	if (row == NULL && words_begin(text, "animation", &rest)) {
		if (words_yes(rest, &yes)) {
			settings->animations = yes ? ANIMATIONS_YES : ANIMATIONS_NO;
		} else if (strchr(rest, ' ') == NULL) {
			return false; // A workspace can have such a name.
		} else {
			char name[COURSE_NAME];
			snprintf(name, sizeof(name), "%.*s", (int)strcspn(rest, " "), rest);
			events_find(name, wrong);
		}
		return true;
	}
	if (row == NULL || row->levels == 0 || value[0] == '\0') {
		return false;
	}
	if ((row->levels & level) == 0) {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" cannot be said for one %s alone", row->name,
			level == LEVEL_WINDOW ? "window" : level == LEVEL_SPACE ? "workspace" : "screen");
	} else {
		set(row, (char *)settings + row->at, value, wrong);
	}
	return true;
}
