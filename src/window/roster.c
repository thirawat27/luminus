#include "window/roster.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "base/text.h"
#include "window/window.h"

static const char BETWEEN[] = " > ";

static bool has_letters(const char *name, const char *typed) {
	for (; *name != '\0'; name++) {
		if (strncasecmp(name, typed, strlen(typed)) == 0) {
			return true;
		}
	}
	return false;
}

// Each menu is there once, however many lines it has.
static bool has_menu(const struct roster *roster, const struct row *row) {
	for (int at = 0; at < roster->count; at++) {
		if (roster->rows[at].length == row->length &&
				strncmp(roster->rows[at].name, row->name, (size_t)row->length) == 0) {
			return true;
		}
	}
	return false;
}

static void find(struct roster *roster) {
	const size_t inside = strlen(roster->inside);
	roster->count = 0;
	for (int at = 0; at < roster->all_count; at++) {
		struct row row = roster->all[at];
		if (roster->typed[0] != '\0') {
			if (has_letters(row.name, roster->typed)) {
				roster->rows[roster->count++] = row;
			}
			continue;
		}
		if (strncmp(row.name, roster->inside, inside) != 0) {
			continue;
		}
		row.name += inside;
		const char *end = roster->nested ? strstr(row.name, BETWEEN) : NULL;
		row.length = end != NULL ? (int)(end - row.name) : 0;
		if (row.length == 0 || !has_menu(roster, &row)) {
			roster->rows[roster->count++] = row;
		}
	}
}

void roster_read(struct roster *roster, const char *lines, bool nested) {
	roster_finish(roster);
	roster->lines = strdup(lines);
	roster->nested = nested;
	for (char *line = roster->lines; line != NULL && *line != '\0' && roster->all_count < ROSTER_MOST;) {
		char *end = strchr(line, '\n');
		if (end != NULL) {
			*end = '\0';
		}
		char *tab = strchr(line, '\t');
		if (tab != NULL) {
			*tab = '\0';
			roster->all[roster->all_count++] = (struct row){.name = line, .does = tab + 1};
		}
		line = end != NULL ? end + 1 : NULL;
	}
	find(roster);
}

void roster_finish(struct roster *roster) {
	free(roster->lines);
	*roster = (struct roster){0};
}

void roster_add_window(struct text *lines, const struct window *window) {
	const char *title = window->kind->title(window), *program = window->kind->program(window);
	const bool has_title = title != NULL && title[0] != '\0';
	text_add_short(lines, has_title ? title : program);
	if (has_title && program != NULL && program[0] != '\0') {
		text_add(lines, " - ");
		text_add_short(lines, program);
	}
	text_add(lines, "\tuse %s\n", window->identifier);
}

const char *roster_name(const struct row *row, char name[], size_t size) {
	if (row->length == 0) {
		return row->name;
	}
	snprintf(name, size, "%.*s", row->length, row->name);
	return name;
}

bool roster_enter(struct roster *roster, const struct row *row) {
	const size_t inside = strlen(roster->inside), more = (size_t)row->length + strlen(BETWEEN);
	if (row->length == 0 || inside + more >= sizeof(roster->inside)) {
		return false;
	}
	memcpy(roster->inside + inside, row->name, more);
	roster->inside[inside + more] = '\0';
	find(roster);
	return true;
}

bool roster_leave(struct roster *roster) {
	const size_t length = strlen(roster->inside), end = strlen(BETWEEN);
	char *last = roster->inside;
	if (length < end || roster->typed[0] != '\0') {
		return false;
	}
	roster->inside[length - end] = '\0';
	for (char *next = strstr(last, BETWEEN); next != NULL; next = strstr(last, BETWEEN)) {
		last = next + end;
	}
	*last = '\0';
	find(roster);
	return true;
}

bool roster_type(struct roster *roster, const char *typed) {
	const size_t length = strlen(roster->typed), more = strlen(typed);
	if (more == 0 || (unsigned char)typed[0] < 0x20 || typed[0] == 0x7f || length + more >= sizeof(roster->typed)) {
		return false;
	}
	memcpy(roster->typed + length, typed, more + 1);
	find(roster);
	return true;
}

bool roster_untype(struct roster *roster) {
	size_t length = strlen(roster->typed);
	if (length == 0) {
		return false;
	}
	do {
		length--;
	} while (length > 0 && ((unsigned char)roster->typed[length] & 0xc0) == 0x80);
	roster->typed[length] = '\0';
	find(roster);
	return true;
}
