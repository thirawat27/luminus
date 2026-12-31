#include "settings/absence.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <wayland-server-core.h>

#include "base/server.h"
#include "base/words.h"
#include "settings/action.h"

enum {
	MOST = 32, // lines
	LONGEST = 24 * 60 * 60, // seconds
};

static struct {
	struct server *server; // NULL as long as the settings are only read
	struct wl_event_source *timer;
	struct wl_listener settings_change;
	int64_t since; // the milliseconds when somebody was there
	bool held;
	int count;
	struct {
		int64_t after; // milliseconds
		struct orders *orders;
		bool done;
	} lines[MOST];
} parts;

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

// "5 minutes", in seconds, or 0
static int read_time(const char *text) {
	static const struct {
		const char *name;
		int seconds;
	} units[] = {{"seconds", 1}, {"second", 1}, {"minutes", 60}, {"minute", 60}, {"hours", 3600}, {"hour", 3600}};
	char number[16];
	int count;
	const char *unit = strchr(text, ' ');
	if (unit == NULL || unit - text >= (int)sizeof(number)) {
		return 0;
	}
	snprintf(number, sizeof(number), "%.*s", (int)(unit - text), text);
	for (size_t at = 0; at < sizeof(units) / sizeof(units[0]); at++) {
		if (strcasecmp(units[at].name, unit + 1) == 0) {
			return words_number(number, 1, LONGEST / units[at].seconds, &count) ? count * units[at].seconds : 0;
		}
	}
	return 0;
}

void absences_add(const char *text, const char *value, char wrong[]) {
	const int seconds = read_time(text);
	if (seconds == 0) {
		snprintf(wrong, WORDS_MESSAGE, "\"away\" needs a time up to a day, such as \"away 5 minutes\"");
		return;
	}
	if (parts.count == MOST) {
		snprintf(wrong, WORDS_MESSAGE, "These are more than %d lines with \"away\"", MOST);
		return;
	}
	struct orders *orders = orders_read(value, wrong);
	if (orders != NULL) {
		parts.lines[parts.count].after = (int64_t)seconds * 1000;
		parts.lines[parts.count].done = false;
		parts.lines[parts.count++].orders = orders;
	}
}

void absences_reset(void) {
	while (parts.count > 0) {
		orders_free(parts.lines[--parts.count].orders);
	}
}

// Until the next line that was not done yet.
static void wait(void) {
	int64_t least = 0;
	for (int at = 0; at < parts.count; at++) {
		if (!parts.lines[at].done && (least == 0 || parts.lines[at].after < least)) {
			least = parts.lines[at].after;
		}
	}
	const int64_t left = parts.since + least - now();
	wl_event_source_timer_update(parts.timer, least == 0 || parts.held ? 0 : left > 1 ? (int)left : 1);
}

// The timer is not set anew with each move of a mouse, so perhaps somebody was there in the meantime.
static int on_time(void *data) {
	const int64_t gone = now() - parts.since;
	for (int at = 0; at < parts.count && !parts.held; at++) {
		if (!parts.lines[at].done && gone >= parts.lines[at].after) {
			parts.lines[at].done = true;
			orders_do(parts.server, parts.lines[at].orders);
		}
	}
	wait();
	return 0;
}

void absences_end(void) {
	bool any = false;
	parts.since = now();
	for (int at = 0; at < parts.count; at++) {
		any = any || parts.lines[at].done;
		parts.lines[at].done = false;
	}
	if (any) {
		wait();
	}
}

void absences_hold(bool held) {
	parts.held = held;
	absences_end();
	wait();
}

// What would have happened already does not happen again because the file was written.
static void on_settings_change(struct wl_listener *listener, void *data) {
	for (int at = 0; at < parts.count; at++) {
		parts.lines[at].done = now() - parts.since >= parts.lines[at].after;
	}
	wait();
}

void absences_start(struct server *server) {
	parts.server = server;
	parts.since = now();
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
	if (parts.timer == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	parts.settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
	wait();
}

void absences_finish(struct server *server) {
	wl_event_source_remove(parts.timer);
	wl_list_remove(&parts.settings_change.link);
	absences_reset();
}
