// The menus that Luminus shows itself, and the list of Alt+Tab: board <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <unistd.h>

#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	BLUE = 0xff0000ff,
	GROUND = 0xff203040, // of titles and menus
	SHIFT = 1,
	ALT = 8,
	SUPER = 64,
	BEYOND = 6, // the first line of a menu is so far below its upper end
};

static char path[] = "/tmp/luminus-board-XXXXXX";
static const char usual[] = "title color = #203040\ngap = 0\ncorners = 0\nshadows = no\ntitles = no\nchoice outline = no\n"
	"menu Fill > Whole = maximize\nmenu Fill > Half > Left = fill left\nmenu Fill > Half > Right = fill right\n"
	"menu Zebra = close\n";

static void write_settings(const char *more) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "%s%s", usual, more) >= 0 && fclose(file) == 0);
}

// Whether there is a menu, and where.
static bool is_there(struct program *program, int box[4]) {
	int own[4];
	struct shot shot = shot_screen(program);
	return shot_find(&shot, GROUND, box != NULL ? box : own);
}

static bool is_away(struct program *program) {
	program_settle(program);
	return !is_there(program, NULL);
}

static void key(struct program *program, uint32_t which) {
	keys_press(program, 0, which, 0);
}

static void press_button(struct program *program, uint32_t button) {
	for (int down = 1; down >= 0; down--) {
		zwlr_virtual_pointer_v1_button(program->hand, 0, button, (uint32_t)down);
		zwlr_virtual_pointer_v1_frame(program->hand);
	}
	program_settle(program);
}

static void click(struct program *program, int x, int y) {
	hand_move(program, x, y);
	press_button(program, BTN_LEFT);
}

static void with_keys(struct program *program, struct sheet *red) {
	int box[4], after[4];
	const unsigned heard = program->keys_heard;
	keys_alt(program, KEY_SPACE);
	CHECK(is_there(program, box) && box[0] >= 440 && box[1] >= 200 && box[3] - box[1] > 200);
	key(program, KEY_ESC);
	CHECK(is_away(program));
	// Down is the first line: close. The third one fills the screen.
	keys_alt(program, KEY_SPACE);
	for (int times = 0; times < 3; times++) {
		key(program, KEY_DOWN);
	}
	key(program, KEY_ENTER);
	CHECK(is_away(program) && red->maximized);
	// Letters find a line, and the way back is there as well.
	keys_alt(program, KEY_SPACE);
	CHECK(is_there(program, box));
	key(program, KEY_L);
	key(program, KEY_A);
	key(program, KEY_R);
	key(program, KEY_G);
	CHECK(is_there(program, after) && after[3] - after[1] < (box[3] - box[1]) / 2);
	for (int times = 0; times < 4; times++) {
		key(program, KEY_BACKSPACE);
	}
	CHECK(is_there(program, after) && after[3] - after[1] == box[3] - box[1]);
	key(program, KEY_L);
	key(program, KEY_A);
	key(program, KEY_R);
	key(program, KEY_G);
	key(program, KEY_ENTER);
	CHECK(is_away(program) && !red->maximized && !red->closed);
	// Nothing that was meant for the menu came to the window.
	CHECK(program->keys_heard - heard <= 8);
	// Letters that nothing has.
	keys_alt(program, KEY_SPACE);
	key(program, KEY_Q);
	key(program, KEY_Q);
	key(program, KEY_DOWN);
	key(program, KEY_UP);
	key(program, KEY_END);
	key(program, KEY_ENTER);
	CHECK(is_there(program, NULL));
	key(program, KEY_ESC);
	CHECK(is_away(program));
}

static void with_the_pointer(struct program *program, struct sheet *red) {
	int box[4];
	const unsigned clicks = program->clicks;
	keys_alt(program, KEY_SPACE);
	CHECK(is_there(program, box));
	const int high = (box[3] - box[1] + 1 - 2 * BEYOND) / 14, x = (box[0] + box[2]) / 2;
	// Beside it: it goes, and the window below hears nothing.
	click(program, 830, 500);
	CHECK(is_away(program) && program->clicks == clicks);
	click(program, 830, 500);
	CHECK(program->clicks == clicks + 1);
	keys_alt(program, KEY_SPACE);
	click(program, x, box[1] + BEYOND + 2 * high + high / 2);
	CHECK(is_away(program) && red->maximized && program->clicks == clicks + 1);
	keys_alt(program, KEY_SPACE);
	CHECK(is_there(program, box));
	click(program, (box[0] + box[2]) / 2, box[1] + BEYOND + 2 * high + high / 2);
	CHECK(is_away(program) && !red->maximized);
	// The program below hears of the pointer again as soon as the menu is gone, and not only when it moves.
	keys_alt(program, KEY_SPACE);
	hand_move(program, 830, 500);
	key(program, KEY_ESC);
	press_button(program, BTN_LEFT);
	CHECK(program->clicks == clicks + 2);
}

static void nested(struct program *program, struct sheet *red) {
	int box[4], inside[4];
	hand_move(program, 1270, 710);
	keys_press(program, SUPER, KEY_X, 0);
	// It has room, wherever the pointer is.
	CHECK(is_there(program, box) && box[2] < 1280 && box[3] < 720);
	key(program, KEY_DOWN);
	key(program, KEY_ENTER);
	CHECK(is_there(program, inside) && inside[3] - inside[1] < (box[3] - box[1]) / 2);
	key(program, KEY_LEFT);
	CHECK(is_there(program, inside) && inside[3] - inside[1] == box[3] - box[1]);
	key(program, KEY_RIGHT); // Fill, and in it Half, and in that Right
	key(program, KEY_DOWN);
	key(program, KEY_RIGHT);
	key(program, KEY_DOWN);
	key(program, KEY_ENTER);
	CHECK(is_away(program));
	struct shot shot = shot_screen(program);
	CHECK(shot_find(&shot, RED, box) && box[0] == 640 && box[2] == 1279);
	// All lines are found, also those of menus.
	keys_press(program, SUPER, KEY_X, 0);
	key(program, KEY_Z);
	key(program, KEY_ENTER);
	CHECK(is_away(program) && red->closed);
	red->closed = false;
}

static void lists(struct program *program, struct sheet *red) {
	struct sheet *green = window_open(program, 300, 200, GREEN, "Green");
	CHECK(green->active);
	zwp_virtual_keyboard_v1_modifiers(program->keys, ALT, 0, 0, 0);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_TAB, 1);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_TAB, 0);
	program_settle(program);
	int box[4];
	CHECK(is_there(program, box) && box[0] > 300 && box[2] < 980);
	// The second line is lit, and a click on the first one takes that.
	click(program, (box[0] + box[2]) / 2, box[1] + BEYOND + 8);
	CHECK(is_away(program) && green->active);
	zwp_virtual_keyboard_v1_modifiers(program->keys, 0, 0, 0, 0);
	program_settle(program);
	CHECK(green->active);
	keys_alt(program, KEY_TAB);
	CHECK(is_away(program) && red->active);
	sheet_close(green);
}

static void ends(struct program *program, struct sheet *red) {
	// A program asks for it, as often as it likes.
	for (int times = 0; times < 50; times++) {
		xdg_toplevel_show_window_menu(red->toplevel, program->seat, program->serial, 7, 9);
	}
	program_settle(program);
	CHECK(is_there(program, NULL));
	// The window goes while its menu is there: its lines do nothing then.
	sheet_close(red);
	program_settle(program);
	key(program, KEY_DOWN);
	key(program, KEY_ENTER);
	CHECK(is_away(program));
	// Another key that means something does that, and the menu goes.
	keys_press(program, SUPER, KEY_X, 0);
	CHECK(is_there(program, NULL));
	keys_press(program, SUPER, KEY_2, 0);
	CHECK(is_away(program));
	keys_press(program, SUPER, KEY_1, 0);
	// So do other settings.
	keys_press(program, SUPER, KEY_X, 0);
	CHECK(is_there(program, NULL));
	write_settings("choice list = no\n");
	for (int times = 0; times < 60 && is_there(program, NULL); times++) {
		usleep(50000);
	}
	CHECK(is_away(program));
	window_open(program, 300, 200, GREEN, "Green");
	window_open(program, 300, 200, BLUE, "Blue");
	zwp_virtual_keyboard_v1_modifiers(program->keys, ALT, 0, 0, 0);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_TAB, 1);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_TAB, 0);
	program_settle(program);
	CHECK(is_away(program));
	zwp_virtual_keyboard_v1_modifiers(program->keys, 0, 0, 0, 0);
	// Many windows, and more than there is room for.
	for (int more = 0; more < 60; more++) {
		window_open(program, 50, 50, RED, "One of many");
	}
	keys_press(program, SUPER, KEY_X, 0);
	for (const char *at = "windows"; *at != '\0'; at++) {
		static const uint32_t keys[] = {['w'] = KEY_W, ['i'] = KEY_I, ['n'] = KEY_N, ['d'] = KEY_D, ['o'] = KEY_O,
			['s'] = KEY_S};
		key(program, keys[(unsigned char)*at]);
	}
	key(program, KEY_ENTER);
	int box[4];
	CHECK(is_there(program, box) && box[1] >= 0 && box[3] < 720 && box[3] - box[1] > 600);
	hand_move(program, (box[0] + box[2]) / 2, 360);
	for (int times = 0; times < 30; times++) {
		zwlr_virtual_pointer_v1_axis_discrete(program->hand, 0, WL_POINTER_AXIS_VERTICAL_SCROLL,
			wl_fixed_from_int(15), 1);
		zwlr_virtual_pointer_v1_frame(program->hand);
	}
	program_settle(program);
	key(program, KEY_END); // The oldest one is the last one.
	key(program, KEY_ENTER);
	CHECK(is_away(program));
	struct shot shot = shot_screen(program);
	CHECK(shot_find(&shot, GREEN, box));
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	write_settings("");
	struct program *program = program_start_with(words[1], path);
	program->wants_frames = true;
	struct sheet *red = window_open(program, 400, 300, RED, "Red");
	with_keys(program, red);
	with_the_pointer(program, red);
	nested(program, red);
	lists(program, red);
	ends(program, red);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
