// What a broken or hostile program for X11 may do, and the window manager goes on: x11odd <luminus>
#include <limits.h>
#include <string.h>
#include <time.h>
#include <xcb/xcb.h>

#include "program.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
};

static xcb_connection_t *x;
static xcb_window_t root;

static bool is_seen(struct program *program, uint32_t color) {
	struct shot shot = shot_screen(program);
	int box[4];
	return shot_find(&shot, color, box);
}

static void until(struct program *program, uint32_t color, bool seen) {
	int tries = 200;
	while (is_seen(program, color) != seen && --tries > 0) {
		nanosleep(&(struct timespec){.tv_nsec = 50 * 1000 * 1000}, NULL);
	}
	CHECK(tries > 0);
}

static void sync_x(struct program *program) {
	for (int times = 0; times < 4; times++) {
		free(xcb_get_input_focus_reply(x, xcb_get_input_focus(x), NULL));
		program_settle(program);
	}
}

static xcb_window_t open_window(int width, int height, uint32_t color) {
	xcb_window_t window = xcb_generate_id(x);
	const uint32_t values[] = {color & 0xffffff};
	xcb_create_window(x, XCB_COPY_FROM_PARENT, window, root, 0, 0, (uint16_t)width, (uint16_t)height, 0,
		XCB_WINDOW_CLASS_INPUT_OUTPUT, XCB_COPY_FROM_PARENT, XCB_CW_BACK_PIXEL, values);
	xcb_map_window(x, window);
	xcb_flush(x);
	return window;
}

// A window that is used becomes a menu, and a window again.
static void becomes_menu(struct program *program) {
	const uint32_t yes[] = {1}, no[] = {0}, beside[] = {20};
	xcb_window_t red = open_window(300, 200, RED);
	until(program, RED, true);
	for (int times = 0; times < 3; times++) {
		xcb_change_window_attributes(x, red, XCB_CW_OVERRIDE_REDIRECT, times % 2 == 0 ? yes : no);
		xcb_configure_window(x, red, XCB_CONFIG_WINDOW_X, beside); // It says so with the next event.
		xcb_unmap_window(x, red);
		xcb_map_window(x, red);
		sync_x(program);
		until(program, RED, true);
	}
	// While it is seen.
	xcb_change_window_attributes(x, red, XCB_CW_OVERRIDE_REDIRECT, no);
	xcb_unmap_window(x, red);
	xcb_map_window(x, red);
	sync_x(program);
	until(program, RED, true);
	xcb_change_window_attributes(x, red, XCB_CW_OVERRIDE_REDIRECT, yes);
	const uint32_t size[] = {310};
	xcb_configure_window(x, red, XCB_CONFIG_WINDOW_WIDTH, size);
	sync_x(program);
	until(program, RED, true);
	xcb_destroy_window(x, red);
	xcb_flush(x);
	until(program, RED, false);
}

// Bars and docks hear of the title, and one message has only so much room.
static void long_title(struct program *program) {
	static char title[8192];
	memset(title, 'a', sizeof(title));
	xcb_window_t red = open_window(300, 200, RED);
	until(program, RED, true);
	xcb_change_property(x, XCB_PROP_MODE_REPLACE, red, XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, sizeof(title), title);
	xcb_change_property(x, XCB_PROP_MODE_REPLACE, red, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 8, sizeof(title), title);
	xcb_flush(x);
	sync_x(program);
	xcb_destroy_window(x, red);
	xcb_flush(x);
	until(program, RED, false);
}

static void odd_limits(struct program *program) {
	const int32_t numbers[] = {INT32_MAX, INT32_MIN, -1, 0, 1, 70000};
	xcb_window_t red = open_window(300, 200, RED);
	until(program, RED, true);
	for (int least = 0; least < 6; least++) {
		for (int most = 0; most < 6; most++) {
			// Both limits, as WM_NORMAL_HINTS has them.
			int32_t hints[18] = {16 | 32};
			hints[5] = hints[6] = numbers[least];
			hints[7] = hints[8] = numbers[most];
			xcb_change_property(x, XCB_PROP_MODE_REPLACE, red, XCB_ATOM_WM_NORMAL_HINTS, XCB_ATOM_WM_SIZE_HINTS, 32, 18,
				hints);
			const uint32_t size[] = {(uint32_t)(300 + most), 65535};
			xcb_configure_window(x, red, XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, size);
			xcb_flush(x);
			keys_press(program, 64, 105, 0); // Super and Left
			keys_press(program, 64, 106, 0);
		}
	}
	sync_x(program);
	xcb_destroy_window(x, red);
	xcb_flush(x);
	until(program, RED, false);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	struct program *program = program_start(words[1]);
	x = xcb_connect(NULL, NULL);
	CHECK(xcb_connection_has_error(x) == 0);
	root = xcb_setup_roots_iterator(xcb_get_setup(x)).data->root;
	becomes_menu(program);
	odd_limits(program);
	long_title(program);
	struct sheet *green = window_open(program, 200, 100, GREEN, "Green");
	CHECK(is_seen(program, GREEN));
	sheet_close(green);
	xcb_disconnect(x);
	program_settle(program);
	program_end(program);
	return EXIT_SUCCESS;
}
