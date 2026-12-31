// A title without a program that draws it: the buttons that the settings want at both ends, and the tabs of windows that
// share a place, with the names of the windows.
#ifndef LUMINUS_PLAIN_H
#define LUMINUS_PLAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "settings/settings.h"
#include "window/strip.h"

struct wlr_buffer;

// All that a picture depends on.
struct plain_look {
	int width, height; // of the title
	double scale;
	uint32_t signs; // the color of the buttons, 0xrrggbb
	bool dim; // they are a little weaker
	bool calls;
	struct title_end ends[2]; // the buttons at the left and at the right end
	uint32_t lit; // a bit for each of them that is on now, such as TITLE_FILL while the window fills the screen
	int tabs, own; // how many, and the number of its own from 0 on
	uint32_t calling; // a bit for each tab whose window calls
	int button, tab; // below the pointer: the number of the button, and that of the tab from 1 on
	bool down;
	const char *words; // the name of the window, or that of each tab, with \n between them
	enum title_text place; // of the name
	const char *font;
};

struct plain_picture {
	struct wlr_buffer *buffer; // NULL when there was no memory for it. Whoever gets it drops it.
	int left, name, right; // as in luminus_frame_v1
	struct strip_place buttons[TITLE_BUTTONS];
	int tab; // the width of each
};

// Whether they are the same, but for the words and their font.
bool plain_same(const struct plain_look *one, const struct plain_look *other);
struct plain_picture plain_draw(const struct plain_look *look);

#endif
