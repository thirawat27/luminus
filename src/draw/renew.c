#include "draw/renew.h"

#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "draw/effects.h"
#include "screen/screen.h"

enum {
	AGAIN = 500, // milliseconds, when the card is not ready yet
	MOST = 20, // tries
};

static struct {
	struct server *server;
	struct wl_listener lost;
	struct wl_event_source *timer;
	int tries;
} parts;

static void listen(void) {
	wl_signal_add(&parts.server->renderer->events.lost, &parts.lost);
}

static void draw_on(const struct wl_list *screens) {
	struct screen *screen;
	wl_list_for_each(screen, screens, link) {
		struct wlr_output *output = screen->output;
		if (!wlr_output_init_render(output, parts.server->allocator, parts.server->renderer)) {
			wlr_log(WLR_ERROR, "Cannot draw on the screen %s any more", output->name);
			continue;
		}
		pixman_region32_t all;
		pixman_region32_init_rect(&all, 0, 0, (unsigned)output->width, (unsigned)output->height);
		struct wlr_output_event_damage event = {.output = output, .damage = &all};
		wl_signal_emit_mutable(&output->events.damage, &event);
		pixman_region32_fini(&all);
	}
}

static bool renew(void) {
	struct server *server = parts.server;
	struct wlr_renderer *last = server->renderer, *next = effects_renderer(server->backend);
	struct wlr_allocator *last_allocator = server->allocator;
	struct wlr_allocator *allocator = next != NULL ? wlr_allocator_autocreate(server->backend, next) : NULL;
	if (allocator == NULL) {
		if (next != NULL) {
			wlr_renderer_destroy(next);
		}
		return false;
	}
	wl_list_remove(&parts.lost.link);
	server->renderer = next;
	server->allocator = allocator;
	listen();
	wlr_compositor_set_renderer(server->compositor, next);
	draw_on(&server->screens);
	draw_on(&server->screens_off);
	wl_signal_emit_mutable(&server->events.renewed, NULL);
	wlr_allocator_destroy(last_allocator);
	wlr_renderer_destroy(last);
	return true;
}

static int on_time(void *data) {
	if (renew()) {
		wlr_log(WLR_INFO, "The graphics card draws again");
		parts.tries = 0;
	} else if (++parts.tries < MOST) {
		wl_event_source_timer_update(parts.timer, AGAIN);
	} else {
		wlr_log(WLR_ERROR, "The graphics card does not draw any more. Save what you can, and begin a new session");
		parts.tries = 0;
	}
	return 0;
}

// Somebody is drawing right now, so not at once.
static void on_lost(struct wl_listener *listener, void *data) {
	if (parts.tries == 0) {
		wlr_log(WLR_ERROR, "The graphics card was reset");
		wl_event_source_timer_update(parts.timer, 1);
	}
}

void renew_start(struct server *server) {
	parts.server = server;
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
	parts.lost.notify = on_lost;
	listen();
}

void renew_finish(struct server *server) {
	wl_list_remove(&parts.lost.link);
	wl_event_source_remove(parts.timer);
}
