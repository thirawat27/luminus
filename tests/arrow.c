// The pointer is hidden when nobody uses it: arrow <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <unistd.h>

#include "program.h"

enum { RED = 0xffff0000 };

static char settings[] = "/tmp/luminus-arrow-XXXXXX";
static bool shown; // the picture of the pointer

static void on_enter(void *data, struct wl_surface *surface, struct wl_output *output) {
	shown = true;
}
static void on_leave(void *data, struct wl_surface *surface, struct wl_output *output) {
	shown = false;
}
static void on_scale(void *data, struct wl_surface *surface, int32_t scale) {
}
static void on_transform(void *data, struct wl_surface *surface, uint32_t transform) {
}
static const struct wl_surface_listener picture_listener = {
	.enter = on_enter,
	.leave = on_leave,
	.preferred_buffer_scale = on_scale,
	.preferred_buffer_transform = on_transform,
};

static void save(struct program *program, const char *text) {
	FILE *file = fopen(settings, "w");
	CHECK(file != NULL && fprintf(file, "titles = no\n%s", text) > 0 && fclose(file) == 0);
	if (program != NULL) {
		usleep(150000);
		program_settle(program);
	}
}

static bool becomes(struct program *program, bool wanted) {
	for (int turn = 0; turn < 100 && shown != wanted; turn++) {
		program_settle(program);
	}
	return shown == wanted;
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(settings));
	save(NULL, "");
	struct program *program = program_start_with(words[1], settings);
	window_open(program, 400, 300, RED, "red");
	hand_move(program, 640, 360);
	struct sheet picture = {.program = program, .color = 0xff00ff00, .width = 16, .height = 16};
	picture.surface = wl_compositor_create_surface(program->compositor);
	wl_surface_add_listener(picture.surface, &picture_listener, NULL);
	wl_pointer_set_cursor(program->pointer, 0, picture.surface, 0, 0);
	sheet_paint(&picture);
	CHECK(becomes(program, true));

	// Usually it stays, whatever somebody does.
	keys_press(program, 0, KEY_A, 0);
	usleep(1200000);
	program_settle(program);
	CHECK(shown);

	save(program, "cursor hide = 1\n");
	CHECK(becomes(program, false));
	hand_move(program, 650, 360);
	CHECK(becomes(program, true)); // with the same picture as before
	usleep(600000);
	hand_move(program, 640, 360);
	usleep(600000);
	program_settle(program);
	CHECK(shown); // It counts from the last move on.
	CHECK(becomes(program, false));

	save(program, "cursor hide typing = yes\n");
	hand_move(program, 650, 360);
	CHECK(becomes(program, true));
	keys_press(program, 0, KEY_LEFTSHIFT, 0);
	program_settle(program);
	CHECK(shown); // Perhaps for a click.
	keys_press(program, 0, KEY_A, 0);
	CHECK(becomes(program, false));
	hand_press(program, true);
	hand_press(program, false);
	CHECK(becomes(program, true));

	// The picture goes while nobody sees it.
	keys_press(program, 0, KEY_A, 0);
	CHECK(becomes(program, false));
	wl_surface_destroy(picture.surface);
	hand_move(program, 640, 360);
	program_end(program);
	unlink(settings);
	return EXIT_SUCCESS;
}
