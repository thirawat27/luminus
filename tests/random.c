// Programs that send anything in any order, and the window manager goes on: random <luminus> [seed [how many]]
// Each seed is one program, and meanwhile a person uses the mouse, keys, fingers and a pen.
#include <linux/input-event-codes.h>
#include <string.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "luminus-trial-client.h"
#include "program.h"
#include "stranger.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

enum {
	SEEDS = 40, // when none is named
	PATIENCE = 40, // seconds that one program and the look afterwards may take
};

// The person

static void stir(struct program *program, struct luminus_trial_v1 *trial) {
	const wl_fixed_t x = wl_fixed_from_int((int)chance(1280)), y = wl_fixed_from_int((int)chance(720));
	const int finger = (int)chance(3);
	const uint32_t down = chance(2);
	static const uint32_t keys[] = {KEY_A, KEY_TAB, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_LEFTMETA, KEY_ESC};
	switch (chance(11)) {
	default:
		zwlr_virtual_pointer_v1_motion_absolute(program->hand, 0, (uint32_t)wl_fixed_to_int(x),
			(uint32_t)wl_fixed_to_int(y), 1280, 720);
		zwlr_virtual_pointer_v1_frame(program->hand);
		break;
	case 4:
		zwlr_virtual_pointer_v1_button(program->hand, 0, chance(4) == 0 ? BTN_RIGHT : BTN_LEFT, down);
		zwlr_virtual_pointer_v1_frame(program->hand);
		break;
	case 5:
		zwp_virtual_keyboard_v1_modifiers(program->keys, down * (chance(2) == 0 ? 64 : 8), 0, 0, 0);
		zwp_virtual_keyboard_v1_key(program->keys, 0, keys[chance(sizeof(keys) / sizeof(keys[0]))], 1);
		zwp_virtual_keyboard_v1_modifiers(program->keys, 0, 0, 0, 0);
		break;
	case 6:
		luminus_trial_v1_touch_down(trial, finger, x, y);
		luminus_trial_v1_touch_frame(trial);
		break;
	case 7:
		luminus_trial_v1_touch_move(trial, finger, x, y);
		luminus_trial_v1_touch_frame(trial);
		break;
	case 8:
		(chance(4) == 0 ? luminus_trial_v1_touch_cancel : luminus_trial_v1_touch_up)(trial, finger);
		luminus_trial_v1_touch_frame(trial);
		break;
	case 9:
		luminus_trial_v1_pen_near(trial, down, x, y);
		luminus_trial_v1_pen_tip(trial, chance(2));
		break;
	case 10:
		luminus_trial_v1_tablet_button(trial, chance(4), down, chance(2));
		luminus_trial_v1_tablet_ring(trial, x);
		break;
	}
	CHECK(wl_display_roundtrip(program->display) >= 0);
}

static void let_go(struct program *program, struct luminus_trial_v1 *trial) {
	for (int finger = 0; finger < 3; finger++) {
		luminus_trial_v1_touch_up(trial, finger);
	}
	luminus_trial_v1_pen_tip(trial, 0);
	luminus_trial_v1_pen_near(trial, 0, 0, 0);
	zwlr_virtual_pointer_v1_button(program->hand, 0, BTN_LEFT, 0);
	zwlr_virtual_pointer_v1_button(program->hand, 0, BTN_RIGHT, 0);
	zwlr_virtual_pointer_v1_frame(program->hand);
	keys_press(program, 0, KEY_ESC, 0);
}

// The screens may have been left locked. Whoever locks them after that may open them again.

static struct ext_session_lock_manager_v1 *locks;
static int locked; // or -1 when somebody else has them

static void on_locked(void *data, struct ext_session_lock_v1 *lock) {
	locked = 1;
}
static void on_finished(void *data, struct ext_session_lock_v1 *lock) {
	locked = -1;
}
static const struct ext_session_lock_v1_listener lock_listener = {.locked = on_locked, .finished = on_finished};

static void unlock(struct program *program) {
	locked = 0;
	struct ext_session_lock_v1 *lock = ext_session_lock_manager_v1_lock(locks);
	ext_session_lock_v1_add_listener(lock, &lock_listener, NULL);
	for (int tries = 0; locked == 0 && tries < 200; tries++) {
		program_settle(program);
	}
	CHECK(locked == 1);
	ext_session_lock_v1_unlock_and_destroy(lock);
	program_settle(program);
}

// All of it

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface,
		uint32_t version) {
	if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static void try(struct program *program, struct luminus_trial_v1 *trial, uint32_t seed) {
	fprintf(stderr, "seed %u\n", seed);
	alarm(PATIENCE);
	stranger_comes(seed);
	for (uint32_t left = 4 + chance(40); left > 0 && stranger_does(); left--) {
		stir(program, trial);
	}
	stranger_goes();

	// Everything still works for the others.
	let_go(program, trial);
	unlock(program);
	struct sheet *sheet = window_open(program, 200, 100, 0xff00ff00, "Green");
	CHECK(!sheet->closed);
	sheet_close(sheet);
	alarm(0);
}

int main(int count, char *words[]) {
	CHECK(count >= 2);
	const uint32_t first = count > 2 ? (uint32_t)strtoul(words[2], NULL, 10) : 1;
	const uint32_t seeds = count > 3 ? (uint32_t)strtoul(words[3], NULL, 10) : count > 2 ? 1 : SEEDS;
	struct program *program = program_start(words[1]);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	struct luminus_trial_v1 *trial =
		wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 2);
	program_settle(program);
	CHECK(locks != NULL);
	for (uint32_t seed = first; seed < first + seeds; seed++) {
		try(program, trial, seed);
	}
	fprintf(stderr, "%u programs sent %lu requests, and %lu were thrown out\n", seeds, stranger_sent,
		stranger_thrown_out);
	program_end(program);
	return EXIT_SUCCESS;
}
