#include "settings/trigger.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/log.h>

#include "base/near.h"
#include "base/server.h"
#include "base/words.h"
#include "settings/action.h"
#include "settings/keys.h"
#include "settings/settings.h"
#include "window/choice.h"

enum {
	WORDS = 13, // of one kind, with its end
	FINGERS_LEAST = 3, // two scroll and zoom
	FINGERS_MOST = 4,
};

static const struct {
	const char *name;
	const char *words[WORDS];
	bool counts; // the fingers
} kinds[] = {
	[TRIGGER_MOUSE] = {"mouse", {"left", "middle", "right", "back", "forward", "scroll-up", "scroll-down",
		"scroll-left", "scroll-right", "double-left", "double-middle", "double-right"}, false},
	[TRIGGER_SWIPE] = {"swipe", {"left", "right", "up", "down"}, true},
	[TRIGGER_PINCH] = {"pinch", {"in", "out"}, true},
	[TRIGGER_CORNER] = {"corner", {"top-left", "top-right", "bottom-left", "bottom-right"}, false},
	[TRIGGER_TOUCH] = {"touch", {"left", "right", "top", "bottom"}, false},
};

static const struct {
	const char *text, *orders;
} usual[] = {
	{"mouse super+left", "move"},
	{"mouse super+right", "resize"},
	{"mouse desktop right", "menu desktop"},
	{"swipe 3 left", "workspace next"},
	{"swipe 3 right", "workspace previous"},
};

static const char *const places[] = {
	[PLACE_TITLE] = "title",
	[PLACE_BORDER] = "border",
	[PLACE_DESKTOP] = "desktop",
};

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

struct entry {
	struct wl_list link;
	struct trigger trigger;
	bool usual; // nobody has written it down
	struct orders *orders;
};

static struct wl_list all = {&all, &all};

static struct entry *find(struct trigger trigger) {
	struct entry *entry;
	wl_list_for_each(entry, &all, link) {
		const struct trigger *its = &entry->trigger;
		if (its->kind == trigger.kind && its->which == trigger.which && its->modifiers == trigger.modifiers &&
				its->fingers == trigger.fingers && its->place == trigger.place && (its->always || !trigger.always)) {
			return entry;
		}
	}
	return NULL;
}

static void drop(struct entry *entry) {
	wl_list_remove(&entry->link);
	orders_free(entry->orders);
	free(entry);
}

static void drop_all(bool only_usual) {
	struct entry *entry, *next;
	wl_list_for_each_safe(entry, next, &all, link) {
		if (entry->usual || !only_usual) {
			drop(entry);
		}
	}
}

// Reading

static void complain(const char *text, enum trigger_kind kind, const char *word, char wrong[]) {
	struct near whole = near_to(text), near = near_to(word);
	settings_suggest(&whole); // such as "mouse speed"
	char list[192] = "";
	for (int at = 0; kinds[kind].words[at] != NULL; at++) {
		near_try(&near, kinds[kind].words[at]);
		const size_t length = strlen(list);
		snprintf(list + length, sizeof(list) - length, "%s%s", at > 0 ? ", " : "", kinds[kind].words[at]);
	}
	const char *rest;
	const bool is_setting = whole.best != NULL && words_begin(whole.best, kinds[kind].name, &rest);
	if (is_setting && (near.best == NULL || whole.away <= near.away)) {
		snprintf(wrong, WORDS_MESSAGE, "There is no setting \"%.60s\". Perhaps it is \"%s\"", text, whole.best);
	} else if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" knows no \"%.40s\". Perhaps it is \"%s\"", kinds[kind].name, word,
			near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" knows no \"%.40s\", only %s", kinds[kind].name, word, list);
	}
}

// Takes the number away from the beginning of the text.
static char *read_fingers(char *text, enum trigger_kind kind, int *fingers, char wrong[]) {
	char *room = strchr(text, ' ');
	if (room != NULL) {
		*room = '\0';
	}
	if (room == NULL || !words_number(text, FINGERS_LEAST, FINGERS_MOST, fingers)) {
		snprintf(wrong, WORDS_MESSAGE, "\"%s\" needs %d or %d fingers and a direction, such as \"%s 3 %s\"",
			kinds[kind].name, FINGERS_LEAST, FINGERS_MOST, kinds[kind].name, kinds[kind].words[0]);
		return text;
	}
	return room + 1;
}

// Programs could not be used any more without these.
static bool is_needed(const struct trigger *trigger) {
	return trigger->kind == TRIGGER_MOUSE && trigger->place == PLACE_ANY &&
		(trigger->modifiers & ~(uint32_t)WLR_MODIFIER_SHIFT) == 0 && trigger->which != MOUSE_BACK && trigger->which != MOUSE_FORWARD;
}

// Takes "always" away from the end.
static bool read_always(char *text) {
	char *last = strrchr(text, ' ');
	const bool always = last != NULL && strcasecmp(last + 1, "always") == 0;
	if (always) {
		*last = '\0';
	}
	return always;
}

// "title" and the other places stand before everything else. Returns what comes after it.
static const char *read_place(const char *text, enum trigger_place *place, char wrong[]) {
	char first[32];
	snprintf(first, sizeof(first), "%.*s", (int)strcspn(text, " "), text);
	struct near near = near_to(first);
	for (size_t at = PLACE_TITLE; at < COUNT(places); at++) {
		const char *rest;
		if (words_begin(text, places[at], &rest)) {
			*place = (enum trigger_place)at;
			if (rest[0] == '\0') {
				snprintf(wrong, WORDS_MESSAGE, "\"mouse %s\" does not say which button, such as \"mouse %s middle\"",
					places[at], places[at]);
			}
			return rest;
		}
		near_try(&near, places[at]);
	}
	if (near.best != NULL && strchr(text, ' ') != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "\"mouse\" knows no \"%s\". Perhaps it is \"%s\"", first, near.best);
	}
	return text;
}

static struct trigger read_trigger(const char *text, enum trigger_kind kind, const char *rest, char wrong[]) {
	struct trigger trigger = {.kind = kind};
	rest = kind == TRIGGER_MOUSE ? read_place(rest, &trigger.place, wrong) : rest;
	if (wrong[0] != '\0') {
		return trigger;
	}
	char copy[128];
	snprintf(copy, sizeof(copy), "%s", rest);
	char *word = copy;
	if (kind == TRIGGER_MOUSE) {
		trigger.always = read_always(copy);
		word = keys_read_modifiers(copy, &trigger.modifiers, wrong);
	} else if (kinds[kind].counts) {
		word = read_fingers(copy, kind, &trigger.fingers, wrong);
	}
	if (wrong[0] != '\0') {
		return trigger;
	}
	// "scroll up" is as good as "scroll-up".
	for (char *room = strchr(word, ' '); room != NULL; room = strchr(room, ' ')) {
		*room = '-';
	}
	while (kinds[kind].words[trigger.which] != NULL && strcasecmp(kinds[kind].words[trigger.which], word) != 0) {
		trigger.which++;
	}
	if (kinds[kind].words[trigger.which] == NULL) {
		complain(text, kind, word, wrong);
	} else if (is_needed(&trigger)) {
		snprintf(wrong, WORDS_MESSAGE, "Programs need this themselves. Put a key beside it, such as \"mouse super+%s\"",
			word);
	}
	return trigger;
}

static bool set(const char *text, const char *orders, bool is_usual, char wrong[]) {
	const char *rest = NULL;
	size_t kind = 0;
	while (kind < COUNT(kinds) && !words_begin(text, kinds[kind].name, &rest)) {
		kind++;
	}
	if (kind == COUNT(kinds)) {
		return false;
	}
	wrong[0] = '\0';
	const struct trigger trigger = read_trigger(text, (enum trigger_kind)kind, rest, wrong);
	struct orders *read = wrong[0] == '\0' ? orders_read(orders, wrong) : NULL;
	if (read == NULL) {
		return true;
	}
	struct trigger like = trigger;
	like.always = false;
	struct entry *last = find(like);
	if (last != NULL) {
		drop(last);
	}
	// No program waits for what happens on a title, and there "none" also takes away what it does by itself.
	const bool goes = strcasecmp(orders, "none") == 0 && trigger.place == PLACE_ANY;
	struct entry *entry = goes ? NULL : calloc(1, sizeof(*entry));
	if (entry == NULL) {
		orders_free(read);
		return true;
	}
	*entry = (struct entry){.trigger = trigger, .usual = is_usual, .orders = read};
	wl_list_insert(&all, &entry->link);
	return true;
}

bool trigger_set(const char *text, const char *orders, char wrong[]) {
	return set(text, orders, false, wrong);
}

void triggers_reset(void) {
	drop_all(false);
	for (size_t at = 0; at < COUNT(usual); at++) {
		char wrong[WORDS_MESSAGE] = "";
		set(usual[at].text, usual[at].orders, true, wrong);
		if (wrong[0] != '\0') {
			wlr_log(WLR_ERROR, "%s: %s", usual[at].text, wrong);
		}
	}
}

void triggers_finish(void) {
	drop_all(false);
}

void triggers_drop_usual(void) {
	drop_all(true);
}

void triggers_print(FILE *file) {
	for (size_t at = 0; at < COUNT(usual); at++) {
		fprintf(file, "#%-28s = %s\n", usual[at].text, usual[at].orders);
	}
}

// Doing it

bool trigger_is_set(struct trigger trigger) {
	return find(trigger) != NULL;
}

bool triggers_want(enum trigger_kind kind, int fingers) {
	const struct entry *entry;
	wl_list_for_each(entry, &all, link) {
		if (entry->trigger.kind == kind && entry->trigger.fingers == fingers) {
			return true;
		}
	}
	return false;
}

int trigger_way(struct trigger trigger) {
	const struct entry *entry = find(trigger);
	return entry != NULL ? orders_way(entry->orders) : 0;
}

// Nobody lets go of Alt afterwards to take the window that was chosen.
static void end_choice(struct server *server) {
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(server->seat);
	if (keyboard == NULL || (wlr_keyboard_get_modifiers(keyboard) & WLR_MODIFIER_ALT) == 0) {
		choice_end();
	}
}

bool trigger_do(struct server *server, struct trigger trigger) {
	// The screens may have been locked since the fingers began.
	const struct entry *entry = !server->locked ? find(trigger) : NULL;
	if (entry != NULL) {
		orders_do(server, entry->orders);
		end_choice(server);
	}
	return entry != NULL;
}

bool trigger_do_with(struct server *server, struct trigger trigger, struct window *window) {
	server->meant = window;
	const bool done = trigger_do(server, trigger);
	server->meant = NULL;
	return done;
}

bool trigger_hold(struct server *server, struct trigger trigger, struct window *window) {
	const struct entry *entry = !server->locked ? find(trigger) : NULL;
	if (entry == NULL || !orders_do_held(server, window, entry->orders)) {
		return false;
	}
	end_choice(server);
	return true;
}
