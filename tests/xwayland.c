// When Xwayland runs: xwayland <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <unistd.h>
#include <xcb/xcb.h>

#include "program.h"

static char folder[] = "/tmp/luminus-xwayland-XXXXXX";
static char path[64], mark[64];

static struct program *start(const char *manager, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "start x11 = echo $DISPLAY >> %s\n%s", mark, text) > 0 && fclose(file) == 0);
	unlink(mark);
	return program_start_with(manager, path);
}

// What the command has written, once it has.
static bool comes(void) {
	char said[64] = "", expected[64];
	for (int tries = 0; tries < 100; tries++) {
		FILE *file = fopen(mark, "r");
		if (file != NULL) {
			said[fread(said, 1, sizeof(said) - 1, file)] = '\0';
			fclose(file);
			if (said[0] != '\0') {
				snprintf(expected, sizeof(expected), "%s\n", getenv("DISPLAY"));
				CHECK(strcmp(said, expected) == 0); // And only once.
				return true;
			}
		}
		usleep(50000);
	}
	return false;
}

int main(int count, char *words[]) {
	CHECK(count == 2 && mkdtemp(folder) != NULL);
	snprintf(path, sizeof(path), "%s/luminus.conf", folder);
	snprintf(mark, sizeof(mark), "%s/started", folder);

	// It waits for the first program.
	struct program *program = start(words[1], "");
	usleep(500000);
	CHECK(access(mark, F_OK) != 0);
	xcb_connection_t *x = xcb_connect(NULL, NULL);
	CHECK(xcb_connection_has_error(x) == 0 && comes());
	xcb_disconnect(x);
	program_end(program);

	program = start(words[1], "x11 = always\n");
	CHECK(comes());
	program_end(program);

	setenv("TEST_WITHOUT_X11", "1", 1);
	program = start(words[1], "x11 = no\n");
	program_end(program);
	unlink(mark);
	CHECK(unlink(path) == 0 && rmdir(folder) == 0);
	return EXIT_SUCCESS;
}
