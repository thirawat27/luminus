// What else than a key can ask for something: a button of a mouse, fingers on a touchpad, a corner of the screen, and a
// finger that comes from an edge of a touchscreen.
#ifndef LUMINUS_TRIGGER_H
#define LUMINUS_TRIGGER_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

struct server;
struct window;

enum trigger_kind {
	TRIGGER_MOUSE,
	TRIGGER_SWIPE,
	TRIGGER_PINCH,
	TRIGGER_CORNER,
	TRIGGER_TOUCH,
};

// Each in the order of its words in trigger.c.
enum { MOUSE_LEFT, MOUSE_MIDDLE, MOUSE_RIGHT, MOUSE_BACK, MOUSE_FORWARD, MOUSE_UP, MOUSE_DOWN, MOUSE_TO_LEFT,
	MOUSE_TO_RIGHT, MOUSE_TWICE_LEFT, MOUSE_TWICE_MIDDLE, MOUSE_TWICE_RIGHT };
enum { SWIPE_LEFT, SWIPE_RIGHT, SWIPE_UP, SWIPE_DOWN };
enum { PINCH_IN, PINCH_OUT };
enum { CORNER_TOP_LEFT, CORNER_TOP_RIGHT, CORNER_BOTTOM_LEFT, CORNER_BOTTOM_RIGHT };
enum { TOUCH_LEFT, TOUCH_RIGHT, TOUCH_TOP, TOUCH_BOTTOM };

// Where a mouse is.
enum trigger_place {
	PLACE_ANY,
	PLACE_TITLE, // of a window, when it is ours
	PLACE_BORDER,
	PLACE_DESKTOP, // where there is no window and no other program
};

struct trigger {
	enum trigger_kind kind;
	int which; // of those above
	uint32_t modifiers; // of a mouse: enum wlr_keyboard_modifier
	int fingers; // of a swipe or a pinch
	enum trigger_place place; // of a mouse
	// Of a line: it also counts while a program has all keys. To find one: only such a line counts.
	bool always;
};

// Back to the usual ones.
void triggers_reset(void);
void triggers_finish(void);
// Such as "swipe 3 left" with "workspace next". "none" gives it back to the programs. False when the text begins with
// none of these kinds. Otherwise `wrong` says what is wrong, or is empty.
bool trigger_set(const char *text, const char *orders, char wrong[]);
// Those that nobody has written down go.
void triggers_drop_usual(void);
// The usual ones, as lines that somebody can change.
void triggers_print(FILE *file);

bool trigger_is_set(struct trigger trigger);
// Whether so many fingers mean something in any direction.
bool triggers_want(enum trigger_kind kind, int fingers);
// 1 when it only goes to the next workspace, -1 when to the one before, and otherwise 0.
int trigger_way(struct trigger trigger);
// Does it. False when there is nothing to do.
bool trigger_do(struct server *server, struct trigger trigger);
// The same for this window, which need not be the one that is used. With NULL it is that one.
bool trigger_do_with(struct server *server, struct trigger trigger, struct window *window);
// The same for a button that is held on this window, which is used now, or with NULL beside all of them.
bool trigger_hold(struct server *server, struct trigger trigger, struct window *window);

#endif
