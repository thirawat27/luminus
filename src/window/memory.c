#include "window/memory.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/window.h"
#include "window/windows.h"

enum {
	MOST = 200, // programs
	LONGEST = 200, // letters of the name of one
	FARTHEST = 16384, // points
	SOON = 1000, // milliseconds until it is written
};

// The place is counted from the corner of the screen, without the bars.
struct place {
	struct wl_list link; // parts.places, the newest one first
	struct wlr_box box;
	bool maximized;
	char program[LONGEST + 1];
};

struct watched {
	struct wl_list link; // parts.windows
	struct window *window;
	struct wl_listener hidden;
};

static struct {
	struct server *server;
	struct wl_list places;
	struct wl_list windows;
	struct wl_event_source *timer;
	bool read, changed;
	struct wl_listener window_shown;
} parts;

// The name is what a program says, so it can be anything.
static bool is_name(const char *program) {
	const size_t length = program != NULL ? strlen(program) : 0;
	for (size_t at = 0; at < length; at++) {
		if ((unsigned char)program[at] < ' ' || program[at] == 0x7f) {
			return false;
		}
	}
	return length > 0 && length <= LONGEST;
}

static struct place *find(const char *program) {
	struct place *place;
	wl_list_for_each(place, &parts.places, link) {
		if (strcmp(place->program, program) == 0) {
			return place;
		}
	}
	return NULL;
}

static void forget(struct place *place) {
	wl_list_remove(&place->link);
	free(place);
}

static void keep(const char *program, struct wlr_box box, bool maximized) {
	struct place *last = find(program), *place = calloc(1, sizeof(*place));
	if (place == NULL) {
		return;
	}
	*place = (struct place){.box = box, .maximized = maximized};
	snprintf(place->program, sizeof(place->program), "%s", program);
	if (last != NULL) {
		forget(last);
	} else if (wl_list_length(&parts.places) == MOST) {
		forget(wl_container_of(parts.places.prev, last, link));
	}
	wl_list_insert(&parts.places, &place->link);
}

// The file

static bool find_file(char path[PATH_MAX]) {
	const char *state = getenv("XDG_STATE_HOME"), *home = getenv("HOME");
	const int length = state != NULL && state[0] == '/' ? snprintf(path, PATH_MAX, "%s/luminus/windows", state) :
		home != NULL ? snprintf(path, PATH_MAX, "%s/.local/state/luminus/windows", home) : 0;
	return length > 0 && length < PATH_MAX;
}

static bool is_right(const struct wlr_box *box) {
	return box->x > -FARTHEST && box->x < FARTHEST && box->y > -FARTHEST && box->y < FARTHEST && box->width > 0 &&
		box->width < FARTHEST && box->height > 0 && box->height < FARTHEST;
}

// "120 80 800 600 0 firefox". What is not like that is left out.
static void read_line(const char *line) {
	long numbers[5];
	char *rest;
	for (int at = 0; at < 5; at++) {
		numbers[at] = strtol(line, &rest, 10);
		if (rest == line || *rest != ' ' || labs(numbers[at]) > FARTHEST) {
			return;
		}
		line = rest + 1;
	}
	const struct wlr_box box = {(int)numbers[0], (int)numbers[1], (int)numbers[2], (int)numbers[3]};
	if (is_right(&box) && is_name(line)) {
		keep(line, box, numbers[4] != 0);
	}
}

static void read_file(void) {
	char path[PATH_MAX], line[LONGEST + 64];
	const int number = find_file(path) ? open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK) : -1;
	struct stat about;
	FILE *file = number >= 0 && fstat(number, &about) == 0 && S_ISREG(about.st_mode) ? fdopen(number, "r") : NULL;
	parts.read = true;
	if (file == NULL) {
		if (number >= 0) {
			close(number);
		}
		return;
	}
	for (int count = 0; count < MOST && fgets(line, sizeof(line), file) != NULL; count++) {
		char *end = strchr(line, '\n');
		if (end == NULL) {
			break; // Nobody has written this here.
		}
		*end = '\0';
		read_line(line);
	}
	fclose(file);
}

static void write_file(void) {
	char path[PATH_MAX], beside[PATH_MAX + 8];
	if (!parts.changed || !find_file(path)) {
		return;
	}
	parts.changed = false;
	for (char *slash = strchr(path + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
		*slash = '\0';
		mkdir(path, 0700);
		*slash = '/';
	}
	snprintf(beside, sizeof(beside), "%s.new", path);
	const int number = open(beside, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
	FILE *file = number >= 0 ? fdopen(number, "w") : NULL;
	bool good = file != NULL;
	if (good) {
		// The newest one comes last, as it is read.
		const struct place *place;
		wl_list_for_each_reverse(place, &parts.places, link) {
			const struct wlr_box *box = &place->box;
			fprintf(file, "%d %d %d %d %d %s\n", box->x, box->y, box->width, box->height, place->maximized, place->program);
		}
		good = ferror(file) == 0;
		good = fclose(file) == 0 && good && rename(beside, path) == 0;
	}
	if (!good) {
		wlr_log_errno(WLR_ERROR, "Cannot keep the places of the windows in %s", path);
	}
}

static int on_time(void *data) {
	write_file();
	return 0;
}

// The windows

static bool is_wanted(const struct window *window) {
	return settings()->remember && window->parent == NULL && window->space != NULL && is_name(window->kind->program(window));
}

static void remember(const struct window *window) {
	if (!is_wanted(window)) {
		return;
	}
	const struct wlr_box room = window->space->screen->free;
	struct wlr_box box = window_fills(window) || window->tile.on ? window->before : window->box;
	box.x -= room.x;
	box.y -= room.y;
	if (is_right(&box)) {
		keep(window->kind->program(window), box, window->maximized);
		parts.changed = true;
		wl_event_source_timer_update(parts.timer, SOON);
	}
}

static int between(int value, int least, int most) {
	value = most > 0 && value > most ? most : value;
	return value < least ? least : value;
}

static void put_back(struct window *window, const struct place *place) {
	const struct wlr_box room = window->space->screen->free;
	const struct limits limits = window->kind->limits(window);
	struct wlr_box box = place->box;
	// It may be a smaller screen than the last time.
	box.width = between(box.width < room.width ? box.width : room.width, limits.least_width, limits.most_width);
	box.height = between(box.height < room.height ? box.height : room.height, limits.least_height, limits.most_height);
	box.x += room.x;
	box.y += room.y;
	box = windows_reachable(window, box);
	if (!window->tile.on && !window_fills(window)) {
		window_move(window, box.x, box.y);
		window_place(window, box);
		if (place->maximized) {
			windows_maximize(window, true);
		}
	}
	if (window->tile.on || window_fills(window)) {
		window->before = box; // It goes there afterwards.
	}
}

// Two of the same program would lie on top of each other.
static bool is_alone(const struct window *window) {
	const struct window *other;
	const char *program = window->kind->program(window);
	wl_list_for_each(other, &parts.server->windows, link) {
		const char *its = other->kind->program(other);
		if (other != window && other->parent == NULL && its != NULL && strcmp(its, program) == 0) {
			return false;
		}
	}
	return true;
}

static void let_go(struct watched *watched) {
	wl_list_remove(&watched->hidden.link);
	wl_list_remove(&watched->link);
	free(watched);
}

static void on_hidden(struct wl_listener *listener, void *data) {
	struct watched *watched = wl_container_of(listener, watched, hidden);
	remember(watched->window);
	let_go(watched);
}

static void on_window_shown(struct wl_listener *listener, void *data) {
	struct window *window = data;
	struct watched *watched = calloc(1, sizeof(*watched));
	if (watched != NULL) {
		watched->window = window;
		watched->hidden.notify = on_hidden;
		wl_signal_add(&window->events.hidden, &watched->hidden);
		wl_list_insert(&parts.windows, &watched->link);
	}
	if (!is_wanted(window)) {
		return;
	}
	if (!parts.read) {
		read_file();
	}
	const struct place *place = find(window->kind->program(window));
	if (place != NULL && is_alone(window)) {
		put_back(window, place);
	}
}

void memory_start(struct server *server) {
	parts.server = server;
	wl_list_init(&parts.places);
	wl_list_init(&parts.windows);
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
	parts.window_shown.notify = on_window_shown;
	wl_signal_add(&server->events.window_shown, &parts.window_shown);
}

void memory_finish(struct server *server) {
	struct watched *watched, *next;
	struct place *place, *other;
	wl_list_for_each_safe(watched, next, &parts.windows, link) {
		remember(watched->window);
		let_go(watched);
	}
	write_file();
	wl_list_for_each_safe(place, other, &parts.places, link) {
		forget(place);
	}
	wl_list_remove(&parts.window_shown.link);
	wl_event_source_remove(parts.timer);
}
