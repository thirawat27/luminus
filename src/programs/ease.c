#include "programs/ease.h"

#include <stdlib.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "base/hear.h"
#include "base/server.h"
#include "draw/background.h"
#include "programs/frames.h"
#include "screen/screen.h"
#include "settings/settings.h"

enum {
	TOO_MUCH = 30, // so many more late pictures than others in a row, which is half a second of a film
	ENOUGH = 30, // pictures without blur that say something
	FIRST_WAIT = 10, // seconds until it is tried again, and twice as many after each time that it was too much again
	LONGEST_WAIT = 640,
};

static struct {
	struct server *server;
	struct wl_event_source *timer;
	int wait; // seconds, for the next time
	unsigned pictures, heavy; // since blur was given up, and those of them that leave no room for it
	struct wl_listener screen_drawn;
	struct wl_listener settings_change;
} parts;

static void forget(void) {
	struct screen *screen;
	wl_list_for_each(screen, &parts.server->screens, link) {
		screen->strain = 0;
	}
	parts.pictures = parts.heavy = 0;
}

static void give_up(const struct screen *screen) {
	wlr_log(WLR_INFO, "The screen %s is too slow with blur, which is tried again in %d seconds", screen->output->name,
		parts.wait);
	background_set(false);
	forget();
	wl_event_source_timer_update(parts.timer, parts.wait * 1000);
	parts.wait = parts.wait * 2 < LONGEST_WAIT ? parts.wait * 2 : LONGEST_WAIT;
}

static int on_time(void *data) {
	const bool busy = parts.pictures >= ENOUGH && parts.heavy > parts.pictures / 2;
	forget();
	if (busy) {
		wl_event_source_timer_update(parts.timer, FIRST_WAIT * 1000);
	} else {
		background_set(true);
	}
	return 0;
}

static void on_screen_drawn(struct wl_listener *listener, void *data) {
	struct screen *screen = data;
	const struct meter *meter = &screen->meter;
	// The first one after a rest is slow with every card, for that has slept as well.
	if (settings()->blur != BLUR_AUTO || meter->rested) {
		return;
	}
	const float room = meter_room(screen->output);
	if (!background_is_on()) {
		parts.pictures++;
		parts.heavy += meter->last > room / 2;
		return;
	}
	const struct wlr_box box = screens_box(parts.server, screen);
	// What a game needs has nothing to do with the bar behind it.
	if (meter->direct || !background_is_seen(&box) || frames_filling(parts.server, screen) != NULL) {
		return;
	}
	if (meter->last > room) {
		if (++screen->strain >= TOO_MUCH) {
			give_up(screen);
		}
	} else if (screen->strain > 0) {
		screen->strain--;
	}
}

static void begin(void) {
	wl_event_source_timer_update(parts.timer, 0);
	parts.wait = FIRST_WAIT;
	forget();
	background_set(settings()->blur != BLUR_NO);
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	begin();
}

void ease_start(struct server *server) {
	parts.server = server;
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
	if (parts.timer == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	hear(&server->events.screen_drawn, &parts.screen_drawn, on_screen_drawn);
	hear(&server->events.settings_change, &parts.settings_change, on_settings_change);
	begin();
}

void ease_finish(struct server *server) {
	wl_list_remove(&parts.screen_drawn.link);
	wl_list_remove(&parts.settings_change.link);
	wl_event_source_remove(parts.timer);
}
