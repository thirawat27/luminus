// What a person can set with a number, a word or a yes. Keys and windows have files of their own.
#ifndef LUMINUS_SETTINGS_H
#define LUMINUS_SETTINGS_H

#include <stdbool.h>
#include <stdio.h>

#include "base/level.h"
#include "motion/manner.h"

struct near;

enum focus {
	FOCUS_CLICK,
	FOCUS_POINTER, // the window below the pointer has the keyboard
};

enum trust {
	TRUST_CHOSEN, // the programs that the settings start as trusted ones
	TRUST_ALL, // that are not in a sandbox
};

enum session {
	SESSION_CONSOLE, // only when it was started from a console, and not in a window
	SESSION_YES,
	SESSION_NO,
};

enum blur {
	BLUR_AUTO, // not while pictures come too late because of it
	BLUR_YES,
	BLUR_NO,
};

enum tearing {
	TEARING_NO,
	TEARING_FULLSCREEN, // for a window that fills its screen and asks for it
};

enum title_text {
	TITLE_TEXT_NO,
	TITLE_TEXT_LEFT,
	TITLE_TEXT_MIDDLE,
};

enum menus {
	MENUS_OWN,
	MENUS_LAUNCHER, // shown as a list by a program such as fuzzel
};

enum x11 {
	X11_NEEDED, // Xwayland runs as long as there is a program that needs it
	X11_ALWAYS,
	X11_NO,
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

// How fast the pointer or the view goes for each speed of the hand.
struct curve {
	int count; // of points, or 0 when the device does it by itself
	double step; // from the speed of the hand for one point to that for the next. The first one is for 0
	double points[64];
};

// How a mouse or a touchpad feels. What a device cannot do is left out.
struct feel {
	int speed; // from -100 to 100
	bool even; // the same speed however fast the hand is
	struct curve curve, scroll_curve; // in the place of both
	int angle; // degrees to the right that the mouse lies turned in the hand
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

// What a title can have. The first ones have the numbers of luminus_frame_v1, and the others are only on titles of ours.
enum title_button {
	TITLE_NONE,
	TITLE_HIDE,
	TITLE_FILL,
	TITLE_CLOSE,
	TITLE_MENU,
	TITLE_ROLL,
	TITLE_EVERYWHERE,
	TITLE_ON_TOP,
	TITLE_BUTTONS,
};

// Those at one end of a title, from the left to the right.
struct title_end {
	int count;
	enum title_button buttons[TITLE_BUTTONS];
};

// The key that is held to drop a window into a region.
enum region_key {
	REGION_NONE,
	REGION_SHIFT,
	REGION_CTRL,
	REGION_ALT,
	REGION_SUPER,
};

enum {
	COLOR_SAME = 0x1000000, // as that of the window that is used
};

enum animations {
	ANIMATIONS_NO,
	ANIMATIONS_YES,
	ANIMATIONS_AUTO, // not while that is too much for the graphics card
};

struct settings {
	enum trust trust; // who may see the screen, type for a person and hear every key
	bool remember; // where the windows of each program were last
	bool notices; // of lines that are wrong, on the screen
	enum session session; // whether D-Bus and systemd hear of this display
	bool sharing; // programs may ask for the picture of a screen, through the desktop portal

	// Windows
	int workspaces; // of each screen at the beginning
	bool workspaces_around, workspaces_together;
	int gap; // around windows that share a screen
	int corners; // how round they are
	enum animations animations; // ask settings_animated()
	int animation_speed; // percent
	struct manner motions[EVENTS];
	bool choice_outline, choice_list; // while somebody chooses with Alt+Tab
	enum menus menus; // while no desktop shows them
	char *font; // of all letters
	int region_key; // enum region_key
	int edge_pull, edge_snap; // points
	int pull_off; // points that a window which fills something is pulled until it comes along
	int border_grip, border_corner; // points
	int double_click; // milliseconds
	int zoom_step; // percent
	int zoom_lens; // how wide it is, or 0 for the whole screen
	bool zoom_smooth;
	enum blur blur; // behind what asks for it
	bool shadows;
	int shadow_size; // points that it reaches beyond the window that is used
	unsigned shadow_color;
	bool titles; // as long as no program of a desktop draws them
	int title_height;
	enum title_text title_text; // the name of the window
	bool title_filled; // also windows that fill the screen have one
	struct title_end title_left, title_right;
	unsigned title_color, title_signs, line_color; // 0xrrggbb
	unsigned title_color_unused, title_signs_unused, line_color_unused; // the same, or COLOR_SAME
	int line_width;
	unsigned hint_color; // where a window that is moved would go
	enum focus focus;
	int raise; // milliseconds until a window that has the keyboard by the pointer alone comes to the front, or 0

	enum tearing tearing;
	enum x11 x11;

	// Keyboards
	bool usual_keys; // those of the lists in shortcut.c and trigger.c
	char *layouts, *variants, *layout_options; // as XKB names them, or empty for those of the system
	enum layout_for layout_for;
	int repeat_rate, repeat_delay;
	bool num_lock;
	bool keys_by_place; // on an English keyboard, and not by their letters
	bool programs_take_keys; // see claim.h

	// Mice and touchpads
	int mouse_speed, touchpad_speed; // from -100 to 100
	bool mouse_even, touchpad_even; // the same speed however fast the hand is
	bool mouse_natural, touchpad_natural; // what is below moves with the fingers
	bool mouse_left, touchpad_left; // for the left hand
	int mouse_scroll, touchpad_scroll; // percent
	bool middle_paste; // what was marked last
	bool middle; // both buttons at once are the middle one
	bool tap, tap_drag, still_while_typing;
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
// Whether anything may move by itself. The tests can do without, with LUMINUS_STILL=1.
bool settings_animated(void);
// The same with the settings that settings_for has found.
bool settings_animate(const struct settings *settings);
// It is too much for the graphics card, or not any more: see ease.h.
void settings_rest(bool too_much);

void settings_reset(void);
// False when there is no setting of this name. Otherwise `wrong` says what is wrong with the value, or is empty.
bool settings_set(const char *name, const char *value, char wrong[]);
// "animation open slide, way up", for something that has a value of its own at this level. False when it is no setting that
// can have one. A window, a workspace or a screen asks for what is right for it with settings_for in own.h.
bool settings_put(struct settings *settings, enum level level, const char *text, char wrong[]);
// Only what is behind "mouse " or "touchpad " in the names above, such as "speed -20", for one device.
bool settings_feel(struct feel *feel, const char *text, char wrong[]);
void settings_suggest_feel(struct near *near);
void settings_suggest(struct near *near);
// All of them as a file that somebody can read and change, with what they are without it.
void settings_print(FILE *file);

#endif
