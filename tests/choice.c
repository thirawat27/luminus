// Alt+Tab, which chooses a window as long as Alt is held: choice <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	SHIFT = 1,
	ALT = 8,
	SUPER = 64,
};

static void hold(struct program *program, uint32_t modifiers) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, modifiers, 0, 0, 0);
	program_settle(program);
}

static void press(struct program *program, uint32_t key) {
	zwp_virtual_keyboard_v1_key(program->keys, 0, key, 1);
	zwp_virtual_keyboard_v1_key(program->keys, 0, key, 0);
	program_settle(program);
}

static struct sheet *open_window(struct program *program, uint32_t color, const char *name) {
	struct sheet *sheet = window_open(program, 300, 200, color, name);
	xdg_toplevel_set_app_id(sheet->toplevel, name);
	program_settle(program);
	return sheet;
}

static uint32_t dot(struct program *program, int x, int y) {
	struct shot shot = shot_screen(program);
	const uint32_t found = shot_dot(&shot, x, y);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return found;
}

// The one that is chosen comes to the front with a line around it, and goes back when nobody wants it.
static void outline(const char *manager, bool wanted) {
	enum { RED = 0xffff0000, GREEN = 0xff00ff00, VIOLET = 0xff8576ea };
	char path[] = "/tmp/luminus-choice-XXXXXX";
	const int file = mkstemp(path);
	const char *text = wanted ? "titles = no\nchoice list = no\n" : "titles = no\nchoice list = no\nchoice outline = no\n";
	CHECK(file >= 0 && write(file, text, strlen(text)) == (ssize_t)strlen(text) && close(file) == 0);
	struct program *program = program_start_with(manager, path);
	const uint32_t ground = dot(program, 5, 5);
	struct sheet *red = window_open(program, 300, 200, RED, "red"); // at 490,260
	struct sheet *green = window_open(program, 400, 300, GREEN, "green"); // at 440,210
	CHECK(dot(program, 640, 360) == GREEN && dot(program, 488, 360) == GREEN);
	hold(program, ALT);
	press(program, KEY_TAB);
	CHECK(dot(program, 640, 360) == (wanted ? RED : GREEN) && dot(program, 488, 360) == (wanted ? VIOLET : GREEN));
	CHECK(dot(program, 484, 360) == GREEN && green->active && !red->active);
	press(program, KEY_TAB);
	CHECK(dot(program, 640, 360) == GREEN && dot(program, 438, 360) == (wanted ? VIOLET : ground));
	press(program, KEY_TAB);
	press(program, KEY_ESC);
	hold(program, 0);
	CHECK(dot(program, 640, 360) == GREEN && dot(program, 488, 360) == GREEN && dot(program, 438, 360) == ground);

	// One that closes meanwhile takes its line along.
	hold(program, ALT);
	press(program, KEY_TAB);
	sheet_close(red);
	program_settle(program);
	CHECK(dot(program, 640, 360) == GREEN && dot(program, 488, 360) == GREEN);
	hold(program, 0);
	CHECK(dot(program, 640, 360) == GREEN && dot(program, 438, 360) == ground);

	// Of one that was put away only the place can be seen.
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(dot(program, 640, 360) == ground);
	hold(program, ALT);
	press(program, KEY_TAB);
	CHECK((dot(program, 438, 360) == VIOLET) == wanted && (dot(program, 640, 360) != ground) == wanted);
	hold(program, 0);
	CHECK(dot(program, 640, 360) == GREEN && dot(program, 438, 360) == ground && green->active);

	// Of one that fills the screen the line is inside.
	keys_press(program, SUPER, KEY_UP, 0);
	hold(program, ALT);
	press(program, KEY_TAB);
	CHECK(dot(program, 2, 360) == (wanted ? VIOLET : GREEN) && dot(program, 640, 360) == GREEN);
	hold(program, 0);
	CHECK(dot(program, 2, 360) == GREEN);
	program_end(program);
	unlink(path);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	struct program *program = program_start(words[1]);
	// There is nothing to choose from.
	hold(program, ALT);
	press(program, KEY_TAB);
	press(program, KEY_GRAVE);
	hold(program, 0);

	struct sheet *one = open_window(program, 0xffff0000, "web"), *two = open_window(program, 0xff00ff00, "files");
	struct sheet *three = open_window(program, 0xff0000ff, "web"), *four = open_window(program, 0xffffffff, "notes");

	// Nothing happens until Alt is let go, and then it is the third one that was used before.
	hold(program, ALT);
	press(program, KEY_TAB);
	press(program, KEY_TAB);
	press(program, KEY_TAB);
	CHECK(four->active && program->typed == four->surface);
	hold(program, 0);
	CHECK(one->active && !four->active && program->typed == one->surface);

	// The order is now one, four, three, two. Back and forth, also with the arrows.
	hold(program, ALT | SHIFT);
	press(program, KEY_TAB);
	hold(program, ALT);
	press(program, KEY_LEFT);
	press(program, KEY_LEFT);
	press(program, KEY_DOWN);
	hold(program, 0);
	CHECK(three->active);

	// Escape leaves all as it was, and so does the pointer.
	const unsigned heard = program->keys_heard;
	hold(program, ALT);
	press(program, KEY_TAB);
	press(program, KEY_ESC);
	hold(program, 0);
	CHECK(three->active && program->keys_heard == heard);
	hold(program, ALT);
	press(program, KEY_TAB);
	hand_move(program, 5, 5);
	hand_press(program, true);
	hand_press(program, false);
	hold(program, 0);
	CHECK(three->active);

	// Enter uses it at once. After that the keys are for the window again.
	hold(program, ALT);
	press(program, KEY_TAB);
	press(program, KEY_ENTER);
	CHECK(one->active);
	press(program, KEY_A);
	CHECK(program->keys_heard == heard + 2);
	hold(program, 0);
	CHECK(one->active);

	// Only the windows of one program.
	hold(program, ALT);
	press(program, KEY_GRAVE);
	hold(program, 0);
	CHECK(three->active);
	hold(program, ALT);
	press(program, KEY_GRAVE);
	press(program, KEY_GRAVE);
	hold(program, 0);
	CHECK(three->active);

	// It closes the one that is chosen, and goes on with the next one: three, one, four, two.
	hold(program, ALT);
	press(program, KEY_TAB);
	press(program, KEY_DELETE);
	CHECK(one->closed && !three->closed);
	sheet_close(one);
	hold(program, 0);
	CHECK(four->active);

	// A window and its dialog are one, and the dialog has the keyboard again.
	struct sheet *dialog = window_open(program, 100, 100, 0xffff00ff, "Dialog");
	xdg_toplevel_set_parent(dialog->toplevel, four->toplevel);
	wl_surface_commit(dialog->surface);
	program_settle(program);
	keys_alt(program, KEY_TAB);
	program_settle(program);
	CHECK(three->active);
	keys_alt(program, KEY_TAB);
	program_settle(program);
	CHECK(dialog->active);

	// In Thai the key lies at the same place.
	keys_press(program, ALT, KEY_TAB, 1);
	program_settle(program);
	CHECK(three->active && !two->active);
	program_end(program);
	outline(words[1], true);
	outline(words[1], false);
	return EXIT_SUCCESS;
}
