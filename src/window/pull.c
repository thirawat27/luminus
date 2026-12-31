#include "window/pull.h"

#include <stdbool.h>
#include <stdlib.h>
#include <wlr/util/edges.h>

#include "base/server.h"
#include "screen/screen.h"
#include "settings/settings.h"
#include "window/window.h"

// Where a box begins and ends, from the left to the right or from the top to the bottom.
struct span {
	int first, last;
};

static struct span span_of(struct wlr_box box, bool across) {
	return across ? (struct span){box.x, box.x + box.width} : (struct span){box.y, box.y + box.height};
}

// How far it is to the nearest edge, as long as that is near enough.
struct step {
	int by, length;
};

static void look(struct step *step, int from, int to) {
	if (abs(to - from) < step->length) {
		*step = (struct step){to - from, abs(to - from)};
	}
}

// The places are those of the action "go": windows keep the gap between them that they also have in halves.
static int find(const struct window *window, struct wlr_box box, struct wlr_box room, bool across, bool first,
		bool last) {
	const int gap = settings()->gap, strength = settings()->edge_pull, far = strength + gap;
	const struct span own = span_of(box, across), beside = span_of(box, !across), all = span_of(room, across);
	struct step step = {0, strength};
	if (first) {
		look(&step, own.first, all.first + gap);
	}
	if (last) {
		look(&step, own.last, all.last - gap);
	}
	const struct window *other;
	wl_list_for_each(other, &window->server->windows, link) {
		const struct wlr_box its = window_outside(other, other->box);
		const struct span span = span_of(its, across), its_beside = span_of(its, !across);
		if (other == window || !window_is_drawn(other) || its_beside.first >= beside.last + far ||
				its_beside.last + far <= beside.first) {
			continue;
		}
		if (first) {
			look(&step, own.first, span.last + gap);
			look(&step, own.first, span.first);
		}
		if (last) {
			look(&step, own.last, span.first - gap);
			look(&step, own.last, span.last);
		}
	}
	return step.by;
}

struct wlr_box pull_near(const struct window *window, struct wlr_box box, uint32_t edges, double x, double y) {
	const struct screen *screen = settings()->edge_pull > 0 ? screens_at(window->server, x, y) : NULL;
	if (screen == NULL) {
		return box;
	}
	const struct wlr_box all = window_outside(window, box);
	const bool whole = edges == 0;
	const bool left = (edges & WLR_EDGE_LEFT) != 0, right = (edges & WLR_EDGE_RIGHT) != 0;
	const bool top = (edges & WLR_EDGE_TOP) != 0, bottom = (edges & WLR_EDGE_BOTTOM) != 0;
	const int across = find(window, all, screen->free, true, whole || left, whole || right);
	const int down = find(window, all, screen->free, false, whole || top, whole || bottom);
	box.x += whole || left ? across : 0;
	box.y += whole || top ? down : 0;
	box.width += right ? across : left ? -across : 0;
	box.height += bottom ? down : top ? -down : 0;
	return box;
}
