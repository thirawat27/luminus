// Help for hands that find a keyboard or a mouse hard: help <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "luminus-trial-v1-client.h"
#include "program.h"

enum {
	RED = 0xffff0000,
	SHIFT = 1,
	CTRL = 4,
};

static char settings[] = "/tmp/luminus-help-XXXXXX";
static struct luminus_trial_v1 *trial;
static struct ext_session_lock_manager_v1 *locks;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static void save(struct program *program, const char *text) {
	FILE *file = fopen(settings, "w");
	CHECK(file != NULL && fprintf(file, "titles = no\n%s", text) > 0 && fclose(file) == 0);
	if (program != NULL) {
		usleep(150000);
		program_settle(program);
	}
}

static void act(struct program *program, const char *manager, const char *orders) {
	char line[512];
	snprintf(line, sizeof(line), "%s do %s", manager, orders);
	CHECK(system(line) == 0);
	program_settle(program);
}

static void key(struct program *program, uint32_t key, bool down) {
	luminus_trial_v1_key(trial, key, down);
	program_settle(program);
}

static void tap(struct program *program, uint32_t number) {
	key(program, number, true);
	key(program, number, false);
}

// Which modifiers count while this key goes down.
static uint32_t with(struct program *program, uint32_t number) {
	program->key = 0;
	key(program, number, true);
	const uint32_t modifiers = program->modifiers;
	CHECK(program->key == number);
	key(program, number, false);
	return modifiers;
}

static void sticky(struct program *program, const char *manager) {
	// Usually a modifier that went up is gone.
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == 0);
	key(program, KEY_LEFTSHIFT, true);
	CHECK(with(program, KEY_A) == SHIFT);
	key(program, KEY_LEFTSHIFT, false);
	CHECK(with(program, KEY_A) == 0);

	save(program, "sticky keys = yes\n");
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == SHIFT && with(program, KEY_A) == 0);
	tap(program, KEY_LEFTCTRL);
	tap(program, KEY_RIGHTSHIFT);
	CHECK(with(program, KEY_A) == (SHIFT | CTRL) && with(program, KEY_A) == 0);
	// Twice is until the third time.
	tap(program, KEY_LEFTSHIFT);
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == SHIFT && with(program, KEY_A) == SHIFT);
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == 0);
	// Together with a key it is as always.
	key(program, KEY_LEFTSHIFT, true);
	CHECK(with(program, KEY_A) == SHIFT);
	key(program, KEY_LEFTSHIFT, false);
	CHECK(with(program, KEY_A) == 0);
	// A click is like a key.
	tap(program, KEY_LEFTCTRL);
	CHECK(program->modifiers == CTRL);
	hand_press(program, true);
	hand_press(program, false);
	program_settle(program);
	CHECK(program->modifiers == 0);

	// A key of ours: it hears of it, and no program does.
	save(program, "sticky keys = yes\nkey super+j = sticky-keys off\n");
	const unsigned heard = program->keys_heard;
	tap(program, KEY_LEFTMETA);
	tap(program, KEY_J);
	CHECK(program->keys_heard == heard + 2);
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == 0);
	act(program, manager, "sticky-keys");
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == SHIFT);

	save(program, "sticky keys = shift\n");
	for (int turn = 0; turn < 4; turn++) {
		tap(program, KEY_LEFTSHIFT);
	}
	CHECK(with(program, KEY_A) == 0);
	for (int turn = 0; turn < 5; turn++) {
		tap(program, KEY_LEFTSHIFT);
	}
	CHECK(with(program, KEY_A) == 0);
	tap(program, KEY_LEFTSHIFT);
	CHECK(with(program, KEY_A) == SHIFT);
}

static void slow(struct program *program, const char *manager) {
	save(program, "slow keys = 200\n");
	unsigned heard = program->keys_heard;
	tap(program, KEY_A);
	usleep(300000);
	program_settle(program);
	CHECK(program->keys_heard == heard);
	key(program, KEY_A, true);
	CHECK(program->keys_heard == heard);
	usleep(300000);
	program_settle(program);
	CHECK(program->keys_heard == heard + 1 && program->key == KEY_A);
	key(program, KEY_A, false);
	CHECK(program->keys_heard == heard + 2);
	// Only the last of them counts.
	key(program, KEY_A, true);
	key(program, KEY_B, true);
	usleep(300000);
	program_settle(program);
	CHECK(program->keys_heard == heard + 3 && program->key == KEY_B);
	key(program, KEY_A, false);
	key(program, KEY_B, false);
	CHECK(program->keys_heard == heard + 4);

	save(program, "bounce keys = 200\n");
	heard = program->keys_heard;
	tap(program, KEY_A);
	tap(program, KEY_A);
	CHECK(program->keys_heard == heard + 2);
	tap(program, KEY_B);
	CHECK(program->keys_heard == heard + 4);
	usleep(250000);
	tap(program, KEY_B);
	CHECK(program->keys_heard == heard + 6);
	act(program, manager, "bounce-keys off");
	tap(program, KEY_B);
	CHECK(program->keys_heard == heard + 8);
}

static void numbers(struct program *program, const char *manager) {
	save(program, "");
	const unsigned heard = program->keys_heard;
	tap(program, KEY_KP5);
	CHECK(program->keys_heard == heard + 2);
	act(program, manager, "mouse-keys on");
	hand_move(program, 640, 360);
	program_settle(program);
	const int x = program->pointed_x, y = program->pointed_y;
	tap(program, KEY_KP6);
	CHECK(program->pointed_x > x && program->pointed_x < x + 60 && program->pointed_y == y);
	const int near = program->pointed_x;
	key(program, KEY_KP4, true);
	usleep(400000);
	program_settle(program);
	CHECK(program->pointed_x < near - 5);
	key(program, KEY_KP4, false);

	unsigned clicks = program->clicks;
	tap(program, KEY_KP5);
	CHECK(program->clicks == clicks + 1 && program->button == BTN_LEFT);
	tap(program, KEY_KPMINUS);
	tap(program, KEY_KPPLUS);
	CHECK(program->clicks == clicks + 3 && program->button == BTN_RIGHT);
	CHECK(program->keys_heard == heard + 2);
	act(program, manager, "mouse-keys off");
	tap(program, KEY_KP5);
	CHECK(program->clicks == clicks + 3 && program->keys_heard == heard + 4);
}

static void resting(struct program *program, const char *manager) {
	save(program, "rest click = 200\n");
	const unsigned clicks = program->clicks;
	usleep(300000);
	program_settle(program);
	CHECK(program->clicks == clicks); // It has not moved.
	hand_move(program, 600, 360);
	program_settle(program);
	CHECK(program->clicks == clicks);
	usleep(300000);
	program_settle(program);
	CHECK(program->clicks == clicks + 1 && program->button == BTN_LEFT);
	hand_move(program, 603, 360); // A hand that trembles.
	usleep(300000);
	program_settle(program);
	CHECK(program->clicks == clicks + 1);
	act(program, manager, "rest-click next right");
	hand_move(program, 640, 360);
	usleep(300000);
	program_settle(program);
	CHECK(program->clicks == clicks + 2 && program->button == BTN_RIGHT);
	// A program that moves the pointer does not click with it.
	act(program, manager, "pointer window 25% 25%");
	usleep(300000);
	program_settle(program);
	CHECK(program->clicks == clicks + 2);
	act(program, manager, "rest-click off");
	hand_move(program, 650, 380);
	usleep(300000);
	program_settle(program);
	CHECK(program->clicks == clicks + 2);
}

// Nothing that somebody has pressed before counts behind the lock screen, nor the other way round.
static void locked(struct program *program) {
	save(program, "sticky keys = yes\n");
	tap(program, KEY_LEFTSHIFT);
	tap(program, KEY_LEFTSHIFT);
	struct ext_session_lock_v1 *lock = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	program_settle(program);
	tap(program, KEY_LEFTCTRL);
	ext_session_lock_v1_unlock_and_destroy(lock);
	program_settle(program);
	CHECK(with(program, KEY_A) == 0);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(settings));
	save(NULL, "");
	struct program *program = program_start_with(words[1], settings);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	trial = wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 3);
	window_open(program, 400, 300, RED, "red");
	hand_move(program, 640, 360);
	program_settle(program);
	CHECK(locks != NULL && program->typed != NULL);
	sticky(program, words[1]);
	slow(program, words[1]);
	numbers(program, words[1]);
	resting(program, words[1]);
	locked(program);
	program_end(program);
	unlink(settings);
	return EXIT_SUCCESS;
}
