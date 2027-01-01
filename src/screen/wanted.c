#define _GNU_SOURCE
#include "screen/wanted.h"

#include <fnmatch.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_output.h>
#include <wlr/util/box.h>

#include "base/near.h"
#include "base/words.h"
#include "screen/mode.h"
#include "settings/own.h"

enum { LEAST = 100 }; // points of a screen that margins leave

struct wanted {
	struct wl_list link;
	char *which;
	// Only what the line names counts.
	bool names_on, names_scale, names_turn, names_adaptive, names_place, names_margin, names_hdr, names_profile;
	bool on, adaptive, adaptive_fullscreen, hdr;
	int width, height, refresh; // or 0
	float scale;
	enum wl_output_transform transform;
	int x, y;
	int margin[4]; // above, on the right, below and on the left, in points
	char profile[PROFILE_PATH]; // with its whole path, or empty
	struct own *own; // settings that are different on this screen
};

static struct wl_list all;

static void drop(struct wanted *wanted) {
	own_drop(&wanted->own);
	free(wanted->which);
	free(wanted);
}

void wanted_reset(void) {
	if (all.next == NULL) {
		wl_list_init(&all);
	}
	struct wanted *wanted, *next;
	wl_list_for_each_safe(wanted, next, &all, link) {
		wl_list_remove(&wanted->link);
		drop(wanted);
	}
}

// Reading

static bool read_size(struct wanted *wanted, const char *text) {
	char *end;
	const long width = strtol(text, &end, 10), height = *end == 'x' ? strtol(end + 1, &end, 10) : 0;
	if (*end != '\0' || width < 320 || height < 200 || width > 16384 || height > 16384) {
		return false;
	}
	wanted->width = (int)width;
	wanted->height = (int)height;
	return true;
}

static bool read_real(const char *text, double least, double most, double *value) {
	char *end;
	*value = strtod(text, &end);
	return end != text && *end == '\0' && *value >= least && *value <= most;
}

static bool read_rate(struct wanted *wanted, const char *text) {
	double rate;
	if (!read_real(text, 10, 1000, &rate)) {
		return false;
	}
	wanted->refresh = (int)lround(rate * 1000);
	return true;
}

static bool read_scale(struct wanted *wanted, const char *text) {
	double scale;
	if (!read_real(text, 0.5, 8, &scale)) {
		return false;
	}
	wanted->scale = (float)scale;
	return wanted->names_scale = true;
}

static bool read_turn(struct wanted *wanted, const char *text) {
	static const char *const ways[] = {"none", "left", "over", "right"}; // in the order of wl_output
	for (int way = 0; way < 4; way++) {
		if (strcasecmp(text, ways[way]) == 0) {
			wanted->transform = (enum wl_output_transform)way;
			return wanted->names_turn = true;
		}
	}
	return false;
}

static bool read_place(struct wanted *wanted, const char *text) {
	char *end;
	const long x = strtol(text, &end, 10), y = *end == ' ' ? strtol(end + 1, &end, 10) : 1 << 20;
	const long most = 1 << 16;
	if (end == text || *end != '\0' || labs(x) > most || labs(y) > most) {
		return false;
	}
	wanted->x = (int)x;
	wanted->y = (int)y;
	return wanted->names_place = true;
}

static bool read_adaptive(struct wanted *wanted, const char *text) {
	wanted->adaptive_fullscreen = strcasecmp(text, "fullscreen") == 0;
	return wanted->names_adaptive = wanted->adaptive_fullscreen || words_yes(text, &wanted->adaptive);
}

// One for all sides, or four as a clock goes from the top.
static bool read_margin(struct wanted *wanted, const char *text) {
	int count = 0;
	while (*text != '\0' && count < 4) {
		char *end;
		const long margin = strtol(text, &end, 10);
		if (end == text || (*end != '\0' && *end != ' ') || margin < 0 || margin > 4096) {
			return false;
		}
		wanted->margin[count++] = (int)margin;
		text = *end == ' ' ? end + 1 : end;
	}
	for (int side = 1; count == 1 && side < 4; side++) {
		wanted->margin[side] = wanted->margin[0];
	}
	return wanted->names_margin = *text == '\0' && (count == 1 || count == 4);
}

static bool read_hdr(struct wanted *wanted, const char *text) {
	return wanted->names_hdr = words_yes(text, &wanted->hdr);
}

static bool read_profile(struct wanted *wanted, const char *text) {
	const char *home = getenv("HOME");
	const bool at_home = strncmp(text, "~/", 2) == 0 && home != NULL;
	int length = 0;
	if (at_home || text[0] == '/') {
		length = snprintf(wanted->profile, PROFILE_PATH, "%s%s", at_home ? home : "", text + at_home);
	}
	return wanted->names_profile = (length > 0 && length < PROFILE_PATH) || strcasecmp(text, "none") == 0;
}

static const struct word {
	const char *name;
	bool (*read)(struct wanted *wanted, const char *text);
	const char *like;
} words[] = {
	{"size", read_size, "1920x1080"},
	{"rate", read_rate, "144"},
	{"scale", read_scale, "1.5"},
	{"turn", read_turn, "left, right, over or none"},
	{"place", read_place, "1920 0"},
	{"adaptive", read_adaptive, "on, off or fullscreen"},
	{"margin", read_margin, "20, or 0 0 40 0 for above, right, below and left"},
	{"hdr", read_hdr, "on or off"},
	{"profile", read_profile, "~/.config/luminus/screen.icc, or none"},
};

enum { WORDS = sizeof(words) / sizeof(words[0]) };

static void read_word(struct wanted *wanted, const char *text, char **others, char wrong[]) {
	const char *rest;
	if (words_yes(text, &wanted->on)) {
		wanted->names_on = true;
		return;
	}
	if (own_take(&wanted->own, LEVEL_SCREEN, text, others, wrong)) {
		return;
	}
	char first[32];
	snprintf(first, sizeof(first), "%.*s", (int)strcspn(text, " "), text);
	struct near near = near_to(first);
	for (int at = 0; at < WORDS; at++) {
		near_try(&near, words[at].name);
		if (words_begin(text, words[at].name, &rest)) {
			if (!words[at].read(wanted, rest)) {
				snprintf(wrong, WORDS_MESSAGE, "Behind \"%s\" there has to be something like %s", words[at].name,
					words[at].like);
			}
			return;
		}
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "A screen has no \"%.60s\". Perhaps it is \"%s\"", text, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "A screen has no \"%.60s\", but off, size, rate, scale, turn, place, adaptive, "
			"margin, hdr, profile and animation", text);
	}
}

void wanted_add(const char *which, const char *what, char wrong[]) {
	struct wanted *wanted = calloc(1, sizeof(*wanted));
	char *copy = strdup(what), *rest = copy;
	wrong[0] = '\0';
	if (which[0] == '\0') {
		snprintf(wrong, WORDS_MESSAGE, "It does not say which screen. \"luminus get screens\" has their names");
	}
	while (wanted != NULL && wrong[0] == '\0' && rest != NULL) {
		read_word(wanted, words_tidy(words_next(&rest)), &rest, wrong);
	}
	free(copy);
	if (wanted == NULL) {
		return;
	}
	if (wrong[0] != '\0' || (wanted->which = strdup(which)) == NULL) {
		drop(wanted);
		return;
	}
	wl_list_insert(all.prev, &wanted->link);
}

// Using

static bool fits(const struct wanted *wanted, const struct wlr_output *output, const char *name) {
	return fnmatch(wanted->which, output->name, FNM_CASEFOLD) == 0 || fnmatch(wanted->which, name, FNM_CASEFOLD) == 0;
}

// The fastest picture of the size, or the one that is nearest to what somebody wants.
static int find_refresh(const struct wlr_output *output, int width, int height, int refresh) {
	const struct wlr_output_mode *mode, *best = NULL;
	wl_list_for_each(mode, &output->modes, link) {
		if (mode->width == width && mode->height == height && (best == NULL || (refresh == 0 ?
				mode->refresh > best->refresh : abs(mode->refresh - refresh) < abs(best->refresh - refresh)))) {
			best = mode;
		}
	}
	return best != NULL ? best->refresh : refresh;
}

void wanted_apply(const struct wlr_output *output, const char *name, struct setup *setup) {
	const struct wanted *wanted;
	bool scaled = false; // by a line, and not only by the size
	wl_list_for_each(wanted, &all, link) {
		if (!fits(wanted, output, name)) {
			continue;
		}
		if (wanted->width > 0) {
			setup->width = wanted->width;
			setup->height = wanted->height;
			setup->scale = scaled ? setup->scale : mode_scale(output, wanted->width, wanted->height);
		}
		if (wanted->width > 0 || wanted->refresh > 0) {
			setup->refresh = find_refresh(output, setup->width, setup->height, wanted->refresh);
		}
		setup->on = wanted->names_on ? wanted->on : setup->on;
		setup->scale = wanted->names_scale ? wanted->scale : setup->scale;
		scaled = scaled || wanted->names_scale;
		setup->transform = wanted->names_turn ? wanted->transform : setup->transform;
		if (wanted->names_adaptive) {
			setup->adaptive = wanted->adaptive;
			setup->adaptive_fullscreen = wanted->adaptive_fullscreen;
		}
		setup->hdr = wanted->names_hdr ? wanted->hdr : setup->hdr;
		if (wanted->names_place) {
			setup->placed = true;
			setup->x = wanted->x;
			setup->y = wanted->y;
		}
	}
}

const char *wanted_profile(const struct wlr_output *output, const char *name) {
	const struct wanted *wanted;
	const char *path = "";
	wl_list_for_each(wanted, &all, link) {
		path = wanted->names_profile && fits(wanted, output, name) ? wanted->profile : path;
	}
	return path;
}

void wanted_own(const struct where *where, struct settings *settings) {
	const struct wanted *wanted;
	wl_list_for_each(wanted, &all, link) {
		if (where->output != NULL && wanted->own != NULL && fits(wanted, where->output, where->name)) {
			own_put(wanted->own, LEVEL_SCREEN, settings);
		}
	}
}

struct wlr_box wanted_room(const struct wlr_output *output, const char *name, struct wlr_box box) {
	const struct wanted *wanted, *last = NULL;
	wl_list_for_each(wanted, &all, link) {
		last = wanted->names_margin && fits(wanted, output, name) ? wanted : last;
	}
	if (last == NULL) {
		return box;
	}
	const int *margin = last->margin;
	const struct wlr_box room = {box.x + margin[3], box.y + margin[0], box.width - margin[1] - margin[3],
		box.height - margin[0] - margin[2]};
	return room.width >= LEAST && room.height >= LEAST ? room : box;
}
