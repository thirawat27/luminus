#include "settings/settings.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"

enum type {
	TYPE_NUMBER,
	TYPE_YES,
	TYPE_WORD, // one of some words
	TYPE_COLOR,
	TYPE_TEXT,
};

enum { MOST_WORDS = 5 };

static struct settings now;

static const struct row {
	const char *name;
	enum type type;
	size_t at; // in struct settings
	const char *usual;
	int least, most;
	const char *words[MOST_WORDS];
	const char *help;
} all[] = {
	{"workspaces", TYPE_NUMBER, offsetof(struct settings, workspaces), "4", 1, 32, {0},
		"How many workspaces each screen has from the beginning"},
	{"workspaces around", TYPE_YES, offsetof(struct settings, workspaces_around), "yes", 0, 0, {0},
		"Whether the first workspace comes after the last one"},
	{"workspaces together", TYPE_YES, offsetof(struct settings, workspaces_together), "no", 0, 0, {0},
		"Whether all screens show the same workspace, except for a stage"},
	{"gap", TYPE_NUMBER, offsetof(struct settings, gap), "8", 0, 200, {0},
		"The room around windows that share a screen, in points"},
	{"corners", TYPE_NUMBER, offsetof(struct settings, corners), "12", 0, 40, {0}, "How round the corners of windows are"},
	{"shadows", TYPE_YES, offsetof(struct settings, shadows), "yes", 0, 0, {0}, "Whether windows have shadows"},
	{"titles", TYPE_YES, offsetof(struct settings, titles), "yes", 0, 0, {0},
		"Whether windows that do not draw a title themselves get one, with buttons to hide, fill and close"},
	{"title height", TYPE_NUMBER, offsetof(struct settings, title_height), "36", 20, 80, {0}, "How high they are"},
	{"title color", TYPE_COLOR, offsetof(struct settings, title_color), "#42434e", 0, 0, {0}, "What they are made of"},
	{"title buttons", TYPE_COLOR, offsetof(struct settings, title_signs), "#f7f7fa", 0, 0, {0},
		"The color of the buttons and tabs on them"},
	{"line color", TYPE_COLOR, offsetof(struct settings, line_color), "#565866", 0, 0, {0},
		"The color of the thin line around windows with a title"},
	{"focus", TYPE_WORD, offsetof(struct settings, focus), "click", 0, 0, {"click", "pointer"},
		"Which window has the keyboard: the one that was clicked, or the one below the pointer"},
	{"focus raise", TYPE_NUMBER, offsetof(struct settings, raise), "0", 0, 10000, {0},
		"With \"focus = pointer\", after so many milliseconds that window comes to the front. 0 is never"},
	{"tearing", TYPE_WORD, offsetof(struct settings, tearing), "no", 0, 0, {"no", "fullscreen"},
		"Whether a game that fills the screen may show a picture at once, in the middle of the one before. It comes a little "
			"sooner then, and can be torn in two"},
	{"x11", TYPE_WORD, offsetof(struct settings, x11), "needed", 0, 0, {"needed", "always", "no"},
		"Whether Xwayland runs, for programs that only know X11: as long as there is one, always, or never. It counts when "
			"Luminus starts"},
	{"trust", TYPE_WORD, offsetof(struct settings, trust), "chosen", 0, 0, {"chosen", "all"},
		"Which programs may see the screen, type for you and hear every key: those behind \"start trusted\" and \"run "
			"trusted\", or all that are not in a sandbox"},
	{"sharing", TYPE_YES, offsetof(struct settings, sharing), "yes", 0, 0, {0},
		"Whether a program such as a browser can ask to show a screen to others. You choose which one each time. It counts "
			"when Luminus starts"},
	{"session", TYPE_WORD, offsetof(struct settings, session), "console", 0, 0, {"console", "yes", "no"},
		"Whether D-Bus and systemd hear of Luminus, so that what they start comes to its screens: when it was started from a "
			"console or a login screen and not in a window, always, or never. It counts when Luminus starts"},
	{"remember", TYPE_YES, offsetof(struct settings, remember), "no", 0, 0, {0},
		"Whether a program opens its window again where it was the last time, and as large"},
	{"notices", TYPE_YES, offsetof(struct settings, notices), "yes", 0, 0, {0},
		"Whether a line that is wrong is told on the screen when this file is read. This needs notify-send, and a program "
			"that shows notices, and works where D-Bus hears of Luminus"},
	{"usual keys", TYPE_YES, offsetof(struct settings, usual_keys), "yes", 0, 0, {0},
		"Whether the keys, buttons and swipes at the end of this file are there without being written down"},
	{"keyboard layout", TYPE_TEXT, offsetof(struct settings, layouts), "", 0, 0, {0},
		"One or more layouts, such as \"us, th\". Super+Space goes to the next one. Empty is that of the system"},
	{"keyboard variant", TYPE_TEXT, offsetof(struct settings, variants), "", 0, 0, {0},
		"A variant for each of the layouts, such as \"dvorak,\""},
	{"keyboard options", TYPE_TEXT, offsetof(struct settings, layout_options), "", 0, 0, {0},
		"Options of XKB, such as \"caps:escape, grp:alt_shift_toggle\""},
	{"keyboard remember", TYPE_WORD, offsetof(struct settings, layout_for), "no", 0, 0, {"no", "window"},
		"Whether each window keeps the layout that you have used in it last. A new one begins with the first layout"},
	{"keyboard repeat", TYPE_NUMBER, offsetof(struct settings, repeat_rate), "25", 0, 200, {0},
		"How often a key that is held comes again in a second. 0 is never"},
	{"keyboard delay", TYPE_NUMBER, offsetof(struct settings, repeat_delay), "600", 50, 5000, {0},
		"After how many milliseconds that begins"},
	{"keyboard numbers", TYPE_YES, offsetof(struct settings, num_lock), "no", 0, 0, {0},
		"Whether the keys on the right of a keyboard write numbers from the beginning"},
	{"keys by place", TYPE_YES, offsetof(struct settings, keys_by_place), "no", 0, 0, {0},
		"Whether super+q and all others are the keys at that place of an English keyboard, whatever is written on them"},
	{"programs take keys", TYPE_YES, offsetof(struct settings, programs_take_keys), "yes", 0, 0, {0},
		"Whether a program with another computer in it may have all keys while it is used. Super+Escape takes them back"},
	{"middle paste", TYPE_YES, offsetof(struct settings, middle_paste), "yes", 0, 0, {0},
		"Whether the middle button pastes what was marked last. Programs for X11 still do it among themselves"},
	{"mouse speed", TYPE_NUMBER, offsetof(struct settings, mouse.speed), "0", -100, 100, {0}, "From -100 to 100"},
	{"mouse even", TYPE_YES, offsetof(struct settings, mouse.even), "no", 0, 0, {0},
		"Whether the pointer goes the same way however fast the hand is, which some like for games"},
	{"mouse natural", TYPE_YES, offsetof(struct settings, mouse.natural), "no", 0, 0, {0},
		"Whether the wheel moves the page and not the view"},
	{"mouse left-handed", TYPE_YES, offsetof(struct settings, mouse.left), "no", 0, 0, {0},
		"Whether the buttons are the other way around"},
	{"mouse scroll", TYPE_NUMBER, offsetof(struct settings, mouse.scroll), "100", 10, 1000, {0},
		"How far the wheel scrolls, in percent"},
	{"mouse scroll way", TYPE_WORD, offsetof(struct settings, mouse.scroll_way), "usual", 0, 0,
		{"usual", "fingers", "edge", "button", "never"},
		"With what a mouse without a wheel scrolls: \"button\" is one that you hold while you move it"},
	{"mouse scroll button", TYPE_WORD, offsetof(struct settings, mouse.scroll_button), "usual", 0, 0,
		{"usual", "middle", "right", "back", "forward"}, "Which button that is"},
	{"mouse scroll lock", TYPE_YES, offsetof(struct settings, mouse.scroll_lock), "no", 0, 0, {0},
		"Whether you press that button once, and once more at the end, and do not have to hold it"},
	{"mouse middle", TYPE_YES, offsetof(struct settings, mouse.middle), "no", 0, 0, {0},
		"Whether both buttons at once are the middle one"},
	{"touchpad speed", TYPE_NUMBER, offsetof(struct settings, touchpad.speed), "0", -100, 100, {0}, "From -100 to 100"},
	{"touchpad even", TYPE_YES, offsetof(struct settings, touchpad.even), "no", 0, 0, {0},
		"Whether the pointer goes the same way however fast the finger is"},
	{"touchpad natural", TYPE_YES, offsetof(struct settings, touchpad.natural), "yes", 0, 0, {0},
		"Whether two fingers move the page and not the view"},
	{"touchpad left-handed", TYPE_YES, offsetof(struct settings, touchpad.left), "no", 0, 0, {0},
		"Whether the buttons are the other way around"},
	{"touchpad scroll", TYPE_NUMBER, offsetof(struct settings, touchpad.scroll), "100", 10, 1000, {0},
		"How far two fingers scroll, in percent"},
	{"touchpad scroll way", TYPE_WORD, offsetof(struct settings, touchpad.scroll_way), "usual", 0, 0,
		{"usual", "fingers", "edge", "button", "never"}, "With what it scrolls: two fingers, or one at the right edge"},
	{"touchpad click", TYPE_WORD, offsetof(struct settings, touchpad.click), "usual", 0, 0, {"usual", "areas", "fingers"},
		"Which button it is when you press it down: that of the area below your finger, or that of so many fingers"},
	{"touchpad tap", TYPE_YES, offsetof(struct settings, touchpad.tap), "yes", 0, 0, {0},
		"Whether a tap is a click, one with two fingers the right button and one with three the middle one"},
	{"touchpad drag", TYPE_YES, offsetof(struct settings, touchpad.tap_drag), "yes", 0, 0, {0},
		"Whether a tap and a finger that stays afterwards drag"},
	{"touchpad tap order", TYPE_WORD, offsetof(struct settings, touchpad.tap_order), "right-middle", 0, 0,
		{"right-middle", "middle-right"}, "What two fingers and three fingers are, with a tap and with a click"},
	{"touchpad drag lock", TYPE_WORD, offsetof(struct settings, touchpad.drag_lock), "no", 0, 0, {"no", "short", "yes"},
		"Whether you can lift the finger while you drag: for a moment, or until the next tap"},
	{"touchpad drag fingers", TYPE_WORD, offsetof(struct settings, touchpad.drag_fingers), "no", 0, 0,
		{"no", "three", "four"}, "Whether so many fingers drag. Swipes with as many are gone then"},
	{"touchpad rest", TYPE_WORD, offsetof(struct settings, touchpad.rest), "never", 0, 0, {"never", "always", "mouse"},
		"When the touchpad does nothing at all: always, or while there is a mouse"},
	{"touchpad typing", TYPE_YES, offsetof(struct settings, touchpad.still_while_typing), "yes", 0, 0, {0},
		"Whether the touchpad rests while somebody types"},
	{"cursor theme", TYPE_TEXT, offsetof(struct settings, cursor_theme), "", 0, 0, {0},
		"The name of the pictures of the pointer. Empty is that of the system"},
	{"cursor size", TYPE_NUMBER, offsetof(struct settings, cursor_size), "24", 8, 256, {0}, "How large they are"},
	{"cursor hide", TYPE_NUMBER, offsetof(struct settings, cursor_hide), "0", 0, 3600, {0},
		"After how many seconds the pointer is hidden when nobody moves it. 0 is never"},
	{"cursor hide typing", TYPE_YES, offsetof(struct settings, cursor_hides_typing), "no", 0, 0, {0},
		"Whether it is hidden while somebody types, until it moves"},
	{"corner delay", TYPE_NUMBER, offsetof(struct settings, corner_delay), "300", 0, 5000, {0},
		"How many milliseconds the pointer has to rest in a corner of the screen before that does something"},
};

enum { COUNT = sizeof(all) / sizeof(all[0]) };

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
		for (int at = 0; at < MOST_WORDS && row->words[at] != NULL; at++) {
			if (strcasecmp(row->words[at], value) == 0) {
				*(int *)place = at;
				return;
			}
		}
		list_words(row, list, sizeof(list));
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" is either %s", row->name, list);
		break;
	case TYPE_COLOR:
		if (!words_color(value, place)) {
			snprintf(wrong, WORDS_MESSAGE, "\"%s\" has to be a color such as #1e90ff", row->name);
		}
		break;
	case TYPE_TEXT:
		set_text(place, value);
		break;
	}
}

void settings_reset(void) {
	char wrong[WORDS_MESSAGE];
	for (int at = 0; at < COUNT; at++) {
		set(&all[at], (char *)&now + all[at].at, all[at].usual, wrong);
	}
}

bool settings_set(const char *name, const char *value, char wrong[]) {
	wrong[0] = '\0';
	for (int at = 0; at < COUNT; at++) {
		if (strcasecmp(all[at].name, name) == 0) {
			set(&all[at], (char *)&now + all[at].at, value, wrong);
			return true;
		}
	}
	return false;
}

// The name of a row without what it is about, and where it is in struct feel. NULL when it is about something else.
static const char *feel_name(const struct row *row, size_t *at) {
	const char *rest;
	if (words_begin(row->name, "mouse", &rest)) {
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
	for (int row = 0; row < COUNT; row++) {
		size_t at;
		const char *rest, *name = feel_name(&all[row], &at);
		// "scroll way" begins with "scroll", so the longest one counts.
		if (name != NULL && words_begin(text, name, &rest) && strlen(name) > strlen(best.name)) {
			best = all[row];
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
	for (int row = 0; row < COUNT; row++) {
		size_t at;
		const char *name = feel_name(&all[row], &at);
		if (name != NULL) {
			near_try(near, name);
		}
	}
}

void settings_suggest(struct near *near) {
	for (int at = 0; at < COUNT; at++) {
		near_try(near, all[at].name);
	}
}

void settings_print(FILE *file) {
	for (int at = 0; at < COUNT; at++) {
		fprintf(file, "# %s\n#%s = %s\n\n", all[at].help, all[at].name, all[at].usual);
	}
}
