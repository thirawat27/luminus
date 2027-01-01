// What stands behind "luminus" when it starts as a window manager.
#ifndef LUMINUS_OPTIONS_H
#define LUMINUS_OPTIONS_H

#include <stdbool.h>

struct options {
	const char *config; // the file, "none", or NULL for the usual one
	const char *socket; // the name for WAYLAND_DISPLAY, or NULL for the first one that is free
	const char *title; // of the windows in which it runs, or NULL
	int ready, trusted; // open files, or -1
	bool trusts_all;
};

// False when there is nothing to start. Then all is said, and the program ends with this code.
bool options_read(int count, char *words[], struct options *options, int *code);

#endif
