#include "screen/power.h"

#include <time.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "screen/screen.h"
#include "settings/deed.h"

enum {
	CALM = 500, // milliseconds, in which the key that switched the screens off goes up again
};

static bool asleep; // at least one screen
static int64_t since; // the milliseconds when the last one fell asleep

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

void power_set(struct screen *screen, bool on) {
	if (screen->output->enabled == on) {
		return;
	}
	struct setup setup = screen->setup;
	setup.on = on;
	if (!mode_set(screen->output, &setup)) {
		wlr_log(WLR_ERROR, "Cannot switch the screen %s %s", screen->output->name, on ? "on" : "off");
	} else if (!on) {
		asleep = true;
		since = now();
	}
}

static void set_all(struct server *server, bool on) {
	struct screen *screen;
	wl_list_for_each(screen, &server->screens, link) {
		power_set(screen, on);
	}
}

void power_change(struct server *server, uint32_t change) {
	bool any = false;
	const struct screen *screen;
	wl_list_for_each(screen, &server->screens, link) {
		any = any || screen->output->enabled;
	}
	set_all(server, change == CHANGE_ON || (change == CHANGE_OTHER && !any));
}

void power_wake(struct server *server) {
	// A program that has broken meanwhile would leave a person with black screens.
	if (asleep && now() - since > CALM) {
		asleep = false;
		set_all(server, true);
	}
}
