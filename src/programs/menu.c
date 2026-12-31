#include "programs/menu.h"

#include <stdio.h>

#include "base/run.h"
#include "base/server.h"
#include "programs/desktop.h"
#include "window/window.h"
#include "window/windows.h"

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
	if (!desktop_ask_menu(window, x, y) && window->identifier != NULL) {
		char what[64];
		snprintf(what, sizeof(what), "window %.40s", window->identifier);
		show(window->server, what, for_program);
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
	if (!desktop_ask("menu desktop")) {
		show(server, "desktop", false);
	}
}

void menu_do_end(struct server *server, uint32_t value) {
	if (!desktop_ask("menu end")) {
		show(server, "end", false);
	}
}

void menu_do_windows(struct server *server, uint32_t value) {
	if (!desktop_ask("menu windows")) {
		show(server, "windows", false);
	}
}
