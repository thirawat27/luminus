// What the colors of a program and of a screen mean: colors <luminus>
#define _GNU_SOURCE
#include <math.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "color-management-v1-client.h"
#include "ext-background-effect-v1-client.h"
#include "luminus-trial-client.h"
#include "program.h"
#include "wlr-gamma-control-unstable-v1-client.h"
#include "wlr-layer-shell-unstable-v1-client.h"

enum { TRIES = 50, BETWEEN = 100000 }; // microseconds

static const char *manager;
static char settings[] = "/tmp/luminus-colors-XXXXXX", profile[] = "/tmp/luminus-profile-XXXXXX";
static struct wp_color_manager_v1 *colors;
static struct zwlr_gamma_control_manager_v1 *lights;
static bool ready;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, wp_color_manager_v1_interface.name) == 0) {
		colors = wl_registry_bind(registry, name, &wp_color_manager_v1_interface, 1);
	} else if (strcmp(interface, zwlr_gamma_control_manager_v1_interface.name) == 0) {
		lights = wl_registry_bind(registry, name, &zwlr_gamma_control_manager_v1_interface, 1);
	}
}

static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}

static const struct wl_registry_listener registry_listener = {on_global, on_global_remove};

static void save(struct program *program, const char *text) {
	FILE *file = fopen(settings, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
	usleep(150000);
	program_settle(program);
}

static bool says_now(const char *what) {
	char line[256], said[1 << 13];
	snprintf(line, sizeof(line), "%s get screens", manager);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	CHECK(pclose(pipe) == 0);
	return strstr(said, what) != NULL;
}

// A processor that draws everything itself may need a while for what has changed.
static bool says(const char *what) {
	for (int times = 0; times < TRIES; times++) {
		if (says_now(what)) {
			return true;
		}
		usleep(BETWEEN);
	}
	fprintf(stderr, "it never says %s\n", what);
	return false;
}

// Rounding may be one or two steps off.
static bool is_near(uint32_t dot, uint32_t like) {
	for (int shift = 0; shift < 24; shift += 8) {
		if (abs((int)(dot >> shift & 255) - (int)(like >> shift & 255)) > 2) {
			return false;
		}
	}
	return true;
}

// Whether the screen becomes like this at this place.
static bool is(struct program *program, int x, int y, uint32_t like) {
	uint32_t dot = 0;
	for (int times = 0; times < TRIES; times++) {
		program_settle(program);
		const struct shot shot = shot_screen(program);
		dot = shot_dot(&shot, x, y);
		if (is_near(dot, like)) {
			return true;
		}
		usleep(BETWEEN);
	}
	fprintf(stderr, "%d,%d is %06x and not %06x\n", x, y, dot & 0xffffff, like & 0xffffff);
	return false;
}

// Profiles

static void put(unsigned char *at, uint32_t number) {
	for (int part = 0; part < 4; part++) {
		at[part] = (unsigned char)(number >> (24 - 8 * part));
	}
}

// Of a screen that shows red where others show green, and the other way around, and twice as much light for twice the
// number.
static void write_profile(void) {
	enum { HEAD = 128, TAGS = 7, PLACES = HEAD + 4 + TAGS * 12, SIZE = PLACES + 4 * 20 + 12 };
	static const char *const names[TAGS] = {"rXYZ", "gXYZ", "bXYZ", "wtpt", "rTRC", "gTRC", "bTRC"};
	static const double lights_of[4][3] = {{0.3851, 0.7169, 0.0971}, {0.4361, 0.2225, 0.0139}, {0.1431, 0.0606, 0.7142},
		{0.9642, 1, 0.8249}};
	unsigned char data[SIZE] = {0};
	put(data, SIZE);
	put(data + 8, 0x02100000);
	memcpy(data + 12, "mntrRGB XYZ ", 12);
	memcpy(data + 36, "acsp", 4);
	for (int part = 0; part < 3; part++) {
		put(data + 68 + 4 * part, (uint32_t)(lights_of[3][part] * 65536));
	}
	put(data + HEAD, TAGS);
	for (int tag = 0; tag < TAGS; tag++) {
		unsigned char *entry = data + HEAD + 4 + 12 * tag;
		const int place = PLACES + 20 * (tag < 4 ? tag : 4);
		memcpy(entry, names[tag], 4);
		put(entry + 4, (uint32_t)place);
		put(entry + 8, tag < 4 ? 20 : 12);
		memcpy(data + place, tag < 4 ? "XYZ " : "curv", 4);
		for (int part = 0; tag < 4 && part < 3; part++) {
			put(data + place + 8 + 4 * part, (uint32_t)(lights_of[tag][part] * 65536));
		}
	}
	FILE *file = fopen(profile, "w");
	CHECK(file != NULL && fwrite(data, 1, SIZE, file) == SIZE && fclose(file) == 0);
}

static void profiles(struct program *program) {
	char text[256];
	CHECK(is(program, 100, 100, 0xff0000) && is(program, 500, 100, 0x808080) && says("\"profile\":false"));
	snprintf(text, sizeof(text), "screen * = profile %s\n", profile);
	save(program, text);
	CHECK(says("\"profile\":true"));
	CHECK(is(program, 100, 100, 0x00ff00) && is(program, 500, 100, 0x383838) && is(program, 900, 100, 0xffffff));
	// Around the glass and in it
	snprintf(text, sizeof(text), "%s do zoom", manager);
	hand_move(program, 640, 360);
	CHECK(system(text) == 0);
	CHECK(is(program, 100, 100, 0x00ff00) && is(program, 200, 100, 0x383838) && is(program, 1100, 100, 0xffffff));
	CHECK(system(text) == 0);
	save(program, "screen * = profile /nowhere.icc\n");
	CHECK(says("\"profile\":false") && is(program, 100, 100, 0xff0000));
	snprintf(text, sizeof(text), "screen * = profile %s\n", settings);
	save(program, text); // This is no profile.
	CHECK(says("\"profile\":false") && is(program, 500, 100, 0x808080));
	save(program, "");
}

// The light for the night

static void on_size(void *data, struct zwlr_gamma_control_v1 *control, uint32_t size) {
	*(uint32_t *)data = size;
}

static void on_failed(void *data, struct zwlr_gamma_control_v1 *control) {
	CHECK(!"the light of this screen can be changed");
}

static const struct zwlr_gamma_control_v1_listener light_listener = {on_size, on_failed};

// The right half of the screen is usually like this, and then with half of the blue.
static void light(struct program *program, uint32_t usual, uint32_t warm) {
	uint32_t size = 0;
	struct zwlr_gamma_control_v1 *control = zwlr_gamma_control_manager_v1_get_gamma_control(lights, program->output);
	zwlr_gamma_control_v1_add_listener(control, &light_listener, &size);
	program_settle(program);
	CHECK(size > 1);
	const int file = memfd_create("light", 0);
	// Half of the blue
	for (uint32_t at = 0; at < 3 * size; at++) {
		const uint16_t value = (uint16_t)(at % size * 65535 / (size - 1) / (at >= 2 * size ? 2 : 1));
		CHECK(write(file, &value, sizeof(value)) == sizeof(value));
	}
	CHECK(lseek(file, 0, SEEK_SET) == 0);
	zwlr_gamma_control_v1_set_gamma(control, file);
	close(file);
	CHECK(is(program, 900, 100, warm));
	zwlr_gamma_control_v1_destroy(control);
	CHECK(is(program, 900, 100, usual));
}

// HDR

static void on_image_failed(void *data, struct wp_image_description_v1 *image, uint32_t cause, const char *message) {
	CHECK(!"these colors are known");
}

static void on_ready(void *data, struct wp_image_description_v1 *image, uint32_t identity) {
	ready = true;
}

static void on_ready2(void *data, struct wp_image_description_v1 *image, uint32_t high, uint32_t low) {
	ready = true;
}

static const struct wp_image_description_v1_listener image_listener = {on_image_failed, on_ready, on_ready2};

static void mean_hdr(struct program *program, struct sheet *sheet) {
	struct wp_image_description_creator_params_v1 *creator = wp_color_manager_v1_create_parametric_creator(colors);
	wp_image_description_creator_params_v1_set_tf_named(creator, WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	wp_image_description_creator_params_v1_set_primaries_named(creator, WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	struct wp_image_description_v1 *image = wp_image_description_creator_params_v1_create(creator);
	wp_image_description_v1_add_listener(image, &image_listener, NULL);
	program_settle(program);
	CHECK(ready);
	struct wp_color_management_surface_v1 *surface = wp_color_manager_v1_get_surface(colors, sheet->surface);
	wp_color_management_surface_v1_set_image_description(surface, image, WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL);
	wp_image_description_v1_destroy(image);
	sheet_paint(sheet);
}

// A pane of glass over the edge between gray and white, whose blur makes one go over into the other.
static void glass(struct program *program) {
	enum { RIGHT = ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT, TOP = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP };
	CHECK(is(program, 796, 300, 0x6d6d6d) && is(program, 804, 300, 0x949494));
	struct sheet *pane = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, RIGHT | TOP, 640, 720, -1, 0x01010101);
	struct ext_background_effect_surface_v1 *effect =
		ext_background_effect_manager_v1_get_background_effect(program->effects, pane->surface);
	struct wl_region *region = wl_compositor_create_region(program->compositor);
	wl_region_add(region, 0, 0, 640, 720);
	ext_background_effect_surface_v1_set_blur_region(effect, region);
	wl_region_destroy(region);
	sheet_paint(pane);
	unsigned left = 0, right = 0;
	for (int times = 0; times < TRIES && !(left > 0x74 && left < right && right < 0x8e); times++) {
		usleep(BETWEEN);
		program_settle(program);
		const struct shot shot = shot_screen(program);
		left = shot_dot(&shot, 796, 300) & 255;
		right = shot_dot(&shot, 804, 300) & 255;
	}
	CHECK(left > 0x74 && left < right && right < 0x8e);
	ext_background_effect_surface_v1_destroy(effect);
	sheet_close(pane);
}

static void hdr(struct program *program, struct sheet *sheet) {
	struct luminus_trial_v1 *trial =
		wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 5);
	// 148 is the white of a usual window.
	mean_hdr(program, sheet);
	CHECK(is(program, 100, 100, 0xffffff));
	sheet->color = 0xffc0c0c0;
	sheet_paint(sheet);
	CHECK(is(program, 100, 100, 0xffffff));
	// A screen with HDR shows what is brighter than that, and the usual windows as before.
	luminus_trial_v1_bright(trial, 1);
	CHECK(is(program, 100, 100, 0xc0c0c0) && is(program, 900, 100, 0x949494));
	CHECK(says("\"hdr\":true"));
	sheet->color = 0xff949494;
	sheet_paint(sheet);
	CHECK(is(program, 100, 100, 0x949494) && is(program, 900, 100, 0x949494));
	light(program, 0x949494, 0x94944a);
	glass(program);
	luminus_trial_v1_bright(trial, 0);
	CHECK(is(program, 100, 100, 0xffffff) && is(program, 900, 100, 0xffffff) && says("\"hdr\":false"));
	luminus_trial_v1_destroy(trial);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	enum { LEFT = ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT, TOP = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP };
	manager = words[1];
	close(mkstemp(settings));
	close(mkstemp(profile));
	write_profile();
	struct program *program = program_start_with(manager, settings);
	struct wl_registry *registry = wl_display_get_registry(program->display);
	wl_registry_add_listener(registry, &registry_listener, NULL);
	program_settle(program);
	CHECK(colors != NULL && lights != NULL);

	layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, LEFT | TOP, 1280, 720, -1, 0xffffffff);
	layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM, LEFT | TOP, 800, 720, -1, 0xff808080);
	struct sheet *sheet = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_TOP, LEFT | TOP, 400, 720, -1, 0xffff0000);
	hand_move(program, 1270, 710); // Its picture must not be where the colors are looked at.
	profiles(program);
	light(program, 0xffffff, 0xffff80);
	sheet->color = 0xff949494;
	hdr(program, sheet);
	program_end(program);
	unlink(settings);
	unlink(profile);
	return EXIT_SUCCESS;
}
