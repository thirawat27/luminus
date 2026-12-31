// What stands behind a key, such as "locked": keys <luminus>
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	SHIFT = 1,
	SUPER = 64,
};

static struct ext_session_lock_manager_v1 *locks;
static char folder[] = "/tmp/luminus-keys-XXXXXX";
static char settings[64], said[64];

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

// A program that only says that it was called.
static void write_program(const char *name) {
	char path[96];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE *file = fopen(path, "w");
	CHECK(file != NULL);
	fprintf(file, "#!/bin/sh\necho %s \"$1\" >> %s\n", name, said);
	CHECK(fclose(file) == 0 && chmod(path, 0755) == 0);
}

static void save(const char *text) {
	FILE *file = fopen(settings, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

// What the programs have said since the last time. It waits for something, or a while for nothing.
static bool hears(struct program *program, const char *line) {
	char all[256] = "";
	for (int turn = 0; turn < (line[0] != '\0' ? 200 : 15) && all[0] == '\0'; turn++) {
		program_settle(program);
		FILE *file = fopen(said, "r");
		if (file != NULL) {
			const size_t got = fread(all, 1, sizeof(all) - 1, file);
			all[got] = '\0';
			fclose(file);
		}
	}
	unlink(said);
	if (strcmp(all, line) != 0) {
		fprintf(stderr, "\"%s\" and not \"%s\"\n", all, line);
	}
	return strcmp(all, line) == 0;
}

static void while_locked(struct program *program) {
	// All of them work while nothing is locked.
	keys_press(program, SUPER, KEY_B, 0);
	CHECK(hears(program, "say b\n"));
	keys_press(program, 0, KEY_MUTE, 0);
	CHECK(hears(program, "wpctl set-mute\n"));

	struct ext_session_lock_v1 *lock = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	program_settle(program);
	// The one for the sound does what it always does, and with another key only when somebody has said so.
	keys_press(program, 0, KEY_MUTE, 0);
	CHECK(hears(program, "wpctl set-mute\n"));
	keys_press(program, SUPER, KEY_M, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER, KEY_N, 0);
	CHECK(hears(program, "wpctl set-mute\n"));
	// This key is made for the light, but somebody has given it something that is not for everybody.
	keys_press(program, 0, KEY_BRIGHTNESSUP, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER, KEY_B, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER, KEY_C, 0);
	CHECK(hears(program, "say c\n"));
	// "check" says that this is wrong, so the usual key is still there, and it does nothing now.
	keys_press(program, SUPER, KEY_ENTER, 0);
	CHECK(hears(program, ""));
	ext_session_lock_v1_unlock_and_destroy(lock);
	program_settle(program);
	keys_press(program, SUPER, KEY_ENTER, 0);
	CHECK(hears(program, "xterm \n"));
}

// "none" gives a usual key to the program, and does not only do nothing.
static void given_back(struct program *program) {
	const unsigned heard = program->keys_heard;
	keys_press(program, SUPER, KEY_LEFT, 0);
	program_settle(program);
	CHECK(program->keys_heard == heard + 2);
	keys_press(program, SUPER, KEY_RIGHT, 0);
	program_settle(program);
	CHECK(program->keys_heard == heard + 2);
}

static void hold(struct program *program, uint32_t others, uint32_t key, bool down) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, others, 0, 0, 0);
	zwp_virtual_keyboard_v1_key(program->keys, 0, key, down);
	program_settle(program);
}

// Such as a microphone that is on as long as a key is held.
static void when_it_goes_up(struct program *program) {
	const unsigned heard = program->keys_heard;
	hold(program, SUPER, KEY_V, true);
	CHECK(hears(program, "say down\n"));
	hold(program, 0, KEY_V, false); // Super is up already.
	CHECK(hears(program, "say up\n"));
	hold(program, SUPER, KEY_X, true);
	CHECK(hears(program, ""));
	hold(program, SUPER, KEY_X, false);
	CHECK(hears(program, "say end\n"));
	hold(program, 0, KEY_X, true);
	hold(program, 0, KEY_X, false);
	CHECK(hears(program, "") && program->keys_heard == heard + 2);

	// Nothing of it happens over a lock that came in between.
	hold(program, SUPER, KEY_X, true);
	struct ext_session_lock_v1 *lock = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	hold(program, SUPER, KEY_X, false);
	CHECK(hears(program, ""));
	ext_session_lock_v1_unlock_and_destroy(lock);
	program_settle(program);
}

// The window has all keys, or a layer, except for those that somebody has kept.
static void always(struct program *program) {
	keys_press(program, SUPER, KEY_K, 0);
	keys_press(program, SUPER, KEY_B, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER, KEY_A, 0);
	CHECK(hears(program, "say a\n"));
	keys_press(program, SUPER, KEY_K, 0);
	struct sheet *layer = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, 0, 100, 100, 0, RED);
	zwlr_layer_surface_v1_set_keyboard_interactivity(layer->layer, 1);
	wl_surface_commit(layer->surface);
	program_settle(program);
	keys_press(program, SUPER, KEY_B, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER, KEY_A, 0);
	CHECK(hears(program, "say a\n"));
	sheet_close(layer);
	struct ext_session_lock_v1 *lock = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	keys_press(program, SUPER, KEY_A, 0);
	CHECK(hears(program, ""));
	ext_session_lock_v1_unlock_and_destroy(lock);
	program_settle(program);
}

// A German keyboard has its Z where an English one has the Y, and the other way around.
static void places(struct program *program) {
	keys_layout(program, "de");
	keys_press(program, SUPER, KEY_Y, 0);
	CHECK(hears(program, "say z\n"));
	keys_press(program, SUPER, KEY_Z, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER | SHIFT, KEY_Y, 0);
	CHECK(hears(program, "say place\n"));
	keys_press(program, SUPER | SHIFT, KEY_Z, 0);
	CHECK(hears(program, ""));

	// All of them, except for one.
	save("keys by place = yes\nkey super+z = run say z\nkey super+shift+z letter = run say letter\n");
	usleep(150000);
	keys_press(program, SUPER, KEY_Y, 0);
	CHECK(hears(program, ""));
	keys_press(program, SUPER, KEY_Z, 0);
	CHECK(hears(program, "say z\n"));
	keys_press(program, SUPER | SHIFT, KEY_Y, 0);
	CHECK(hears(program, "say letter\n"));
	keys_press(program, SUPER | SHIFT, KEY_Z, 0);
	CHECK(hears(program, ""));
}

// Each window keeps the layout that was used in it.
static void layouts(struct program *program) {
	save("keyboard remember = window\nmouse back = layout next\n");
	usleep(150000);
	keys_layout(program, "us,th");
	struct sheet *left = window_open(program, 200, 200, RED, "left");
	CHECK(program->layout == 0);
	zwlr_virtual_pointer_v1_button(program->hand, 0, BTN_BACK, 1);
	zwlr_virtual_pointer_v1_button(program->hand, 0, BTN_BACK, 0);
	program_settle(program);
	CHECK(program->layout == 1);
	struct sheet *right = window_open(program, 200, 200, RED, "right");
	CHECK(right->active && program->layout == 0);
	sheet_close(right);
	CHECK(left->active && program->layout == 1);

	// Without this it is the same one everywhere.
	save("");
	usleep(150000);
	right = window_open(program, 200, 200, RED, "right");
	CHECK(right->active && program->layout == 1);
	sheet_close(right);
	sheet_close(left);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	CHECK(mkdtemp(folder) != NULL);
	snprintf(settings, sizeof(settings), "%s/settings", folder);
	snprintf(said, sizeof(said), "%s/said", folder);
	char path[1024];
	snprintf(path, sizeof(path), "%s:%s", folder, getenv("PATH"));
	setenv("PATH", path, 1);
	setenv("TERMINAL", "xterm", 1);
	write_program("wpctl");
	write_program("say");
	write_program("xterm");
	save("titles = no\n"
		"key super+m = volume mute\n"
		"key super+n locked = volume mute\n"
		"key super+b = run say b\n"
		"key super+c locked = run say c\n"
		"key super+return locked = terminal\n"
		"key super+left = none\n"
		"key super+v = run say down\n"
		"key super+v release = run say up\n"
		"key super+x release = run say end\n"
		"key super+a always = run say a\n"
		"key super+z = run say z\n"
		"key super+shift+y place = run say place\n"
		"key super+k = all-keys\n"
		"key brightness-up = run say light\n");

	struct program *program = program_start_with(words[1], settings);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(locks != NULL);
	window_open(program, 400, 300, RED, "red");
	while_locked(program);
	given_back(program);
	when_it_goes_up(program);
	always(program);
	places(program);
	layouts(program);
	program_end(program);
	const char *const names[] = {"settings", "wpctl", "say", "xterm"};
	for (size_t at = 0; at < sizeof(names) / sizeof(names[0]); at++) {
		snprintf(path, sizeof(path), "%s/%s", folder, names[at]);
		unlink(path);
	}
	CHECK(rmdir(folder) == 0);
	return EXIT_SUCCESS;
}
