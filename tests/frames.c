// How long the pictures of a screen take, and why a game does not go to it directly: frames <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum { RED = 0xffff0000, GREEN = 0xff00ff00 };

static const char *manager;
static char said[1 << 14];

static int ask(struct program *program, const char *words) {
	char line[512];
	snprintf(line, sizeof(line), "%s %s 2>&1", manager, words);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	const int state = pclose(pipe);
	CHECK(WIFEXITED(state));
	program_settle(program);
	return WEXITSTATUS(state);
}

static double number(const char *name) {
	char what[32];
	snprintf(what, sizeof(what), "\"%s\":", name);
	const char *place = strstr(said, what);
	CHECK(place != NULL);
	return atof(place + strlen(what));
}

// After some more pictures, until it is so.
static bool says(struct program *program, struct sheet *sheet, const char *what) {
	for (int times = 0; times < 50; times++) {
		if (sheet != NULL) {
			sheet_paint(sheet);
		}
		program_settle(program);
		usleep(20000);
		CHECK(ask(program, "get frames") == 0);
		if (strstr(said, what) != NULL) {
			return true;
		}
	}
	fprintf(stderr, "%s\nhas no %s\n", said, what);
	return false;
}

static void whole(struct program *program, struct sheet *sheet) {
	struct wl_region *region = wl_compositor_create_region(program->compositor);
	wl_region_add(region, 0, 0, INT32_MAX, INT32_MAX);
	wl_surface_set_opaque_region(sheet->surface, region);
	wl_region_destroy(region);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	manager = words[1];
	unsetenv("LUMINUS_SOCKET");
	setenv("WLR_NO_HARDWARE_CURSORS", "1", 1); // For a screen that nobody sees says that it can show one.
	struct program *program = program_start(manager);
	struct sheet *red = window_open(program, 400, 300, RED, "Red");
	CHECK(says(program, red, "\"direct\":false,\"why\":\"window\""));
	CHECK(strstr(said, "\"name\":\"HEADLESS-1\"") != NULL);

	// The numbers. What cannot blur at all says so.
	CHECK((strstr(said, "\"blur\":true") != NULL) == (program->effects != NULL));
	const double drawn = number("drawn");
	CHECK(number("room") > 16 && number("room") < 17 && number("last") > 0);
	CHECK(number("longest") >= number("last") && number("longest") >= number("mean") && number("late") >= 0);
	sheet_paint(red);
	program_settle(program);
	usleep(100000);
	CHECK(ask(program, "get frames") == 0 && number("drawn") > drawn);

	// A window through which one can see.
	CHECK(ask(program, "do fullscreen on") == 0 && red->fullscreen);
	CHECK(says(program, red, "\"direct\":false,\"why\":\"clear\""));
	whole(program, red);
	CHECK(says(program, red, "\"direct\":true") && strstr(said, "\"why\"") == NULL);

	// A pointer that the card does not show.
	hand_move(program, 640, 360);
	uint32_t *dots;
	struct wl_surface *arrow = wl_compositor_create_surface(program->compositor);
	wl_surface_attach(arrow, program_buffer(program, 16, 16, WL_SHM_FORMAT_XRGB8888, &dots), 0, 0);
	wl_surface_damage(arrow, 0, 0, 16, 16);
	wl_surface_commit(arrow);
	wl_pointer_set_cursor(program->pointer, 0, arrow, 0, 0);
	CHECK(says(program, red, "\"direct\":false,\"why\":\"pointer\""));
	wl_pointer_set_cursor(program->pointer, 0, NULL, 0, 0);
	CHECK(says(program, red, "\"direct\":true"));

	// Something in front of it.
	struct sheet *above = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP, 100,
		20, 0, GREEN);
	CHECK(says(program, red, "\"direct\":false,\"why\":\"front\""));
	sheet_close(above);
	CHECK(says(program, red, "\"direct\":true"));

	// Larger than it is.
	CHECK(ask(program, "do zoom in") == 0 && says(program, red, "\"direct\":false,\"why\":\"zoom\""));
	CHECK(ask(program, "do zoom out") == 0 && says(program, red, "\"direct\":true"));
	CHECK(ask(program, "do fullscreen off") == 0 && says(program, red, "\"why\":\"window\""));

	program_end(program);
	return EXIT_SUCCESS;
}
