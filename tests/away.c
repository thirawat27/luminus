// What the settings say for when nobody is there, and the action that switches the screens off: away <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "idle-inhibit-unstable-v1-client.h"
#include "program.h"
#include "wlr-gamma-control-unstable-v1-client.h"
#include "wlr-output-power-management-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	SUPER = 64,
};

static struct zwp_idle_inhibit_manager_v1 *films;
static struct zwlr_output_power_manager_v1 *powers;
static struct zwlr_gamma_control_manager_v1 *colors;
static bool on = true;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, zwp_idle_inhibit_manager_v1_interface.name) == 0) {
		films = wl_registry_bind(registry, name, &zwp_idle_inhibit_manager_v1_interface, 1);
	} else if (strcmp(interface, zwlr_output_power_manager_v1_interface.name) == 0) {
		powers = wl_registry_bind(registry, name, &zwlr_output_power_manager_v1_interface, 1);
	} else if (strcmp(interface, zwlr_gamma_control_manager_v1_interface.name) == 0) {
		colors = wl_registry_bind(registry, name, &zwlr_gamma_control_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static void on_mode(void *data, struct zwlr_output_power_v1 *power, uint32_t mode) {
	on = mode == ZWLR_OUTPUT_POWER_V1_MODE_ON;
}
static void on_failed(void *data, struct zwlr_output_power_v1 *power) {
	CHECK(!"the screen can be switched off");
}
static const struct zwlr_output_power_v1_listener power_listener = {.mode = on_mode, .failed = on_failed};

static void on_size(void *data, struct zwlr_gamma_control_v1 *control, uint32_t size) {
	CHECK(size > 1);
	*(int *)data = 1;
}
static void on_refused(void *data, struct zwlr_gamma_control_v1 *control) {
	*(int *)data = -1;
}
static const struct zwlr_gamma_control_v1_listener gamma_listener = {.gamma_size = on_size, .failed = on_refused};

static int64_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

// Milliseconds until the window is maximized, or the screen is off, or -1 when that does not happen in this time.
static int64_t wait_for(struct program *program, const bool *what, bool value, int64_t most) {
	const int64_t begin = now();
	while (*what != value && now() - begin < most) {
		program_settle(program);
	}
	return *what == value ? now() - begin : -1;
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	char settings[] = "/tmp/luminus-away-XXXXXX";
	const int file = mkstemp(settings);
	CHECK(file >= 0);
	dprintf(file, "away 1 second = maximize on\naway 2 seconds = screens off\nkey super+k = screens off\n");
	close(file);
	struct program *program = program_start_with(words[1], settings);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(films != NULL && powers != NULL);
	struct zwlr_output_power_v1 *power = zwlr_output_power_manager_v1_get_output_power(powers, program->output);
	zwlr_output_power_v1_add_listener(power, &power_listener, NULL);
	struct sheet *red = window_open(program, 400, 300, RED, "Red");

	// A program for the light at night hears whether that can be done. The screens of a test have no table of colors, so
	// it has to be drawn.
	int answer = 0;
	CHECK(colors != NULL);
	struct zwlr_gamma_control_v1 *control =
		zwlr_gamma_control_manager_v1_get_gamma_control(colors, program->output);
	zwlr_gamma_control_v1_add_listener(control, &gamma_listener, &answer);
	program_settle(program);
	CHECK(answer == (program->effects != NULL ? 1 : -1));
	zwlr_gamma_control_v1_destroy(control);

	// Each one in its turn, counted from the last key.
	keys_press(program, 0, KEY_A, 0);
	const int64_t first = wait_for(program, &red->maximized, true, 5000);
	CHECK(first > 700 && on);
	const int64_t second = wait_for(program, &on, false, 5000);
	CHECK(second > 500);

	// Somebody is there again, and it begins anew.
	usleep(600000);
	keys_press(program, 0, KEY_A, 0);
	CHECK(wait_for(program, &on, true, 1000) >= 0);
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(!red->maximized);
	CHECK(wait_for(program, &red->maximized, true, 5000) > 500);
	hand_move(program, 300, 300);

	// Not while a film is seen.
	struct zwp_idle_inhibitor_v1 *film = zwp_idle_inhibit_manager_v1_create_inhibitor(films, red->surface);
	CHECK(wait_for(program, &on, false, 3500) < 0);
	zwp_idle_inhibitor_v1_destroy(film);
	CHECK(wait_for(program, &on, false, 6000) > 500);

	// The same with a key, whose own way up does not switch them on again.
	usleep(600000);
	keys_press(program, 0, KEY_A, 0);
	CHECK(wait_for(program, &on, true, 1000) >= 0);
	keys_press(program, SUPER, KEY_K, 0);
	CHECK(wait_for(program, &on, false, 500) >= 0);
	program_end(program);
	CHECK(unlink(settings) == 0);
	return EXIT_SUCCESS;
}
