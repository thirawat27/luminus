// Windows that open where they were the last time: memory <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "program.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
};

static const char *manager;
static char folder[] = "/tmp/luminus-memory-XXXXXX";
static char path[64], kept[64];

static void act(struct program *program, const char *what) {
	char line[256];
	snprintf(line, sizeof(line), "%s do %s", manager, what);
	CHECK(system(line) == 0);
	program_settle(program);
	program_settle(program);
}

static bool is(struct program *program, uint32_t color, int left, int top, int width, int height) {
	struct shot shot = shot_screen(program);
	int box[4] = {0, 0, -1, -1};
	if (shot_find(&shot, color, box) && box[0] == left && box[1] == top && box[2] - box[0] + 1 == width &&
			box[3] - box[1] + 1 == height) {
		return true;
	}
	fprintf(stderr, "it is %dx%d at %d,%d\n", box[2] - box[0] + 1, box[3] - box[1] + 1, box[0], box[1]);
	return false;
}

static void save(const char *name, const char *text) {
	FILE *file = fopen(name, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static struct program *start(const char *more) {
	char text[128];
	snprintf(text, sizeof(text), "titles = no\n%s", more);
	save(path, text);
	return program_start_with(manager, path);
}

static struct sheet *open_red(struct program *program) {
	return window_open_as(program, "red", 400, 300, RED, "red");
}

int main(int count, char *words[]) {
	CHECK(count == 2 && mkdtemp(folder) != NULL);
	manager = words[1];
	snprintf(path, sizeof(path), "%s/luminus.conf", folder);
	snprintf(kept, sizeof(kept), "%s/luminus/windows", folder);
	CHECK(setenv("XDG_STATE_HOME", folder, 1) == 0);

	// Nobody has asked for it, so nothing is kept.
	struct program *program = start("");
	struct sheet *red = open_red(program);
	act(program, "place 0% 0%");
	sheet_close(red);
	program_settle(program);
	red = open_red(program);
	CHECK(is(program, RED, 440, 210, 400, 300));
	program_end(program);
	CHECK(access(kept, F_OK) != 0);

	// The second one of a program does not lie on the first one.
	program = start("remember = yes\n");
	red = open_red(program);
	CHECK(is(program, RED, 440, 210, 400, 300));
	act(program, "size 500x200, place 100% 0%");
	CHECK(is(program, RED, 780, 0, 500, 200));
	sheet_close(red);
	program_settle(program);
	red = open_red(program);
	CHECK(is(program, RED, 780, 0, 500, 200));
	struct sheet *second = window_open_as(program, "red", 100, 100, GREEN, "second");
	CHECK(is(program, GREEN, 590, 310, 100, 100));
	sheet_close(second);
	program_settle(program);
	act(program, "use red, maximize on");
	program_end(program); // While it is still there.
	struct stat about;
	CHECK(stat(kept, &about) == 0 && (about.st_mode & 0777) == 0600);

	// It is so after the next beginning as well, and it knows where it was before it filled the screen.
	program = start("remember = yes\n");
	red = open_red(program);
	program_settle(program);
	CHECK(red->maximized && is(program, RED, 0, 0, 1280, 720));
	act(program, "maximize off");
	CHECK(is(program, RED, 780, 0, 500, 200));
	program_end(program);

	// What nobody can have written here does no harm, and a window stays where one can reach it.
	save(kept, "nonsense\n1 2 3\n0 0 -5 10 0 red\n99999999999999999999 0 10 10 0 red\n5 5 10 10 0 \n"
		"9000 9000 9000 9000 0 red\n0 0 50 50 0 a name that has no end");
	program = start("remember = yes\n");
	red = open_red(program);
	program_settle(program);
	CHECK(red->width == 1280 && red->height == 720);
	const struct shot shot = shot_screen(program);
	int box[4];
	CHECK(shot_find(&shot, RED, box));
	window_open_as(program, "a\nb", 100, 100, GREEN, "two lines");
	program_end(program);
	FILE *file = fopen(kept, "r");
	char line[256];
	int lines = 0;
	CHECK(file != NULL);
	while (fgets(line, sizeof(line), file) != NULL) {
		CHECK(strstr(line, " red\n") != NULL);
		lines++;
	}
	CHECK(lines == 1 && fclose(file) == 0);
	snprintf(line, sizeof(line), "rm -r %s", folder);
	CHECK(system(line) == 0);
	return EXIT_SUCCESS;
}
