// What a person can set with a number, a word or a yes. Keys and windows have files of their own.
#ifndef LUMINUS_SETTINGS_H
#define LUMINUS_SETTINGS_H

#include <stdbool.h>
#include <stdio.h>

#include "base/level.h"
#include "settings/values.h"

struct near;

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
