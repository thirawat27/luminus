// Blur and animations go while they are too much for the card, and come back: ease <luminus> blur|auto|animations
#define _GNU_SOURCE
#include <string.h>
#include <unistd.h>

#include "ext-background-effect-v1-client.h"
#include "luminus-trial-client.h"
#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"

static bool is_mixed(uint32_t dot) {
	const unsigned red = dot >> 16 & 0xff, blue = dot & 0xff;
	return red > 40 && blue > 40;
}

static void change(struct program *program, const char *path, const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
	usleep(150000);
	program_settle(program);
}

static uint32_t can = 99; // what the window manager said last

static void on_capabilities(void *data, struct ext_background_effect_manager_v1 *manager, uint32_t flags) {
	can = flags;
}
static const struct ext_background_effect_manager_v1_listener can_listener = {.capabilities = on_capabilities};

// So many new pictures, one right after the other.
static void play(struct program *program, struct sheet *sheet, int count) {
	for (int at = 0; at < count; at++) {
		sheet->color ^= 0x00010000;
		sheet_paint(sheet);
		program_settle(program);
		usleep(17000);
	}
	program_settle(program);
}

static bool moves(struct program *program, const char *manager) {
	char line[256], said[32];
	snprintf(line, sizeof(line), "%s get animations", manager);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL && fgets(said, sizeof(said), pipe) != NULL);
	while (fgetc(pipe) != EOF) {
	}
	CHECK(pclose(pipe) == 0);
	program_settle(program);
	return strncmp(said, "{\"on\":true", strlen("{\"on\":true")) == 0;
}

// Opens windows until nothing moves any more, and says how many there were.
static int open_until_still(struct program *program, const char *manager, int most) {
	int count = 0;
	while (count < most && moves(program, manager)) {
		struct sheet *sheet = window_open(program, 300, 200, 0xffff0000, "red");
		usleep(400000);
		program_settle(program);
		sheet_close(sheet);
		count++;
	}
	return count;
}

enum { LEFT = ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT, TOP = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP };

static void animations(const char *manager, const char *path) {
	enum { MANY = 8 };
	CHECK(setenv("LUMINUS_STILL", "0", 1) == 0);
	struct program *program = program_start_with(manager, path);
	struct luminus_trial_v1 *trial =
		wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 4);
	luminus_trial_v1_slow(trial, 100);
	change(program, path, "animations = yes\nanimation open = fade, 400 ms\n");
	CHECK(open_until_still(program, manager, MANY) == MANY);
	change(program, path, "animations = auto\nanimation open = fade, 400 ms\n");
	const int slow = open_until_still(program, manager, MANY);
	CHECK(slow > 0 && slow < MANY);
	luminus_trial_v1_slow(trial, 0);
	usleep(5000000);
	CHECK(!moves(program, manager));
	usleep(6000000);
	CHECK(moves(program, manager));
	CHECK(open_until_still(program, manager, MANY) == MANY);
	program_end(program);
}

// Red on the left and blue on the right, with a pane of glass in front of both. It gives the red one.
static struct sheet *scene(struct program *program, const char *path, struct luminus_trial_v1 **trial) {
	change(program, path, "titles = no\nblur = yes\n");
	*trial = wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 4);
	ext_background_effect_manager_v1_add_listener(program->effects, &can_listener, NULL);
	struct ext_background_effect_manager_v1 *other =
		wl_registry_bind(program->registry, program->effects_name, &ext_background_effect_manager_v1_interface, 1);
	ext_background_effect_manager_v1_add_listener(other, &can_listener, NULL);
	program_settle(program);
	CHECK(can == EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR);
	ext_background_effect_manager_v1_destroy(other);

	layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, LEFT | TOP, 1280, 720, -1, 0xff0000ff);
	struct sheet *red = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM, LEFT | TOP, 640, 720, -1, 0xffff0000);
	struct sheet *pane = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, 0, 200, 200, 0, 0x10101010);
	struct ext_background_effect_surface_v1 *effect =
		ext_background_effect_manager_v1_get_background_effect(program->effects, pane->surface);
	struct wl_region *region = wl_compositor_create_region(program->compositor);
	wl_region_add(region, 0, 0, 200, 200);
	ext_background_effect_surface_v1_set_blur_region(effect, region);
	wl_region_destroy(region);
	sheet_paint(pane);
	program_settle(program);
	return red;
}

// Always, and never.
static void blur(struct program *program, const char *path) {
	struct luminus_trial_v1 *trial;
	struct sheet *red = scene(program, path, &trial);
	luminus_trial_v1_slow(trial, 100);
	play(program, red, 60);
	struct shot shot = shot_screen(program);
	CHECK(can == EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR && is_mixed(shot_dot(&shot, 635, 360)));
	change(program, path, "titles = no\nblur = no\n");
	shot = shot_screen(program);
	CHECK(can == 0 && !is_mixed(shot_dot(&shot, 635, 360)));
}

// Only as long as it is not too much. It comes back after ten seconds.
static void ease(struct program *program, const char *path) {
	struct luminus_trial_v1 *trial;
	struct sheet *red = scene(program, path, &trial);
	change(program, path, "titles = no\nblur = no\n");
	CHECK(can == 0);
	change(program, path, "titles = no\nblur = auto\n");
	struct shot shot = shot_screen(program);
	CHECK(can == EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR && is_mixed(shot_dot(&shot, 635, 360)));
	luminus_trial_v1_slow(trial, 100);
	for (int times = 0; times < 20 && can != 0; times++) {
		play(program, red, 10);
	}
	shot = shot_screen(program);
	CHECK(can == 0 && !is_mixed(shot_dot(&shot, 635, 360)) && !is_mixed(shot_dot(&shot, 645, 360)));
	luminus_trial_v1_slow(trial, 0);
	usleep(5000000);
	program_settle(program);
	CHECK(can == 0);
	for (int tenths = 0; tenths < 100 && can == 0; tenths++) {
		usleep(100000);
		program_settle(program);
	}
	shot = shot_screen(program);
	CHECK(can == EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR && is_mixed(shot_dot(&shot, 635, 360)));
}

int main(int count, char *words[]) {
	CHECK(count == 3);
	char path[] = "/tmp/luminus-ease-XXXXXX";
	close(mkstemp(path));
	if (strcmp(words[2], "animations") == 0) {
		animations(words[1], path);
	} else {
		struct program *program = program_start_with(words[1], path);
		(strcmp(words[2], "blur") == 0 ? blur : ease)(program, path);
		program_end(program);
	}
	unlink(path);
	return EXIT_SUCCESS;
}
