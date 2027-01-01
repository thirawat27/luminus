#include "motion/drive.h"

#include <math.h>
#include <time.h>
#include <wlr/types/wlr_output.h>

#include "base/hear.h"
#include "base/server.h"
#include "screen/screen.h"

enum { PATIENCE = 500 }; // milliseconds after which something ends of which no picture is shown
static const double LANDS = 0.93; // of its time
static const double SOON = 0.01; // of its time, after which it is seen how fast something begins

static struct {
	struct server *server;
	struct wl_list all;
	struct wl_event_source *timer;
	struct wl_listener screen_draws;
	struct wl_listener screen_gone;
	struct wl_listener screens_change;
	struct wl_listener lock_change;
	struct wl_listener settings_change;
} parts = {.all = {&parts.all, &parts.all}};

static double now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (double)time.tv_sec * 1000 + (double)time.tv_nsec / 1000000;
}

bool drive_is_on(const struct drive *drive) {
	return drive->driver != NULL;
}

bool drives_any(void) {
	return !wl_list_empty(&parts.all);
}

void drive_leave(struct drive *drive) {
	if (drive->driver == NULL) {
		return;
	}
	wl_list_remove(&drive->link);
	drive->driver = NULL;
	if (!drives_any()) {
		wl_event_source_timer_update(parts.timer, 0);
	}
}

void drive_end(struct drive *drive) {
	const struct driver *driver = drive->driver;
	if (driver != NULL) {
		drive_leave(drive);
		driver->end(drive);
	}
}

// The end of one may end others as well, so this begins again after each.
static void end_those(bool (*is_meant)(const struct drive *drive, const void *about), const void *about) {
	struct drive *drive;
	bool any = true;
	while (any) {
		any = false;
		wl_list_for_each(drive, &parts.all, link) {
			if (is_meant(drive, about)) {
				drive_end(drive);
				any = true;
				break;
			}
		}
	}
}

static bool is_any(const struct drive *drive, const void *about) {
	return true;
}

void drives_stop(void) {
	end_those(is_any, NULL);
}

static void show(struct drive *drive, double at, double time) {
	struct pose pose = manner_pose(&drive->manner, &drive->stage, &drive->course, time);
	// What is left of the place and the speed before: both are gone at the end, and so is their change.
	const double left = (1 - time) * (1 - time), stays = left * (1 + 2 * time), goes = left * time * drive->length;
	const double past = at - drive->seen_at;
	for (int part = 0; part < PARTS; part++) {
		pose.parts[part] += drive->more.parts[part] * stays + drive->more_speed.parts[part] * goes;
		if (past > 0 && time > 0) {
			drive->speed.parts[part] = (pose.parts[part] - drive->seen.parts[part]) / past;
		}
	}
	drive->seen = pose;
	drive->seen_at = at;
	drive->driver->show(drive, &pose);
}

static void step(struct drive *drive, double at) {
	if (drive->since < 0) {
		drive->since = at; // However long it took until now, nothing of it is left out.
	}
	const double time = (at - drive->since) / drive->length;
	if (time >= LANDS && !drive->landed && drive->driver->lands != NULL) {
		drive->landed = true;
		drive->driver->lands(drive);
	}
	if (time >= 1) {
		drive_end(drive);
		return;
	}
	show(drive, at, fmax(0, time));
	wlr_output_schedule_frame(drive->screen->output);
}

static void on_screen_draws(struct wl_listener *listener, void *data) {
	const struct screen *screen = data;
	const double at = now();
	struct drive *drive, *next;
	// A step ends no other drive than its own.
	wl_list_for_each_safe(drive, next, &parts.all, link) {
		if (drive->screen == screen) {
			step(drive, at);
		}
	}
}

// A screen that sleeps, or a window of another desktop that nobody sees, shows no pictures.
static bool is_overdue(const struct drive *drive, const void *about) {
	return drive->due <= *(const double *)about;
}

static void wait(void) {
	const struct drive *drive;
	double first = 0;
	wl_list_for_each(drive, &parts.all, link) {
		first = first == 0 || drive->due < first ? drive->due : first;
	}
	wl_event_source_timer_update(parts.timer, first == 0 ? 0 : (int)fmax(1, ceil(first - now())));
}

static int on_time(void *data) {
	const double at = now();
	end_those(is_overdue, &at);
	wait();
	return 0;
}

void drive_begin(struct drive *drive, const struct driver *driver, struct screen *screen, const struct manner *manner,
		int speed, const struct stage *stage, const struct drive *last) {
	char wrong[256];
	const double at = now();
	const struct pose seen = last != NULL ? last->seen : (struct pose){0};
	const struct pose seen_speed = last != NULL ? last->speed : (struct pose){0};
	*drive = (struct drive){.driver = driver, .screen = screen, .manner = *manner, .stage = *stage, .since = -1,
		.length = fmax(1, manner->length * 100.0 / speed)};
	courses_find(manner->course, &drive->course, wrong);
	drive->due = at + drive->length + PATIENCE;
	drive->seen = manner_pose(manner, stage, &drive->course, 0);
	if (last != NULL) {
		const struct pose soon = manner_pose(manner, stage, &drive->course, SOON);
		for (int part = 0; part < PARTS; part++) {
			const double own = (soon.parts[part] - drive->seen.parts[part]) / (SOON * drive->length);
			drive->more.parts[part] = seen.parts[part] - drive->seen.parts[part];
			drive->more_speed.parts[part] = seen_speed.parts[part] - own;
		}
		drive->speed = seen_speed;
	}
	wl_list_insert(&parts.all, &drive->link);
	show(drive, at, 0);
	wlr_output_schedule_frame(screen->output);
	wait();
}

// Nobody is to see a picture of what was before.
static void on_change(struct wl_listener *listener, void *data) {
	drives_stop();
}

void drives_start(struct server *server) {
	parts.server = server;
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
	hear(&server->events.screen_draws, &parts.screen_draws, on_screen_draws);
	hear(&server->events.screen_gone, &parts.screen_gone, on_change);
	hear(&server->events.screens_change, &parts.screens_change, on_change);
	hear(&server->events.lock_change, &parts.lock_change, on_change);
	hear(&server->events.settings_change, &parts.settings_change, on_change);
}

void drives_finish(struct server *server) {
	drives_stop();
	wl_event_source_remove(parts.timer);
	wl_list_remove(&parts.screen_draws.link);
	wl_list_remove(&parts.screen_gone.link);
	wl_list_remove(&parts.screens_change.link);
	wl_list_remove(&parts.lock_change.link);
	wl_list_remove(&parts.settings_change.link);
}
