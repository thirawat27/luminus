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

// What something is about. Each can be NULL.
struct where {
	const struct window *window;
	const struct space *space;
	const struct screen *screen;
};

struct where where_window(const struct window *window);
struct where where_space(const struct space *space);
struct where where_screen(const struct screen *screen);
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
