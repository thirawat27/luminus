// Settings that count for less than everything: for one window, one workspace or one screen. Such a line has the name of a
// setting and its value behind the =, such as "window foot = animation open slide, way up".
#ifndef LUMINUS_OWN_H
#define LUMINUS_OWN_H

#include <stdbool.h>

#include "base/level.h"

struct own;
struct screen;
struct settings;
struct space;
struct window;
struct wlr_output;

// What something is about. Each can be NULL. Who knows such a thing makes one: where_window of window.h, and where_space and
// where_screen of screen.h.
struct where {
	const struct window *window;
	const struct space *space;
	const struct screen *screen;
	const struct wlr_output *output; // of the screen, and the name by which it is known again
	const char *name;
};

// Who reads the lines for a level puts what they say into the settings, for each of the things in `where` that it knows.
typedef void (*own_puts)(const struct where *where, struct settings *settings);
void own_from(enum level level, own_puts put);

// This is the one that everybody asks. What is said for the window counts more than what is said for its workspace, then
// comes its screen, then what is said for everything, and at last what is usual. It counts until the next one is asked.
const struct settings *settings_for(struct where where);

// Reads a part of a line, and as many of the next ones as belong to it: after "animation open slide" the part "way up".
// False when it is no setting, and then nothing was taken. NULL is an empty list.
bool own_take(struct own **own, enum level level, const char *part, char **rest, char wrong[]);
// Puts more behind it.
void own_join(struct own **own, struct own *more);
void own_put(const struct own *own, enum level level, struct settings *settings);
void own_drop(struct own **own);

#endif
