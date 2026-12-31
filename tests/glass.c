// What is seen larger, by steps and below a lens: glass <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <unistd.h>

#include "program.h"

enum { RED = 0xffff0000, BLUE = 0xff0000ff, RIM = 0xff00ff00 };

static char path[] = "/tmp/luminus-glass-XXXXXX";
static const char *manager;

static void save(struct program *program, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "titles = no\ncorners = 0\nshadows = no\nline color = #00ff00\nline width = 0\n%s",
		text) > 0 && fclose(file) == 0);
	if (program != NULL) {
		usleep(150000);
		program_settle(program);
	}
}

static void act(struct program *program, const char *what) {
	char line[256];
	snprintf(line, sizeof(line), "%s do '%s'", manager, what);
	CHECK(system(line) == 0);
	program_settle(program);
}

static bool is(const struct shot *shot, uint32_t color, int x, int y) {
	const uint32_t dot = shot_dot(shot, x, y);
	if (dot != color) {
		fprintf(stderr, "%d %d is %08x and not %08x\n", x, y, dot, color);
	}
	return dot == color;
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	manager = words[1];
	close(mkstemp(path));
	save(NULL, "zoom step = 200\nzoom smooth = no\n");
	struct program *program = program_start_with(manager, path);
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	act(program, "place 600 300, pointer screen 0 0, zoom in, zoom out, zoom in");

	// Twice as large, from the corner where the pointer is.
	struct shot shot = shot_screen(program);
	CHECK(is(&shot, RED, 1200, 600) && !is(&shot, RED, 1199, 600) && !is(&shot, RED, 1200, 599));

	// Below a lens of 300 times 200 only. The pointer is in the middle of it, at the corner of the window.
	save(program, "zoom step = 200\nzoom smooth = no\nzoom lens = 300\n");
	act(program, "pointer screen 610 310, pointer hide");
	shot = shot_screen(program);
	CHECK(is(&shot, RED, 590, 290) && !is(&shot, RED, 589, 290) && !is(&shot, RED, 590, 289));
	CHECK(is(&shot, RED, 759, 409) && is(&shot, RIM, 760, 409) && is(&shot, RIM, 761, 409) && is(&shot, RED, 762, 409));
	CHECK(is(&shot, RIM, 459, 310) && !is(&shot, RIM, 457, 310) && is(&shot, RED, 899, 499) && !is(&shot, RED, 900, 499));

	// At the edge of the screen the lens stays on it, and shows the edge.
	act(program, "place 0 0, pointer screen 0 0, pointer hide");
	shot = shot_screen(program);
	CHECK(is(&shot, RED, 0, 0) && is(&shot, RED, 299, 199) && !is(&shot, RED, 300, 100));
	act(program, "size 100x100");
	red->color = RED;
	shot = shot_screen(program);
	CHECK(is(&shot, RED, 199, 150) && !is(&shot, RED, 201, 150));

	act(program, "zoom off");
	shot = shot_screen(program);
	CHECK(is(&shot, RED, 99, 99) && !is(&shot, RED, 101, 99));
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
