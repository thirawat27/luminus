// Windows that go to their button on a bar, and what a desktop can ask for and set: goals <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "luminus-shell-client.h"
#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	GREY = 0xff404040,
	LONG = 1000, // milliseconds
	TOP = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP,
	BOTTOM = ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM,
	LEFT = ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT,
	RIGHT = ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT,
};

static struct {
	struct luminus_window_v1 *window; // the last one
	int x, y, width, height;
	unsigned boxes, landings, acted, done;
	const void *landed;
	char wrong[300];
	unsigned settings, motions, options, animations, curves;
	bool knows_gap, knows_minimize, knows_shrink, knows_way;
} all;

static void on_identifier(void *data, struct luminus_window_v1 *window, const char *identifier) {
}
static void on_state(void *data, struct luminus_window_v1 *window, uint32_t state, uint32_t can) {
}
static void on_place(void *data, struct luminus_window_v1 *window, const char *output, uint32_t space) {
}
static void on_done(void *data, struct luminus_window_v1 *window) {
}
static void on_gone(void *data, struct luminus_window_v1 *window) {
}
static void on_box(void *data, struct luminus_window_v1 *window, int32_t x, int32_t y, int32_t width, int32_t height) {
	all.x = x;
	all.y = y;
	all.width = width;
	all.height = height;
	all.boxes++;
}
static void on_landed(void *data, struct luminus_window_v1 *window, struct wl_surface *surface) {
	all.landed = surface;
	all.landings++;
}
static const struct luminus_window_v1_listener window_listener = {
	.identifier = on_identifier,
	.state = on_state,
	.place = on_place,
	.done = on_done,
	.gone = on_gone,
	.box = on_box,
	.landed = on_landed,
};

static void on_window(void *data, struct luminus_desktop_v1 *desktop, struct luminus_window_v1 *window) {
	all.window = window;
	luminus_window_v1_add_listener(window, &window_listener, NULL);
}
static void on_menu(void *data, struct luminus_desktop_v1 *desktop, struct luminus_window_v1 *window,
		const char *output, int32_t x, int32_t y) {
}
static void on_choice(void *data, struct luminus_desktop_v1 *desktop, struct luminus_window_v1 *window) {
}
static void on_choice_end(void *data, struct luminus_desktop_v1 *desktop) {
}
static void on_ask(void *data, struct luminus_desktop_v1 *desktop, const char *action) {
}
static void on_frames(void *data, struct luminus_desktop_v1 *desktop, const char *output, uint32_t drawn, uint32_t room,
		uint32_t last, uint32_t mean, uint32_t longest, uint32_t late, const char *why) {
}
static void on_frames_done(void *data, struct luminus_desktop_v1 *desktop) {
}
static void on_acted(void *data, struct luminus_desktop_v1 *desktop, const char *wrong) {
	snprintf(all.wrong, sizeof(all.wrong), "%s", wrong);
	all.acted++;
}
static void on_setting(void *data, struct luminus_desktop_v1 *desktop, const char *name, const char *type, int32_t least,
		int32_t most, const char *list, const char *usual, uint32_t levels, const char *help) {
	CHECK(name[0] != '\0' && type[0] != '\0' && help[0] != '\0' && least <= most);
	all.settings++;
	if (strcmp(name, "gap") == 0) {
		all.knows_gap = strcmp(type, "number") == 0 && least == 0 && most == 200 && strcmp(usual, "8") == 0;
	}
	if (strcmp(name, "blur") == 0) {
		CHECK(strcmp(type, "word") == 0 && strcmp(list, "auto,yes,no") == 0);
	}
}
static void on_motion(void *data, struct luminus_desktop_v1 *desktop, const char *name, const char *help) {
	all.motions++;
	all.knows_shrink = all.knows_shrink || strcmp(name, "shrink") == 0;
}
static void on_option(void *data, struct luminus_desktop_v1 *desktop, const char *motion, const char *name,
		const char *type, int32_t least, int32_t most, const char *usual, const char *help) {
	CHECK(all.motions > 0 && least <= most);
	all.options++;
	all.knows_way = all.knows_way || (strcmp(motion, "slide") == 0 && strcmp(type, "way") == 0);
}
static void on_animation(void *data, struct luminus_desktop_v1 *desktop, const char *name, const char *shows,
		const char *usual, const char *can, uint32_t levels, const char *help) {
	all.animations++;
	if (strcmp(name, "minimize") == 0) {
		all.knows_minimize = strncmp(shows, "shrink, 1000 ms", 15) == 0 && strstr(can, "shrink") != NULL &&
			strstr(can, "a-motion-with-a-long-name-31") != NULL &&
			(levels & LUMINUS_DESKTOP_V1_LEVEL_WINDOW) != 0;
	}
}
static void on_curve(void *data, struct luminus_desktop_v1 *desktop, const char *name, const char *is, const char *help) {
	all.curves++;
}
static void on_abilities_done(void *data, struct luminus_desktop_v1 *desktop) {
	all.done++;
}
static const struct luminus_desktop_v1_listener desktop_listener = {
	.window = on_window,
	.menu = on_menu,
	.can_choose = on_choice,
	.chosen = on_choice,
	.choice_end = on_choice_end,
	.ask = on_ask,
	.frames = on_frames,
	.frames_done = on_frames_done,
	.acted = on_acted,
	.setting = on_setting,
	.motion = on_motion,
	.option = on_option,
	.animation = on_animation,
	.curve = on_curve,
	.abilities_done = on_abilities_done,
};

static char path[] = "/tmp/luminus-goals-XXXXXX";

static void change(struct program *program, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fprintf(file, "titles = no\nshadows = no\nanimations = yes\nanimation open = off\n"
		"animation restore = off\nanimation minimize = shrink, 1000 ms, curve linear, clear 0%%\n%s", text) > 0 &&
		fclose(file) == 0);
	usleep(150000);
	program_settle(program);
}

static long now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

// Empty when it was done.
static const char *act(struct program *program, struct luminus_desktop_v1 *desktop, const char *line) {
	const unsigned before = all.acted;
	luminus_desktop_v1_act(desktop, line);
	program_settle(program);
	CHECK(all.acted == before + 1);
	return all.wrong;
}

static bool finds(struct program *program, int box[4]) {
	struct shot shot = shot_screen(program);
	const bool found = shot_find(&shot, RED, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	return found;
}

// The middle of what is seen has to be on the line from the middle of the window to that of the goal, in pixels.
static void is_on_way(struct program *program, const int from[4], double to_x, double to_y) {
	int box[4];
	CHECK(finds(program, box));
	const double begin_x = (from[0] + from[2]) / 2., begin_y = (from[1] + from[3]) / 2.;
	const double across = (box[0] + box[2]) / 2. - begin_x, down = (box[1] + box[3]) / 2. - begin_y;
	const double far_x = to_x - begin_x, far_y = to_y - begin_y, far = far_x * far_x + far_y * far_y;
	const double done = (across * far_x + down * far_y) / far;
	const double beside_x = across - done * far_x, beside_y = down - done * far_y;
	if (done < 0.15 || done > 0.95 || beside_x * beside_x + beside_y * beside_y > 64) {
		fprintf(stderr, "%.0f of 100 done, and %.0f %.0f beside the way to %.0f %.0f\n", done * 100, beside_x, beside_y,
			to_x, to_y);
		exit(EXIT_FAILURE);
	}
}

static void wait_for_landing(struct program *program, long began) {
	while (all.landings == 0 && now() - began < 2 * LONG) {
		usleep(5000);
		program_settle(program);
	}
}

// The button is 100 points along the bar and 10 into it, and has 40 x 20 points.
static void one_edge(struct program *program, struct luminus_desktop_v1 *desktop, uint32_t edge, double scale) {
	const bool lies = edge == TOP || edge == BOTTOM;
	const int width = (int)(1280 / scale), height = (int)(720 / scale);
	const uint32_t edges = edge | (lies ? LEFT | RIGHT : TOP | BOTTOM);
	struct sheet *bar =
		layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, edges, lies ? 0 : 40, lies ? 40 : 0, 40, GREY);
	const int x = lies ? 100 : 10, y = lies ? 10 : 100;
	const int left = edge == RIGHT ? width - 40 : 0, top = edge == BOTTOM ? height - 40 : 0;
	int from[4];
	CHECK(act(program, desktop, "center")[0] == '\0'); // so that no part of it is behind the bar
	usleep(200000);
	CHECK(finds(program, from));
	luminus_window_v1_set_goal(all.window, bar->surface, x, y, 40, 20);
	all.landings = 0;
	const long began = now();
	CHECK(act(program, desktop, "hide on")[0] == '\0');
	usleep(400000);
	is_on_way(program, from, (left + x + 20) * scale, (top + y + 10) * scale);
	// A busy computer takes so long for the picture that it may be there by now, but never before its time.
	CHECK(all.landings == 0 || now() - began >= LONG * 85 / 100);
	wait_for_landing(program, began);
	const long took = now() - began;
	if (all.landings != 1 || all.landed != bar->surface || took < LONG * 85 / 100 || took > LONG * 130 / 100) {
		fprintf(stderr, "%u landings after %ld ms\n", all.landings, took);
		exit(EXIT_FAILURE);
	}
	usleep(200000);
	luminus_window_v1_use(all.window);
	program_settle(program);
	sheet_close(bar);
	program_settle(program);
}

static void without_bar(struct program *program, struct luminus_desktop_v1 *desktop) {
	int from[4], box[4];
	struct sheet *bar = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, TOP | LEFT, 300, 40, 0, GREY);
	CHECK(finds(program, from));
	luminus_window_v1_set_goal(all.window, bar->surface, 10, 10, 40, 20);
	luminus_window_v1_set_goal(all.window, bar->surface, 10, 10, 0, 0); // none any more
	all.landings = 0;
	CHECK(act(program, desktop, "hide on")[0] == '\0');
	usleep(400000);
	is_on_way(program, from, 640, 720);
	luminus_window_v1_use(all.window);
	usleep(100000);
	// It goes while the window is on its way there.
	luminus_window_v1_set_goal(all.window, bar->surface, 10, 10, 40, 20);
	CHECK(act(program, desktop, "hide on")[0] == '\0');
	usleep(200000);
	sheet_close(bar);
	program_settle(program);
	usleep(1000000);
	program_settle(program);
	CHECK(!finds(program, box));
	CHECK(all.landings == 0);
	luminus_window_v1_use(all.window);
}

static void lines(struct program *program, struct luminus_desktop_v1 *desktop) {
	static const char *const refused[] = {"run touch /tmp/never", "run trusted foot", "terminal", "picture", "volume up",
		"if window then run foot", "each window do maximize, run foot", "use nobody else run foot",
		"if not window then back else launcher", "maximize, terminal"};
	for (size_t at = 0; at < sizeof(refused) / sizeof(refused[0]); at++) {
		if (strstr(act(program, desktop, refused[at]), "starts a program") == NULL) {
			fprintf(stderr, "%s: \"%s\"\n", refused[at], all.wrong);
			exit(EXIT_FAILURE);
		}
	}
	CHECK(strstr(act(program, desktop, "maximise"), "Perhaps it is \"maximize\"") != NULL);
	CHECK(act(program, desktop, "")[0] != '\0');
	const unsigned boxes = all.boxes;
	CHECK(act(program, desktop, "if not maximized then maximize on")[0] == '\0');
	program_settle(program);
	CHECK(all.boxes > boxes && all.x == 0 && all.y == 0 && all.width == 1280 && all.height == 720);
	CHECK(act(program, desktop, "maximize off")[0] == '\0');
	program_settle(program);
	CHECK(all.width < 1280);
}

static void abilities(struct program *program, struct luminus_desktop_v1 *desktop) {
	luminus_desktop_v1_get_abilities(desktop);
	program_settle(program);
	CHECK(all.done == 1 && all.settings > 100 && all.motions > 5 && all.options > 5 && all.animations > 20);
	CHECK(all.curves > 3 && all.knows_gap && all.knows_minimize && all.knows_shrink && all.knows_way);
}

// A number without a meaning ends the program, and nobody else.
static void bad_numbers(struct program *program, struct sheet *sheet) {
	static const int bad[][4] = {{-1, 0, 10, 10}, {0, 0, -5, 10}, {0, 70000, 10, 10}, {INT32_MAX, 0, INT32_MAX, 1}};
	struct luminus_window_v1 *const own = all.window; // Each of the others hears of a window, too.
	for (size_t at = 0; at < sizeof(bad) / sizeof(bad[0]); at++) {
		struct program *other = program_join(program);
		struct luminus_desktop_v1 *desktop =
			wl_registry_bind(other->registry, other->desktop_name, &luminus_desktop_v1_interface, 3);
		luminus_desktop_v1_add_listener(desktop, &desktop_listener, NULL);
		program_settle(other);
		struct wl_surface *surface = wl_compositor_create_surface(other->compositor);
		luminus_window_v1_set_goal(all.window, surface, bad[at][0], bad[at][1], bad[at][2], bad[at][3]);
		CHECK(wl_display_roundtrip(other->display) < 0);
		const struct wl_interface *kind;
		uint32_t id;
		CHECK(wl_display_get_protocol_error(other->display, &kind, &id) == LUMINUS_WINDOW_V1_ERROR_BAD_GOAL);
		wl_display_disconnect(other->display);
		free(other);
	}
	all.window = own;
	program_settle(program);
	CHECK(!sheet->closed);
}

// Its program ends while the window is on its way, and only the picture of it gets there.
static void gone_on_the_way(struct program *program, struct luminus_desktop_v1 *desktop, struct sheet *sheet) {
	int box[4];
	struct sheet *bar = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, TOP | LEFT, 300, 40, 0, GREY);
	luminus_window_v1_use(all.window);
	change(program, "");
	luminus_window_v1_set_goal(all.window, bar->surface, 10, 10, 40, 20);
	all.landings = 0;
	CHECK(act(program, desktop, "hide on")[0] == '\0');
	usleep(200000);
	sheet_close(sheet);
	usleep(1300000);
	program_settle(program);
	CHECK(all.landings == 0 && !finds(program, box));
	sheet_close(bar);
}

int main(int count, char *words[]) {
	CHECK(count == 2 && setenv("LUMINUS_STILL", "0", 1) == 0);
	close(mkstemp(path));
	struct program *program = program_start_with(words[1], path);
	change(program, "gap = 0\n");
	struct luminus_desktop_v1 *desktop =
		wl_registry_bind(program->registry, program->desktop_name, &luminus_desktop_v1_interface, 3);
	luminus_desktop_v1_add_listener(desktop, &desktop_listener, NULL);
	struct sheet *sheet = window_open(program, 300, 200, RED, "red");
	program_settle(program);
	CHECK(all.boxes > 0);
	lines(program, desktop);
	without_bar(program, desktop);
	static const uint32_t edges[] = {TOP, BOTTOM, LEFT, RIGHT};
	for (size_t at = 0; at < sizeof(edges) / sizeof(edges[0]); at++) {
		one_edge(program, desktop, edges[at], 1);
	}
	change(program, "gap = 0\nscreen * = scale 1.5\n");
	one_edge(program, desktop, BOTTOM, 1.5);
	// All of them are told, also when a person has made as many as there can be.
	char own[4096] = "gap = 8\n";
	for (int at = 0; at < 32; at++) {
		const size_t length = strlen(own);
		snprintf(own + length, sizeof(own) - length, "motion a-motion-with-a-long-name-%02d = 100%%: size 50%%\n", at);
	}
	change(program, own);
	abilities(program, desktop);
	bad_numbers(program, sheet);
	gone_on_the_way(program, desktop, sheet);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
