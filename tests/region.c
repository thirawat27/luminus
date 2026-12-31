// Parts of the screen with a name, which windows fill and are dropped into: region <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	SUPER = 64,
	SHIFT = 1,
};

// The keys come first, so that the order of the lines does not matter.
#define ALWAYS "titles = no\ngap = 10\nshadows = no\ncorners = 0\nedge pull = 0\nkey super+a = fill region left\n" \
	"key super+b = fill region Middle\nkey super+c = fill region bar\n" \
	"key super+x = if filling region middle then snap up else snap left\n"
#define REGIONS "region left = 0% 0% 33% 100%\nregion middle = 33% 0% 34% 100%\nregion half = 0% 0% 50% 100%\n"

static char path[] = "/tmp/luminus-region-XXXXXX";

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static void change(struct program *program, const char *text) {
	save(text);
	usleep(150000);
	program_settle(program);
}

static bool is(struct program *program, int left, int top, int width, int height) {
	struct shot shot = shot_screen(program);
	int box[4] = {0, 0, -1, -1};
	const bool found = shot_find(&shot, RED, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	if (found && box[0] == left && box[1] == top && box[2] - box[0] + 1 == width && box[3] - box[1] + 1 == height) {
		return true;
	}
	fprintf(stderr, "it is %dx%d at %d,%d\n", box[2] - box[0] + 1, box[3] - box[1] + 1, box[0], box[1]);
	return false;
}

static void hold(struct program *program, uint32_t keys) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, keys, 0, 0, 0);
	program_settle(program);
}

static uint32_t dot(struct program *program, int x, int y) {
	struct shot shot = shot_screen(program);
	const uint32_t found = shot_dot(&shot, x, y);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return found;
}

static void lines(const char *manager) {
	static const struct {
		const char *lines, *wrong; // or NULL
	} all[] = {
		{"key super+a = fill region wide\nregion wide = 0% 0% 66.6% 100%", NULL},
		{"window foot = fill region wide\nregion wide = 100 0 300 100%", NULL},
		{"region key = ctrl", NULL},
		{"\nkey super+a = fill region wde\nregion wide = 0% 0% 66% 100%", "Line 2: There is no region \"wde\". Perhaps it is \"wide\""},
		{"key super+a = fill region wide", "Line 1: There is no region \"wide\". A line \"region wide = "},
		{"key super+a = fill region", "\"fill region\" makes no sense"},
		{"region = 0% 0% 66% 100%", "A region needs a name"},
		{"region left third = 0% 0% 66% 100%", "A region needs a name"},
		{"region wide = 0% 0% 66%", "\"region wide\" needs left, top, width and height"},
		{"region wide = 0% 0% 66% 100% 3", "\"region wide\" needs left, top, width and height"},
		{"region wide = 0%, 0%, 66%, 100%", "\"region wide\" needs left, top, width and height"},
		{"region wide = 50% 0% 66% 100%", "\"region wide\" goes beyond the screen, or is empty"},
		{"region wide = 0 0 0 100%", "\"region wide\" goes beyond the screen, or is empty"},
		{"region wide = -10 0 100 100%", "\"region wide\" goes beyond the screen, or is empty"},
		{"region key = shft", "\"region key\" is either none, shift, ctrl, alt or super"},
		{"regin wide = 0% 0% 66% 100%", "There is no setting \"regin wide\". Perhaps it is \"region\""},
	};
	for (size_t at = 0; at < sizeof(all) / sizeof(all[0]); at++) {
		char words[256], said[1024];
		save(all[at].lines);
		snprintf(words, sizeof(words), "%s check %s", manager, path);
		FILE *pipe = popen(words, "r");
		CHECK(pipe != NULL);
		said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
		const int state = pclose(pipe);
		const bool good = WIFEXITED(state) && WEXITSTATUS(state) == (all[at].wrong != NULL ? 1 : 0) &&
			strstr(said, all[at].wrong != NULL ? all[at].wrong : "Everything is right") != NULL;
		if (!good) {
			fprintf(stderr, "%s\n%s", all[at].lines, said);
		}
		CHECK(good);
	}
}

static void fills(struct program *program) {
	keys_press(program, SUPER, KEY_A, 0);
	CHECK(is(program, 10, 10, 409, 700));
	keys_press(program, SUPER, KEY_B, 0); // With one gap between both.
	CHECK(is(program, 429, 10, 421, 700));
	keys_press(program, SUPER, KEY_X, 0);
	CHECK(is(program, 0, 0, 1280, 720));
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(is(program, 429, 10, 421, 700));
	keys_press(program, SUPER, KEY_DOWN, 0); // It goes back to where it was.
	CHECK(is(program, 540, 260, 200, 200));
	keys_press(program, SUPER, KEY_C, 0);
	CHECK(is(program, 540, 260, 200, 200)); // There is none yet, and the line does nothing.
	keys_press(program, SUPER, KEY_A, 0);
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(is(program, 540, 260, 200, 200));

	// The one of this name may be somewhere else from now on, and its window goes there.
	keys_press(program, SUPER, KEY_A, 0);
	change(program, ALWAYS "region bar = 0 500 100% 100\nregion left = 50% 50% 50% 50%\n");
	CHECK(is(program, 645, 365, 625, 345));
	keys_press(program, SUPER, KEY_C, 0);
	CHECK(is(program, 10, 510, 1260, 100));
	keys_press(program, SUPER, KEY_A, 0);
	change(program, ALWAYS); // Without its line the window stays where it is.
	CHECK(is(program, 645, 365, 625, 345));
	change(program, ALWAYS REGIONS);
	CHECK(is(program, 10, 10, 409, 700));
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(is(program, 540, 260, 200, 200));
}

static void drops(struct program *program) {
	hand_move(program, 640, 360);
	hold(program, SUPER);
	hand_press(program, true);
	const uint32_t ground = dot(program, 700, 100);
	hand_move(program, 600, 360);
	CHECK(dot(program, 700, 100) == ground);
	hold(program, SHIFT);
	hand_move(program, 560, 360);
	CHECK(dot(program, 440, 100) != ground && dot(program, 840, 100) != ground && dot(program, 860, 100) == ground &&
		dot(program, 400, 100) == ground); // The smaller one of two.
	hold(program, 0);
	hand_move(program, 561, 360);
	CHECK(dot(program, 700, 100) == ground);
	hold(program, SHIFT);
	hand_move(program, 562, 360);
	hand_press(program, false);
	hold(program, 0);
	CHECK(is(program, 429, 10, 421, 700) && dot(program, 200, 100) == ground);
	// It comes off as it was.
	hold(program, SUPER);
	hand_press(program, true);
	hand_move(program, 1000, 360);
	hold(program, SHIFT);
	hand_move(program, 1001, 360); // There is no region.
	hand_press(program, false);
	hold(program, 0);
	int box[4];
	struct shot shot = shot_screen(program);
	CHECK(shot_find(&shot, RED, box) && box[2] - box[0] == 199 && box[3] - box[1] == 199);

	change(program, ALWAYS REGIONS "region key = ctrl\n");
	hand_move(program, (box[0] + box[2]) / 2, (box[1] + box[3]) / 2);
	hold(program, SUPER);
	hand_press(program, true);
	hold(program, SHIFT);
	hand_move(program, 200, 300);
	hand_press(program, false);
	hold(program, 0);
	shot = shot_screen(program);
	CHECK(shot_find(&shot, RED, box) && box[2] - box[0] == 199);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	lines(words[1]);
	save(ALWAYS REGIONS);
	struct program *program = program_start_with(words[1], path);
	window_open(program, 200, 200, RED, "red");
	CHECK(is(program, 540, 260, 200, 200));
	fills(program);
	drops(program);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
