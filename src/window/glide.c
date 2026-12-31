#include "window/glide.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#include "base/server.h"
#include "settings/settings.h"
#include "window/window.h"

enum {
	LENGTH = 120, // milliseconds
	STEP = 8, // between two pictures of it
	PATIENCE = 500, // in which the program has to show its new size
};

struct glide {
	struct wl_list link; // all
	struct window *window;
	struct wlr_box before, goal;
	double from_x, from_y; // from the new place to where it was seen before
	bool goes; // it has its new place
	int64_t since;
	struct wl_listener placed;
	struct wl_listener hidden;
};

static struct wl_list all = {&all, &all};
static struct wl_event_source *timer;

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

static void show(struct glide *glide, double part) {
	glide->window->off_x = (int)lround(glide->from_x * part);
	glide->window->off_y = (int)lround(glide->from_y * part);
	window_slide(glide->window);
}

static void end(struct glide *glide) {
	show(glide, 0);
	wl_list_remove(&glide->placed.link);
	wl_list_remove(&glide->hidden.link);
	wl_list_remove(&glide->link);
	free(glide);
}

void glides_stop(void) {
	struct glide *glide, *next;
	wl_list_for_each_safe(glide, next, &all, link) {
		end(glide);
	}
}

static int on_step(void *data) {
	struct glide *glide, *next;
	wl_list_for_each_safe(glide, next, &all, link) {
		const double past = (double)(now() - glide->since), left = 1 - past / LENGTH;
		if (glide->goes ? left <= 0 : past > PATIENCE) {
			end(glide);
		} else if (glide->goes) {
			show(glide, left * left * left); // It gets slower towards the end.
		}
	}
	wl_event_source_timer_update(timer, wl_list_empty(&all) ? 0 : STEP);
	return 0;
}

static void on_placed(struct wl_listener *listener, void *data) {
	struct glide *glide = wl_container_of(listener, glide, placed);
	const struct wlr_box *box = &glide->window->box, *before = &glide->before;
	if (glide->goes) {
		if (!wlr_box_equal(box, &glide->goal)) {
			end(glide); // Somebody moves it.
		}
	} else if (!wlr_box_equal(box, before)) {
		// It has another size at once, so it is the middle that moves.
		glide->goal = *box;
		glide->goes = true;
		glide->since = now();
		glide->from_x += before->x + before->width / 2.0 - box->x - box->width / 2.0;
		glide->from_y += before->y + before->height / 2.0 - box->y - box->height / 2.0;
		show(glide, 1);
		wl_event_source_timer_update(timer, STEP);
	}
}

static void on_hidden(struct wl_listener *listener, void *data) {
	struct glide *glide = wl_container_of(listener, glide, hidden);
	end(glide);
}

void glide_begin(struct window *window) {
	const double from_x = window->off_x, from_y = window->off_y;
	struct glide *glide, *next;
	wl_list_for_each_safe(glide, next, &all, link) {
		if (glide->window == window) {
			end(glide);
		}
	}
	if (!settings_animated() || !window->seen || !window_is_drawn(window) || window->fullscreen || window->carried ||
			window->resized || window->server->locked || (glide = calloc(1, sizeof(*glide))) == NULL) {
		return;
	}
	// One that is still on its way goes on from where it is seen.
	*glide = (struct glide){.window = window, .before = window->box, .from_x = from_x, .from_y = from_y, .since = now()};
	glide->placed.notify = on_placed;
	wl_signal_add(&window->events.placed, &glide->placed);
	glide->hidden.notify = on_hidden;
	wl_signal_add(&window->events.hidden, &glide->hidden);
	wl_list_insert(&all, &glide->link);
	wl_event_source_timer_update(timer, STEP);
}

void glides_start(struct server *server) {
	timer = wl_event_loop_add_timer(server->loop, on_step, NULL);
}

void glides_finish(struct server *server) {
	glides_stop();
	wl_event_source_remove(timer);
}
