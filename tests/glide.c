// Windows that go to their new place within a moment, or at once: glide <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "program.h"

enum {
	RED = 0xffff0000,
	SUPER = 64,
};

static char path[] = "/tmp/luminus-glide-XXXXXX";

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static int left_of(struct program *program) {
	struct shot shot = shot_screen(program);
	int box[4];
	CHECK(shot_find(&shot, RED, box));
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return box[0];
}

// Whether it was seen on its way from one half to the other. It arrives in any case.
static bool moves(struct program *program, uint32_t key, int goal) {
	bool between = false;
	keys_press(program, SUPER, key, 0);
	for (int times = 0; times < 1000; times++) {
		const int left = left_of(program);
		between = between || (left > 10 && left < 645);
		if (left == goal && times > 0) {
			usleep(30000);
			CHECK(left_of(program) == goal);
			return between;
		}
		usleep(2000);
	}
	fprintf(stderr, "it is at %d\n", left_of(program));
	CHECK(false);
	return false;
}

int main(int count, char *words[]) {
	CHECK(count == 2 && setenv("LUMINUS_STILL", "0", 1) == 0);
	close(mkstemp(path));
	save("titles = no\ngap = 10\nanimations = yes\nanimation open = off\nanimation snap = glide, 1500 ms\n");
	struct program *program = program_start_with(words[1], path);
	struct sheet *red = window_open(program, 200, 200, RED, "red");
	CHECK(left_of(program) == 540);
	// A slow computer needs longer for one picture than the usual way takes, so it is seen on a long one.
	const bool left = moves(program, KEY_LEFT, 10), right = moves(program, KEY_RIGHT, 645);
	CHECK(left || right);
	save("titles = no\ngap = 10\nanimations = yes\nanimation open = off\n");
	usleep(150000);
	program_settle(program);
	for (int times = 0; times < 9; times++) {
		moves(program, KEY_LEFT, 10);
		moves(program, KEY_RIGHT, 645);
	}

	// A click is for what is there in the end, and somebody who moves it has it at once.
	keys_press(program, SUPER, KEY_LEFT, 0);
	keys_press(program, SUPER, KEY_RIGHT, 0);
	hand_move(program, 700, 100);
	hand_press(program, true);
	hand_press(program, false);
	CHECK(left_of(program) == 645 && program->pointed == red->surface);

	save("titles = no\ngap = 10\nanimations = no\n");
	usleep(150000);
	program_settle(program);
	for (int times = 0; times < 10; times++) {
		keys_press(program, SUPER, KEY_LEFT, 0);
		CHECK(left_of(program) == 10);
		keys_press(program, SUPER, KEY_RIGHT, 0);
		CHECK(left_of(program) == 645);
	}
	// One that goes away on its way does no harm.
	save("titles = no\ngap = 10\nanimations = yes\nanimation open = off\n");
	usleep(150000);
	program_settle(program);
	keys_press(program, SUPER, KEY_LEFT, 0);
	sheet_close(red);
	program_settle(program);
	usleep(150000);
	program_settle(program);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
