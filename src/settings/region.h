// Parts of the screen that have a name: "region wide = 0% 0% 67% 100%". Windows fill them as they fill a half.
#ifndef LUMINUS_REGION_H
#define LUMINUS_REGION_H

#include <stdbool.h>
#include <stdint.h>
#include <wlr/util/box.h>

// The message says what is wrong, and stays empty when nothing is. It has room for WORDS_MESSAGE.
void region_add(const char *name, const char *place, char wrong[]);
// Before the settings are read again. A region that comes back is still the same one.
void regions_reset(void);
void regions_finish(void);

// A region is told by a number that no half, quarter or enum wlr_edges has. 0 is none of this name.
uint32_t region_named(const char *name);
bool region_is(uint32_t side);
// The smallest one here, or 0.
uint32_t region_at(struct wlr_box free, double x, double y);
// Where it is on a screen with this free room. There is none when its line has gone.
bool region_box(uint32_t side, struct wlr_box free, struct wlr_box *box);
// For a name that no region has.
void region_complain(const char *name, char wrong[]);

#endif
