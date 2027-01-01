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
	TYPE_CURVE,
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
	{"zoom step", TYPE_NUMBER, offsetof(struct settings, zoom_step), "125", 105, 400, {0},
		"How much larger all is after each \"zoom in\", in percent"},
	{"zoom lens", TYPE_NUMBER, offsetof(struct settings, zoom_lens), "0", 0, 4000, {0},
		"How wide a lens around the pointer is, in points, and all beside it stays as it is. 0 makes the whole screen larger"},
	{"zoom smooth", TYPE_YES, offsetof(struct settings, zoom_smooth), "yes", 0, 0, {0},
		"Whether what is larger gets soft edges, and not dots with sharp ones"},
	{"blur", TYPE_WORD, offsetof(struct settings, blur), "auto", 0, 0, {"auto", "yes", "no"},
		"Whether what is behind a bar or a menu of glass is blurred. With auto it stops while the graphics card is too slow "
			"for it"},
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
		"The color of the buttons, the names and the tabs on them"},
	{"title buttons unused", TYPE_COLOR, offsetof(struct settings, title_signs_unused), "", 0, 0, {0},
		"The same for windows that are not used now. Empty is as above, but a little weaker"},
	{"title left", TYPE_BUTTONS, offsetof(struct settings, title_left), "", 0, 0, {0},
		"Which buttons are at the left end of a title"},
	{"title right", TYPE_BUTTONS, offsetof(struct settings, title_right), "hide, fill, close", 0, 0, {0},
		"Which ones are at the right end"},
	{"title text", TYPE_WORD, offsetof(struct settings, title_text), "middle", 0, 0, {"no", "left", "middle"},
		"Where the name of the window is on its title, or no for none"},
	{"title filled", TYPE_YES, offsetof(struct settings, title_filled), "yes", 0, 0, {0},
		"Whether windows that fill the screen keep their title. Those with tabs always do"},
	{"line color", TYPE_COLOR, offsetof(struct settings, line_color), "#565866", 0, 0, {0},
		"The color of the thin line around windows with a title"},
	{"line color unused", TYPE_COLOR, offsetof(struct settings, line_color_unused), "", 0, 0, {0},
		"The same for windows that are not used now. Empty is as above"},
	{"line width", TYPE_NUMBER, offsetof(struct settings, line_width), "1", 0, 20, {0}, "How wide that line is"},
	{"hint color", TYPE_COLOR, offsetof(struct settings, hint_color), "#8576ea", 0, 0, {0},
		"The color of the area that shows where a window goes when the mouse lets go of it. One sees through it"},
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
	{"animations", TYPE_YES, offsetof(struct settings, animations), "yes", 0, 0, {0},
		"Whether anything moves by itself: windows that go to their new place, and workspaces when the fingers let go"},
	{"choice outline", TYPE_YES, offsetof(struct settings, choice_outline), "yes", 0, 0, {0},
		"Whether Alt+Tab brings the chosen window to the front, with a line around it, when no desktop shows a list"},
	{"choice list", TYPE_YES, offsetof(struct settings, choice_list), "yes", 0, 0, {0},
		"Whether Alt+Tab shows a list with the names of the windows, when no desktop does"},
	{"menus", TYPE_WORD, offsetof(struct settings, menus), "own", 0, 0, {"own", "launcher"},
		"Who shows menus when no desktop does: Luminus itself, or the program that shows the list of all programs"},
	{"font", TYPE_TEXT, offsetof(struct settings, font), "Sans 10", 0, 0, {0},
		"The letters of titles and menus: a name, perhaps a word such as Bold, and a size in points from 4 to 40"},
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
	{"mouse curve", TYPE_CURVE, offsetof(struct settings, mouse.curve), "", 0, 0, {0},
		"How fast the pointer goes for each speed of the hand, in place of both lines above. Empty is without one"},
	{"mouse angle", TYPE_NUMBER, offsetof(struct settings, mouse.angle), "0", 0, 359, {0},
		"How many degrees the mouse lies turned to the right in your hand, so that up is up again"},
	{"mouse natural", TYPE_YES, offsetof(struct settings, mouse.natural), "no", 0, 0, {0},
		"Whether the wheel moves the page and not the view"},
	{"mouse left-handed", TYPE_YES, offsetof(struct settings, mouse.left), "no", 0, 0, {0},
		"Whether the buttons are the other way around"},
	{"mouse scroll", TYPE_NUMBER, offsetof(struct settings, mouse.scroll), "100", 10, 1000, {0},
		"How far the wheel scrolls, in percent"},
	{"mouse scroll curve", TYPE_CURVE, offsetof(struct settings, mouse.scroll_curve), "", 0, 0, {0},
		"The same as \"mouse curve\" for a mouse that scrolls with a button"},
	{"mouse scroll way", TYPE_WORD, offsetof(struct settings, mouse.scroll_way), "usual", 0, 0,
		{"usual", "fingers", "edge", "button", "never"},
		"With what a mouse without a wheel scrolls: \"button\" is one that you hold while you move it"},
	{"mouse scroll button", TYPE_WORD, offsetof(struct settings, mouse.scroll_button), "usual", 0, 0,
		{"usual", "middle", "right", "back", "forward"}, "Which button that is"},
	{"mouse scroll lock", TYPE_YES, offsetof(struct settings, mouse.scroll_lock), "no", 0, 0, {0},
		"Whether you press that button once, and once more at the end, and do not have to hold it"},
	{"sticky keys", TYPE_WORD, offsetof(struct settings, sticky_keys), "no", 0, 0, {"no", "shift", "yes"},
		"Whether Shift, Ctrl, Alt and Super count for the next key when you tap them. \"shift\": after five taps of it"},
	{"slow keys", TYPE_NUMBER, offsetof(struct settings, slow_keys), "0", 0, 5000, {0},
		"How many milliseconds a key has to be held until it counts"},
	{"bounce keys", TYPE_NUMBER, offsetof(struct settings, bounce_keys), "0", 0, 5000, {0},
		"For how many milliseconds the same key does not count again"},
	{"rest click", TYPE_NUMBER, offsetof(struct settings, rest_click), "0", 0, 10000, {0},
		"After how many milliseconds the pointer clicks when it has moved and rests. 0 is never"},
	{"mouse keys", TYPE_YES, offsetof(struct settings, mouse_keys), "no", 0, 0, {0},
		"Whether the numbers at the right side of the keyboard move the pointer and click"},
	{"mouse keys speed", TYPE_NUMBER, offsetof(struct settings, mouse_keys_speed), "600", 10, 5000, {0},
		"How many points in a second that is, once a key is held for a second"},
	{"mouse middle", TYPE_YES, offsetof(struct settings, mouse.middle), "no", 0, 0, {0},
		"Whether both buttons at once are the middle one"},
	{"touchpad speed", TYPE_NUMBER, offsetof(struct settings, touchpad.speed), "0", -100, 100, {0}, "From -100 to 100"},
	{"touchpad even", TYPE_YES, offsetof(struct settings, touchpad.even), "no", 0, 0, {0},
		"Whether the pointer goes the same way however fast the finger is"},
	{"touchpad curve", TYPE_CURVE, offsetof(struct settings, touchpad.curve), "", 0, 0, {0},
		"How fast the pointer goes for each speed of the finger, in place of both lines above. Empty is without one"},
	{"touchpad natural", TYPE_YES, offsetof(struct settings, touchpad.natural), "yes", 0, 0, {0},
		"Whether two fingers move the page and not the view"},
	{"touchpad left-handed", TYPE_YES, offsetof(struct settings, touchpad.left), "no", 0, 0, {0},
		"Whether the buttons are the other way around"},
	{"touchpad scroll", TYPE_NUMBER, offsetof(struct settings, touchpad.scroll), "100", 10, 1000, {0},
		"How far two fingers scroll, in percent"},
	{"touchpad scroll curve", TYPE_CURVE, offsetof(struct settings, touchpad.scroll_curve), "", 0, 0, {0},
		"The same for two fingers that scroll"},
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
	}
}

bool settings_animated(void) {
	const char *still = getenv("LUMINUS_STILL");
	return now.animations && (still == NULL || strcmp(still, "1") != 0);
}

void settings_reset(void) {
	char wrong[WORDS_MESSAGE] = "";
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
