#include "settings/start.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wlr/util/log.h>

#include "base/near.h"
#include "base/run.h"
#include "base/server.h"
#include "base/words.h"
#include "programs/trust.h"

enum when {
	WHEN_START,
	WHEN_START_TRUSTED,
	WHEN_X11,
	WHEN_END,
	WHEN_COUNT,
};

static const char *const names[WHEN_COUNT] = {"start", "start trusted", "start x11", "end"};

enum {
	MOST = 64, // programs of all lines
	LONGEST = 3000, // milliseconds that the end waits for its commands
	OFTEN = 20, // and after so many it looks again
};

static struct {
	enum when when;
	char *line;
} all[MOST];
static int count;

static bool begun;

// The commands at the end
static struct {
	bool begun;
	pid_t programs[MOST]; // or 0 once it is done
	struct timespec since;
	struct wl_event_source *timer; // or NULL
} end;

static void forget(bool (*which)(enum when when, const void *data), const void *data) {
	int kept = 0;
	for (int at = 0; at < count; at++) {
		if (which(all[at].when, data)) {
			free(all[at].line);
		} else {
			all[kept++] = all[at];
		}
	}
	count = kept;
}

static bool any(enum when when, const void *data) {
	return true;
}

static bool same(enum when when, const void *data) {
	return when == *(const enum when *)data;
}

void starts_reset(void) {
	forget(any, NULL);
}

bool starts_add(const char *what, const char *line, char wrong[]) {
	enum when when = WHEN_START;
	while (when < WHEN_COUNT && strcasecmp(what, names[when]) != 0) {
		when++;
	}
	if (when == WHEN_COUNT) {
		return false;
	}
	wrong[0] = '\0';
	if (strcasecmp(line, "none") == 0) {
		forget(same, &when);
	} else if (line[0] == '\0') {
		snprintf(wrong, WORDS_MESSAGE, "It does not say which program");
	} else if (count == MOST) {
		snprintf(wrong, WORDS_MESSAGE, "These are more than %d programs", MOST);
	} else if ((all[count].line = strdup(line)) != NULL) {
		all[count++].when = when;
	}
	return true;
}

void starts_suggest(struct near *near) {
	for (int at = 0; at < WHEN_COUNT; at++) {
		near_try(near, names[at]);
	}
}

void starts_with_x11(void) {
	for (int at = 0; at < count; at++) {
		if (all[at].when == WHEN_X11) {
			run(all[at].line);
		}
	}
}

void starts_begin(void) {
	begun = true;
	for (int at = 0; at < count; at++) {
		if (all[at].when == WHEN_START) {
			run(all[at].line);
		} else if (all[at].when == WHEN_START_TRUSTED) {
			trust_run(all[at].line);
		}
	}
}

// The end

static bool begin_end(void) {
	if (!begun || end.begun) {
		return end.begun;
	}
	for (int at = 0; at < count; at++) {
		if (all[at].when == WHEN_END) {
			const pid_t program = run_child(all[at].line);
			end.programs[at] = program > 0 ? program : 0;
			end.begun = true;
		}
	}
	clock_gettime(CLOCK_MONOTONIC, &end.since);
	return end.begun;
}

// Or nobody waits any longer. Those that are left go on by themselves.
static bool is_done(void) {
	struct timespec now;
	bool done = true;
	for (int at = 0; at < MOST; at++) {
		if (end.programs[at] != 0 && run_ended(end.programs[at])) {
			end.programs[at] = 0;
		}
		done = done && end.programs[at] == 0;
	}
	clock_gettime(CLOCK_MONOTONIC, &now);
	const long passed = (now.tv_sec - end.since.tv_sec) * 1000 + (now.tv_nsec - end.since.tv_nsec) / 1000000;
	if (!done && passed >= LONGEST) {
		wlr_log(WLR_ERROR, "Not all commands of the lines \"end\" are done. Luminus ends without waiting for them");
		memset(end.programs, 0, sizeof(end.programs));
		return true;
	}
	return done;
}

static int on_time(void *data) {
	struct server *server = data;
	if (is_done()) {
		wl_display_terminate(server->display);
	} else {
		wl_event_source_timer_update(end.timer, OFTEN);
	}
	return 0;
}

void starts_end(struct server *server) {
	if (end.begun || !begin_end()) {
		wl_display_terminate(server->display);
		return;
	}
	// Meanwhile everything goes on, so that they can still talk with Luminus.
	end.timer = wl_event_loop_add_timer(server->loop, on_time, server);
	if (end.timer != NULL) {
		wl_event_source_timer_update(end.timer, OFTEN);
	} else {
		wl_display_terminate(server->display);
	}
}

void starts_finish(struct server *server) {
	const bool asked_twice = end.timer != NULL;
	if (end.timer != NULL) {
		wl_event_source_remove(end.timer);
		end.timer = NULL;
	}
	while (!asked_twice && begin_end() && !is_done()) {
		nanosleep(&(struct timespec){.tv_nsec = OFTEN * 1000000L}, NULL);
	}
}
