#include "window/slide.h"

#include <math.h>

#include "base/hear.h"
#include "base/server.h"
#include "draw/scene.h"
#include "motion/act.h"
#include "motion/drive.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/desk.h"
#include "window/window.h"

enum {
	ENOUGH = 120, // points of the fingers that mean another workspace
	WHOLE = 400, // that move by a whole screen
};
static const double RESISTANCE = 0.1; // at the end of the row

static struct {
	struct screen *screen; // NULL while nothing moves
	struct space *here; // the one that it shows
	struct space *beside; // another one that is seen as well, or NULL
	bool before, next; // where it may go
	bool still; // it does not follow, as there are screens beside it that would show a part of it
	bool goes; // it changes the workspace itself just now
	double across; // of the fingers
	double from; // where it was when the fingers left, as a part of the screen
	struct drive drive; // for the rest of the way

	struct space *comes; // that its screen is about to show, or NULL
	int way; // 1 when it comes from the left
	struct wl_listener space_comes;
	struct wl_listener spaces_change;
	struct wl_listener space_gone;
	struct wl_listener screens_change;
	struct wl_listener lock_change;
} slide;

static struct space *space_beside(bool next) {
	const struct wl_list *link = next ? slide.here->link.next : slide.here->link.prev;
	struct space *space = wl_container_of(link, space, link);
	return link != &slide.screen->spaces ? space : NULL;
}

static void put_all(struct server *server) {
	struct window *window;
	wl_list_for_each(window, &server->windows, link) {
		window_slide(window);
	}
}

// The windows of the workspace lie so many screens to the right of their places.
static void place(double part) {
	struct server *server = slide.screen->server;
	const int width = screens_box(server, slide.screen).width;
	struct space *beside = part != 0 ? space_beside(part < 0) : NULL;
	const bool other = beside != slide.beside;
	if (other && slide.beside != NULL) {
		slide.beside->passes = false;
		slide.beside->away = 0;
	}
	slide.beside = beside;
	slide.here->away = (int)lround(part * width);
	if (beside != NULL) {
		beside->passes = true;
		beside->away = slide.here->away + (part < 0 ? width : -width);
	}
	if (other) {
		desk_arrange(server);
	}
	put_all(server);
}

// Everything is where it belongs, at once.
static void stop(void) {
	if (slide.screen == NULL) {
		return;
	}
	struct server *server = slide.screen->server;
	if (drive_is_on(&slide.drive)) {
		drive_end(&slide.drive); // which asks for this again
		return;
	}
	const struct space *beside = slide.beside;
	place(0);
	slide.screen = NULL;
	struct window *window;
	wl_list_for_each(window, &server->windows, link) {
		if (beside != NULL && window->space == beside) {
			window_tell(window); // Nobody sees it any more.
		}
	}
}

static void on_show(struct drive *drive, const struct pose *pose) {
	place(pose->parts[PART_X] / drive->stage.screen.width);
}

static void on_end(struct drive *drive) {
	stop();
}

static const struct driver driver = {.show = on_show, .end = on_end};

static bool has_screens_beside(const struct screen *screen) {
	const struct wlr_box box = screens_box(screen->server, screen);
	const struct wlr_box around = {box.x - box.width, box.y, 3 * box.width, box.height};
	const struct screen *other;
	wl_list_for_each(other, &screen->server->screens, link) {
		const struct wlr_box its = screens_box(screen->server, other);
		struct wlr_box both;
		if (other != screen && wlr_box_intersection(&both, &around, &its)) {
			return true;
		}
	}
	return false;
}

void slide_begin(struct server *server, bool before, bool next) {
	stop();
	struct screen *screen = screens_used(server);
	if (screen == NULL) {
		return;
	}
	slide.screen = screen;
	slide.here = screen->space;
	slide.before = before;
	slide.next = next;
	slide.still = has_screens_beside(screen);
	slide.across = 0;
}

void slide_follow(double across) {
	if (slide.screen == NULL) {
		return;
	}
	const bool may = across < 0 ? slide.next : slide.before;
	slide.across = may ? across : 0;
	double part = fmax(-1, fmin(1, slide.across / WHOLE));
	if (space_beside(across < 0) == NULL) {
		part *= RESISTANCE;
	}
	if (!slide.still) {
		place(part);
	}
	slide.from = slide.still ? 0 : part;
}

void slide_let_go(bool cancelled) {
	if (slide.screen == NULL) {
		return;
	}
	const bool next = slide.across < 0;
	struct space *space = !cancelled && fabs(slide.across) >= ENOUGH ? space_beside(next) : NULL;
	if (space != NULL) {
		// It is used from now on, and what is left of the way is only to look at. The one before is on its other side.
		struct space *last = slide.here;
		last->passes = !slide.still;
		slide.goes = true;
		desk_show(space);
		slide.goes = false;
		space->passes = false;
		slide.here = space;
		slide.beside = slide.still ? NULL : last;
		slide.from += slide.still ? 0 : next ? 1 : -1;
	}
	const struct settings *its = settings_for(where_screen(slide.screen));
	const struct manner *manner = &its->motions[EVENT_SWIPE];
	if (slide.from == 0 || !settings_animate(its) || !manner_moves(manner)) {
		stop();
		return;
	}
	// What moves is a number: how many points it is away from its place.
	const struct wlr_box screen = screens_box(slide.screen->server, slide.screen);
	const struct stage stage = {.flow = FLOW_BETWEEN, .screen = screen, .before = {.x = (int)lround(slide.from * screen.width)}};
	drive_begin(&slide.drive, &driver, slide.screen, manner, its->animation_speed, &stage, NULL);
}

// Another workspace without fingers

static void each_window(void *data, void (*add)(struct copy *copy, struct wlr_scene_node *node), struct copy *copy) {
	const struct space *space = data;
	const struct server *server = space->screen->server;
	struct wlr_scene_node *node;
	// As they lie behind each other.
	for (int depth = DEPTH_WINDOWS_ON_BOTTOM; depth <= DEPTH_FULLSCREEN; depth++) {
		if (depth == DEPTH_TOP) {
			continue;
		}
		wl_list_for_each(node, &server->depths[depth]->children, link) {
			struct window *window = node->data != NULL && *(enum owner *)node->data == OWNER_WINDOW ? node->data : NULL;
			if (window != NULL && window->space == space && window->seen && window_is_drawn(window) &&
					!window_root(window)->everywhere && !window->carried) {
				add(copy, node);
			}
		}
	}
}

static void shift(void *data, int x, int y) {
	struct space *space = data;
	space->away = x;
	space->down = y;
	put_all(space->screen->server);
}

static struct subject subject_of(struct space *space, int way) {
	const struct wlr_box box = screens_box(space->screen->server, space->screen);
	return (struct subject){.key = space, .where = where_space(space), .depth = DEPTH_WINDOWS_ON_TOP, .here = box,
		.plain = has_screens_beside(space->screen), .across = way, .down = way, .each = each_window, .shift = shift,
		.data = space};
}

// To the left when the next one comes.
static int way_from(const struct space *from, const struct space *to) {
	return screens_number(to) > screens_number(from) ? -1 : 1;
}

static void go(struct space *space, int way, enum flow flow) {
	struct server *server = space->screen->server;
	const struct subject subject = subject_of(space, way);
	const struct window *window;
	wl_list_for_each(window, &server->windows, link) {
		if (window->space == space) {
			act_end(window); // They go together, and none on a way of its own.
		}
	}
	act(server, EVENT_WORKSPACE, flow, &subject);
}

static void on_space_comes(struct wl_listener *listener, void *data) {
	struct space *space = data, *last = space->screen->space;
	if (!slide.goes && last != NULL && last != space) {
		stop();
		slide.comes = space;
		slide.way = way_from(last, space);
		go(last, slide.way, FLOW_OUT);
	}
}

// Somebody else has changed something about it, such as with a key.
static void on_spaces_change(struct wl_listener *listener, void *data) {
	struct space *space = slide.comes;
	slide.comes = NULL;
	if (!slide.goes) {
		stop();
	}
	if (space != NULL) {
		go(space, slide.way, FLOW_IN);
	}
}

static void on_space_gone(struct wl_listener *listener, void *data) {
	slide.comes = NULL;
	act_end(data);
	stop();
}

static void on_change(struct wl_listener *listener, void *data) {
	stop();
}

void slides_start(struct server *server) {
	hear(&server->events.space_comes, &slide.space_comes, on_space_comes);
	hear(&server->events.spaces_change, &slide.spaces_change, on_spaces_change);
	hear(&server->events.space_gone, &slide.space_gone, on_space_gone);
	hear(&server->events.screens_change, &slide.screens_change, on_change);
	hear(&server->events.lock_change, &slide.lock_change, on_change);
}

void slides_finish(struct server *server) {
	stop();
	wl_list_remove(&slide.space_comes.link);
	wl_list_remove(&slide.spaces_change.link);
	wl_list_remove(&slide.space_gone.link);
	wl_list_remove(&slide.screens_change.link);
	wl_list_remove(&slide.lock_change.link);
}
