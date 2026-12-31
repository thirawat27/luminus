// What a mouse does on a title, on a border and beside all windows: spots <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	SUPER = 64,
};

static char path[] = "/tmp/luminus-spots-XXXXXX";
static uint32_t now = 1000; // of the clicks

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static void change(struct program *program, const char *text) {
	save(text);
	usleep(150000);
	program_settle(program);
}

static bool finds(struct program *program, uint32_t color, int box[4]) {
	struct shot shot = shot_screen(program);
	const bool found = shot_find(&shot, color, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return found;
}

static bool is_seen(struct program *program, uint32_t color) {
	int box[4];
	return finds(program, color, box);
}

static void click(struct program *program, uint32_t button, int times) {
	now += 5000;
	for (int press = 0; press < 2 * times; press++) {
		zwlr_virtual_pointer_v1_button(program->hand, now += 20, button, press % 2 == 0);
		zwlr_virtual_pointer_v1_frame(program->hand);
	}
	program_settle(program);
}

static void scroll(struct program *program, int steps) {
	zwlr_virtual_pointer_v1_axis_source(program->hand, WL_POINTER_AXIS_SOURCE_WHEEL);
	zwlr_virtual_pointer_v1_axis_discrete(program->hand, now += 20, WL_POINTER_AXIS_VERTICAL_SCROLL,
		wl_fixed_from_int(steps * 15), steps);
	zwlr_virtual_pointer_v1_frame(program->hand);
	program_settle(program);
}

static void hold(struct program *program, uint32_t keys) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, keys, 0, 0, 0);
	program_settle(program);
}

static void lines(const char *manager) {
	static const struct {
		const char *line, *wrong; // or NULL
	} all[] = {
		{"mouse title scroll-up = roll", NULL},
		{"Mouse Title Scroll Up = roll", NULL},
		{"mouse title double left = none", NULL},
		{"mouse border super+middle = lower", NULL},
		{"mouse desktop right = launcher", NULL},
		{"mouse super+double-left = maximize", NULL},
		{"mouse titel middle = lower", "\"mouse\" knows no \"titel\". Perhaps it is \"title\""},
		{"mouse title midle = lower", "\"mouse\" knows no \"midle\". Perhaps it is \"middle\""},
		{"mouse double-left = lower", "Programs need this themselves"},
		{"mouse title = lower", "\"mouse title\" does not say which button"},
	};
	for (size_t at = 0; at < sizeof(all) / sizeof(all[0]); at++) {
		char words[256], said[1024];
		save(all[at].line);
		snprintf(words, sizeof(words), "%s check %s", manager, path);
		FILE *pipe = popen(words, "r");
		CHECK(pipe != NULL);
		said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
		const int state = pclose(pipe);
		const bool good = WIFEXITED(state) && WEXITSTATUS(state) == (all[at].wrong != NULL ? 1 : 0) &&
			strstr(said, all[at].wrong != NULL ? all[at].wrong : "Everything is right") != NULL;
		if (!good) {
			fprintf(stderr, "%s\n%s", all[at].line, said);
		}
		CHECK(good);
	}
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	lines(words[1]);
	save("mouse title scroll-up = roll\nmouse title scroll-down = unroll\nmouse title middle = lower\n"
		"mouse border middle = maximize across\nmouse desktop right = workspace 2\nmouse desktop scroll-up = workspace 1\n"
		"mouse title super+middle = maximize\nmouse super+middle = on-top\nkey super+x = place 0 0\n");
	struct program *program = program_start_with(words[1], path);
	program->wants_frames = true;
	struct sheet *red = window_open(program, 300, 200, RED, "red"); // at 490,278
	keys_press(program, SUPER, KEY_X, 0);
	struct sheet *green = window_open(program, 400, 300, GREEN, "green"); // at 440,228
	int box[4];
	CHECK(finds(program, RED, box) && box[0] == 1 && box[1] == 37);

	// The wheel is for the window that is below it, whichever one is used.
	hand_move(program, 100, 18);
	scroll(program, -1);
	CHECK(!is_seen(program, RED) && is_seen(program, GREEN) && green->active && !red->active);
	scroll(program, 1);
	CHECK(is_seen(program, RED) && green->active && program->scrolls == 0);
	// Inside of a window all of it belongs to the program.
	hand_move(program, 640, 360);
	scroll(program, -1);
	click(program, BTN_MIDDLE, 1);
	click(program, BTN_RIGHT, 1);
	CHECK(is_seen(program, GREEN) && program->scrolls == 1 && program->clicks == 2);

	// The middle button puts it behind the other one, which is at the same place now.
	hand_move(program, 100, 18);
	hand_press(program, true);
	hand_move(program, 600, 209);
	hand_press(program, false);
	CHECK(red->active && finds(program, RED, box) && box[0] == 501 && box[1] == 228);
	struct shot shot = shot_screen(program);
	CHECK(shot_dot(&shot, 600, 300) == RED);
	hand_move(program, 600, 210);
	click(program, BTN_MIDDLE, 1);
	shot = shot_screen(program);
	CHECK(shot_dot(&shot, 600, 300) == GREEN && red->active);
	// With a key the line for the title goes before that for every place.
	hold(program, SUPER);
	click(program, BTN_MIDDLE, 1);
	hold(program, 0);
	CHECK(green->maximized);
	hand_move(program, 640, 18);
	click(program, BTN_LEFT, 2);
	CHECK(!green->maximized && green->width == 400);

	// On the border.
	hand_move(program, 436, 350);
	click(program, BTN_MIDDLE, 1);
	CHECK(green->width == 1280 - 2);
	keys_press(program, SUPER, KEY_X, 0);
	sheet_close(green);
	CHECK(red->active);

	// Beside all windows.
	hand_move(program, 1200, 700);
	click(program, BTN_RIGHT, 1);
	CHECK(!is_seen(program, RED));
	scroll(program, -1);
	CHECK(is_seen(program, RED) && program->clicks == 2 && program->scrolls == 1);
	// A line that began in a window goes on beside it, and other buttons too are for its program.
	CHECK(finds(program, RED, box));
	hand_move(program, box[0] + 50, box[1] + 50);
	hand_press(program, true);
	hand_move(program, 1200, 700);
	click(program, BTN_RIGHT, 1);
	CHECK(is_seen(program, RED) && program->clicks == 4);
	hand_press(program, false);

	// Two clicks do something else, or nothing.
	change(program, "mouse title double-left = roll\nmouse desktop double-left = show-desktop\n");
	CHECK(finds(program, RED, box));
	hand_move(program, box[0] + 100, box[1] - 18);
	click(program, BTN_LEFT, 1);
	CHECK(is_seen(program, RED));
	click(program, BTN_LEFT, 2);
	CHECK(!is_seen(program, RED) && !red->maximized);
	change(program, "mouse title double-left = none\nmouse desktop double-left = show-desktop\n");
	keys_press(program, SUPER | 4, KEY_DOWN, 0);
	CHECK(is_seen(program, RED));
	click(program, BTN_LEFT, 2);
	CHECK(is_seen(program, RED) && !red->maximized);
	hand_move(program, 1200, 700);
	click(program, BTN_LEFT, 1);
	CHECK(is_seen(program, RED));
	click(program, BTN_LEFT, 2);
	CHECK(!is_seen(program, RED));
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
