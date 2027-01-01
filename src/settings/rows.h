// The table of all settings: their names, what they can be, and what they are as long as nobody says anything. What reads
// the file, "luminus check", the example, the documents and the list for a desktop all come from here.
#ifndef LUMINUS_ROWS_H
#define LUMINUS_ROWS_H

#include <stddef.h>

#include "base/level.h"

enum type {
	TYPE_NUMBER,
	TYPE_YES,
	TYPE_WORD, // one of some words
	TYPE_COLOR,
	TYPE_BUTTONS,
	TYPE_TEXT,
	TYPE_CURVE,
	TYPE_MOTION, // of an event
};

enum { MOST_WORDS = 5 };

struct row {
	const char *name;
	enum type type;
	size_t at; // in struct settings
	const char *usual;
	int least, most; // with TYPE_MOTION the first one is the enum event
	const char *words[MOST_WORDS];
	const char *help;
	unsigned levels; // enum level: where it can have a value of its own, or 0 when it is one for everything
};

// From 0 on, and NULL after the last one.
const struct row *rows_at(int at);
// "number", "motion" and so on.
const char *rows_type(const struct row *row);

#endif
