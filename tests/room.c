// The room that a new window has beside the bars: room <luminus>
#define _GNU_SOURCE
#include <unistd.h>

#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum { RED = 0xffff0000, GREEN = 0xff00ff00, GRAY = 0xff808080 };

static bool lies(struct program *program, uint32_t color, int x, int y, int width, int height) {
	int box[4] = {0};
	for (int left = 4; left > 0; left--) {
		program_settle(program);
	}
	struct shot shot = shot_screen(program);
	const bool right = shot_find(&shot, color, box) && box[0] == x && box[1] == y && box[2] - box[0] + 1 == width &&
		box[3] - box[1] + 1 == height;
	if (!right) {
		fprintf(stderr, "it is %d %d %d %d\n", box[0], box[1], box[2] - box[0] + 1, box[3] - box[1] + 1);
	}
	return right;
}

static bool hears(struct program *program, const struct sheet *sheet, int width, int height) {
	program_settle(program);
	if (sheet->room_width != width || sheet->room_height != height) {
		fprintf(stderr, "it has heard of %d %d\n", sheet->room_width, sheet->room_height);
	}
	return sheet->room_width == width && sheet->room_height == height;
}

// The title and the line need some of the room.
static void titles(const char *manager) {
	char path[] = "/tmp/luminus-room-XXXXXX";
	const int file = mkstemp(path);
	CHECK(file >= 0);
	const char text[] = "title height = 36\nline width = 1\nshadows = no\n";
	CHECK(write(file, text, sizeof(text) - 1) == sizeof(text) - 1);
	close(file);
	struct program *program = program_start_with(manager, path);
	program->wants_frames = true;
	struct sheet *red = window_open(program, 400, 300, RED, "Title");
	CHECK(red->framed && hears(program, red, 1278, 682));
	window_open(program, 1500, 900, GREEN, "Large");
	CHECK(lies(program, GREEN, 1, 37, 1278, 682));
	program_end(program);
	unlink(path);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	const uint32_t bottom = ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM;
	const uint32_t right = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM;
	struct program *program = program_start(words[1]);
	struct sheet *bar = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, bottom, 0, 40, 40, GRAY);
	struct sheet *side = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, right, 80, 0, 80, GRAY);

	// It hears how much there is, and again when that changes.
	struct sheet *red = window_open(program, 400, 300, RED, "Red");
	CHECK(hears(program, red, 1200, 680) && lies(program, RED, 400, 190, 400, 300));
	sheet_close(side);
	CHECK(hears(program, red, 1280, 680));
	const unsigned configured = red->configured;
	side = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, right, 80, 0, 0, GRAY); // It keeps no room.
	CHECK(hears(program, red, 1280, 680) && red->configured == configured);
	sheet_close(side);
	sheet_close(red);

	// One that wants more than there is gets all of it, and lies below no bar.
	struct sheet *large = window_open(program, 1500, 900, RED, "Large");
	CHECK(lies(program, RED, 0, 0, 1280, 680));
	sheet_close(large);
	large = window_open(program, 600, 900, RED, "High");
	CHECK(lies(program, RED, 340, 0, 600, 680));

	// Its dialog stays beside the bars, too.
	hand_move(program, 640, 300);
	program->parent = large;
	struct sheet *dialog = window_open(program, 300, 700, GREEN, "Dialog");
	program->parent = NULL;
	CHECK(lies(program, GREEN, 490, 0, 300, 680));
	sheet_close(dialog);
	sheet_close(large);

	// One that cannot be smaller shows its beginning.
	program->fixed = true;
	large = window_open(program, 600, 900, RED, "Fixed");
	program->fixed = false;
	CHECK(lies(program, RED, 340, 0, 600, 680) && large->height == 900);
	sheet_close(large);

	sheet_close(bar);
	program_end(program);
	titles(words[1]);
	return EXIT_SUCCESS;
}
