#include "screen/label.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/near.h"
#include "base/server.h"
#include "base/words.h"
#include "screen/screen.h"
#include "settings/own.h"

static char *names[SPACES_MOST]; // from number 1 on
static struct own *owns[SPACES_MOST]; // settings that are different there

void labels_reset(void) {
	for (int at = 0; at < SPACES_MOST; at++) {
		free(names[at]);
		names[at] = NULL;
		own_drop(&owns[at]);
	}
}

// "animation open off, animation speed 50". False when it is a name.
static bool add_own(int at, const char *what, char wrong[]) {
	char *copy = strdup(what), *rest = copy;
	struct own *own = NULL;
	bool any = false;
	while (rest != NULL && wrong[0] == '\0') {
		const char *part = words_tidy(words_next(&rest));
		if (!own_take(&own, LEVEL_SPACE, part, &rest, wrong)) {
			if (any) {
				snprintf(wrong, WORDS_MESSAGE, "\"%.60s\" is no setting that a workspace can have of its own", part);
			}
			break;
		}
		any = true;
	}
	free(copy);
	if (any && wrong[0] == '\0') {
		own_join(&owns[at], own);
	} else {
		own_drop(&own);
	}
	return any;
}

void labels_add(const char *number, const char *name, char wrong[]) {
	int at;
	if (!words_number(number, 1, SPACES_MOST, &at)) {
		snprintf(wrong, WORDS_MESSAGE, "A workspace has a number from 1 to %d", SPACES_MOST);
	} else if (add_own(at - 1, name, wrong)) {
		return;
	} else if (name[0] == '\0' || strlen(name) > 60 || strchr(name, ',') != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "The name of a workspace has up to 60 letters, and no comma");
	} else {
		free(names[at - 1]);
		names[at - 1] = strdup(name);
	}
}

const char *labels_of(const struct space *space) {
	const unsigned number = screens_number(space);
	return space->name != NULL ? space->name : number <= SPACES_MOST ? names[number - 1] : NULL;
}

unsigned labels_find(struct server *server, const char *name) {
	const struct screen *screen = server != NULL ? screens_used(server) : NULL;
	const struct space *space;
	unsigned number = 0;
	if (screen != NULL) {
		wl_list_for_each(space, &screen->spaces, link) {
			number++;
			if (space->name != NULL && strcasecmp(space->name, name) == 0) {
				return number;
			}
		}
	}
	for (unsigned at = 0; at < SPACES_MOST; at++) {
		if (names[at] != NULL && strcasecmp(names[at], name) == 0) {
			return at + 1;
		}
	}
	return 0;
}

void labels_own(const struct where *where, struct settings *settings) {
	const unsigned number = where->space != NULL ? screens_number(where->space) : 0;
	if (number >= 1 && number <= SPACES_MOST) {
		own_put(owns[number - 1], LEVEL_SPACE, settings);
	}
}

void labels_complain(const char *name, char wrong[]) {
	struct near near = near_to(name);
	for (int at = 0; at < SPACES_MOST; at++) {
		if (names[at] != NULL) {
			near_try(&near, names[at]);
		}
	}
	if (near.best != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "No workspace is called \"%.60s\". Perhaps it is \"%s\"", name, near.best);
	} else {
		snprintf(wrong, WORDS_MESSAGE, "No workspace is called \"%.60s\". A line such as \"workspace 2 = Mail\" gives a name",
			name);
	}
}
