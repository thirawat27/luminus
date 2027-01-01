// Mice, touchpads, touchscreens and pens as the settings want them, all of a kind or only one: devices <luminus>
// The driver is the one of driver.c, which writes down what it is told.
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <math.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "finger.h"
#include "luminus-trial-client.h"
#include "painter.h"
#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	ALL = 15, // edges
};

static char settings[] = "/tmp/luminus-devices-XXXXXX";
static char told[] = "/tmp/luminus-told-XXXXXX";
static char said[8192];

// Everything that the driver hears from now on.
static void forget(void) {
	CHECK(truncate(told, 0) == 0);
}

static void save(struct program *program, const char *text) {
	forget();
	FILE *file = fopen(settings, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
	if (program != NULL) {
		usleep(150000);
		program_settle(program);
	}
}

static bool hears(const char *line) {
	char all[8192] = "\n", whole[64];
	FILE *file = fopen(told, "r");
	CHECK(file != NULL);
	all[1 + fread(all + 1, 1, sizeof(all) - 2, file)] = '\0';
	fclose(file);
	snprintf(whole, sizeof(whole), "\n%s\n", line);
	if (strstr(all, whole) == NULL) {
		fprintf(stderr, "\"%s\" is not in:%s", line, all);
		return false;
	}
	return true;
}

static const char *ask(const char *manager, const char *words) {
	char line[512];
	snprintf(line, sizeof(line), "%s %s 2>&1", manager, words);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	pclose(pipe);
	return said;
}

static void as_usual(void) {
	static const char *const usual[] = {"mouse events 0", "mouse speed 0", "mouse profile 2", "mouse left 0", "mouse scroll 0",
		"mouse button 274", "mouse lock 0", "mouse natural 0", "mouse middle 0", "touchpad events 0", "touchpad speed 0",
		"touchpad scroll 1", "touchpad natural 1", "touchpad tap 1", "touchpad tap-map 0", "touchpad drag 1",
		"touchpad drag-lock 0", "touchpad drag-fingers 0", "touchpad click 1", "touchpad click-map 0", "touchpad typing 1",
		"screen events 0"};
	for (size_t at = 0; at < sizeof(usual) / sizeof(usual[0]); at++) {
		CHECK(hears(usual[at]));
	}
}

static void all_of_a_kind(struct program *program, const char *manager) {
	save(program, "mouse scroll way = button\nmouse scroll button = back\nmouse scroll lock = yes\nmouse speed = 50\n"
		"touchpad scroll way = edge\ntouchpad click = fingers\ntouchpad tap order = middle-right\n"
		"touchpad drag lock = yes\ntouchpad drag fingers = three\ntouchpad rest = mouse\n");
	static const char *const now[] = {"mouse scroll 4", "mouse button 275", "mouse lock 1", "mouse speed 0.5",
		"touchpad scroll 2", "touchpad click 2", "touchpad tap-map 1", "touchpad click-map 1", "touchpad drag-lock 2",
		"touchpad drag-fingers 1", "touchpad events 2"};
	for (size_t at = 0; at < sizeof(now) / sizeof(now[0]); at++) {
		CHECK(hears(now[at]));
	}
	save(program, "touchpad drag lock = short\ntouchpad drag fingers = four\ntouchpad rest = always\n"
		"touchpad scroll way = never\n");
	CHECK(hears("touchpad drag-lock 1") && hears("touchpad drag-fingers 2") && hears("touchpad events 1"));
	CHECK(hears("touchpad scroll 0"));

	// A curve of one's own, and back.
	save(program, "mouse curve = 0.5 0 1.5 4\nmouse angle = 30\ntouchpad scroll curve = 2 1 1\n");
	CHECK(hears("mouse profile 4") && hears("mouse curve 55.5") && hears("mouse scroll-curve 0") && hears("mouse angle 30"));
	CHECK(hears("touchpad profile 4") && hears("touchpad curve 0") && hears("touchpad scroll-curve 202"));
	save(program, "mouse curve = 1 0 1\ndevice *pointer* = curve, angle 90\n");
	CHECK(hears("mouse profile 2") && hears("mouse angle 90") && hears("touchpad profile 2"));
	save(program, "touchpad drag lock = short\ntouchpad drag fingers = four\ntouchpad rest = always\n");

	// A key can say something else, until the settings are read again.
	forget();
	ask(manager, "do touchpad");
	CHECK(hears("touchpad events 0") && hears("mouse events 0"));
	forget();
	ask(manager, "do touchpad");
	CHECK(hears("touchpad events 1") && hears("mouse events 0"));
	save(program, "");
	as_usual();
}

static void only_one(struct program *program, const char *manager) {
	CHECK(strstr(ask(manager, "get devices"), "{\"name\":\"Trial touchpad\",\"kind\":\"touchpad\"}") != NULL);
	CHECK(strstr(said, "{\"name\":\"Trial touchscreen\",\"kind\":\"touchscreen\",\"screen\":\"HEADLESS-1\"}") != NULL);
	save(program, "touchpad speed = 10\nmouse speed = 20\ndevice *touchpad = speed -20, scroll way edge, tap no\n"
		"device \"Trial Touchscreen\" = off\ndevice Nothing = speed 100\n");
	CHECK(hears("touchpad speed -0.2") && hears("touchpad scroll 2") && hears("touchpad tap 0"));
	CHECK(hears("mouse speed 0.2") && hears("mouse scroll 0") && hears("screen events 1"));

	// What the wheel of this mouse says comes on as much more.
	save(program, "mouse scroll = 100\ndevice *pointer* = scroll 300\n");
	hand_move(program, 640, 360);
	zwlr_virtual_pointer_v1_axis(program->hand, 0, 0, wl_fixed_from_int(10));
	zwlr_virtual_pointer_v1_frame(program->hand);
	program_settle(program);
	CHECK(program->scrolls == 1 && program->scrolled == 30);
}

static bool touches(struct program *program, struct fingers *fingers, int x, int y, int there_x, int there_y) {
	finger_down(program, fingers, 1, x, y);
	finger_up(program, fingers, 1);
	fprintf(stderr, "%d,%d comes to %d,%d\n", x, y, fingers->x, fingers->y);
	return abs(fingers->x - there_x) <= 1 && abs(fingers->y - there_y) <= 1;
}

static void places(struct program *program, struct fingers *fingers) {
	save(program, "");
	CHECK(touches(program, fingers, 320, 180, 320, 180));
	save(program, "device *touchscreen = area 0% 0% 50% 100%\n");
	CHECK(touches(program, fingers, 320, 180, 640, 180));
	// Its upper left corner is at the lower left when it lies on its left side.
	save(program, "device *touchscreen = turn left\n");
	CHECK(touches(program, fingers, 128, 72, 128, 648) && touches(program, fingers, 640, 72, 128, 360));
	save(program, "device *touchscreen = turn right\n");
	CHECK(touches(program, fingers, 128, 72, 1152, 72));
	save(program, "device *touchscreen = turn over\n");
	CHECK(touches(program, fingers, 320, 180, 960, 540));
	// It is 10% too far to the left.
	save(program, "device *touchscreen = calibrate 1 0 0.1 0 1 0\n");
	CHECK(touches(program, fingers, 320, 180, 448, 180));
}

static void pen_is(struct program *program, struct fingers *fingers, int x, int y, double pressure) {
	luminus_trial_v1_pen_move(fingers->trial, wl_fixed_from_int(x), wl_fixed_from_int(y), wl_fixed_from_double(pressure));
	program_settle(program);
}

static void pens(struct program *program, struct fingers *fingers) {
	struct painter *painter = painter_start(program);
	save(program, "device *tablet = turn over, pressure 20% 60%\n");
	luminus_trial_v1_pen_near(fingers->trial, 1, wl_fixed_from_int(320), wl_fixed_from_int(180));
	luminus_trial_v1_pen_tip(fingers->trial, 1);
	pen_is(program, fingers, 320, 180, 0.4);
	CHECK(fabs(painter->x - 960) <= 1 && fabs(painter->y - 540) <= 1 && fabs(painter->pressure - 0.5) < 0.01);
	pen_is(program, fingers, 330, 180, 0.1);
	CHECK(painter->pressure < 0.01);
	pen_is(program, fingers, 320, 180, 0.7);
	CHECK(painter->pressure > 0.99);
	luminus_trial_v1_pen_tip(fingers->trial, 0);
	luminus_trial_v1_pen_near(fingers->trial, 0, 0, 0);
	program_settle(program);
}

// A finger comes to the screen that somebody has named.
static void screens(struct program *program, struct fingers *fingers) {
	save(program, "device *touchscreen = screen HEADLESS-2\n");
	CHECK(kill(program->manager, SIGUSR1) == 0);
	program_settle(program);
	// The layer is on the first one, so no program hears of the finger.
	const unsigned downs = fingers->downs;
	finger_down(program, fingers, 1, 640, 360);
	finger_up(program, fingers, 1);
	CHECK(fingers->downs == downs);
	save(program, "device *touchscreen = screen HEADLESS-1\n");
	finger_down(program, fingers, 1, 640, 360);
	finger_up(program, fingers, 1);
	CHECK(fingers->downs == downs + 1 && fingers->x == 320); // Both of them together are twice as wide.
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(settings));
	close(mkstemp(told));
	setenv("LUMINUS_TOLD", told, 1);
	save(NULL, "titles = no\n");
	struct program *program = program_start_with(words[1], settings);
	struct sheet *all = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM, ALL, 0, 0, 0, RED);
	CHECK(all->width == 1280 && all->height == 720);
	struct fingers *fingers = fingers_start(program, true);
	program_settle(program);
	as_usual();
	all_of_a_kind(program, words[1]);
	only_one(program, words[1]);
	places(program, fingers);
	pens(program, fingers);
	screens(program, fingers);
	program_end(program);
	unlink(settings);
	unlink(told);
	return EXIT_SUCCESS;
}
