// What is seen when windows come, go and move, and that nothing else waits for it: motions <luminus> [part]
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	SUPER = 64,
};

static char path[] = "/tmp/luminus-motions-XXXXXX";
static const char *manager;
static char said[1 << 17];

static void change(struct program *program, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "titles = no\ngap = 0\nshadows = no\nanimations = yes\n%s", text) > 0 && fclose(file) == 0);
	usleep(150000);
	program_settle(program);
}

static int ask(struct program *program, const char *words) {
	char line[256];
	snprintf(line, sizeof(line), "%s %s 2>&1", manager, words);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	const int state = pclose(pipe);
	program_settle(program);
	return WIFEXITED(state) ? WEXITSTATUS(state) : -1;
}

static void tell(struct program *program, const char *words) {
	if (ask(program, words) != 0) {
		fprintf(stderr, "%s: %s\n", words, said);
		exit(EXIT_FAILURE);
	}
}

static uint32_t dot_at(struct program *program, int x, int y) {
	struct shot shot = shot_screen(program);
	const uint32_t dot = shot_dot(&shot, x, y);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return dot;
}

static int red_of(uint32_t dot) {
	return (int)(dot >> 16 & 0xff);
}

static int green_of(uint32_t dot) {
	return (int)(dot >> 8 & 0xff);
}

static bool finds(struct program *program, uint32_t color, int box[4]) {
	struct shot shot = shot_screen(program);
	const bool found = shot_find(&shot, color, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return found;
}

static unsigned long drawn(struct program *program) {
	tell(program, "get frames");
	const char *count = strstr(said, "\"drawn\":");
	CHECK(count != NULL);
	return strtoul(count + strlen("\"drawn\":"), NULL, 10);
}

// Nothing is drawn while nothing moves.
static void rests(struct program *program) {
	usleep(100000);
	const unsigned long before = drawn(program);
	usleep(400000);
	CHECK(drawn(program) == before);
}

// Every motion with every event that it is for, as the program itself tells them

static bool next_word(const char **at, const char *before, char word[32]) {
	const char *begin = strstr(*at, before);
	if (begin == NULL) {
		return false;
	}
	begin += strlen(before);
	const size_t length = strcspn(begin, "\"");
	CHECK(length < 32);
	memcpy(word, begin, length);
	word[length] = '\0';
	*at = begin + length;
	return true;
}

static void all_of_them(struct program *program) {
	static const char *const own = "motion leap = 0%: at window\nmotion leap = 40%: at window 0 -60, size 70%, corners 24, tint 50%\n"
		"motion leap = 100%: at goal, size 10%, clear 100%, shadow 0%\n";
	static char all[1 << 17];
	char text[8192], motion[32], event[32], words[64];
	int box[4], played = 0;
	change(program, own);
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	usleep(300000);
	CHECK(finds(program, RED, box));
	tell(program, "get animations");
	strcpy(all, said);
	const char *motions = strstr(all, "\"motions\":[");
	CHECK(motions != NULL);
	while (next_word(&motions, "{\"motion\":\"", motion)) {
		// All events that take it have it now.
		size_t length = (size_t)snprintf(text, sizeof(text), "%sanimation speed = 200\n", own);
		char with[40];
		snprintf(with, sizeof(with), "\"%s\"", motion);
		const char *at = all;
		while (next_word(&at, "{\"event\":\"", event)) {
			const char *can = strstr(at, "\"can\":["), *end = strchr(can, ']');
			const char *has = strstr(can, with);
			if (has != NULL && has < end) {
				length += (size_t)snprintf(text + length, sizeof(text) - length, "animation %s = %s, 60 ms\n", event, motion);
			}
		}
		change(program, text);
		for (const char *line = text; (line = strstr(line, "\nanimation ")) != NULL; line++) {
			if (sscanf(line, "\nanimation %31s = %*s", event) != 1 || strcmp(event, "speed") == 0) {
				continue;
			}
			snprintf(words, sizeof(words), "do animation %s", event);
			const unsigned long before = drawn(program);
			tell(program, words);
			usleep(50000);
			const unsigned long after = drawn(program);
			if (strcmp(motion, "off") != 0 && after <= before) {
				fprintf(stderr, "nothing is seen of %s with %s\n", event, motion);
				exit(EXIT_FAILURE);
			}
			played++;
		}
		// And it is as it was before.
		int now[4];
		usleep(50000);
		CHECK(finds(program, RED, now) && memcmp(now, box, sizeof(box)) == 0);
	}
	fprintf(stderr, "%d were played\n", played);
	CHECK(played > 50);
	CHECK(ask(program, "do animation opne") != 0 && strstr(said, "Perhaps it is \"open\"") != NULL);
	sheet_close(red);
	rests(program);
}

// Coming and going

// One that comes from below is not where it belongs yet, but its keys are.
static void come_up(struct program *program) {
	int box[4];
	change(program, "animation open = rise, 1500 ms, curve linear, far 200\n");
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	CHECK(program->typed == red->surface);
	usleep(700000);
	const uint32_t above = dot_at(program, 640, 262), below = dot_at(program, 640, 480);
	CHECK(red_of(above) < 20 && red_of(below) > 40);
	usleep(1100000);
	CHECK(finds(program, RED, box) && box[1] < 262 && box[3] < 480);
	sheet_close(red);
}

// What a rule does with a new window is done before it is seen to open, and takes nothing away from that.
static void by_rule(struct program *program) {
	int box[4];
	change(program, "animation close = off\nanimation open = fade, 4000 ms, curve linear\nanimation maximize = glide, 100 ms\n"
		"window large = maximize\nwindow away = workspace 2\n");
	struct sheet *large = window_open_as(program, "large", 300, 200, RED, "large");
	usleep(700000);
	const int red = red_of(dot_at(program, 640, 360));
	CHECK(red > 20 && red < 250);
	usleep(4000000);
	CHECK(finds(program, RED, box) && box[0] == 0 && box[1] == 0 && box[2] == 1279 && box[3] == 719);
	sheet_close(large);
	struct sheet *away = window_open_as(program, "away", 300, 200, RED, "away");
	usleep(700000);
	CHECK(red_of(dot_at(program, 640, 360)) < 30);
	sheet_close(away);
	rests(program);
}

static void come_and_go(struct program *program) {
	change(program, "animation open = fade, 1500 ms, curve linear\nanimation close = fade, 1500 ms, curve linear\n");
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	const uint32_t first = dot_at(program, 640, 360);
	CHECK(red_of(first) < 200);
	CHECK(program->typed == red->surface); // It can be used already.
	hand_move(program, 640, 360);
	CHECK(program->pointed == red->surface);
	usleep(500000);
	CHECK(red_of(dot_at(program, 640, 360)) > red_of(first));
	usleep(1200000);
	CHECK(dot_at(program, 640, 360) == RED);
	rests(program);

	// The window is gone for everybody, and only its picture goes slowly.
	struct sheet *green = window_open(program, 300, 200, GREEN, "green");
	usleep(1700000);
	CHECK(dot_at(program, 640, 360) == GREEN);
	sheet_close(green);
	hand_move(program, 641, 361);
	CHECK(program->typed == red->surface && program->pointed == red->surface);
	const uint32_t going = dot_at(program, 640, 360);
	CHECK(green_of(going) > 60);
	usleep(1700000);
	CHECK(dot_at(program, 640, 360) == RED);
	sheet_close(red);
	usleep(1700000);
	rests(program);
}

// To the lower edge of the screen and back, and no step is a jump.
static void turn_back(struct program *program) {
	int box[4];
	change(program, "animation open = off\nanimation minimize = shrink, 3000 ms, curve linear, clear 0%\n"
		"animation restore = shrink, 3000 ms, curve linear, clear 0%\n");
	struct sheet *green = window_open(program, 1280, 720, GREEN, "green");
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	CHECK(finds(program, RED, box) && box[2] - box[0] == 399);
	tell(program, "do hide on");
	CHECK(program->typed == green->surface);
	hand_move(program, 640, 360);
	CHECK(program->pointed == green->surface); // Nobody can click on the picture.
	int width = 400;
	for (int times = 0; times < 4; times++) {
		usleep(60000);
		CHECK(finds(program, RED, box));
		const int now = box[2] - box[0] + 1;
		CHECK(now < width + 1 && now > 100 && box[1] > 200);
		width = now;
	}
	CHECK(width < 395);
	tell(program, "do each title red do raise");
	tell(program, "do each title red do hide off");
	CHECK(finds(program, RED, box));
	const int back = box[2] - box[0] + 1;
	fprintf(stderr, "it turned back at %d, and was %d wide then\n", width, back);
	CHECK(abs(back - width) < 120); // as fast as it was, and not from one end
	usleep(3200000);
	CHECK(finds(program, RED, box));
	fprintf(stderr, "in the end it is from %d to %d\n", box[0], box[2]);
	CHECK(box[2] - box[0] == 399);

	// It ends well, whatever goes away meanwhile.
	tell(program, "do each program '*' do hide on");
	sheet_close(red);
	sheet_close(green);
	usleep(100000);
	change(program, "animation minimize = shrink, 1500 ms\n");
	CHECK(!finds(program, RED, box) && !finds(program, GREEN, box));
	rests(program);
}

static struct ext_session_lock_manager_v1 *locks;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface,
		uint32_t version) {
	if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};
static void on_locked(void *data, struct ext_session_lock_v1 *lock) {
}
static void on_finished(void *data, struct ext_session_lock_v1 *lock) {
}
static const struct ext_session_lock_v1_listener lock_listener = {.locked = on_locked, .finished = on_finished};

// Nobody sees a picture of a window while the screens are locked.
static void lock(struct program *program) {
	change(program, "animation open = off\nanimation close = fade, 1500 ms\nanimation minimize = fade, 1500 ms\n"
		"animation lock = fade, 300 ms\n");
	struct sheet *red = window_open(program, 1280, 720, RED, "red");
	struct sheet *other = window_open(program, 1280, 720, RED, "other");
	tell(program, "do hide on");
	sheet_close(other);
	CHECK(red_of(dot_at(program, 640, 360)) > 100);
	struct ext_session_lock_v1 *held = ext_session_lock_manager_v1_lock(locks);
	ext_session_lock_v1_add_listener(held, &lock_listener, NULL);
	usleep(100000);
	program_settle(program);
	CHECK(red_of(dot_at(program, 640, 360)) == 0);
	ext_session_lock_v1_unlock_and_destroy(held);
	program_settle(program);
	usleep(400000);
	CHECK(dot_at(program, 640, 360) == RED);
	sheet_close(red);
}

// Which line counts

static bool is_slow(struct program *program, const char *name) {
	struct sheet *sheet = window_open_as(program, name, 300, 200, RED, "red");
	const bool slow = dot_at(program, 640, 360) != RED;
	sheet_close(sheet);
	return slow;
}

static void levels(struct program *program) {
	const char *const slow = "animation close = off\nanimation open = fade, 1500 ms\n";
	char text[512];
	change(program, slow);
	CHECK(is_slow(program, "one"));
	snprintf(text, sizeof(text), "%sscreen * = animation open off\n", slow);
	change(program, text);
	CHECK(!is_slow(program, "one"));
	snprintf(text, sizeof(text), "%sscreen * = animation open off\nworkspace 1 = animation open fade, 1500 ms, curve linear\n", slow);
	change(program, text);
	CHECK(is_slow(program, "one"));
	snprintf(text, sizeof(text), "%sscreen * = animation open off\nworkspace 1 = animation open fade, 1500 ms\n"
		"window one = animation open off\nwindow two = animation off\nwindow three = maximize, animation open fade, 1500 ms\n", slow);
	change(program, text);
	CHECK(!is_slow(program, "one") && !is_slow(program, "two") && is_slow(program, "three") && is_slow(program, "four"));
	// The later one of two lines, and nothing at all when nobody wants any.
	snprintf(text, sizeof(text), "%swindow one = animation open off\nwindow o* = animation open fade, 1500 ms\n", slow);
	change(program, text);
	CHECK(is_slow(program, "one"));
	snprintf(text, sizeof(text), "%sanimations = no\nwindow one = animation on, animation open fade, 1500 ms\n", slow);
	change(program, text);
	CHECK(!is_slow(program, "one"));
}

// Lines that are wrong, each of which is told with its number, and none of which changes anything

static void lines(struct program *program) {
	static const char *const wrong[] = {"animations = perhaps", "animation speed = 0", "animation speed = 99999999999999999999",
		"animation open = jump", "animation jump = fade", "animation open = fade, 99999999 ms", "animation open = fade, -5 ms",
		"animation open = fade, 0 ms", "animation open = fade, curve nothing", "animation open = pop, from 900%",
		"animation open = pop, from nan", "animation open = pop, far 3", "animation open = slide, way nowhere",
		"animation open = glide", "animation minimize = rise, far 999999999999", "animation open =", "curve = 1",
		"curve soft = 0.1 0.2 0.3 0.4", "curve mine = bezier 0.1 0.2 nan 1", "curve mine = bezier 5 0 0 1",
		"curve mine = spring 0 0 0", "curve mine = spring 1e99 1 1", "motion fade = 100%: size 50%",
		"motion mine = 100%: size -3%", "motion mine = 200%: size 50%", "motion mine = 50%: wings 3", "motion mine =",
		"window a = animation open jump", "workspace 1 = animation nothing fade",
		"screen * = animation open fade, curve nothing"};
	static const char *const right[] = {"animations = auto", "animation speed = 10", "animation speed = 1000",
		"animation open = fade, 1 ms", "animation open = fade, 5000 ms", "animation open = pop, from 1%",
		"animation open = pop, from 400%", "animation open = rise, far 10000", "curve mine = bezier 0 0 1 1",
		"curve mine = spring 10000 0.1 0.1", "motion mine = 100%: at goal, size 10%", "window a = animation off",
		"workspace 1 = animation speed 50", "screen * = animation workspace fade, 100 ms"};
	char own[] = "/tmp/luminus-lines-XXXXXX", words[64], number[32];
	close(mkstemp(own));
	snprintf(words, sizeof(words), "check %s", own);
	FILE *file = fopen(own, "w");
	for (size_t at = 0; at < sizeof(wrong) / sizeof(wrong[0]); at++) {
		CHECK(fprintf(file, "%s\n", wrong[at]) > 0);
	}
	CHECK(fclose(file) == 0 && ask(program, words) == 1);
	for (size_t at = 0; at < sizeof(wrong) / sizeof(wrong[0]); at++) {
		snprintf(number, sizeof(number), "Line %zu: ", at + 1);
		if (strstr(said, number) == NULL) {
			fprintf(stderr, "nothing is said of \"%s\"\n", wrong[at]);
			exit(EXIT_FAILURE);
		}
	}
	for (size_t at = 0; at < sizeof(right) / sizeof(right[0]); at++) {
		file = fopen(own, "w");
		CHECK(file != NULL && fprintf(file, "%s\n", right[at]) > 0 && fclose(file) == 0);
		tell(program, words);
	}
	unlink(own);
	change(program, "animation close = off\nanimation open = fade, 1500 ms\nanimation open = jump\n");
	CHECK(is_slow(program, "one"));
}

// What moves while the file is saved is where it belongs at once, and the next one moves as the file says.
static void save(struct program *program) {
	int box[4];
	change(program, "animation open = rise, 5000 ms, curve linear, far 300\n");
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	usleep(200000);
	CHECK(dot_at(program, 640, 262) != RED);
	change(program, "animation open = off\nanimation close = off\n");
	CHECK(finds(program, RED, box) && box[1] == 260 && box[3] == 459 && program->typed == red->surface);
	rests(program);
	sheet_close(red);
	CHECK(!is_slow(program, "one"));
}

// Nothing moves by itself, whatever the file says.
static void still(struct program *program) {
	change(program, "animation open = fade, 5000 ms\nanimation close = fade, 5000 ms\n");
	CHECK(!is_slow(program, "one"));
	CHECK(red_of(dot_at(program, 640, 360)) < 30);
	tell(program, "get animations");
	CHECK(strncmp(said, "{\"on\":false", strlen("{\"on\":false")) == 0);
	rests(program);
}

// Many at once, and screens that come and go

static void crowd(struct program *program) {
	enum { MANY = 36 };
	struct sheet *sheets[MANY];
	change(program, "animation open = pop, 80 ms\nanimation show-desktop = shrink, 300 ms\nanimation close = shrink, 200 ms\n");
	for (int at = 0; at < MANY; at++) {
		sheets[at] = window_open(program, 200 + 5 * at, 150, at % 2 == 0 ? RED : GREEN, "one of many");
	}
	for (int times = 0; times < 4; times++) {
		tell(program, "do show-desktop");
		usleep(times * 60000);
	}
	tell(program, "do show-desktop");
	int box[4];
	usleep(400000);
	CHECK(!finds(program, RED, box) && !finds(program, GREEN, box));
	tell(program, "do show-desktop");
	usleep(400000);
	CHECK(finds(program, GREEN, box));
	for (int at = 0; at < MANY; at++) {
		sheet_close(sheets[at]);
	}
	usleep(300000);
	CHECK(!finds(program, RED, box) && !finds(program, GREEN, box));
	rests(program);
}

static void screens(struct program *program) {
	int box[4];
	change(program, "screen HEADLESS-1 = scale 1.5\nscreen HEADLESS-2 = rate 120\nanimation open = pop, 300 ms\n"
		"animation minimize = shrink, 800 ms\n");
	tell(program, "do screen add 1280x720");
	struct sheet *red = window_open(program, 300, 200, RED, "red");
	usleep(50000);
	tell(program, "do screen take next");
	tell(program, "do hide on");
	tell(program, "do screen remove"); // on its way there
	usleep(100000);
	program_settle(program);
	tell(program, "do each hidden do hide off");
	usleep(900000);
	CHECK(finds(program, RED, box));
	const int width = box[2] - box[0] + 1;
	CHECK(width >= 448 && width <= 452);
	sheet_close(red);
	usleep(400000);
	rests(program);
	change(program, "screen HEADLESS-1 = scale 1\n");
}

static void workspaces(struct program *program) {
	int box[4];
	change(program, "animation open = off\nanimation workspace = slide, 4000 ms, curve linear, way sideways\n");
	struct sheet *red = window_open(program, 200, 200, RED, "red");
	CHECK(finds(program, RED, box));
	const int left = box[0];
	keys_press(program, SUPER, KEY_2, 0);
	struct sheet *green = window_open(program, 200, 200, GREEN, "green");
	CHECK(program->typed == green->surface);
	// So far that a jump back would be seen, and so slowly that a busy computer does not look like one.
	usleep(1200000);
	CHECK(finds(program, RED, box) && box[0] < left - 300);
	const int went = box[0];
	keys_press(program, SUPER, KEY_1, 0);
	CHECK(program->typed == red->surface);
	CHECK(finds(program, RED, box) && abs(box[0] - went) < 250);
	usleep(4300000);
	CHECK(finds(program, RED, box) && box[0] == left && !finds(program, GREEN, box));
	sheet_close(red);
	sheet_close(green);
	usleep(300000);
	rests(program);
}

int main(int count, char *words[]) {
	CHECK(count >= 2 && setenv("LUMINUS_STILL", count > 2 && strcmp(words[2], "still") == 0 ? "1" : "0", 1) == 0);
	manager = words[1];
	close(mkstemp(path));
	struct program *program = program_start_with(words[1], path);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(locks != NULL);
	static const struct {
		const char *name;
		void (*does)(struct program *program);
	} parts[] = {{"all", all_of_them}, {"come", come_and_go}, {"rise", come_up}, {"rule", by_rule}, {"back", turn_back}, {"lock", lock}, {"levels", levels}, {"lines", lines},
		{"save", save}, {"still", still}, {"crowd", crowd}, {"screens", screens}, {"spaces", workspaces}};
	const char *only = count > 2 ? words[2] : NULL;
	for (size_t at = 0; at < sizeof(parts) / sizeof(parts[0]); at++) {
		if (only == NULL || strcmp(only, parts[at].name) == 0) {
			fprintf(stderr, "%s\n", parts[at].name);
			parts[at].does(program);
		}
	}
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
