#include "programs/menu.h"

#include <stdio.h>
#include <wlr/types/wlr_cursor.h>

#include "base/run.h"
#include "base/server.h"
#include "base/text.h"
#include "programs/desktop.h"
#include "settings/items.h"
#include "settings/settings.h"
#include "window/board.h"
#include "window/roster.h"
#include "window/window.h"
#include "window/windows.h"

// Our own

static void open_board(struct server *server, struct text *lines, struct board_look look) {
	if (lines->bytes != NULL && !lines->failed) {
		look.lines = lines->bytes;
		board_open(server, look);
	}
	text_finish(lines);
}

static void add(struct text *lines, const struct window *window, const char *name, const char *action) {
	text_add(lines, "%s\tuse %s, %s\n", name, window->identifier, action);
}

static void add_change(struct text *lines, const struct window *window, bool is, const char *off, const char *on,
		const char *action) {
	text_add(lines, "%s\tuse %s, %s %s\n", is ? off : on, window->identifier, action, is ? "off" : "on");
}

static void open_window(struct window *window, double x, double y) {
	struct text lines = {0};
	add(&lines, window, "Close", "close");
	add(&lines, window, "Hide", "hide");
	add_change(&lines, window, window->maximized, "As large as before", "Fill the screen", "maximize");
	add_change(&lines, window, window->fullscreen, "No longer fullscreen", "Fullscreen", "fullscreen");
	add_change(&lines, window, window->on_top, "No longer in front of all", "In front of all", "on-top");
	add_change(&lines, window, window_root(window)->everywhere, "Only on this workspace", "On every workspace",
		"everywhere");
	add(&lines, window, window->rolled ? "Show all of it" : "Only the title", window->rolled ? "unroll" : "roll");
	add(&lines, window, "Left half", "fill left");
	add(&lines, window, "Right half", "fill right");
	add(&lines, window, "Move", "move");
	add(&lines, window, "Change the size", "resize");
	add(&lines, window, "To the workspace on the left", "workspace take previous");
	add(&lines, window, "To the workspace on the right", "workspace take next");
	add(&lines, window, "To the next screen", "screen take next");
	open_board(window->server, &lines, (struct board_look){.x = x, .y = y});
}

static void open_desktop(struct server *server) {
	struct text lines = {0};
	items_tell(&lines);
	text_add(&lines, "Programs\tlauncher\nTerminal\tterminal\nWindows\tmenu windows\n"
		"Picture of the screen\tpicture\nPicture of a part\tpicture area\n"
		"Show the desktop\tshow-desktop\nLock\tlock\nRead the settings again\treload\nEnd Luminus\tmenu end\n");
	open_board(server, &lines, (struct board_look){.nested = true, .x = server->cursor->x, .y = server->cursor->y});
}

static void open_end(struct server *server) {
	struct text lines = {0};
	text_add(&lines, "Stay here\tnone\nEnd Luminus and all programs\tend\n");
	open_board(server, &lines, (struct board_look){.in_middle = true});
}

static void open_windows(struct server *server) {
	struct text lines = {0};
	const struct window *window;
	wl_list_for_each(window, &server->windows, link) {
		if (window->identifier != NULL) {
			roster_add_window(&lines, window);
		}
	}
	open_board(server, &lines, (struct board_look){.in_middle = true});
}

static bool is_own(const struct server *server) {
	return !server->has_desktop && settings()->menus == MENUS_OWN;
}

// Those of another program

static pid_t last; // the list that a program has asked for, or 0

// A program can ask as often as it likes, and gets the next one when the last one is gone.
static void show(const struct server *server, const char *what, bool for_program) {
	if (server->has_desktop || (for_program && last > 0 && !run_ended(last))) {
		return;
	}
	char line[256];
	snprintf(line, sizeof(line), "[ ! -e " LUMINUS_SHARE "/menu.sh ] || exec sh " LUMINUS_SHARE "/menu.sh %.100s", what);
	if (for_program) {
		last = run_child(line);
	} else {
		run(line);
	}
}

static void ask_window(struct window *window, double x, double y, bool for_program) {
	if (desktop_ask_menu(window, x, y) || window->identifier == NULL) {
		return;
	}
	if (!is_own(window->server)) {
		char what[64];
		snprintf(what, sizeof(what), "window %.40s", window->identifier);
		show(window->server, what, for_program);
	} else if (!for_program || !board_is_open()) {
		open_window(window, x, y);
	}
}

void menu_window(struct window *window, double x, double y) {
	ask_window(window, x, y, false);
}

void menu_for_program(struct window *window, double x, double y) {
	ask_window(window, x, y, true);
}

void menu_do_window(struct server *server, uint32_t value) {
	struct window *window = window_meant(server);
	if (window != NULL) {
		menu_window(window, window->box.x, window->box.y);
	} else {
		menu_do_desktop(server, value);
	}
}

void menu_do_desktop(struct server *server, uint32_t value) {
	if (desktop_ask("menu desktop")) {
		return;
	}
	if (is_own(server)) {
		open_desktop(server);
	} else {
		show(server, "desktop", false);
	}
}

void menu_do_end(struct server *server, uint32_t value) {
	if (desktop_ask("menu end")) {
		return;
	}
	if (is_own(server)) {
		open_end(server);
	} else {
		show(server, "end", false);
	}
}

void menu_do_windows(struct server *server, uint32_t value) {
	if (desktop_ask("menu windows")) {
		return;
	}
	if (is_own(server)) {
		open_windows(server);
	} else {
		show(server, "windows", false);
	}
}
