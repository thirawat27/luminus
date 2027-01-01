#define _GNU_SOURCE
#include "settings/rule.h"

#include <fnmatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_output.h>

#include "base/near.h"
#include "base/server.h"
#include "base/words.h"
#include "programs/trust.h"
#include "screen/space.h"
#include "settings/action.h"
#include "settings/own.h"
#include "window/desk.h"
#include "window/window.h"
#include "window/windows.h"

enum kind {
	KIND_ANY,
	KIND_DIALOG,
	KIND_SPLASH,
	KIND_UTILITY,
	KIND_X11,
	KIND_WAYLAND,
	KIND_COUNT,
};
static const char *const kinds[KIND_COUNT] = {
	[KIND_DIALOG] = "dialog",
	[KIND_SPLASH] = "splash",
	[KIND_UTILITY] = "utility",
	[KIND_X11] = "x11",
	[KIND_WAYLAND] = "wayland",
};

struct rule {
	struct wl_list link;
	char *program, *title, *sandbox; // patterns, or NULL for any
	enum kind kind;
	bool first; // while its program has no other window
	char *screen; // its name, or NULL
	int space; // the number of the workspace, or 0
	bool stays_behind; // it does not get the keyboard
	struct own *own; // settings that are different for it
	struct orders *orders; // everything else, or NULL
};

static struct wl_list all;
static struct wl_listener window_ready;

static void drop(struct rule *rule) {
	free(rule->program);
	free(rule->title);
	free(rule->sandbox);
	free(rule->screen);
	own_drop(&rule->own);
	orders_free(rule->orders);
	free(rule);
}

void rules_reset(void) {
	if (all.next == NULL) {
		wl_list_init(&all);
	}
	struct rule *rule, *next;
	wl_list_for_each_safe(rule, next, &all, link) {
		wl_list_remove(&rule->link);
		drop(rule);
	}
}

static void read_kind(struct rule *rule, const char *name, char wrong[]) {
	struct near near = near_to(name);
	for (int kind = KIND_DIALOG; kind < KIND_COUNT; kind++) {
		if (strcasecmp(kinds[kind], name) == 0) {
			rule->kind = (enum kind)kind;
			return;
		}
		near_try(&near, kinds[kind]);
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is no kind \"%.40s\". Perhaps it is \"%s\"", name, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "There is no kind \"%.40s\", only dialog, splash, utility, x11 and wayland", name);
	}
}

// Takes "kind dialog", "sandbox org.*" or "first" away from the end. Everything before that is the name of a program,
// which may have several words.
static bool take_last(struct rule *rule, char *text, char wrong[]) {
	char *last = strrchr(text, ' ');
	if (last == NULL) {
		return false;
	}
	if (strcasecmp(last + 1, "first") == 0) {
		rule->first = true;
		*last = '\0';
		return true;
	}
	char *word = last;
	while (word > text && word[-1] != ' ') {
		word--;
	}
	const size_t length = (size_t)(last - word);
	const bool is_kind = length == 4 && strncasecmp(word, "kind", length) == 0;
	if (!is_kind && !(length == 7 && strncasecmp(word, "sandbox", length) == 0)) {
		return false;
	}
	if (is_kind) {
		read_kind(rule, last + 1, wrong);
	} else {
		free(rule->sandbox);
		rule->sandbox = strdup(last + 1);
	}
	*(word > text ? word - 1 : word) = '\0';
	return true;
}

// "firefox", "title *Private*", "firefox title *Private*" or "firefox kind dialog sandbox * first title *Private*"
static void read_which(struct rule *rule, const char *which, char wrong[]) {
	const char *title;
	if (words_begin(which, "title", &title) && title[0] != '\0') {
		rule->title = strdup(title);
		return;
	}
	const char *between = strstr(which, " title ");
	char *before = between != NULL ? strndup(which, (size_t)(between - which)) : strdup(which);
	rule->title = between != NULL ? strdup(between + strlen(" title ")) : NULL;
	while (wrong[0] == '\0' && take_last(rule, before, wrong)) {
	}
	rule->program = before;
	if (before[0] == '\0') {
		free(before);
		rule->program = NULL;
	}
}

// What only means something for a window that comes. Here the person stays where they are, and the window goes.
static bool read_own(struct rule *rule, const char *order) {
	const char *rest;
	if (words_begin(order, "workspace", &rest) && words_number(rest, 1, SPACES_MOST, &rule->space)) {
		return true;
	}
	if (words_begin(order, "screen", &rest) && rest[0] != '\0' && !orders_known(order)) {
		free(rule->screen);
		rule->screen = strdup(rest);
		return true;
	}
	if (words_begin(order, "behind", &rest) && rest[0] == '\0') {
		rule->stays_behind = true;
		return true;
	}
	return false;
}

void rule_add(const char *which, const char *orders, char wrong[]) {
	struct rule *rule = calloc(1, sizeof(*rule));
	char *copy = strdup(orders), *others = calloc(1, strlen(orders) + 2), *rest = copy;
	wrong[0] = '\0';
	if (which[0] == '\0') {
		snprintf(wrong, WORDS_MESSAGE, "It does not say which program. \"window *\" is all of them");
	}
	while (wrong[0] == '\0' && rest != NULL) {
		if (orders_take_all(words_trim(rest))) {
			strcat(strcat(others, others[0] != '\0' ? "," : ""), rest);
			break;
		}
		char *order = words_tidy(words_next(&rest));
		if (!read_own(rule, order) && !own_take(&rule->own, LEVEL_WINDOW, order, &rest, wrong)) {
			strcat(strcat(others, others[0] != '\0' ? "," : ""), order);
		}
	}
	const bool has_own = rule->space != 0 || rule->screen != NULL || rule->stays_behind || rule->own != NULL;
	if (wrong[0] == '\0' && (others[0] != '\0' || !has_own)) {
		rule->orders = orders_read(others, wrong);
	}
	free(copy);
	free(others);
	if (wrong[0] == '\0') {
		read_which(rule, which, wrong);
	}
	if (wrong[0] != '\0') {
		drop(rule);
		return;
	}
	wl_list_insert(all.prev, &rule->link);
}

static bool fits(const char *pattern, const char *text) {
	return pattern == NULL || fnmatch(pattern, text != NULL ? text : "", FNM_CASEFOLD) == 0;
}

static bool is_kind(const struct window *window, enum kind kind) {
	const enum window_sort sort = window->kind->sort != NULL ? window->kind->sort(window) : WINDOW_USUAL;
	switch (kind) {
	case KIND_DIALOG:
		return sort == WINDOW_DIALOG || (sort == WINDOW_USUAL && window_is_dialog(window));
	case KIND_SPLASH:
		return sort == WINDOW_SPLASH;
	case KIND_UTILITY:
		return sort == WINDOW_UTILITY;
	case KIND_X11:
		return window->kind->sort != NULL;
	case KIND_WAYLAND:
		return window->kind->sort == NULL;
	default:
		return true;
	}
}

// By the name of the program or of the sandbox. All X11 programs come through Xwayland, so nobody knows it of them.
static bool is_in_sandbox(const struct window *window, const char *pattern) {
	const struct wlr_surface *surface = window->kind->sort == NULL ? window->kind->surface(window) : NULL;
	const char *program, *engine;
	return surface != NULL && trust_sandbox(wl_resource_get_client(surface->resource), &program, &engine) &&
		(fits(pattern, program) || fits(pattern, engine));
}

static bool is_first(const struct window *window) {
	const char *name = window->kind->program(window);
	const struct window *other;
	wl_list_for_each(other, &window->server->windows, link) {
		const char *its = other->kind->program(other);
		if (other != window && strcmp(name != NULL ? name : "", its != NULL ? its : "") == 0) {
			return false;
		}
	}
	return true;
}

static bool is_meant(const struct rule *rule, const struct window *window) {
	return fits(rule->program, window->kind->program(window)) && fits(rule->title, window->kind->title(window)) &&
		is_kind(window, rule->kind) && (rule->sandbox == NULL || is_in_sandbox(window, rule->sandbox)) &&
		(!rule->first || is_first(window));
}

static struct screen *screen_named(const struct server *server, const char *name) {
	struct screen *screen;
	wl_list_for_each(screen, &server->screens, link) {
		if (strcasecmp(screen->output->name, name) == 0) {
			return screen;
		}
	}
	return NULL;
}

// The window that was used before this one, and is still seen.
static struct window *one_before(const struct window *window) {
	struct window *other;
	wl_list_for_each(other, &window->server->windows, link) {
		if (other != window && other->seen && window_root(other) != window) {
			return other;
		}
	}
	return NULL;
}

static void on_window_ready(struct wl_listener *listener, void *data) {
	struct window *window = data;
	struct server *server = window->server;
	const struct rule *rule;
	const char *screen = NULL;
	int space = 0;
	bool behind = false;
	wl_list_for_each(rule, &all, link) {
		if (!is_meant(rule, window)) {
			continue;
		}
		screen = rule->screen != NULL ? rule->screen : screen;
		space = rule->space != 0 ? rule->space : space;
		behind = behind || rule->stays_behind;
		// Everything else is done with the window that is used, and by now this is the one.
		if (rule->orders != NULL && server->active == window) {
			orders_do_new(server, rule->orders);
		}
	}
	if (window->space == NULL || window->parent != NULL) {
		return; // A dialog stays with its window.
	}
	struct screen *there = screen != NULL ? screen_named(server, screen) : NULL;
	there = there != NULL ? there : window->space->screen;
	struct space *to = space != 0 ? spaces_reach(there, (unsigned)space) :
		there != window->space->screen ? there->space : window->space;
	if (to != window->space) {
		windows_send(window, to);
	}
	if (behind && server->active == window) {
		struct window *before = one_before(window);
		if (before != NULL) {
			desk_use(server, before);
		}
	}
}

void rules_own(const struct where *where, struct settings *settings) {
	const struct rule *rule;
	wl_list_for_each(rule, &all, link) {
		if (where->window != NULL && rule->own != NULL && is_meant(rule, where->window)) {
			own_put(rule->own, LEVEL_WINDOW, settings);
		}
	}
}

void rules_start(struct server *server) {
	window_ready.notify = on_window_ready;
	wl_signal_add(&server->events.window_ready, &window_ready);
}

void rules_finish(struct server *server) {
	wl_list_remove(&window_ready.link);
	rules_reset();
}
