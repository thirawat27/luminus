#include "motion/act.h"

#include <math.h>
#include <stdlib.h>
#include <wlr/types/wlr_cursor.h>

#include "base/server.h"
#include "motion/drive.h"
#include "screen/screen.h"
#include "settings/settings.h"

enum {
	FAR = 1 << 20, // points from where the screens begin: nobody sees what is as far or as large
	MANY = 4, // that go or come in the same way at once. More of them do it in a plainer one
};
static const double GOAL = 0.1; // how large something gets, as a part of itself, when there is no button for it

struct act {
	struct wl_list link;
	struct drive drive;
	struct subject subject;
	enum event event;
	struct server *server;
	struct copy *copy; // or NULL as long as it is the real one that is seen
	bool shifted; // the real one is not in its place
	bool goes; // for good: only the copy is left
};

static struct wl_list all = {&all, &all};

static struct act *act_of(const void *key) {
	struct act *act;
	wl_list_for_each(act, &all, link) {
		if (key != NULL && act->subject.key == key) {
			return act;
		}
	}
	return NULL;
}

static void shift(struct act *act, int x, int y) {
	if (act->subject.shift != NULL && !act->goes && (act->shifted || x != 0 || y != 0)) {
		act->shifted = x != 0 || y != 0;
		act->subject.shift(act->subject.data, x, y);
	}
}

static void on_end(struct drive *drive) {
	struct act *act = wl_container_of(drive, act, drive);
	wl_list_remove(&act->link);
	if (act->copy != NULL) {
		copy_destroy(act->copy);
	}
	shift(act, 0, 0);
	free(act);
}

// Only what is somewhere else, and looks as always, can be shown without a copy.
static bool is_only_elsewhere(const struct pose *pose, const struct pose *here) {
	for (int part = PART_WIDTH; part < PARTS; part++) {
		if (fabs(pose->parts[part] - here->parts[part]) > 0.001) {
			return false;
		}
	}
	return true;
}

static void look(struct act *act) {
	if (!act->goes) {
		copy_look(act->copy, act->subject.each, act->subject.data, act->subject.here);
	}
}

static void on_show(struct drive *drive, const struct pose *pose) {
	struct act *act = wl_container_of(drive, act, drive);
	const struct pose here = pose_here(&drive->stage);
	if (act->copy == NULL && act->subject.shift != NULL && is_only_elsewhere(pose, &here)) {
		shift(act, (int)lround(pose->parts[PART_X] - here.parts[PART_X]),
			(int)lround(pose->parts[PART_Y] - here.parts[PART_Y]));
		return;
	}
	if (act->copy == NULL) {
		shift(act, 0, 0);
		act->copy = act->subject.each != NULL ? copy_create(act->server, act->subject.depth) : NULL;
	}
	if (act->copy != NULL) {
		look(act);
		copy_show(act->copy, pose);
	}
}

static void on_land(struct drive *drive) {
	struct act *act = wl_container_of(drive, act, drive);
	if (act->subject.lands != NULL) {
		act->subject.lands(act->subject.data);
	}
}

static const struct driver driver = {.show = on_show, .end = on_end, .lands = on_land};

static int count(enum event event, enum flow flow) {
	const struct act *act;
	int found = 0;
	wl_list_for_each(act, &all, link) {
		found += act->event == event && act->drive.stage.flow == flow;
	}
	return found;
}

static struct stage stage_of(struct server *server, enum flow flow, const struct subject *subject) {
	const struct wlr_box screen = screens_box(server, subject->where.screen), *here = &subject->here;
	struct wlr_box goal = subject->goal;
	if (goal.width <= 0) {
		goal = (struct wlr_box){.width = (int)fmax(1, here->width * GOAL), .height = (int)fmax(1, here->height * GOAL)};
		goal.x = screen.x + (screen.width - goal.width) / 2;
		goal.y = screen.y + screen.height - goal.height / 2;
	}
	return (struct stage){.flow = flow, .here = *here, .before = subject->before, .goal = goal, .screen = screen,
		.pointer_x = server->cursor->x, .pointer_y = server->cursor->y, .corners = subject->corners,
		.across = subject->across, .down = subject->down};
}

static bool is_near(const struct wlr_box *box) {
	return box->width > 0 && box->width < FAR && box->height > 0 && box->height < FAR && box->x > -FAR && box->x < FAR &&
		box->y > -FAR && box->y < FAR;
}

static bool begin(struct server *server, enum event event, enum flow flow, const struct subject *subject, bool for_good) {
	struct act *last = act_of(subject->key);
	const bool goes_on = last != NULL;
	const struct settings *its = subject->where.screen != NULL ? settings_for(subject->where) : settings();
	struct manner manner = its->motions[event];
	const int speed = its->animation_speed;
	const bool may = settings_animate(its) && subject->where.screen != NULL && !server->ends &&
		(!server->locked || event == EVENT_LOCK) && manner_moves(&manner) &&
		is_near(&subject->here);
	struct act *next = may ? calloc(1, sizeof(*next)) : NULL;
	if (next == NULL) {
		act_end(subject->key);
		return false;
	}
	if (subject->plain || (flow != FLOW_BETWEEN && count(event, flow) >= MANY)) {
		manner_plain(event, &manner);
	}
	// The last one gives the real thing back first, so that this one can look at it.
	struct drive before = {0};
	if (goes_on) {
		before = last->drive;
		drive_end(&last->drive);
	}
	*next = (struct act){.subject = *subject, .event = event, .server = server};
	wl_list_insert(&all, &next->link);
	if (for_good) {
		next->copy = copy_create(server, subject->depth);
		if (next->copy != NULL) {
			copy_look(next->copy, subject->each, subject->data, subject->here);
			copy_keep(next->copy);
		}
		next->goes = true;
		if (next->copy == NULL || copy_is_empty(next->copy)) {
			on_end(&next->drive);
			return false;
		}
	}
	const struct stage stage = stage_of(server, flow, subject);
	drive_begin(&next->drive, &driver, (struct screen *)subject->where.screen, &manner, speed, &stage,
		goes_on ? &before : NULL);
	return true;
}

bool act(struct server *server, enum event event, enum flow flow, const struct subject *subject) {
	return begin(server, event, flow, subject, flow == FLOW_OUT);
}

bool act_preview(struct server *server, enum event event, enum flow flow, const struct subject *subject) {
	return begin(server, event, flow, subject, false);
}

void act_end(const void *key) {
	struct act *act = act_of(key);
	if (act != NULL) {
		drive_end(&act->drive);
	}
}

void act_follow(const void *key, struct wlr_box here) {
	struct act *act = act_of(key);
	if (act == NULL || act->goes || wlr_box_equal(&act->subject.here, &here)) {
		return;
	}
	if (act->drive.stage.flow == FLOW_BETWEEN) {
		drive_end(&act->drive); // Somebody moves it.
		return;
	}
	act->subject.here = act->drive.stage.here = here;
}

void act_forget(const void *key) {
	struct act *act = act_of(key);
	if (act != NULL && act->goes) {
		act->subject.key = act->subject.data = NULL;
		act->subject.lands = NULL; // Only the copy gets there, and nobody is left to hear of it.
	} else {
		act_end(key);
	}
}

bool act_is_on(const void *key) {
	return act_of(key) != NULL;
}

void acts_stop(void) {
	drives_stop();
}
