#include "motion/events.h"

#include <stdio.h>
#include <strings.h>

#include "base/level.h"
#include "base/near.h"
#include "base/words.h"
#include "motion/pose.h"

enum {
	BOTH = FLOW_IN | FLOW_OUT,
	PLACES = LEVEL_SCREEN | LEVEL_SPACE,
};

static const struct event_row all[EVENTS] = {
	[EVENT_OPEN] = {"open", FLOW_IN, LEVELS_ALL, "pop, 160 ms, curve soft, from 94%", "A window opens"},
	[EVENT_CLOSE] = {"close", FLOW_OUT, LEVELS_ALL, "fade, 120 ms, curve calm", "A window closes"},
	[EVENT_MINIMIZE] = {"minimize", FLOW_OUT, LEVELS_ALL, "shrink, 260 ms, curve soft", "A window is put away"},
	[EVENT_RESTORE] = {"restore", FLOW_IN, LEVELS_ALL, "shrink, 240 ms, curve soft", "A window comes back from there"},
	[EVENT_MAXIMIZE] = {"maximize", FLOW_BETWEEN, LEVELS_ALL, "glide, 120 ms, curve calm", "A window fills the screen"},
	[EVENT_UNMAXIMIZE] = {"unmaximize", FLOW_BETWEEN, LEVELS_ALL, "glide, 120 ms, curve calm",
		"A window does not fill it any more"},
	[EVENT_FULLSCREEN] = {"fullscreen", FLOW_BETWEEN, LEVELS_ALL, "off, 160 ms, curve calm",
		"A window takes all of the screen, or ends to do so"},
	[EVENT_SNAP] = {"snap", FLOW_BETWEEN, LEVELS_ALL, "glide, 120 ms, curve calm",
		"A window goes to a half, a quarter or a region, or comes back from there"},
	[EVENT_MOVE] = {"move", FLOW_BETWEEN, LEVELS_ALL, "glide, 120 ms, curve calm",
		"A window goes somewhere else without the mouse, such as with a key or when others arrange themselves"},
	[EVENT_RESIZE] = {"resize", FLOW_BETWEEN, LEVELS_ALL, "glide, 120 ms, curve calm",
		"A window gets another size without the mouse"},
	[EVENT_WORKSPACE] = {"workspace", BOTH, PLACES, "slide, 200 ms, curve calm, way sideways",
		"A screen shows another workspace"},
	[EVENT_SWIPE] = {"swipe", FLOW_VALUE, LEVEL_SCREEN, "glide, 180 ms, curve calm",
		"Fingers on a touchpad let go of a workspace that they have moved, and it goes the rest of the way"},
	[EVENT_SPACE_MOVE] = {"space-move", FLOW_OUT, LEVELS_ALL, "fade, 120 ms, curve calm",
		"A window is sent to a workspace that is not seen"},
	[EVENT_FOCUS] = {"focus", FLOW_IN, LEVELS_ALL, "off, 120 ms, curve calm", "Another window is used"},
	[EVENT_DIALOG] = {"dialog", BOTH, LEVELS_ALL, "pop, 120 ms, curve soft, from 96%", "A dialog opens or closes"},
	[EVENT_MENU] = {"menu", BOTH, PLACES, "off, 90 ms, curve calm", "A menu opens or closes"},
	[EVENT_LAYER] = {"layer", BOTH, LEVEL_SCREEN, "off, 160 ms, curve soft",
		"A bar, a launcher or something like it comes or goes"},
	[EVENT_TAB] = {"tab", FLOW_OUT, LEVELS_ALL, "off, 120 ms, curve calm", "Another tab is shown, and this is the last one"},
	[EVENT_ROLL] = {"roll", BOTH, LEVELS_ALL, "off, 120 ms, curve calm", "A window is rolled up into its title, or down"},
	[EVENT_SHOW_DESKTOP] = {"show-desktop", BOTH, LEVELS_ALL, "fade, 140 ms, curve calm",
		"All windows are put away to show the desktop, or come back"},
	[EVENT_ZOOM] = {"zoom", FLOW_VALUE, LEVEL_SCREEN, "glide, 120 ms, curve calm",
		"The magnifier shows everything larger or smaller, by a step"},
	[EVENT_LOCK] = {"lock", BOTH, LEVEL_SCREEN, "off, 200 ms, curve calm",
		"The picture of the lock comes or goes. The windows are hidden and the keyboard is locked at once"},
};

const struct event_row *events_row(enum event event) {
	return &all[event];
}

enum event events_find(const char *name, char wrong[]) {
	struct near near = near_to(name);
	for (int event = 0; event < EVENTS; event++) {
		if (strcasecmp(all[event].name, name) == 0) {
			return (enum event)event;
		}
		near_try(&near, all[event].name);
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is no animation \"%.40s\". Perhaps it is \"%s\"", name, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "There is no animation \"%.40s\". \"luminus get animations\" has all of them", name);
	}
	return EVENTS;
}
