// A length as somebody writes it: points, or a part of the screen such as 40%.
#ifndef LUMINUS_LENGTH_H
#define LUMINUS_LENGTH_H

#include <stdbool.h>

struct length {
	double value;
	bool percent;
};

// Returns what comes after it, or NULL when this is no length.
const char *length_read(const char *text, struct length *length);
int length_points(struct length length, int whole);

#endif
