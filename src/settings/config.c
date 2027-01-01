#include "settings/config.h"

#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wlr/util/log.h>

#include "base/near.h"
#include "base/server.h"
#include "base/words.h"
#include "motion/course.h"
#include "motion/keys.h"
#include "screen/label.h"
#include "screen/wanted.h"
#include "settings/absence.h"
#include "settings/action.h"
#include "settings/items.h"
#include "settings/files.h"
#include "settings/lines.h"
#include "settings/notice.h"
#include "settings/gear.h"
#include "settings/region.h"
#include "settings/rule.h"
#include "settings/settings.h"
#include "settings/shortcut.h"
#include "settings/start.h"
#include "settings/trigger.h"

enum {
	SOON = 50, // milliseconds: some editors write a file in several steps
	FIRST = 3000, // and after so many what shows notices has begun as well
};

static struct {
	struct server *server;
	char *path; // or NULL

	bool usual; // Nobody has named another one.
	struct wl_event_source *soon;
	struct wl_listener reload;
} parts;

// Reading

// The program that shows the menu asks for it as a script does.
static void add_item(const char *name, const char *value, char wrong[]) {
	orders_from(ASKER_SCRIPT);
	struct orders *orders = orders_read(value, wrong);
	orders_from(ASKER_PERSON);
	if (orders != NULL) {
		orders_free(orders);
		items_add(name, value, wrong);
	}
}

static void set_variable(const char *name, const char *value, char wrong[]) {
	if (name[0] == '\0' || strchr(name, ' ') != NULL || setenv(name, value, 1) != 0) {
		snprintf(wrong, WORDS_MESSAGE, "\"%.60s\" cannot be the name of a variable", name);
	}
}

static void complain(const char *what, char wrong[]) {
	static const char *const words[] = {"key", "window", "screen", "environment", "away", "include", "menu",
		"device", "workspace", "mouse", "swipe", "pinch", "corner", "touch", "region", "curve", "motion",
		"animation"};
	const char *room = strchr(what, ' ');
	char first[32];
	snprintf(first, sizeof(first), "%.*s", room != NULL ? (int)(room - what) : 31, what);
	struct near near = near_to(what), word = near_to(first);
	settings_suggest(&near);
	starts_suggest(&word);
	for (size_t at = 0; at < sizeof(words) / sizeof(words[0]); at++) {
		near_try(&word, words[at]);
	}
	const char *best = near.best != NULL ? near.best : word.best;
	if (best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is no setting \"%.60s\". Perhaps it is \"%s\"", what, best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "There is no setting \"%.60s\"", what);
	}
}

static void read_line(char *line, char wrong[]) {
	words_cut_remark(line);
	line = words_trim(line);
	if (line[0] == '\0') {
		return;
	}
	char *equal = strchr(line, '=');
	if (equal == NULL) {
		snprintf(wrong, WORDS_MESSAGE, "This needs a = between the name and what it is");
		return;
	}
	*equal = '\0';
	const char *what = words_tidy(line), *value = words_trim(equal + 1), *rest;
	if (words_begin(what, "region", &rest) && strcasecmp(rest, "key") != 0) {
		region_add(rest, words_tidy(equal + 1), wrong);
	} else if (words_begin(what, "curve", &rest)) {
		courses_add(rest, words_tidy(equal + 1), wrong);
	} else if (words_begin(what, "motion", &rest)) {
		motions_add(rest, value, wrong);
	} else if (words_begin(what, "key", &rest)) {
		shortcut_set(rest, value, wrong);
	} else if (words_begin(what, "window", &rest)) {
		rule_add(rest, value, wrong);
	} else if (words_begin(what, "screen", &rest)) {
		wanted_add(rest, value, wrong);
	} else if (words_begin(what, "workspace", &rest)) {
		labels_add(rest, value, wrong);
	} else if (words_begin(what, "device", &rest)) {
		gears_add(rest, value, wrong);
	} else if (words_begin(what, "away", &rest)) {
		absences_add(rest, value, wrong);
	} else if (words_begin(what, "menu", &rest)) {
		add_item(rest, value, wrong);
	} else if (words_begin(what, "environment", &rest)) {
		set_variable(rest, value, wrong);
	} else if (!starts_add(what, value, wrong) && !settings_set(what, value, wrong) && !trigger_set(what, value, wrong)) {
		complain(what, wrong);
	}
}

static const char *main_file; // while it is read, for what is wrong with it

static bool is_main(const char *path) {
	return main_file == NULL || strcmp(path, main_file) == 0;
}

void config_put(char text[], size_t size, const char *path, int line, const char *message) {
	char file[PATH_MAX + 2] = "";
	if (!is_main(path)) {
		snprintf(file, sizeof(file), line > 0 ? "%s, " : "%s: ", path);
	}
	if (line > 0) {
		snprintf(text, size, "%s%s %d: %s", file, file[0] != '\0' ? "line" : "Line", line, message);
	} else {
		snprintf(text, size, "%s%s", file, message);
	}
}

// Written by whoever looks after the computer: /etc/xdg/luminus/luminus.conf
bool config_base_path(char path[], size_t size) {
	const char *folders = getenv("XDG_CONFIG_DIRS");
	folders = folders != NULL && folders[0] != '\0' ? folders : "/etc/xdg";
	while (*folders != '\0') {
		const size_t length = strcspn(folders, ":");
		const int whole = snprintf(path, size, "%.*s/luminus/luminus.conf", (int)length, folders);
		if (folders[0] == '/' && whole > 0 && (size_t)whole < size) {
			files_watch(path);
			if (access(path, R_OK) == 0) {
				return true;
			}
		}
		folders += length + (folders[length] == ':');
	}
	return false;
}

// What others name has to be known first, wherever it stands: a motion names curves, a workspace can have motions of its
// own, and a key may go to any workspace or region.
enum { PASSES = 4 };

static int pass_of(const char *text) {
	const char *rest;
	text += strspn(text, " \t");
	return words_begin(text, "curve", &rest) ? 0 : words_begin(text, "motion", &rest) ? 1 :
		words_begin(text, "workspace", &rest) || words_begin(text, "region", &rest) ? 2 : 3;
}

static void read_lines(const struct lines *lines, int pass, config_say say) {
	for (int at = 0; at < lines->count; at++) {
		const struct line *line = &lines->all[at];
		char wrong[WORDS_MESSAGE] = "";
		if (line->text[0] == '\0' || pass_of(line->text) != pass) {
			continue;
		}
		read_line(line->text, wrong);
		if (wrong[0] != '\0') {
			say(line->path, line->number, wrong);
		}
		line->text[0] = '\0'; // It is done.
	}
}

bool config_read(const char *path, bool usual, config_say say) {
	char base[PATH_MAX];
	struct lines lines = {0};
	courses_reset();
	keys_reset();
	settings_reset();
	regions_reset();
	shortcuts_reset();
	triggers_reset();
	rules_reset();
	wanted_reset();
	labels_reset();
	absences_reset();
	items_reset();
	gears_reset();
	starts_reset();
	files_reset();
	main_file = path;
	if (usual && config_base_path(base, sizeof(base)) && !is_main(base)) {
		lines_read(&lines, base, say);
	}
	const bool good = path == NULL || lines_read(&lines, path, say);
	for (int pass = 0; pass < PASSES; pass++) {
		read_lines(&lines, pass, say);
	}
	lines_free(&lines);
	main_file = NULL;
	if (!settings()->usual_keys) {
		shortcuts_drop_usual();
		triggers_drop_usual();
	}
	return good;
}

// While the window manager runs

static void say(const char *path, int line, const char *message) {
	char whole[PATH_MAX + WORDS_MESSAGE + 32];
	config_put(whole, sizeof(whole), path, line, message);
	if (line > 0) {
		wlr_log(WLR_ERROR, "%s:%d: %s", path, line, message);
	} else {
		wlr_log(WLR_ERROR, "%s: %s", path, message);
	}
	notices_add(whole);
}

static int on_soon(void *data) {
	// Without the file everything stays as it is: it may be written anew just now.
	if (access(parts.path, R_OK) == 0) {
		notices_reset();
		config_read(parts.path, parts.usual, say);
		wlr_log(WLR_INFO, "%s has been read again", parts.path);
		notices_show(1);
		wl_signal_emit_mutable(&parts.server->events.settings_change, NULL);
		// Every window looks for its place again.
		wl_signal_emit_mutable(&parts.server->events.screen_free, NULL);
	}
	return 0;
}

static void on_reload(struct wl_listener *listener, void *data) {
	if (parts.path != NULL) {
		wl_event_source_timer_update(parts.soon, 1);
	}
}

static void on_changed(void) {
	wl_event_source_timer_update(parts.soon, SOON);
}

bool config_usual_path(char path[], size_t size) {
	const char *config = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
	const int length = config != NULL && config[0] == '/' ? snprintf(path, size, "%s/luminus/luminus.conf", config) :
		home != NULL ? snprintf(path, size, "%s/.config/luminus/luminus.conf", home) : 0;
	return length > 0 && (size_t)length < size;
}

// Somebody who has none gets one to look at.
static void write_example(const char *path) {
	char folder[PATH_MAX];
	snprintf(folder, sizeof(folder), "%s", path);
	for (char *slash = strchr(folder + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
		*slash = '\0';
		mkdir(folder, 0700);
		*slash = '/';
	}
	const int number = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	FILE *file = number >= 0 ? fdopen(number, "w") : NULL;
	if (file != NULL) {
		config_print_example(file);
		fclose(file);
	}
}

bool config_start(struct server *server, const char *path) {
	char usual[PATH_MAX];
	parts.server = server;
	parts.reload.notify = on_reload;
	wl_signal_add(&server->events.reload, &parts.reload);
	parts.soon = wl_event_loop_add_timer(server->loop, on_soon, NULL);
	if (path != NULL && path[0] == '\0' && config_usual_path(usual, sizeof(usual))) {
		write_example(usual);
		path = usual;
		parts.usual = true;
	}
	parts.path = path != NULL && path[0] != '\0' ? strdup(path) : NULL;
	notices_start(server);
	if (parts.path != NULL) {
		files_start(server, on_changed);
	}
	config_read(parts.path, parts.usual, say);
	notices_show(FIRST);
	return parts.soon != NULL;
}

void config_finish(struct server *server) {
	labels_reset();
	starts_reset();
	gears_reset();
	regions_finish();
	wl_list_remove(&parts.reload.link);
	notices_finish(server);
	files_finish(server);
	wl_event_source_remove(parts.soon);
	free(parts.path);
	parts.path = NULL;
}

void config_print_example(FILE *file) {
	fputs("# The settings of Luminus. Take the # away from the beginning of a line and change what is behind the =.\n"
		"# It counts as soon as this file is saved. \"luminus check\" says what is wrong with it.\n"
		"# \"luminus actions\" has everything that a key can do.\n"
		"\n"
		"# A key and what it does. Several things have commas between them, and \"none\" takes a key away.\n"
		"#key super+b = run firefox\n"
		"#key super+m = maximize\n"
		"\n"
		"# A mouse, a touchpad, a touchscreen and the corners do the same things: a button with keys beside it, three\n"
		"# or four fingers on a touchpad, the pointer that rests in a corner, and a finger that comes from an edge.\n"
		"#mouse super+middle = close\n"
		"#mouse super+scroll-up = volume up\n"
		"#swipe 3 up = windows next\n"
		"#pinch 4 in = show-desktop\n"
		"#corner top-left = show-desktop\n"
		"#touch left = workspace previous\n"
		"\n"
		"# What happens to the windows of a program as they come. A * stands for any letters. \"workspace 2\" sends the\n"
		"# window there, \"screen HDMI-A-1\" to that screen, and with \"behind\" it does not get the keyboard.\n"
		"#window firefox = workspace 2, maximize\n"
		"#window foot title *notes* = size 40%x50%, place 100% 0%, on-top\n"
		"\n"
		"# Parts of the screen with a name: left, top, width and height. Fill one with \"fill region wide\", or drop a window\n"
		"# there while Shift is held.\n"
		"#region wide = 0% 0% 67% 100%\n"
		"#region beside = 67% 0% 33% 100%\n"
		"\n"
		"# How fast something goes on its way, and a motion of your own. \"animation minimize = leap, 400 ms\" uses it\n"
		"#curve bounce = spring 300 20 1\n"
		"#motion leap = 0%: at window\n"
		"#motion leap = 40%: at window 0 -60, size 70%, corners 24\n"
		"#motion leap = 100%: at goal, size 10%, clear 100%\n"
		"\n"
		"# How a screen is: off, size, rate, scale, turn (left, right, over or none), place and adaptive.\n"
		"# \"luminus get screens\" has their names, and what stands here for all of them is *.\n"
		"#screen eDP-1 = scale 1.5, place 0 0\n"
		"#screen HDMI-A-1 = size 2560x1440, rate 144, turn left, place 1280 0\n"
		"\n"
		"# The name of a workspace. \"workspace to Mail\" goes there\n"
		"#workspace 2 = Mail\n"
		"# Only one mouse, touchpad, touchscreen or tablet. \"luminus get devices\" has their names. It takes what stands\n"
		"# behind \"mouse\" and \"touchpad\" below, and off, screen, area, turn, calibrate and pressure.\n"
		"#device Logitech* = speed -20, natural yes\n"
		"#device Wacom* = screen HDMI-A-1, area 0% 0% 50% 100%, pressure 10% 90%\n"
		"\n"
		"# Programs that begin together with Luminus, one in each line\n"
		"#start = waybar\n"
		"# The same for one that may see the screen, type for you and hear every key, such as an input method\n"
		"#start trusted = fcitx5\n"
		"# And one that is run each time when Xwayland has started, for programs that only know X11\n"
		"#start x11 = xrdb ~/.Xresources\n"
		"# A command that is done before Luminus ends. It waits for it, but not for more than 3 seconds\n"
		"#end = playerctl pause\n"
		"\n"
		"# What happens when nobody has typed or moved anything for so long, and no film is seen\n"
		"#away 5 minutes = lock\n"
		"#away 10 minutes = screens off\n"
		"\n"
		"# More lines in the menu of Super+X\n"
		"#menu My files = run thunar\n"
		"# With > between names there is a menu in it\n"
		"#menu Office > Letters = run libreoffice --writer\n"
		"\n"
		"# Another file with such lines, in the place of this one. A name alone lies beside this file\n"
		"#include = other.conf\n"
		"\n"
		"# Variables for all programs\n"
		"#environment MOZ_ENABLE_WAYLAND = 1\n"
		"\n", file);
	settings_print(file);
	fputs("# These keys are there from the beginning. With \"repeat\" behind them they go on as long as they are\n"
		"# held, with \"release\" they do it when they go up, with \"locked\" they\n"
		"# also count while the screens are locked, and with \"always\" while a program has all keys.\n", file);
	shortcuts_print(file);
	fputs("\n# And so are these. \"none\" gives them back to the programs.\n", file);
	triggers_print(file);
}
