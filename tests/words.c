// The names of windows on titles that nobody else draws: words <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <unistd.h>

#include "program.h"
#include "xdg-shell-client.h"

enum {
	SUPER = 64,
	LEFT = 440, // the window of 400 x 300 is here, with its title above it
	TOP = 192,
	WIDE = 400,
	HIGH = 36,
	BUTTONS = 104, // at the right end
};

static const uint32_t RED = 0xffff0000, GREEN = 0xff00ff00, GROUND = 0xff203040;
static char path[] = "/tmp/luminus-words-XXXXXX";
static const char usual[] = "title color = #203040\ntitle buttons = #00ffff\ncorners = 0\nshadows = no\n";

static void write_settings(const char *more) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "%s%s", usual, more) >= 0 && fclose(file) == 0);
}

struct place {
	int count, first, last; // dots of another color than the ground, and the columns where they begin and end
	unsigned sum; // another one for another picture
};

static struct place letters(struct program *program, int left, int width) {
	struct shot shot = shot_screen(program);
	struct place place = {.first = -1};
	for (int x = left; x < left + width; x++) {
		for (int y = TOP; y < TOP + HIGH; y++) {
			const uint32_t dot = shot_dot(&shot, x, y);
			place.sum = place.sum * 31 + dot;
			if (dot != GROUND) {
				place.count++;
				place.first = place.first < 0 ? x : place.first;
				place.last = x;
			}
		}
	}
	return place;
}

static struct place name(struct program *program) {
	return letters(program, LEFT, WIDE - BUTTONS);
}

static void call(struct sheet *sheet, const char *title) {
	xdg_toplevel_set_title(sheet->toplevel, title);
	program_settle(sheet->program);
	program_settle(sheet->program);
}

// Until the settings count.
static struct place changes(struct program *program, struct place last) {
	struct place now = name(program);
	for (int times = 0; times < 60 && now.sum == last.sum; times++) {
		usleep(50000);
		program_settle(program);
		now = name(program);
	}
	CHECK(now.sum != last.sum);
	return now;
}

static void names(struct program *program) {
	struct sheet *red = window_open(program, WIDE, 300, RED, "Letters");
	const struct place first = name(program);
	CHECK(first.count > 100);
	// In the middle of the window.
	const int middle = (first.first + first.last) / 2;
	CHECK(middle >= LEFT + WIDE / 2 - 3 && middle <= LEFT + WIDE / 2 + 3);
	call(red, "Something else");
	const struct place second = name(program);
	CHECK(second.sum != first.sum && second.last - second.first > first.last - first.first);
	call(red, "Letters");
	CHECK(name(program).sum == first.sum);
	call(red, "");
	CHECK(name(program).count == 0);

	// Too long for its place: it ends before the buttons, which stay as they are.
	const struct place before = letters(program, LEFT + WIDE - BUTTONS, BUTTONS);
	char text[4000];
	memset(text, 'W', sizeof(text));
	text[sizeof(text) - 1] = '\0';
	call(red, text);
	const struct place full = name(program);
	CHECK(full.first < LEFT + 20 && full.last > LEFT + 260 && full.last < LEFT + WIDE - BUTTONS);
	CHECK(letters(program, LEFT + WIDE - BUTTONS, BUTTONS).sum == before.sum);

	// Any language, and signs that are orders for others.
	static const char *const some[] = {"ภาษาไทย ที่นี่", "日本語 العربية עברית", "one\ntwo\tthree\r\x1b[31m", "🙂🇹🇭", "\u202e\u2066 turned"};
	for (size_t at = 0; at < sizeof(some) / sizeof(some[0]); at++) {
		call(red, some[at]);
		CHECK(name(program).count > 50);
	}
	// Many of them at once: the last one counts.
	for (int times = 0; times < 20000; times++) {
		snprintf(text, sizeof(text), "Name %d", times);
		xdg_toplevel_set_title(red->toplevel, text);
		if (times % 1000 == 0) {
			program_settle(program);
		}
	}
	call(red, "Letters");
	CHECK(name(program).sum == first.sum);

	write_settings("title text = left\n");
	const struct place left = changes(program, first);
	CHECK(left.first >= LEFT + 6 && left.first <= LEFT + 20 && left.count > 100);
	write_settings("title text = left\nfont = Sans Bold 16\n");
	const struct place large = changes(program, left);
	CHECK(large.last - large.first > (left.last - left.first) * 5 / 4);
	write_settings("title text = no\n");
	const struct place none = changes(program, large);
	CHECK(none.count == 0);
	write_settings("");
	CHECK(changes(program, none).sum == first.sum);
	sheet_close(red);
}

static void tabs(struct program *program) {
	struct sheet *red = window_open(program, WIDE, 300, RED, "Red");
	struct sheet *green = window_open(program, WIDE, 300, GREEN, "Green");
	hand_move(program, 0, 0);
	keys_press(program, SUPER, KEY_G, 0);
	struct shot shot = shot_screen(program);
	int box[4];
	CHECK(green->active && shot_find(&shot, GREEN, box));
	const int left = box[0], middle = box[1] - 18;
	// Each tab has one color but for its name.
	int dots[2] = {0, 0};
	const int each = (WIDE - 8 - 36 - BUTTONS) / 2;
	for (int tab = 0; tab < 2; tab++) {
		const uint32_t ground = shot_dot(&shot, left + 8 + tab * each + each - 8, middle);
		for (int x = 0; x < each - 16; x++) {
			for (int y = -6; y < 6; y++) {
				dots[tab] += shot_dot(&shot, left + 8 + tab * each + 6 + x, middle + y) != ground;
			}
		}
	}
	CHECK(dots[0] > 30 && dots[1] > 30);
	sheet_close(red);
	sheet_close(green);
	program_settle(program);
	// No room for any.
	struct sheet *narrow = window_open(program, 60, 60, RED, "A long name for a small window");
	program_settle(program);
	sheet_close(narrow);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	write_settings("");
	struct program *program = program_start_with(words[1], path);
	program->wants_frames = true;
	names(program);
	tabs(program);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
