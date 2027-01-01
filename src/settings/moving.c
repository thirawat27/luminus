#include "settings/moving.h"

#include "base/server.h"
#include "base/text.h"
#include "base/words.h"
#include "motion/course.h"
#include "motion/events.h"
#include "motion/manner.h"
#include "motion/motions.h"
#include "settings/settings.h"
#include "window/desk.h"
#include "window/moves.h"
#include "window/window.h"

static void add(struct text *text, const char *name, const char *value) {
	text_add(text, ",\"%s\":", name);
	text_add_quoted(text, value);
}

static void tell_event(struct text *text, enum event event) {
	const struct event_row *row = events_row(event);
	const struct manner *manner = &settings()->motions[event];
	const struct motion *motion;
	char shown[WORDS_MESSAGE];
	const char *between = "";
	manner_print(manner, shown);
	text_add(text, "{\"event\":");
	text_add_quoted(text, row->name);
	add(text, "shows", shown);
	add(text, "motion", manner->motion->name);
	text_add(text, ",\"time\":%d", manner->length);
	add(text, "curve", manner->course);
	add(text, "usual", row->usual);
	add(text, "help", row->help);
	text_add(text, ",\"can\":[");
	for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
		if (motion_can(motion, event)) {
			text_add(text, "%s", between);
			text_add_quoted(text, motion->name);
			between = ",";
		}
	}
	text_add(text, "]}");
}

static void tell_motion(struct text *text, const struct motion *motion) {
	text_add(text, "{\"motion\":");
	text_add_quoted(text, motion->name);
	add(text, "help", motion->help);
	text_add(text, ",\"options\":[");
	for (int at = 0; at < MOTION_OPTIONS && motion->options[at].name != NULL; at++) {
		const struct option *option = &motion->options[at];
		text_add(text, "%s{\"option\":", at > 0 ? "," : "");
		text_add_quoted(text, option->name);
		add(text, "type", option_type(option));
		text_add(text, ",\"least\":%g,\"most\":%g", option->least, option->most);
		add(text, "usual", option->usual);
		add(text, "help", option->help);
		text_add(text, "}");
	}
	text_add(text, "]}");
}

struct list {
	struct text *text;
	const char *between;
};

static void tell_curve(void *data, const char *name, const char *what, const char *help) {
	struct list *list = data;
	text_add(list->text, "%s{\"curve\":", list->between);
	text_add_quoted(list->text, name);
	add(list->text, "is", what);
	add(list->text, "help", help);
	text_add(list->text, "}");
	list->between = ",";
}

void moving_tell(struct text *text) {
	const struct motion *motion;
	struct list list = {text, ""};
	text_add(text, "{\"on\":%s,\"speed\":%d,\"events\":[", settings_animated() ? "true" : "false",
		settings()->animation_speed);
	for (int event = 0; event < EVENTS; event++) {
		text_add(text, "%s", event > 0 ? "," : "");
		tell_event(text, (enum event)event);
	}
	text_add(text, "],\"motions\":[");
	for (int at = 0; (motion = motions_at(at)) != NULL; at++) {
		text_add(text, "%s", at > 0 ? "," : "");
		tell_motion(text, motion);
	}
	text_add(text, "],\"curves\":[");
	courses_each(tell_curve, &list);
	text_add(text, "]}");
}

void moving_show(struct server *server, const char *event) {
	char wrong[WORDS_MESSAGE];
	const enum event which = events_find(event, wrong);
	struct window *window = window_meant(server);
	if (which != EVENTS && window != NULL) {
		move_preview(window_root(window), which);
	}
}

bool moving_can_show(const char *event) {
	char wrong[WORDS_MESSAGE];
	return events_find(event, wrong) != EVENTS;
}

void moving_complain(const char *event, char wrong[]) {
	events_find(event, wrong);
}
