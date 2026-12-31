// The lines of a file with settings, with those of the files that it names behind "include" in their place.
#ifndef LUMINUS_LINES_H
#define LUMINUS_LINES_H

#include <stdbool.h>

struct line {
	char *path; // of the file that has it. The next lines of the same file have the same one
	int number; // from 1 on
	char *text;
};

struct lines {
	struct line *all;
	int count, room;
	int files;
	char **paths; // one for each file
};

// Hears what is wrong. The number is 0 when it is about the whole file.
typedef void (*lines_say)(const char *path, int number, const char *message);

// Adds all lines of this file. False when it cannot be read.
bool lines_read(struct lines *lines, const char *path, lines_say say);
void lines_free(struct lines *lines);

#endif
