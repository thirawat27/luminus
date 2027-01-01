#include "screen/zoom.h"

#include <math.h>
#include <wlr/types/wlr_cursor.h>

#include "base/server.h"
#include "motion/drive.h"
#include "screen/lens.h"
#include "screen/screen.h"
#include "settings/own.h"
#include "settings/settings.h"

static const double largest = 16;

enum { FINE = 1000 }; // of its parts are 1, as only a whole number goes on its way

static struct {
	struct server *server;
	double times; // how much larger, or 1 while it is off
	double seen; // the same as it is seen now, on the way there
	double last; // before it was turned off
	struct drive drive;
} parts = {.times = 1, .seen = 1, .last = 2};

bool zoom_is_on(void) {
	return parts.times > 1 && !lens_is_broken();
}

static void on_show(struct drive *drive, const struct pose *pose) {
	parts.seen = fmax(1, fmin(largest, pose->parts[PART_X] / FINE));
	lens_show(parts.seen);
}

static void on_end(struct drive *drive) {
	parts.seen = parts.times;
	lens_show(parts.seen);
}

static const struct driver driver = {.show = on_show, .end = on_end};

static void go(void) {
	struct server *server = parts.server;
	struct screen *screen = lens_output() != NULL ? screens_of(server, lens_output()) :
		screens_at(server, server->cursor->x, server->cursor->y);
	const struct settings *its = settings_for(where_screen(screen));
	const struct manner *manner = &its->motions[EVENT_ZOOM];
	const struct drive last = parts.drive;
	const bool goes_on = drive_is_on(&parts.drive);
	const struct stage stage = {.flow = FLOW_BETWEEN, .here = {.x = (int)lround(parts.times * FINE)},
		.before = {.x = (int)lround(parts.seen * FINE)}};
	if (goes_on) {
		drive_leave(&parts.drive);
	}
	if (screen != NULL && settings_animate(its) && manner_moves(manner) && !server->locked) {
		drive_begin(&parts.drive, &driver, screen, manner, its->animation_speed, &stage, goes_on ? &last : NULL);
	} else {
		on_end(NULL);
	}
}

static void set(double times) {
	parts.times = times < 1 ? 1 : times > largest ? largest : times;
	parts.last = parts.times > 1 ? parts.times : parts.last;
	go();
}

void zoom_set(bool on) {
	set(on ? parts.last : 1);
}

void zoom_step(struct server *server, uint32_t back) {
	const double now = zoom_is_on() ? parts.times : 1, step = settings()->zoom_step / 100.0;
	const double times = back != 0 ? now / step : now * step;
	set(times < 1.01 ? 1 : times); // After as many steps back as there were steps nearer all is as usual.
}

void zoom_start(struct server *server) {
	parts.server = server;
}

void zoom_finish(struct server *server) {
	parts.times = parts.seen = 1;
}
