// A program with another computer in it wants all keys, and a person always gets them back: claim <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "keyboard-shortcuts-inhibit-unstable-v1-client.h"
#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	BLUE = 0xff0000ff,
	SUPER = 64,
};

static struct zwp_keyboard_shortcuts_inhibit_manager_v1 *wishes;
static struct ext_session_lock_manager_v1 *locks;
static bool counts; // the program has heard that it has the keys
static char path[] = "/tmp/luminus-claim-XXXXXX";

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, zwp_keyboard_shortcuts_inhibit_manager_v1_interface.name) == 0) {
		wishes = wl_registry_bind(registry, name, &zwp_keyboard_shortcuts_inhibit_manager_v1_interface, 1);
	} else if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static void on_active(void *data, struct zwp_keyboard_shortcuts_inhibitor_v1 *wish) {
	counts = true;
}
static void on_inactive(void *data, struct zwp_keyboard_shortcuts_inhibitor_v1 *wish) {
	counts = false;
}
static const struct zwp_keyboard_shortcuts_inhibitor_v1_listener wish_listener = {
	.active = on_active,
	.inactive = on_inactive,
};

static struct zwp_keyboard_shortcuts_inhibitor_v1 *ask(struct program *program, struct wl_surface *surface) {
	counts = false;
	struct zwp_keyboard_shortcuts_inhibitor_v1 *wish =
		zwp_keyboard_shortcuts_inhibit_manager_v1_inhibit_shortcuts(wishes, surface, program->seat);
	zwp_keyboard_shortcuts_inhibitor_v1_add_listener(wish, &wish_listener, NULL);
	program_settle(program);
	return wish;
}

static void give_up(struct program *program, struct zwp_keyboard_shortcuts_inhibitor_v1 *wish) {
	zwp_keyboard_shortcuts_inhibitor_v1_destroy(wish);
	program_settle(program);
}

// Whether Super+M goes to the window. If it does not, it fills the screen, and the next one brings it back.
static bool has_keys(struct program *program, const struct sheet *sheet) {
	const unsigned heard = program->keys_heard;
	const bool was = sheet->maximized;
	keys_press(program, SUPER, KEY_M, 0);
	program_settle(program);
	const bool has = sheet->maximized == was;
	CHECK((program->keys_heard == heard + 2) == has);
	if (!has) {
		keys_press(program, SUPER, KEY_M, 0);
		program_settle(program);
	}
	return has;
}

static void button(struct program *program, uint32_t which) {
	zwlr_virtual_pointer_v1_button(program->hand, 0, which, 1);
	zwlr_virtual_pointer_v1_button(program->hand, 0, which, 0);
	zwlr_virtual_pointer_v1_frame(program->hand);
	program_settle(program);
	program_settle(program);
}

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL);
	fprintf(file, "titles = no\nkey super+m = maximize\nkey super+k = all-keys\nkey super+escape = close\nmouse back = close\n"
		"mouse forward always = maximize\n%s", text);
	CHECK(fclose(file) == 0);
}

static void change(struct program *program, const char *text) {
	save(text);
	usleep(150000);
	program_settle(program);
}

static void one_window(struct program *program, struct sheet *red) {
	CHECK(!has_keys(program, red));
	struct zwp_keyboard_shortcuts_inhibitor_v1 *own = ask(program, red->surface);
	CHECK(counts && has_keys(program, red));

	// The same goes for the mouse, and "always" is as it says.
	hand_move(program, 640, 360);
	const bool was = red->maximized;
	button(program, BTN_BACK);
	CHECK(!red->closed);
	button(program, BTN_FORWARD);
	CHECK(red->maximized != was);
	button(program, BTN_FORWARD);
	CHECK(red->maximized == was);

	// Out, and in again.
	const unsigned heard = program->keys_heard;
	keys_press(program, SUPER, KEY_ESC, 0);
	CHECK(!counts && !red->closed && program->keys_heard == heard && !has_keys(program, red));
	keys_press(program, SUPER, KEY_ESC, 0);
	CHECK(counts && has_keys(program, red));
	keys_press(program, SUPER, KEY_K, 0);
	CHECK(!counts && !has_keys(program, red));

	// A program that asks again does not get them against the will of the person.
	give_up(program, own);
	own = ask(program, red->surface);
	CHECK(!counts && !has_keys(program, red));
	keys_press(program, SUPER, KEY_K, 0);
	CHECK(counts && has_keys(program, red));
	keys_press(program, SUPER, KEY_ESC, 0);
	give_up(program, own);

	// Without a wish and with no keys given to it, Super+Escape is a key like all others.
	keys_press(program, SUPER, KEY_ESC, 0);
	CHECK(red->closed);
	red->closed = false;
	// A person can do the same for any window.
	keys_press(program, SUPER, KEY_K, 0);
	CHECK(has_keys(program, red));
	keys_press(program, SUPER, KEY_ESC, 0);
	CHECK(!has_keys(program, red) && !red->closed);
}

static void others(struct program *program) {
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	struct zwp_keyboard_shortcuts_inhibitor_v1 *own = ask(program, red->surface);
	CHECK(counts && has_keys(program, red));

	// Only while it is used.
	struct sheet *green = window_open(program, 200, 100, GREEN, "green");
	CHECK(green->active && !counts && !has_keys(program, green));
	keys_alt(program, KEY_TAB);
	CHECK(red->active && counts && has_keys(program, red));
	keys_alt(program, KEY_TAB);
	CHECK(red->active); // This belongs to it as well.
	sheet_close(green);

	// Not while a layer has the keyboard, and a layer gets nothing at all.
	struct sheet *blue = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, 0, 100, 100, 0, BLUE);
	zwlr_layer_surface_v1_set_keyboard_interactivity(blue->layer, 1);
	wl_surface_commit(blue->surface);
	program_settle(program);
	CHECK(program->typed == blue->surface && !counts);
	sheet_close(blue);
	CHECK(counts);
	give_up(program, own);
	CHECK(!has_keys(program, red));
	blue = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, 0, 100, 100, 0, BLUE);
	own = ask(program, blue->surface);
	CHECK(!counts && !has_keys(program, red));
	give_up(program, own);
	sheet_close(blue);

	// Not while the screens are locked.
	own = ask(program, red->surface);
	CHECK(counts);
	struct ext_session_lock_v1 *all = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	program_settle(program);
	CHECK(!counts);
	ext_session_lock_v1_unlock_and_destroy(all);
	program_settle(program);
	CHECK(counts && has_keys(program, red));

	// The settings say no, also for one that has them already.
	change(program, "programs take keys = no\n");
	CHECK(!counts && !has_keys(program, red));
	change(program, "");
	CHECK(counts && has_keys(program, red));
	give_up(program, own);
	sheet_close(red);

	// Or only for some windows.
	change(program, "window title red = all-keys off\n");
	red = window_open(program, 400, 300, RED, "red");
	own = ask(program, red->surface);
	CHECK(!counts && !has_keys(program, red));
	give_up(program, own);
	sheet_close(red);
	red = window_open(program, 400, 300, RED, "other");
	own = ask(program, red->surface);
	CHECK(counts && has_keys(program, red));

	// The window goes first, and then the wish.
	sheet_close(red);
	give_up(program, own);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	save("");
	struct program *program = program_start_with(words[1], path);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(wishes != NULL && locks != NULL);
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	one_window(program, red);
	sheet_close(red);
	others(program);
	red = window_open(program, 400, 300, RED, "last");
	ask(program, red->surface);
	CHECK(counts);
	program_end(program); // with all keys
	unlink(path);
	return EXIT_SUCCESS;
}
