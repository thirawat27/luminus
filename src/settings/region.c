#include "settings/region.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/words.h"
#include "settings/length.h"
#include "settings/settings.h"

enum {
	MOST = 100,
	SHIFT = 4, // The numbers below belong to enum wlr_edges.
	LEAST = 20, // points that one is wide and high at least
};

struct region {
	char *name;
	bool there; // its line is in the settings
	struct length left, top, width, height;
};

static struct region all[MOST];
static int count;

static struct region *find(const char *name) {
	for (int at = 0; at < count; at++) {
		if (strcasecmp(all[at].name, name) == 0) {
			return &all[at];
		}
	}
	return NULL;
}

// A new one, or in the place of one that has gone when there are too many.
static struct region *find_room(const char *name) {
	struct region *region = find(name);
	if (region != NULL) {
		return region;
	}
	region = count < MOST ? &all[count] : NULL;
	for (int at = 0; region == NULL && at < count; at++) {
		region = all[at].there ? NULL : &all[at];
	}
	char *copy = region != NULL ? strdup(name) : NULL;
	if (copy == NULL) {
		return NULL;
	}
	count += region == &all[count] ? 1 : 0;
	free(region->name);
	*region = (struct region){.name = copy};
	return region;
}

static bool is_part(struct length begin, struct length size) {
	const bool beyond = begin.percent && size.percent && begin.value + size.value > 100;
	return begin.value >= 0 && !(begin.percent && begin.value >= 100) && size.value > 0 &&
		!(size.percent && size.value > 100) && !beyond;
}

void region_add(const char *name, const char *place, char wrong[]) {
	struct length read[4];
	int found = 0;
	const char *rest = place;
	while (found < 4 && (rest = length_read(rest, &read[found])) != NULL && (*rest == ' ' || *rest == '\0')) {
		found++;
		if (*rest == '\0') {
			break;
		}
	}
	if (name[0] == '\0' || strpbrk(name, " ,") != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "A region needs a name of one word, such as \"region wide = 0%% 0%% 67%% 100%%\"");
	} else if (found != 4 || *rest != '\0') {
		snprintf(wrong, WORDS_MESSAGE, "\"region %.40s\" needs left, top, width and height, such as 0%% 0%% 67%% 100%%", name);
	} else if (!is_part(read[0], read[2]) || !is_part(read[1], read[3])) {
		snprintf(wrong, WORDS_MESSAGE, "\"region %.40s\" goes beyond the screen, or is empty", name);
	} else {
		struct region *region = find_room(name);
		if (region == NULL) {
			snprintf(wrong, WORDS_MESSAGE, "These are more than %d regions", MOST);
			return;
		}
		region->there = true;
		region->left = read[0];
		region->top = read[1];
		region->width = read[2];
		region->height = read[3];
	}
}

void regions_reset(void) {
	for (int at = 0; at < count; at++) {
		all[at].there = false;
	}
}

void regions_finish(void) {
	while (count > 0) {
		free(all[--count].name);
		all[count] = (struct region){0};
	}
}

uint32_t region_named(const char *name) {
	const struct region *region = find(name);
	return region != NULL && region->there ? (uint32_t)(region - all + 1) << SHIFT : 0;
}

bool region_is(uint32_t side) {
	return side >> SHIFT != 0;
}

// The gap is around and between them in the same way as with halves: a part of the room that has one gap less takes its
// own gap along on its left.
static void stretch(struct length begin, struct length size, int *at, int *length) {
	const int gap = settings()->gap, room = *length - gap, last = *length - gap;
	int from = gap + length_points(begin, room), till;
	if (size.percent) {
		// Both ends are counted from the same place, so that neighbors meet.
		till = begin.percent ? gap + (int)((begin.value + size.value) * room / 100) - gap :
			from + length_points(size, room) - gap;
	} else {
		till = from + (int)size.value;
	}
	till = till < last ? till : last;
	from = from < till - LEAST ? from : till - LEAST;
	*at += from;
	*length = till - from;
}

bool region_box(uint32_t side, struct wlr_box free, struct wlr_box *box) {
	const uint32_t number = side >> SHIFT;
	if (number == 0 || number > (uint32_t)count || !all[number - 1].there) {
		return false;
	}
	const struct region *region = &all[number - 1];
	*box = free;
	stretch(region->left, region->width, &box->x, &box->width);
	stretch(region->top, region->height, &box->y, &box->height);
	return true;
}

uint32_t region_at(struct wlr_box free, double x, double y) {
	uint32_t best = 0;
	long least = 0;
	for (int at = 0; at < count; at++) {
		const uint32_t side = (uint32_t)(at + 1) << SHIFT;
		struct wlr_box box;
		if (region_box(side, free, &box) && wlr_box_contains_point(&box, x, y)) {
			const long size = (long)box.width * box.height;
			if (best == 0 || size < least) {
				best = side;
				least = size;
			}
		}
	}
	return best;
}

void region_complain(const char *name, char wrong[]) {
	struct near near = near_to(name);
	for (int at = 0; at < count; at++) {
		if (all[at].there) {
			near_try(&near, all[at].name);
		}
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "There is no region \"%.40s\". Perhaps it is \"%s\"", name, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "There is no region \"%.40s\". A line \"region %.40s = 0%% 0%% 50%% 100%%\" makes one", name,
			name);
	}
}
