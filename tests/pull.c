// Edges that hold a window, and how near is near enough: pull <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	SUPER = 64,
};

static char path[] = "/tmp/luminus-pull-XXXXXX";

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "gap = 10\n%s", text) > 0 && fclose(file) == 0);
}

static void change(struct program *program, const char *text) {
	save(text);
	usleep(150000);
	program_settle(program);
}

static bool is(struct program *program, uint32_t color, int left, int top, int width, int height) {
	struct shot shot = shot_screen(program);
	int box[4] = {0, 0, -1, -1};
	shot_find(&shot, color, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	if (box[0] == left && box[1] == top && box[2] - box[0] + 1 == width && box[3] - box[1] + 1 == height) {
		return true;
	}
	fprintf(stderr, "it is %dx%d at %d,%d\n", box[2] - box[0] + 1, box[3] - box[1] + 1, box[0], box[1]);
	return false;
}

static void hold(struct program *program, uint32_t button) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, SUPER, 0, 0, 0);
	zwlr_virtual_pointer_v1_button(program->hand, 0, button, 1);
	zwlr_virtual_pointer_v1_frame(program->hand);
	program_settle(program);
}

static void let_go(struct program *program, uint32_t button) {
	zwlr_virtual_pointer_v1_button(program->hand, 0, button, 0);
	zwlr_virtual_pointer_v1_frame(program->hand);
	zwp_virtual_keyboard_v1_modifiers(program->keys, 0, 0, 0, 0);
	program_settle(program);
}

// The window begins at 540,260. The other one takes 100 to 299 and 100 to 299.
static void moves(struct program *program) {
	hand_move(program, 640, 360);
	hold(program, BTN_LEFT);
	hand_move(program, 640 - 540 + 22, 460); // 22 from the edge of the screen: nothing holds it yet
	CHECK(is(program, RED, 22, 360, 200, 200));
	hand_move(program, 640 - 540 + 21, 460);
	CHECK(is(program, RED, 10, 360, 200, 200));
	hand_move(program, 640 - 540 + 0, 460);
	CHECK(is(program, RED, 10, 360, 200, 200));
	hand_move(program, 640 - 540 - 2, 460); // It goes on once the hand goes on.
	CHECK(is(program, RED, 0, 360, 198, 200));
	// Both ways at once, in the corner at the other end.
	hand_move(program, 640 + 540 - 15, 360 + 260 - 5);
	CHECK(is(program, RED, 1070, 510, 200, 200));

	// Beside the green one, above the same line, and then too far below it to matter.
	hand_move(program, 640 - 540 + 315, 360 - 260 + 95);
	CHECK(is(program, RED, 310, 100, 200, 200));
	hand_move(program, 640 - 540 + 315, 360 - 260 + 330);
	CHECK(is(program, RED, 315, 330, 200, 200));
	let_go(program, BTN_LEFT);
}

static void resizes(struct program *program) {
	// The window lies at 315,330 now, and its upper left corner is held.
	hand_move(program, 325, 340);
	hold(program, BTN_RIGHT);
	hand_move(program, 325 - 8, 340 - 15);
	CHECK(is(program, RED, 310, 310, 205, 220));
	hand_move(program, 325, 340);
	let_go(program, BTN_RIGHT);
	CHECK(is(program, RED, 315, 330, 200, 200));
}

static void without(struct program *program) {
	change(program, "edge pull = 0\n");
	hand_move(program, 415, 430);
	hold(program, BTN_LEFT);
	hand_move(program, 415 - 304, 430);
	CHECK(is(program, RED, 11, 330, 200, 200));
	hand_move(program, 640, 360);
	let_go(program, BTN_LEFT);
	CHECK(is(program, RED, 540, 260, 200, 200));
}

// How near to the edge the pointer has to come, and how far it has to go to take the window off again.
static void snaps(struct program *program, struct sheet *red) {
	change(program, "edge pull = 0\nedge snap = 40\npull off = 100\n");
	hold(program, BTN_LEFT);
	hand_move(program, 41, 360);
	hand_move(program, 40, 360);
	let_go(program, BTN_LEFT);
	CHECK(red->width == 200);
	hand_move(program, 130, 360);
	hold(program, BTN_LEFT);
	hand_move(program, 39, 360);
	let_go(program, BTN_LEFT);
	CHECK(is(program, RED, 10, 10, 625, 700));
	hand_move(program, 300, 300);
	hold(program, BTN_LEFT);
	hand_move(program, 399, 300);
	CHECK(is(program, RED, 10, 10, 625, 700));
	hand_move(program, 400, 300);
	hand_move(program, 640, 300);
	let_go(program, BTN_LEFT);
	CHECK(red->width == 200 && red->height == 200);

	change(program, "edge pull = 0\nedge snap = 0\n");
	hand_move(program, 640, 300);
	hold(program, BTN_LEFT);
	hand_move(program, 1, 300);
	hand_move(program, 0, 300);
	let_go(program, BTN_LEFT);
	CHECK(red->width == 200);
}

// The border of a window with a title of ours, and two clicks on the title.
static void borders(struct program *program) {
	change(program, "border grip = 30\nborder corner = 60\ndouble click = 50\nedge pull = 0\n");
	program->wants_frames = true;
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	CHECK(is(program, RED, 440, 228, 400, 300));
	hand_move(program, 840 + 29, 378);
	hand_press(program, true);
	hand_move(program, 840 + 79, 378);
	hand_press(program, false);
	CHECK(is(program, RED, 440, 228, 450, 300));
	hand_move(program, 890 + 5, 528 - 50); // 50 from the corner
	hand_press(program, true);
	hand_move(program, 890 - 45, 528 - 80);
	hand_press(program, false);
	CHECK(is(program, RED, 440, 228, 400, 270));

	hand_move(program, 600, 210);
	for (int press = 0; press < 4; press++) {
		zwlr_virtual_pointer_v1_button(program->hand, 1000 + (uint32_t)press * 30, BTN_LEFT, press % 2 == 0);
		zwlr_virtual_pointer_v1_frame(program->hand);
	}
	program_settle(program);
	CHECK(!red->maximized);
	for (int press = 0; press < 4; press++) {
		zwlr_virtual_pointer_v1_button(program->hand, 5000 + (uint32_t)press * 20, BTN_LEFT, press % 2 == 0);
		zwlr_virtual_pointer_v1_frame(program->hand);
	}
	program_settle(program);
	CHECK(red->maximized);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	save("edge pull = 12\nkey super+x = place 100 100\n");
	struct program *program = program_start_with(words[1], path);
	struct sheet *green = window_open(program, 200, 200, GREEN, "green");
	keys_press(program, SUPER, KEY_X, 0);
	hand_move(program, 640, 360);
	hold(program, BTN_LEFT);
	let_go(program, BTN_LEFT);
	CHECK(green->active);
	struct sheet *red = window_open(program, 200, 200, RED, "red");
	CHECK(is(program, RED, 540, 260, 200, 200));
	moves(program);
	resizes(program);
	without(program);
	snaps(program, red);
	sheet_close(red);
	sheet_close(green);
	borders(program);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
