// Games that fill the screen: play <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <unistd.h>

#include "program.h"
#include "tearing-control-v1-client.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
};

static const char *manager;
static char path[] = "/tmp/luminus-play-XXXXXX";
static struct wp_tearing_control_manager_v1 *controls;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *kind, uint32_t version) {
	if (strcmp(kind, wp_tearing_control_manager_v1_interface.name) == 0) {
		controls = wl_registry_bind(registry, name, &wp_tearing_control_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener listener = {.global = on_global, .global_remove = on_global_remove};

static bool is_offered(struct program *program) {
	controls = NULL;
	wl_registry_add_listener(wl_display_get_registry(program->display), &listener, NULL);
	program_settle(program);
	return controls != NULL;
}

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
	usleep(120000);
}

// What the screen did with the last picture of this window.
static bool is_torn(struct program *program, struct sheet *sheet) {
	char line[256], said[4096];
	sheet_paint(sheet);
	program_settle(program);
	usleep(50000);
	snprintf(line, sizeof(line), "%s get screens", manager);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	CHECK(pclose(pipe) == 0 && (strstr(said, "\"tearing\":true") == NULL) != (strstr(said, "\"tearing\":false") == NULL));
	return strstr(said, "\"tearing\":true") != NULL;
}

static bool is_seen(struct program *program, uint32_t color) {
	int box[4];
	const struct shot shot = shot_screen(program);
	return shot_find(&shot, color, box);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	manager = words[1];
	const int file = mkstemp(path);
	CHECK(file >= 0 && close(file) == 0);
	// Nobody is asked what nobody would do. A screen that cannot adapt shows everything as ever.
	save("titles = no\nscreen * = adaptive fullscreen\n");
	struct program *program = program_start_with(manager, path);
	CHECK(!is_offered(program));
	save("titles = no\ntearing = fullscreen\nscreen * = adaptive fullscreen\n");
	program_settle(program);
	CHECK(is_offered(program));

	struct sheet *red = window_open(program, 400, 300, RED, "red");
	struct wp_tearing_control_v1 *control = wp_tearing_control_manager_v1_get_tearing_control(controls, red->surface);
	wp_tearing_control_v1_set_presentation_hint(control, WP_TEARING_CONTROL_V1_PRESENTATION_HINT_ASYNC);
	CHECK(!is_torn(program, red));
	xdg_toplevel_set_fullscreen(red->toplevel, NULL);
	program_settle(program);
	CHECK(red->fullscreen && is_torn(program, red) && is_seen(program, RED));

	// One that does not ask, one below another window, and one that nobody lets do it.
	wp_tearing_control_v1_set_presentation_hint(control, WP_TEARING_CONTROL_V1_PRESENTATION_HINT_VSYNC);
	CHECK(!is_torn(program, red));
	wp_tearing_control_v1_set_presentation_hint(control, WP_TEARING_CONTROL_V1_PRESENTATION_HINT_ASYNC);
	CHECK(is_torn(program, red));
	struct sheet *green = window_open(program, 400, 300, GREEN, "green");
	CHECK(!is_torn(program, red) && is_seen(program, GREEN));
	sheet_close(green);
	program_settle(program);
	CHECK(is_torn(program, red));
	save("titles = no\n");
	CHECK(!is_torn(program, red) && red->fullscreen);
	program_end(program);
	CHECK(unlink(path) == 0);
	return EXIT_SUCCESS;
}
