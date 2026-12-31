#include "programs/menu.h"

#include <stdio.h>

#include "base/run.h"
#include "base/server.h"
#include "programs/desktop.h"
#include "window/window.h"
#include "window/windows.h"

static void show(const struct server *server, const char *what) {
	if (server->has_desktop) {
		return;
	}
	char line[256];
	snprintf(line, sizeof(line), "[ ! -e " LUMINUS_SHARE "/menu.sh ] || exec sh " LUMINUS_SHARE "/menu.sh %.100s", what);
	run(line);
}

void menu_window(struct window *window, double x, double y) {
	if (!desktop_ask_menu(window, x, y) && window->identifier != NULL) {
		char what[64];
		snprintf(what, sizeof(what), "window %.40s", window->identifier);
		show(window->server, what);
	}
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
		show(server, "desktop");
	}
}

void menu_do_end(struct server *server, uint32_t value) {
	if (!desktop_ask("menu end")) {
		show(server, "end");
	}
}

void menu_do_windows(struct server *server, uint32_t value) {
	if (!desktop_ask("menu windows")) {
		show(server, "windows");
	}
}
