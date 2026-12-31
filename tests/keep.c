// The folder of the pictures of the screen: keep <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "program.h"

static char folder[] = "/tmp/luminus-keep-XXXXXX";

// A program that is found before the real one.
static void write_program(const char *name, const char *text) {
	char path[64];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "#!/bin/sh\n%s\n", text) > 0 && fclose(file) == 0 && chmod(path, 0700) == 0);
}

// Whether a picture comes to this folder of the person.
static void kept_in(struct program *program, const char *where) {
	char line[160];
	snprintf(line, sizeof(line), "ls %s/%s/*.png > /dev/null 2>&1 && rm -r %s/%s", folder, where, folder, where);
	keys_press(program, 0, KEY_SYSRQ, 0);
	for (int left = 100; system(line) != 0; left--) {
		CHECK(left > 0);
		usleep(50000);
	}
}

int main(int count, char *words[]) {
	CHECK(count == 2 && mkdtemp(folder) != NULL);
	char path[1024], settings[64];
	snprintf(path, sizeof(path), "%s:%s", folder, getenv("PATH"));
	snprintf(settings, sizeof(settings), "%s/settings", folder);
	CHECK(setenv("PATH", path, 1) == 0 && setenv("HOME", folder, 1) == 0);
	write_program("grim", "touch \"$1\"");
	write_program("wl-copy", "cat > /dev/null");
	FILE *file = fopen(settings, "w");
	CHECK(file != NULL && fputs("titles = no\n", file) >= 0 && fclose(file) == 0);

	struct program *program = program_start_with(words[1], settings);
	// Nobody has made such folders yet: then it says the home of the person.
	write_program("xdg-user-dir", "echo \"$HOME\"");
	kept_in(program, "Pictures");
	write_program("xdg-user-dir", "exit 1");
	kept_in(program, "Pictures");
	// In the language of the person
	write_program("xdg-user-dir", "[ \"$1\" = PICTURES ] && echo \"$HOME/Bilder\"");
	kept_in(program, "Bilder");
	program_end(program);

	snprintf(path, sizeof(path), "rm -r %s", folder);
	CHECK(system(path) == 0);
	return EXIT_SUCCESS;
}
