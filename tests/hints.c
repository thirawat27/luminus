// Dialogs that have to be answered first, windows that ring, and the names of windows: hints <luminus>
#define _GNU_SOURCE
#include <string.h>

#include "program.h"
#include "xdg-dialog-v1-client.h"
#include "xdg-shell-client.h"
#include "xdg-system-bell-v1-client.h"
#include "xdg-toplevel-tag-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	BLUE = 0xff0000ff,
};

static const char *manager;
static struct xdg_wm_dialog_v1 *dialogs;
static struct xdg_system_bell_v1 *bell;
static struct xdg_toplevel_tag_manager_v1 *tags;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *kind, uint32_t version) {
	if (strcmp(kind, xdg_wm_dialog_v1_interface.name) == 0) {
		dialogs = wl_registry_bind(registry, name, &xdg_wm_dialog_v1_interface, 1);
	} else if (strcmp(kind, xdg_system_bell_v1_interface.name) == 0) {
		bell = wl_registry_bind(registry, name, &xdg_system_bell_v1_interface, 1);
	} else if (strcmp(kind, xdg_toplevel_tag_manager_v1_interface.name) == 0) {
		tags = wl_registry_bind(registry, name, &xdg_toplevel_tag_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener listener = {.global = on_global, .global_remove = on_global_remove};

static void run(struct program *program, const char *words) {
	char line[256];
	snprintf(line, sizeof(line), "%s do %s", manager, words);
	CHECK(system(line) == 0);
	program_settle(program);
}

static bool tells(const char *part) {
	char line[256], said[8192];
	snprintf(line, sizeof(line), "%s get windows", manager);
	FILE *pipe = popen(line, "r");
	CHECK(pipe != NULL);
	said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
	CHECK(pclose(pipe) == 0);
	return strstr(said, part) != NULL;
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	manager = words[1];
	struct program *program = program_start(manager);
	wl_registry_add_listener(wl_display_get_registry(program->display), &listener, NULL);
	program_settle(program);
	CHECK(dialogs != NULL && bell != NULL && tags != NULL);

	struct sheet *red = window_open_as(program, "red", 400, 300, RED, "red");
	struct sheet *green = window_open_as(program, "green", 200, 100, GREEN, "green");
	xdg_toplevel_set_parent(green->toplevel, red->toplevel);
	program_settle(program);
	run(program, "use red");
	CHECK(red->active && !green->active);

	// Now the program does nothing before this one is answered.
	struct xdg_dialog_v1 *dialog = xdg_wm_dialog_v1_get_xdg_dialog(dialogs, green->toplevel);
	xdg_dialog_v1_set_modal(dialog);
	struct sheet *blue = window_open_as(program, "blue", 200, 100, BLUE, "blue");
	CHECK(blue->active);
	run(program, "use red");
	CHECK(green->active);
	xdg_dialog_v1_unset_modal(dialog);
	program_settle(program);
	run(program, "use red");
	CHECK(red->active && !green->active);

	// The one that is used does not call.
	xdg_system_bell_v1_ring(bell, red->surface);
	xdg_system_bell_v1_ring(bell, NULL);
	program_settle(program);
	CHECK(!tells("\"calls\":true"));
	xdg_system_bell_v1_ring(bell, blue->surface);
	program_settle(program);
	CHECK(tells("\"calls\":true"));
	run(program, "use blue");
	CHECK(!tells("\"calls\":true"));

	CHECK(!tells("\"tag\""));
	xdg_toplevel_tag_manager_v1_set_toplevel_tag(tags, blue->toplevel, "the \"mail\"");
	program_settle(program);
	CHECK(tells("\"tag\":\"the \\\"mail\\\"\""));
	program_end(program);
	return EXIT_SUCCESS;
}
