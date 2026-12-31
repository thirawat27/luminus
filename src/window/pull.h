// While the pointer moves a window or changes its size, the edges of the screen and of other windows draw it to them and
// hold it for a moment.
#ifndef LUMINUS_PULL_H
#define LUMINUS_PULL_H

#include <stdint.h>
#include <wlr/util/box.h>

struct window;

// Where the window goes that would be in this box now, with the pointer at x and y. Only these of its edges move, or
// with 0 the whole window. The box is that of the window, without its frame.
struct wlr_box pull_near(const struct window *window, struct wlr_box box, uint32_t edges, double x, double y);

#endif
