#include "settings/settings.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"

enum {
	WORDS = 5, // that a setting can choose from
};

enum type {
	TYPE_NUMBER,
	TYPE_YES,
	TYPE_WORD, // one of some words
	TYPE_COLOR,
	TYPE_BUTTONS,
	TYPE_TEXT,
};

static struct settings now;

static const struct row {
	const char *name;
	enum type type;
	size_t at; // in struct settings
	const char *usual;
	int least, most;
	const char *words[WORDS];
	const char *help;
} all[] = {
	{"workspaces", TYPE_NUMBER, offsetof(struct settings, workspaces), "4", 1, 32, {0},
		"How many workspaces each screen has from the beginning"},
	{"gap", TYPE_NUMBER, offsetof(struct settings, gap), "8", 0, 200, {0},
		"The room around windows that share a screen, in points"},
	{"corners", TYPE_NUMBER, offsetof(struct settings, corners), "12", 0, 40, {0}, "How round the corners of windows are"},
	{"edge pull", TYPE_NUMBER, offsetof(struct settings, edge_pull), "8", 0, 100, {0},
		"How strongly the edges of the screen and of other windows hold a window that the mouse moves or resizes, in "
			"points. 0 is not at all"},
	{"edge snap", TYPE_NUMBER, offsetof(struct settings, edge_snap), "4", 0, 200, {0},
		"How near to an edge of the screen the pointer has to come for a window to fill a half, a quarter or all of it. 0 "
			"is never"},
	{"region key", TYPE_WORD, offsetof(struct settings, region_key), "shift", 0, 0,
		{"none", "shift", "ctrl", "alt", "super"},
		"The key that is held while the mouse moves a window to drop it into a region"},
	{"pull off", TYPE_NUMBER, offsetof(struct settings, pull_off), "16", 0, 1000, {0},
		"How far a window that fills something has to be pulled until it comes off"},
	{"border grip", TYPE_NUMBER, offsetof(struct settings, border_grip), "8", 0, 50, {0},
		"How far outside of a window with a title its border can still be held to resize it"},
	{"border corner", TYPE_NUMBER, offsetof(struct settings, border_corner), "20", 0, 200, {0},
		"How far from a corner of a window both of its edges are held at once"},
	{"double click", TYPE_NUMBER, offsetof(struct settings, double_click), "400", 50, 2000, {0},
		"How many milliseconds may lie between both clicks on a title"},
	{"shadows", TYPE_YES, offsetof(struct settings, shadows), "yes", 0, 0, {0}, "Whether windows have shadows"},
	{"shadow size", TYPE_NUMBER, offsetof(struct settings, shadow_size), "28", 0, 100, {0},
		"How far the shadow of the window that is used reaches. That of the others is smaller"},
	{"shadow color", TYPE_COLOR, offsetof(struct settings, shadow_color), "#1e1c3c", 0, 0, {0}, "The color of the shadows"},
	{"titles", TYPE_YES, offsetof(struct settings, titles), "yes", 0, 0, {0},
		"Whether windows that do not draw a title themselves get one, with buttons to hide, fill and close"},
	{"title height", TYPE_NUMBER, offsetof(struct settings, title_height), "36", 20, 80, {0}, "How high they are"},
	{"title color", TYPE_COLOR, offsetof(struct settings, title_color), "#42434e", 0, 0, {0}, "What they are made of"},
	{"title color unused", TYPE_COLOR, offsetof(struct settings, title_color_unused), "", 0, 0, {0},
		"The same for windows that are not used now. Empty is as above"},
	{"title buttons", TYPE_COLOR, offsetof(struct settings, title_signs), "#f7f7fa", 0, 0, {0},
		"The color of the buttons and tabs on them"},
	{"title buttons unused", TYPE_COLOR, offsetof(struct settings, title_signs_unused), "", 0, 0, {0},
		"The same for windows that are not used now. Empty is as above, but a little weaker"},
	{"title left", TYPE_BUTTONS, offsetof(struct settings, title_left), "", 0, 0, {0},
		"Which buttons are at the left end of a title"},
	{"title right", TYPE_BUTTONS, offsetof(struct settings, title_right), "hide, fill, close", 0, 0, {0},
		"Which ones are at the right end"},
	{"title filled", TYPE_YES, offsetof(struct settings, title_filled), "yes", 0, 0, {0},
		"Whether windows that fill the screen keep their title. Those with tabs always do"},
	{"line color", TYPE_COLOR, offsetof(struct settings, line_color), "#565866", 0, 0, {0},
		"The color of the thin line around windows with a title"},
	{"line color unused", TYPE_COLOR, offsetof(struct settings, line_color_unused), "", 0, 0, {0},
		"The same for windows that are not used now. Empty is as above"},
	{"line width", TYPE_NUMBER, offsetof(struct settings, line_width), "1", 0, 20, {0}, "How wide that line is"},
	{"focus", TYPE_WORD, offsetof(struct settings, focus), "click", 0, 0, {"click", "pointer"},
		"Which window has the keyboard: the one that was clicked, or the one below the pointer"},
	{"focus raise", TYPE_NUMBER, offsetof(struct settings, raise), "0", 0, 10000, {0},
		"With \"focus = pointer\", after so many milliseconds that window comes to the front. 0 is never"},
	{"animations", TYPE_YES, offsetof(struct settings, animations), "yes", 0, 0, {0},
		"Whether anything moves by itself: windows that go to their new place, and workspaces when the fingers let go"},
	{"choice outline", TYPE_YES, offsetof(struct settings, choice_outline), "yes", 0, 0, {0},
		"Whether Alt+Tab brings the chosen window to the front, with a line around it, when no desktop shows a list"},
	{"trust", TYPE_WORD, offsetof(struct settings, trust), "chosen", 0, 0, {"chosen", "all"},
		"Which programs may see the screen, type for you and hear every key: those behind \"start trusted\" and \"run "
			"trusted\", or all that are not in a sandbox"},
	{"sharing", TYPE_YES, offsetof(struct settings, sharing), "yes", 0, 0, {0},
		"Whether a program such as a browser can ask to show a screen to others. You choose which one each time. It counts "
			"when Luminus starts"},
	{"usual keys", TYPE_YES, offsetof(struct settings, usual_keys), "yes", 0, 0, {0},
		"Whether the keys, buttons and swipes at the end of this file are there without being written down"},
	{"keyboard layout", TYPE_TEXT, offsetof(struct settings, layouts), "", 0, 0, {0},
		"One or more layouts, such as \"us, th\". Super+Space goes to the next one. Empty is that of the system"},
	{"keyboard variant", TYPE_TEXT, offsetof(struct settings, variants), "", 0, 0, {0},
		"A variant for each of the layouts, such as \"dvorak,\""},
	{"keyboard options", TYPE_TEXT, offsetof(struct settings, layout_options), "", 0, 0, {0},
		"Options of XKB, such as \"caps:escape, grp:alt_shift_toggle\""},
	{"keyboard repeat", TYPE_NUMBER, offsetof(struct settings, repeat_rate), "25", 0, 200, {0},
		"How often a key that is held comes again in a second. 0 is never"},
	{"keyboard delay", TYPE_NUMBER, offsetof(struct settings, repeat_delay), "600", 50, 5000, {0},
		"After how many milliseconds that begins"},
	{"keyboard numbers", TYPE_YES, offsetof(struct settings, num_lock), "no", 0, 0, {0},
		"Whether the keys on the right of a keyboard write numbers from the beginning"},
	{"mouse speed", TYPE_NUMBER, offsetof(struct settings, mouse_speed), "0", -100, 100, {0}, "From -100 to 100"},
	{"mouse even", TYPE_YES, offsetof(struct settings, mouse_even), "no", 0, 0, {0},
		"Whether the pointer goes the same way however fast the hand is, which some like for games"},
	{"mouse natural", TYPE_YES, offsetof(struct settings, mouse_natural), "no", 0, 0, {0},
		"Whether the wheel moves the page and not the view"},
	{"mouse left-handed", TYPE_YES, offsetof(struct settings, mouse_left), "no", 0, 0, {0},
		"Whether the buttons are the other way around"},
	{"mouse scroll", TYPE_NUMBER, offsetof(struct settings, mouse_scroll), "100", 10, 1000, {0},
		"How far the wheel scrolls, in percent"},
	{"mouse middle", TYPE_YES, offsetof(struct settings, middle), "no", 0, 0, {0},
		"Whether both buttons at once are the middle one"},
	{"touchpad speed", TYPE_NUMBER, offsetof(struct settings, touchpad_speed), "0", -100, 100, {0}, "From -100 to 100"},
	{"touchpad even", TYPE_YES, offsetof(struct settings, touchpad_even), "no", 0, 0, {0},
		"Whether the pointer goes the same way however fast the finger is"},
	{"touchpad natural", TYPE_YES, offsetof(struct settings, touchpad_natural), "yes", 0, 0, {0},
		"Whether two fingers move the page and not the view"},
	{"touchpad left-handed", TYPE_YES, offsetof(struct settings, touchpad_left), "no", 0, 0, {0},
		"Whether the buttons are the other way around"},
	{"touchpad scroll", TYPE_NUMBER, offsetof(struct settings, touchpad_scroll), "100", 10, 1000, {0},
		"How far two fingers scroll, in percent"},
	{"touchpad tap", TYPE_YES, offsetof(struct settings, tap), "yes", 0, 0, {0},
		"Whether a tap is a click, one with two fingers the right button and one with three the middle one"},
	{"touchpad drag", TYPE_YES, offsetof(struct settings, tap_drag), "yes", 0, 0, {0},
		"Whether a tap and a finger that stays afterwards drag"},
	{"touchpad typing", TYPE_YES, offsetof(struct settings, still_while_typing), "yes", 0, 0, {0},
		"Whether the touchpad rests while somebody types"},
	{"cursor theme", TYPE_TEXT, offsetof(struct settings, cursor_theme), "", 0, 0, {0},
		"The name of the pictures of the pointer. Empty is that of the system"},
	{"cursor size", TYPE_NUMBER, offsetof(struct settings, cursor_size), "24", 8, 256, {0}, "How large they are"},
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

static void complain_word(const struct row *row, char wrong[]) {
	int length = snprintf(wrong, WORDS_MESSAGE, "\"%s\" is either %s", row->name, row->words[0]);
	for (int at = 1; at < WORDS && row->words[at] != NULL; at++) {
		const bool last = at + 1 == WORDS || row->words[at + 1] == NULL;
		length += snprintf(wrong + length, WORDS_MESSAGE - (size_t)length, "%s%s", last ? " or " : ", ", row->words[at]);
	}
}

static void set(const struct row *row, const char *value, char wrong[]) {
	void *place = (char *)&now + row->at;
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
		for (int at = 0; at < WORDS && row->words[at] != NULL; at++) {
			if (strcasecmp(row->words[at], value) == 0) {
				*(int *)place = at;
				return;
			}
		}
		complain_word(row, wrong);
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
	}
}

bool settings_animated(void) {
	const char *still = getenv("LUMINUS_STILL");
	return now.animations && (still == NULL || strcmp(still, "1") != 0);
}

void settings_reset(void) {
	char wrong[WORDS_MESSAGE] = "";
	for (int at = 0; at < COUNT; at++) {
		set(&all[at], all[at].usual, wrong);
	}
}

bool settings_set(const char *name, const char *value, char wrong[]) {
	wrong[0] = '\0';
	for (int at = 0; at < COUNT; at++) {
		if (strcasecmp(all[at].name, name) == 0) {
			set(&all[at], value, wrong);
			return true;
		}
	}
	return false;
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
