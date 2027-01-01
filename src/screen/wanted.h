// How a person wants the screens, from lines such as "screen eDP-1 = scale 1.5, place 0 0".
#ifndef LUMINUS_WANTED_H
#define LUMINUS_WANTED_H

#include <wlr/util/box.h>

struct settings;
struct setup;
struct wlr_output;

enum { PROFILE_PATH = 1024 };

void wanted_reset(void);
// `which` is the name of a socket such as HDMI-A-1, or what the screen says about itself, with * for any letters. What is
// wrong with it is in `wrong`, or it is empty.
void wanted_add(const char *which, const char *what, char wrong[]);
// Changes what the lines for this screen name, one line after the other. `name` is what the screen says about itself.
void wanted_apply(const struct wlr_output *output, const char *name, struct setup *setup);
// What is left of this part of the screen without the margins that somebody wants.
struct wlr_box wanted_room(const struct wlr_output *output, const char *name, struct wlr_box box);

// The file with the profile of its colors, or "" without one.
const char *wanted_profile(const struct wlr_output *output, const char *name);
// Changes the settings that the lines for this screen name.
void wanted_own(const struct wlr_output *output, const char *name, struct settings *settings);

#endif
