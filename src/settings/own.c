#include "settings/own.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base/words.h"
#include "screen/label.h"
#include "screen/screen.h"
#include "screen/wanted.h"
#include "settings/rule.h"
#include "settings/settings.h"
#include "window/window.h"

struct own {
	struct own *next;
	char text[WORDS_MESSAGE];
};

struct where where_screen(const struct screen *screen) {
	return (struct where){.screen = screen};
}

struct where where_space(const struct space *space) {
	return (struct where){.space = space, .screen = space != NULL ? space->screen : NULL};
}

struct where where_window(const struct window *window) {
	struct where where = where_space(window->space);
	where.window = window;
	return where;
}

const struct settings *settings_for(struct where where) {
	static struct settings its;
	its = *settings();
	// From what counts less to what counts more.
	if (where.screen != NULL) {
		wanted_own(where.screen->output, where.screen->name, &its);
	}
	if (where.space != NULL) {
		labels_own(where.space, &its);
	}
	if (where.window != NULL) {
		rules_own(where.window, &its);
	}
	return &its;
}

void own_join(struct own **own, struct own *more) {
	while (*own != NULL) {
		own = &(*own)->next; // The last one counts.
	}
	*own = more;
}

bool own_take(struct own **own, enum level level, const char *part, char **rest, char wrong[]) {
	static struct settings tried;
	char text[WORDS_MESSAGE];
	size_t length = (size_t)snprintf(text, sizeof(text), "%s", part);
	tried = *settings();
	if (!settings_put(&tried, level, text, wrong)) {
		return false;
	}
	// The options of a motion have commas between them, as the parts of this line have.
	while (*rest != NULL && length < sizeof(text)) {
		char next[WORDS_MESSAGE];
		snprintf(next, sizeof(next), "%.*s", (int)strcspn(*rest, ","), *rest);
		const char *option = words_tidy(next);
		if (!manner_goes_on(option)) {
			break;
		}
		length += (size_t)snprintf(text + length, sizeof(text) - length, ", %s", option);
		words_next(rest);
	}
	if (length >= sizeof(text)) {
		snprintf(wrong, WORDS_MESSAGE, "\"%.60s\" is too long", part);
		return true;
	}
	settings_put(&tried, level, text, wrong);
	struct own *next = wrong[0] == '\0' ? calloc(1, sizeof(*next)) : NULL;
	if (next != NULL) {
		memcpy(next->text, text, sizeof(next->text));
		own_join(own, next);
	}
	return true;
}

void own_put(const struct own *own, enum level level, struct settings *settings) {
	char wrong[WORDS_MESSAGE];
	for (; own != NULL; own = own->next) {
		settings_put(settings, level, own->text, wrong);
	}
}

void own_drop(struct own **own) {
	while (*own != NULL) {
		struct own *next = (*own)->next;
		free(*own);
		*own = next;
	}
}
