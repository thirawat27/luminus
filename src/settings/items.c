#include "settings/items.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base/text.h"
#include "base/words.h"
#include "settings/action.h"

enum {
	MOST = 64, // lines
};

static struct {
	int count;
	struct {
		char *name, *value;
	} lines[MOST];
} parts;

void items_add(const char *name, const char *value, char wrong[]) {
	if (parts.count == MOST) {
		snprintf(wrong, WORDS_MESSAGE, "These are more than %d lines with \"menu\"", MOST);
		return;
	}
	if (name[0] == '\0' || strchr(name, '\t') != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "\"menu\" needs a name without tabs, such as \"menu My files\"");
		return;
	}
	// The program that shows the menu asks for it as a script does.
	orders_by_script(true);
	struct orders *orders = orders_read(value, wrong);
	orders_by_script(false);
	if (orders == NULL) {
		return;
	}
	orders_free(orders);
	parts.lines[parts.count].name = strdup(name);
	parts.lines[parts.count++].value = strdup(value);
}

void items_reset(void) {
	while (parts.count > 0) {
		parts.count--;
		free(parts.lines[parts.count].name);
		free(parts.lines[parts.count].value);
	}
}

void items_tell(struct text *text) {
	for (int at = 0; at < parts.count; at++) {
		if (parts.lines[at].name != NULL && parts.lines[at].value != NULL) {
			text_add(text, "%s\t%s\n", parts.lines[at].name, parts.lines[at].value);
		}
	}
}
