// A graphics card that was reset: renew <luminus>
// There is no card here. It is only told that one was lost, so that everything is made anew.
#define _GNU_SOURCE
#include <signal.h>
#include <time.h>

#include "luminus-trial-v1-client.h"
#include "program.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
};

static struct luminus_trial_v1 *trial;

static bool is_seen(struct program *program, uint32_t color) {
	int box[4];
	const struct shot shot = shot_screen(program);
	return shot_find(&shot, color, box);
}

static void lose(struct program *program) {
	luminus_trial_v1_lose_card(trial);
	program_settle(program);
	nanosleep(&(struct timespec){.tv_nsec = 100000000}, NULL);
	program_settle(program);
}

static void act(const char *manager, const char *what) {
	char line[256];
	snprintf(line, sizeof(line), "%s do %s", manager, what);
	CHECK(system(line) == 0);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	struct program *program = program_start(words[1]);
	trial = wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 2);
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	struct ext_foreign_toplevel_handle_v1 *name = program->last_name;
	CHECK(is_seen(program, RED));
	struct shot picture = shot_window(program, name);
	CHECK(shot_dot(&picture, 10, 10) == RED);

	// What lay in the card is gone, until the program paints it again.
	lose(program);
	CHECK(!is_seen(program, RED));
	sheet_paint(red);
	program_settle(program);
	CHECK(is_seen(program, RED));
	picture = shot_window(program, name);
	CHECK(picture.width == 400 && shot_dot(&picture, 10, 10) == RED);

	// The same while the magnifier is on, and with another screen that comes after it.
	act(words[1], "zoom in");
	CHECK(is_seen(program, RED));
	lose(program);
	lose(program);
	sheet_paint(red);
	program_settle(program);
	CHECK(is_seen(program, RED));
	act(words[1], "zoom off");
	hand_move(program, 640, 360);
	CHECK(program->pointed == red->surface);
	CHECK(kill(program->manager, SIGUSR1) == 0);
	program_settle(program);
	lose(program);
	struct sheet *green = window_open(program, 200, 100, GREEN, "green");
	sheet_paint(red);
	program_settle(program);
	CHECK(is_seen(program, RED) && is_seen(program, GREEN));
	CHECK(green->active);
	program_end(program);
	return EXIT_SUCCESS;
}
