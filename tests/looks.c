// What somebody can choose about titles and lines: looks <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	GROUND = 0xff203040,
	UNUSED = 0xff405060,
	LINE = 0xffff00ff,
	LINE_UNUSED = 0xff800080,
	SUPER = 64,
};

#define COLORS "title color = #203040\ntitle buttons = #00ffff\nline color = #ff00ff\ncorners = 0\nshadows = no\n" \
	"edge pull = 0\ntitle text = no\n"

static char path[] = "/tmp/luminus-looks-XXXXXX";

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static void change(struct program *program, const char *text) {
	save(text);
	usleep(150000);
	program_settle(program);
}

static bool find(struct program *program, uint32_t color, int box[4]) {
	struct shot shot = shot_screen(program);
	const bool found = shot_find(&shot, color, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return found;
}

static bool is(struct program *program, uint32_t color, int left, int top, int width, int height) {
	int box[4] = {0, 0, -1, -1};
	if (find(program, color, box) && box[0] == left && box[1] == top && box[2] - box[0] + 1 == width &&
			box[3] - box[1] + 1 == height) {
		return true;
	}
	fprintf(stderr, "%08x is %dx%d at %d,%d\n", color, box[2] - box[0] + 1, box[3] - box[1] + 1, box[0], box[1]);
	return false;
}

static bool is_away(struct program *program, uint32_t color) {
	int box[4];
	return !find(program, color, box);
}

// How many dots have another color than the ground, in this part of the screen.
static int drawn(struct program *program, int left, int top, int width, int height) {
	struct shot shot = shot_screen(program);
	int count = 0;
	for (int y = top; y < top + height; y++) {
		for (int x = left; x < left + width; x++) {
			count += shot_dot(&shot, x, y) != GROUND;
		}
	}
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return count;
}

static void click(struct program *program, int x, int y) {
	hand_move(program, x, y);
	hand_press(program, true);
	hand_press(program, false);
	hand_move(program, 5, 5);
}

static void lines(const char *manager) {
	static const struct {
		const char *line, *wrong; // or NULL
	} all[] = {
		{"title left = close", NULL},
		{"title left =", NULL},
		{"Title Right = Menu, on-top ,roll", NULL},
		{"title color unused =", NULL},
		{"title color unused = #123456", NULL},
		{"line width = 0", NULL},
		{"title left = clse", "\"title left\" knows no button \"clse\". Perhaps it is \"close\""},
		{"title left = hide, close, hide", "\"title left\" has \"hide\" twice"},
		{"title right = zzzzzzzz", "\"title right\" has to be a list of hide, fill, close"},
		{"title right = hide,", "\"title right\" "},
		{"title lefft = hide", "There is no setting \"title lefft\". Perhaps it is \"title left\""},
		{"title color =", "\"title color\" has to be a color"},
		{"line width = 21", "\"line width\" has to be a number from 0 to 20"},
	};
	for (size_t at = 0; at < sizeof(all) / sizeof(all[0]); at++) {
		char words[256], said[1024];
		save(all[at].line);
		snprintf(words, sizeof(words), "%s check %s", manager, path);
		FILE *pipe = popen(words, "r");
		CHECK(pipe != NULL);
		said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
		const int state = pclose(pipe);
		const bool good = WIFEXITED(state) && WEXITSTATUS(state) == (all[at].wrong != NULL ? 1 : 0) &&
			strstr(said, all[at].wrong != NULL ? all[at].wrong : "Everything is right") != NULL;
		if (!good) {
			fprintf(stderr, "%s\n%s", all[at].line, said);
		}
		CHECK(good);
	}
}

// A button is 30 wide, 2 beside the next one, and 8 from the end of the window.
static void buttons(struct program *program) {
	enum { Y = 210, LEFT = 440 + 8 + 15, RIGHT = 840 - 8 - 2 - 15, STEP = 32 };
	change(program, COLORS "title left = close, roll\ntitle right = everywhere, on-top\n");
	struct sheet *red = window_open(program, 400, 300, RED, "Red");
	CHECK(is(program, RED, 440, 228, 400, 300));
	CHECK(drawn(program, LEFT - 6, Y - 6, 12, 12) > 10 && drawn(program, LEFT + STEP - 6, Y - 6, 12, 12) > 5);
	CHECK(drawn(program, RIGHT - 6, Y - 6, 12, 12) > 10 && drawn(program, RIGHT - STEP - 6, Y - 6, 12, 12) > 10);
	CHECK(drawn(program, LEFT + STEP + 20, 192, RIGHT - LEFT - 2 * STEP - 40, 36) == 0);

	click(program, LEFT + STEP, Y);
	CHECK(is_away(program, RED) && !is_away(program, GROUND));
	click(program, LEFT + STEP, Y);
	CHECK(is(program, RED, 440, 228, 400, 300));
	// It stays in front of another one that comes, and the sign says so.
	const int before = drawn(program, RIGHT - 8, Y - 8, 16, 16);
	click(program, RIGHT, Y);
	CHECK(drawn(program, RIGHT - 8, Y - 8, 16, 16) > before);
	struct sheet *green = window_open(program, 400, 300, GREEN, "Green");
	CHECK(green->active && is(program, RED, 440, 228, 400, 300));
	sheet_close(green);
	click(program, RIGHT - STEP, Y);
	keys_press(program, SUPER, KEY_2, 0);
	CHECK(is(program, RED, 440, 228, 400, 300));
	click(program, 442, Y); // The end of the window belongs to the first one.
	CHECK(red->closed);
	sheet_close(red);

	// Where there is no room for both ends, the right one stays.
	struct sheet *narrow = window_open(program, 100, 300, RED, "Narrow");
	int box[4];
	CHECK(find(program, RED, box));
	click(program, box[0] + 10, box[1] - 18);
	CHECK(!narrow->closed && !is_away(program, RED));
	sheet_close(narrow);
	change(program, COLORS "title right =\n");
	red = window_open(program, 400, 300, RED, "Red");
	CHECK(drawn(program, 440, 192, 400, 36) == 0);
	sheet_close(red);
}

static void colors(struct program *program) {
	change(program, COLORS "title color unused = #405060\nline color unused = #800080\ntitle right =\nline width = 5\n");
	struct sheet *red = window_open(program, 400, 300, RED, "Red");
	int box[4];
	CHECK(find(program, RED, box));
	const int left = box[0], top = box[1];
	CHECK(is(program, LINE, left - 5, top - 41, 410, 346) && is(program, GROUND, left, top - 36, 400, 36));
	CHECK(is_away(program, UNUSED) && is_away(program, LINE_UNUSED));
	struct sheet *green = window_open(program, 100, 100, GREEN, "Green");
	CHECK(green->active && is(program, UNUSED, left, top - 36, 400, 36) && is(program, LINE_UNUSED, left - 5, top - 41, 410, 346));
	sheet_close(green);
	CHECK(is_away(program, UNUSED) && is_away(program, LINE_UNUSED));
	// The whole line can be held, and without one the window still can be.
	hand_move(program, left + 402, top + 100);
	hand_press(program, true);
	hand_move(program, left + 422, top + 100);
	hand_press(program, false);
	CHECK(red->width == 420);
	change(program, COLORS "title right =\nline width = 0\n");
	CHECK(is_away(program, LINE));
	hand_move(program, left + 422, top + 100);
	hand_press(program, true);
	hand_move(program, left + 402, top + 100);
	hand_press(program, false);
	CHECK(red->width == 400);
	sheet_close(red);
}

static void filled(struct program *program) {
	change(program, COLORS "title filled = no\n");
	struct sheet *red = window_open(program, 400, 300, RED, "Red");
	keys_press(program, SUPER, KEY_UP, 0);
	CHECK(red->maximized && is(program, RED, 0, 0, 1280, 720) && is_away(program, GROUND));
	// With tabs nobody could go from one to the other without it.
	struct sheet *green = window_open(program, 400, 300, GREEN, "Green");
	keys_press(program, SUPER, KEY_G, 0);
	CHECK(green->maximized && is(program, GREEN, 0, 36, 1280, 684));
	sheet_close(green);
	CHECK(is(program, RED, 0, 0, 1280, 720));
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(!red->maximized && !is_away(program, GROUND) && red->width == 400);
	keys_press(program, SUPER, KEY_UP, 0);
	change(program, COLORS);
	CHECK(is(program, RED, 0, 36, 1280, 684));
	sheet_close(red);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	lines(words[1]);
	save(COLORS);
	struct program *program = program_start_with(words[1], path);
	program->wants_frames = true;
	buttons(program);
	colors(program);
	filled(program);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
