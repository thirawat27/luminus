// The lines of a board, and which of them are seen: those of one menu, or those that have what somebody types.
#ifndef LUMINUS_ROSTER_H
#define LUMINUS_ROSTER_H

#include <stdbool.h>
#include <stddef.h>

enum {
	ROSTER_MOST = 256, // lines
};

struct text;
struct window;

struct row {
	const char *name, *does;
	int length; // of the name as it is seen, when it is the name of a menu, or 0
};

struct roster {
	char *lines; // all names and actions, each with a zero at its end
	bool nested;
	struct row all[ROSTER_MOST], rows[ROSTER_MOST]; // and those that are seen, or would be with more room
	int all_count, count;
	char typed[64], inside[256]; // what the names have to have, and what they begin with
};

// Each line has a name, a tab, and the actions that it stands for. When they are nested, "Office > Letters" is the line
// "Letters" in the menu "Office".
void roster_read(struct roster *roster, const char *lines, bool nested);
void roster_finish(struct roster *roster);
// Adds the line of a window, which gives the keyboard to it.
void roster_add_window(struct text *lines, const struct window *window);
// The name of a row as it is seen. It may be put into this place.
const char *roster_name(const struct row *row, char name[], size_t size);

// All of these are false when nothing has changed. Into the menu that this row is:
bool roster_enter(struct roster *roster, const struct row *row);
// Out of the menu in which it is, to the one before.
bool roster_leave(struct roster *roster);
bool roster_type(struct roster *roster, const char *typed);
// Takes the last letter back.
bool roster_untype(struct roster *roster);

#endif
