// What can happen that is seen as a motion. A new one is one line in the table of events.c, and a call where it happens.
#ifndef LUMINUS_EVENTS_H
#define LUMINUS_EVENTS_H

enum event {
	EVENT_OPEN,
	EVENT_CLOSE,
	EVENT_MINIMIZE,
	EVENT_RESTORE,
	EVENT_MAXIMIZE,
	EVENT_UNMAXIMIZE,
	EVENT_FULLSCREEN,
	EVENT_SNAP,
	EVENT_MOVE,
	EVENT_RESIZE,
	EVENT_WORKSPACE,
	EVENT_SWIPE,
	EVENT_SPACE_MOVE,
	EVENT_FOCUS,
	EVENT_DIALOG,
	EVENT_MENU,
	EVENT_LAYER,
	EVENT_TAB,
	EVENT_ROLL,
	EVENT_SHOW_DESKTOP,
	EVENT_ZOOM,
	EVENT_LOCK,
	EVENTS,
};

struct event_row {
	const char *name;
	unsigned flows; // enum flow: what a motion for it has to be able to do
	unsigned levels; // enum level: where somebody can say something of its own for it
	const char *usual; // as a person writes it, with a time and a curve
	const char *help;
};

const struct event_row *events_row(enum event event);
// EVENTS when there is none, and `wrong` says so.
enum event events_find(const char *name, char wrong[]);

#endif
