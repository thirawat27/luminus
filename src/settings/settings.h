// What a person can set with a number, a word or a yes. Keys and windows have files of their own.
#ifndef LUMINUS_SETTINGS_H
#define LUMINUS_SETTINGS_H

#include <stdbool.h>
#include <stdio.h>

struct near;

enum focus {
	FOCUS_CLICK,
	FOCUS_POINTER, // the window below the pointer has the keyboard
};

enum trust {
	TRUST_CHOSEN, // the programs that the settings start as trusted ones
	TRUST_ALL, // that are not in a sandbox
};

enum layout_for {
	LAYOUT_FOR_ALL,
	LAYOUT_FOR_WINDOW, // each one keeps its own
};

enum scroll_way {
	SCROLL_USUAL, // whatever the device does by itself
	SCROLL_FINGERS, // two of them
	SCROLL_EDGE,
	SCROLL_BUTTON, // that is held, while the hand moves
	SCROLL_NEVER,
};

enum scroll_button { SCROLL_BUTTON_USUAL, SCROLL_BUTTON_MIDDLE, SCROLL_BUTTON_RIGHT, SCROLL_BUTTON_BACK,
	SCROLL_BUTTON_FORWARD };

enum click_way {
	CLICK_USUAL,
	CLICK_AREAS, // below are the areas of the buttons
	CLICK_FINGERS, // two are the right button
};

enum tap_order {
	TAP_RIGHT_MIDDLE, // two fingers are the right button, and three the middle one
	TAP_MIDDLE_RIGHT,
};

enum drag_lock {
	DRAG_LOCK_NO,
	DRAG_LOCK_SHORT, // for a moment
	DRAG_LOCK_YES, // until the next tap
};

enum sticky {
	STICKY_NO,
	STICKY_SHIFT, // when somebody taps Shift five times
	STICKY_YES,
};

enum drag_fingers { DRAG_NO, DRAG_THREE, DRAG_FOUR };

enum rest {
	REST_NEVER,
	REST_ALWAYS, // it does nothing at all
	REST_MOUSE, // nor while there is a mouse
};

// How a mouse or a touchpad feels. What a device cannot do is left out.
struct feel {
	int speed; // from -100 to 100
	bool even; // the same speed however fast the hand is
	bool natural; // what is below moves with the fingers
	bool left; // for the left hand
	int scroll; // percent
	enum scroll_way scroll_way;
	enum scroll_button scroll_button;
	bool scroll_lock; // that button is pressed once in the place of being held
	bool middle; // both buttons at once are the middle one

	// Only of a touchpad
	enum click_way click;
	bool tap, tap_drag, still_while_typing;
	enum tap_order tap_order;
	enum drag_lock drag_lock;
	enum drag_fingers drag_fingers;
	enum rest rest;
};

struct settings {
	enum trust trust; // who may see the screen, type for a person and hear every key
	bool sharing; // programs may ask for the picture of a screen, through the desktop portal

	// Windows
	int workspaces; // of each screen at the beginning
	int gap; // around windows that share a screen
	int corners; // how round they are
	bool shadows;
	bool titles; // as long as no program of a desktop draws them
	int title_height;
	unsigned title_color, title_signs, line_color; // 0xrrggbb
	enum focus focus;
	int raise; // milliseconds until a window that has the keyboard by the pointer alone comes to the front, or 0

	// Keyboards
	bool usual_keys; // those of the lists in shortcut.c and trigger.c
	char *layouts, *variants, *layout_options; // as XKB names them, or empty for those of the system
	enum layout_for layout_for;
	int repeat_rate, repeat_delay;
	bool num_lock;
	bool keys_by_place; // on an English keyboard, and not by their letters
	bool programs_take_keys; // see claim.h

	// Mice and touchpads
	struct feel mouse, touchpad; // see gear.h for only one of them
	char *cursor_theme;
	// For hands that find a keyboard or a mouse hard
	enum sticky sticky_keys;
	int slow_keys, bounce_keys, rest_click; // milliseconds, or 0
	bool mouse_keys;
	int mouse_keys_speed; // points in a second

	int cursor_size;
	int cursor_hide; // seconds without a move until it is hidden, or 0
	bool cursor_hides_typing; // also as soon as somebody types
	int corner_delay; // milliseconds that the pointer has to rest there
};

// Those that are valid now. They stay in the same place.
const struct settings *settings(void);

void settings_reset(void);
// False when there is no setting of this name. Otherwise `wrong` says what is wrong with the value, or is empty.
bool settings_set(const char *name, const char *value, char wrong[]);
// Only what is behind "mouse " or "touchpad " in the names above, such as "speed -20", for one device.
bool settings_feel(struct feel *feel, const char *text, char wrong[]);
void settings_suggest_feel(struct near *near);
void settings_suggest(struct near *near);
// All of them as a file that somebody can read and change, with what they are without it.
void settings_print(FILE *file);

#endif
