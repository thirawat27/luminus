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

struct settings {
	enum trust trust; // who may see the screen, type for a person and hear every key
	bool sharing; // programs may ask for the picture of a screen, through the desktop portal

	// Windows
	int workspaces; // of each screen at the beginning
	int gap; // around windows that share a screen
	int corners; // how round they are
	bool animations; // ask settings_animated()
	bool choice_outline; // while somebody chooses with Alt+Tab
	int region_key; // enum region_key
	int edge_pull, edge_snap; // points
	int pull_off; // points that a window which fills something is pulled until it comes along
	int border_grip, border_corner; // points
	int double_click; // milliseconds
	bool shadows;
	int shadow_size; // points that it reaches beyond the window that is used
	unsigned shadow_color;
	bool titles; // as long as no program of a desktop draws them
	int title_height;
	bool title_filled; // also windows that fill the screen have one
	struct title_end title_left, title_right;
	unsigned title_color, title_signs, line_color; // 0xrrggbb
	unsigned title_color_unused, title_signs_unused, line_color_unused; // the same, or COLOR_SAME
	int line_width;
	enum focus focus;
	int raise; // milliseconds until a window that has the keyboard by the pointer alone comes to the front, or 0

	// Keyboards
	bool usual_keys; // those of the lists in shortcut.c and trigger.c
	char *layouts, *variants, *layout_options; // as XKB names them, or empty for those of the system
	int repeat_rate, repeat_delay;
	bool num_lock;

	// Mice and touchpads
	int mouse_speed, touchpad_speed; // from -100 to 100
	bool mouse_even, touchpad_even; // the same speed however fast the hand is
	bool mouse_natural, touchpad_natural; // what is below moves with the fingers
	bool mouse_left, touchpad_left; // for the left hand
	int mouse_scroll, touchpad_scroll; // percent
	bool middle; // both buttons at once are the middle one
	bool tap, tap_drag, still_while_typing;
	char *cursor_theme;
	int cursor_size;
	int corner_delay; // milliseconds that the pointer has to rest there
};

// Those that are valid now. They stay in the same place.
const struct settings *settings(void);
// Whether anything may move by itself. The tests can do without, with LUMINUS_STILL=1.
bool settings_animated(void);

void settings_reset(void);
// False when there is no setting of this name. Otherwise `wrong` says what is wrong with the value, or is empty.
bool settings_set(const char *name, const char *value, char wrong[]);
void settings_suggest(struct near *near);
// All of them as a file that somebody can read and change, with what they are without it.
void settings_print(FILE *file);

#endif
