// What is on its way. It goes with the pictures of its screen, by the time that has passed and not by their number. While
// nothing moves nothing is done here.
#ifndef LUMINUS_DRIVE_H
#define LUMINUS_DRIVE_H

#include <stdbool.h>
#include <stdint.h>
#include <wayland-server-core.h>

#include "motion/manner.h"

struct drive;
struct screen;
struct server;

struct driver {
	// Show it so. This is asked right before a picture of the screen, or when it begins.
	void (*show)(struct drive *drive, const struct pose *pose);
	// It is there, or it was stopped on its way: both look the same. It is not on its way any more, and may be freed.
	void (*end)(struct drive *drive);
	// It has come so far that it touches what is at its end, or NULL.
	void (*lands)(struct drive *drive);
};

// This belongs to whoever begins it. Nothing in it is changed from outside.
struct drive {
	struct wl_list link;
	const struct driver *driver;
	struct screen *screen;
	struct manner manner;
	struct course course;
	struct stage stage;
	double length; // milliseconds
	double since; // or less than 0 until the first picture
	double due; // when it ends, also when no picture is ever shown
	double seen_at;
	bool landed;
	struct pose seen; // last
	struct pose speed; // how much of it in a millisecond
	// What was seen before it began. It is added to its own way, and gets less and less.
	struct pose more, more_speed;
};

void drives_start(struct server *server);
void drives_finish(struct server *server);

// `speed` is in percent. From `last`, which is a drive that something else has begun before for the same thing, it goes on
// where that is seen, and as fast. It may be NULL.
void drive_begin(struct drive *drive, const struct driver *driver, struct screen *screen, const struct manner *manner,
	int speed, const struct stage *stage, const struct drive *last);
// At once.
void drive_end(struct drive *drive);
// The same without its `end`, for who begins it anew.
void drive_leave(struct drive *drive);
// The end of everything that moves.
void drives_stop(void);
bool drives_any(void);
bool drive_is_on(const struct drive *drive);

#endif
