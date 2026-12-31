#include "settings/length.h"

#include <stdlib.h>

const char *length_read(const char *text, struct length *length) {
	char *end;
	length->value = strtod(text, &end);
	if (end == text || !(length->value >= -100000 && length->value <= 100000)) {
		return NULL;
	}
	length->percent = *end == '%';
	return end + (length->percent ? 1 : 0);
}

int length_points(struct length length, int whole) {
	return (int)(length.percent ? length.value * whole / 100 : length.value);
}
