#include "programs/able.h"

#include <math.h>
#include <stdio.h>
#include <wlr/types/wlr_output.h>

#include "base/level.h"
#include "base/server.h"
#include "base/words.h"
#include "luminus-shell-protocol.h"
#include "motion/course.h"
#include "motion/events.h"
#include "motion/manner.h"
#include "motion/motions.h"
#include "programs/frames.h"
#include "screen/screen.h"
#include "settings/rows.h"
#include "settings/settings.h"

enum { LIST = 2048 }; // letters for all motions with commas between them, and there is room for some of a person

static uint32_t levels_of(unsigned levels) {
	return ((levels & LEVEL_SCREEN) != 0 ? LUMINUS_DESKTOP_V1_LEVEL_SCREEN : 0) |
		((levels & LEVEL_SPACE) != 0 ? LUMINUS_DESKTOP_V1_LEVEL_WORKSPACE : 0) |
		((levels & LEVEL_WINDOW) != 0 ? LUMINUS_DESKTOP_V1_LEVEL_WINDOW : 0);
}

static size_t add(char list[LIST], size_t length, const char *name) {
	const int more = snprintf(list + length, LIST - length, "%s%s", length > 0 ? "," : "", name);
	return length + (size_t)more < LIST ? length + (size_t)more : LIST - 1;
}

static void tell_settings(struct wl_resource *resource) {
	const struct row *row;
	for (int at = 0; (row = rows_at(at)) != NULL; at++) {
		char words[LIST] = "";
		size_t length = 0;
		// With a motion the first number is something else.
		const bool counts = row->type == TYPE_NUMBER;
		for (int word = 0; word < MOST_WORDS && row->words[word] != NULL; word++) {
			length = add(words, length, row->words[word]);
		}
		luminus_desktop_v1_send_setting(resource, row->name, rows_type(row), counts ? row->least : 0,
			counts ? row->most : 0, words, row->usual, levels_of(row->levels), row->help);
	}
}

static void tell_motions(struct wl_resource *resource) {
	const struct motion *motion;
	for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
		luminus_desktop_v1_send_motion(resource, motion->name, motion->help);
		for (int number = 0; number < MOTION_OPTIONS && motion->options[number].name != NULL; number++) {
			const struct option *option = &motion->options[number];
			luminus_desktop_v1_send_option(resource, motion->name, option->name, option_type(option),
				(int)lround(option->least), (int)lround(option->most), option->usual, option->help);
		}
	}
}

static void tell_animations(struct wl_resource *resource) {
	const struct motion *motion;
	for (int event = 0; event < EVENTS; event++) {
		const struct event_row *row = events_row((enum event)event);
		char shows[WORDS_MESSAGE], can[LIST] = "";
		size_t length = 0;
		for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
			length = motion_can(motion, (enum event)event) ? add(can, length, motion->name) : length;
		}
		manner_print(&settings()->motions[event], shows);
		luminus_desktop_v1_send_animation(resource, row->name, shows, row->usual, can, levels_of(row->levels), row->help);
	}
}

static void tell_curve(void *data, const char *name, const char *what, const char *help) {
	luminus_desktop_v1_send_curve(data, name, what, help);
}

void able_tell(struct wl_resource *resource) {
	tell_settings(resource);
	tell_motions(resource);
	tell_animations(resource);
	courses_each(tell_curve, resource);
	luminus_desktop_v1_send_abilities_done(resource);
}

static uint32_t micro(float milliseconds) {
	return (uint32_t)lroundf(milliseconds * 1000);
}

void able_tell_frames(struct wl_resource *resource, struct server *server) {
	struct screen *screen;
	wl_list_for_each(screen, &server->screens, link) {
		const struct meter *meter = &screen->meter;
		const struct meter_sum sum = meter_sum(meter, screen->output);
		luminus_desktop_v1_send_frames(resource, screen->output->name, (uint32_t)meter->count, micro(sum.room),
			micro(meter->last), micro(sum.mean), micro(sum.longest), sum.late, frames_why(server, screen));
	}
	luminus_desktop_v1_send_frames_done(resource);
}
