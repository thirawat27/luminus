#define _GNU_SOURCE
// What a broken or hostile program may send, and the window manager goes on: odd <luminus>
#include <limits.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "program.h"
#include "viewporter-client.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "wlr-output-management-unstable-v1-client.h"
#include "wlr-screencopy-unstable-v1-client.h"
#include "xdg-decoration-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	HUGE_SIZE = INT32_MAX,
};

// A program that knows the newest protocols and does not care whether it is thrown out.
static struct {
	struct program *program;
	struct xdg_wm_base *shell;
	struct wl_subcompositor *parts;
	struct wp_viewporter *views;
	struct zwlr_output_manager_v1 *screens;
	struct zwlr_screencopy_manager_v1 *pictures;
	struct zwlr_output_head_v1 *heads[4];
	int count;
	uint32_t serial;
} odd;

static pid_t process; // of the window manager

static void on_head(void *data, struct zwlr_output_manager_v1 *manager, struct zwlr_output_head_v1 *head) {
	if (odd.count < 4) {
		odd.heads[odd.count++] = head;
	}
}
static void on_heads_done(void *data, struct zwlr_output_manager_v1 *manager, uint32_t serial) {
	odd.serial = serial;
}
static void on_heads_finished(void *data, struct zwlr_output_manager_v1 *manager) {
}
static const struct zwlr_output_manager_v1_listener screens_listener = {
	.head = on_head,
	.done = on_heads_done,
	.finished = on_heads_finished,
};

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, xdg_wm_base_interface.name) == 0) {
		odd.shell = wl_registry_bind(registry, name, &xdg_wm_base_interface, version < 6 ? version : 6);
	} else if (strcmp(interface, wl_subcompositor_interface.name) == 0) {
		odd.parts = wl_registry_bind(registry, name, &wl_subcompositor_interface, 1);
	} else if (strcmp(interface, wp_viewporter_interface.name) == 0) {
		odd.views = wl_registry_bind(registry, name, &wp_viewporter_interface, 1);
	} else if (strcmp(interface, zwlr_screencopy_manager_v1_interface.name) == 0) {
		odd.pictures = wl_registry_bind(registry, name, &zwlr_screencopy_manager_v1_interface, 1);
	} else if (strcmp(interface, zwlr_output_manager_v1_interface.name) == 0) {
		odd.screens = wl_registry_bind(registry, name, &zwlr_output_manager_v1_interface, 1);
		zwlr_output_manager_v1_add_listener(odd.screens, &screens_listener, NULL);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {
	.global = on_global,
	.global_remove = on_global_remove,
};

static void on_configure(void *data, struct xdg_surface *xdg, uint32_t serial) {
	xdg_surface_ack_configure(xdg, serial);
}
static const struct xdg_surface_listener xdg_listener = {.configure = on_configure};

static void settle(void) {
	for (int times = 0; times < 3; times++) {
		wl_display_roundtrip(odd.program->display);
	}
}

// It comes, does it, and goes. Afterwards everything still works for the others.
static void try(struct program *program, const char *name, void (*does)(void)) {
	fprintf(stderr, "%s\n", name);
	memset(&odd, 0, sizeof(odd));
	odd.program = program_join(program);
	struct wl_registry *registry = wl_display_get_registry(odd.program->display);
	wl_registry_add_listener(registry, &registry_listener, NULL);
	settle();
	CHECK(odd.shell != NULL && odd.parts != NULL && odd.views != NULL && odd.screens != NULL);
	does();
	settle();
	program_settle(program);
	shot_screen(program);
	wl_display_disconnect(odd.program->display);
	free(odd.program);
	program_settle(program);
	struct sheet *sheet = window_open(program, 200, 100, GREEN, "Green");
	struct shot shot = shot_screen(program);
	int box[4];
	CHECK(shot_find(&shot, GREEN, box) && box[2] - box[0] == 199 && box[3] - box[1] == 99);
	sheet_close(sheet);
}

struct odd_window {
	struct wl_surface *surface;
	struct xdg_surface *xdg;
	struct xdg_toplevel *toplevel;
};

static void show(struct wl_surface *surface) {
	uint32_t *dots;
	wl_surface_attach(surface, program_buffer(odd.program, 64, 64, WL_SHM_FORMAT_ARGB8888, &dots), 0, 0);
	wl_surface_damage_buffer(surface, 0, 0, INT32_MAX, INT32_MAX);
	wl_surface_commit(surface);
}

static struct odd_window begin(void) {
	struct odd_window window = {.surface = wl_compositor_create_surface(odd.program->compositor)};
	window.xdg = xdg_wm_base_get_xdg_surface(odd.shell, window.surface);
	xdg_surface_add_listener(window.xdg, &xdg_listener, NULL);
	window.toplevel = xdg_surface_get_toplevel(window.xdg);
	zxdg_decoration_manager_v1_get_toplevel_decoration(odd.program->frames, window.toplevel);
	return window;
}

static struct odd_window open(void) {
	struct odd_window window = begin();
	wl_surface_commit(window.surface);
	settle();
	show(window.surface);
	settle();
	return window;
}

// Sizes

static void large_geometry(void) {
	struct odd_window window = begin();
	wl_surface_commit(window.surface);
	settle();
	xdg_surface_set_window_geometry(window.xdg, 1000, 1000, HUGE_SIZE, HUGE_SIZE);
	show(window.surface);
	settle();
	xdg_toplevel_set_maximized(window.toplevel);
	settle();
	xdg_toplevel_unset_maximized(window.toplevel);
}

static void wide_parts(void) {
	struct odd_window window = open();
	for (int side = -1; side < 2; side += 2) {
		struct wl_surface *part = wl_compositor_create_surface(odd.program->compositor);
		wl_subsurface_set_position(wl_subcompositor_get_subsurface(odd.parts, part, window.surface),
			side * 2000000000, side * 2000000000);
		show(part);
		wl_surface_commit(window.surface);
		settle();
	}
}

static void large_view(void) {
	struct odd_window window = open();
	wp_viewport_set_destination(wp_viewporter_get_viewport(odd.views, window.surface), HUGE_SIZE, HUGE_SIZE);
	wl_surface_commit(window.surface);
	settle();
	xdg_toplevel_set_fullscreen(window.toplevel, NULL);
	settle();
	xdg_toplevel_unset_fullscreen(window.toplevel);
}

static void large_limits(void) {
	struct odd_window window = open();
	xdg_toplevel_set_min_size(window.toplevel, HUGE_SIZE, HUGE_SIZE);
	wl_surface_commit(window.surface);
	settle();
	keys_press(odd.program, 64, 105, 0); // Super and Left
	xdg_toplevel_set_maximized(window.toplevel);
	settle();
	xdg_toplevel_unset_maximized(window.toplevel);
}

static void far_menu(void) {
	struct odd_window window = open();
	xdg_toplevel_show_window_menu(window.toplevel, odd.program->seat, 0, INT32_MAX, INT32_MAX);
	xdg_toplevel_show_window_menu(window.toplevel, odd.program->seat, 0, INT32_MIN, INT32_MIN);
}

static bool applied, refused;

// Menus

static struct xdg_positioner *place(int width, int height, int by) {
	struct xdg_positioner *place = xdg_wm_base_create_positioner(odd.shell);
	xdg_positioner_set_size(place, width, height);
	xdg_positioner_set_anchor_rect(place, by, by, 1, 1);
	xdg_positioner_set_constraint_adjustment(place, 63);
	return place;
}

static struct odd_window open_menu(struct xdg_surface *parent, struct xdg_positioner *where, struct xdg_popup **menu) {
	struct odd_window window = {.surface = wl_compositor_create_surface(odd.program->compositor)};
	window.xdg = xdg_wm_base_get_xdg_surface(odd.shell, window.surface);
	xdg_surface_add_listener(window.xdg, &xdg_listener, NULL);
	*menu = xdg_surface_get_popup(window.xdg, parent, where);
	return window;
}

static void menu_far_away(void) {
	struct odd_window window = open();
	struct xdg_popup *menu;
	const int far[] = {INT32_MAX, INT32_MIN, 0};
	for (int at = 0; at < 3; at++) {
		struct odd_window own = open_menu(window.xdg, place(HUGE_SIZE, HUGE_SIZE, far[at]), &menu);
		wl_surface_commit(own.surface);
		settle();
		show(own.surface);
	}
}

// Its place counts from the window, and both together are more than a number can say.
static void menu_farther_away(void) {
	struct odd_window window = open();
	struct xdg_popup *menu;
	const struct odd_window own = open_menu(window.xdg, place(10, 10, HUGE_SIZE - 10), &menu);
	wl_surface_commit(own.surface);
}

static void on_menu_place(void *data, struct xdg_popup *menu, int32_t x, int32_t y, int32_t width, int32_t height) {
	applied = true;
	refused = x < 0 || y < 0;
}
static void on_menu_done(void *data, struct xdg_popup *menu) {
}
static void on_menu_moved(void *data, struct xdg_popup *menu, uint32_t token) {
}
static const struct xdg_popup_listener menu_listener = {
	.configure = on_menu_place,
	.popup_done = on_menu_done,
	.repositioned = on_menu_moved,
};

// Far to the right and below, and pushed on from there. It must not come out on the other side.
static void pushed_menu(void) {
	struct odd_window window = open();
	struct xdg_positioner *where = xdg_wm_base_create_positioner(odd.shell);
	xdg_positioner_set_size(where, 10, 10);
	xdg_positioner_set_anchor_rect(where, HUGE_SIZE - 10, HUGE_SIZE - 10, 1, 1);
	xdg_positioner_set_offset(where, HUGE_SIZE - 10, HUGE_SIZE - 10);
	xdg_positioner_set_gravity(where, XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
	struct xdg_popup *menu;
	const struct odd_window own = open_menu(window.xdg, where, &menu);
	xdg_popup_add_listener(menu, &menu_listener, NULL);
	applied = refused = false;
	wl_surface_commit(own.surface);
	settle();
	CHECK(applied && !refused);
}

static void deep_menus(void) {
	struct odd_window window = open();
	struct xdg_positioner *where = place(10, 10, 0);
	struct xdg_surface *parent = window.xdg;
	for (int depth = 0; depth < 200 && wl_display_get_error(odd.program->display) == 0; depth++) {
		struct xdg_popup *menu;
		parent = open_menu(parent, where, &menu).xdg;
		if (depth % 100 == 0) {
			wl_display_roundtrip(odd.program->display);
		}
	}
	wl_display_roundtrip(odd.program->display);
	CHECK(wl_display_get_error(odd.program->display) != 0); // It is thrown out.
}

// A menu that is moved before it was ever there.
static void early_menu(void) {
	struct odd_window window = open();
	struct xdg_popup *menu;
	open_menu(window.xdg, place(10, 10, 0), &menu);
	xdg_popup_reposition(menu, place(20, 20, 0), 1);
}

// Parts of a window in each other, without an end.
static void deep_parts(void) {
	struct odd_window window = open();
	uint32_t *dots;
	struct wl_buffer *buffer = program_buffer(odd.program, 64, 64, WL_SHM_FORMAT_ARGB8888, &dots);
	struct wl_surface *parent = window.surface;
	for (int depth = 0; depth < 200 && wl_display_get_error(odd.program->display) == 0; depth++) {
		struct wl_surface *part = wl_compositor_create_surface(odd.program->compositor);
		wl_subcompositor_get_subsurface(odd.parts, part, parent);
		wl_surface_attach(part, buffer, 0, 0);
		wl_surface_commit(part);
		if (parent != window.surface) {
			wl_surface_commit(parent);
		}
		parent = part;
		if (depth % 100 == 0) {
			wl_display_roundtrip(odd.program->display);
		}
	}
	wl_display_roundtrip(odd.program->display);
	CHECK(wl_display_get_error(odd.program->display) != 0); // It is thrown out.
}

// Layers

static void on_layer_configure(void *data, struct zwlr_layer_surface_v1 *layer, uint32_t serial, uint32_t width,
		uint32_t height) {
	zwlr_layer_surface_v1_ack_configure(layer, serial);
	show(data);
}
static void on_layer_closed(void *data, struct zwlr_layer_surface_v1 *layer) {
}
static const struct zwlr_layer_surface_v1_listener layer_listener = {
	.configure = on_layer_configure,
	.closed = on_layer_closed,
};

static void greedy_layer(void) {
	const int zones[] = {HUGE_SIZE, 2000000000, 1000};
	for (int at = 0; at < 3; at++) {
		struct wl_surface *surface = wl_compositor_create_surface(odd.program->compositor);
		struct zwlr_layer_surface_v1 *layer = zwlr_layer_shell_v1_get_layer_surface(odd.program->layers, surface, NULL,
			ZWLR_LAYER_SHELL_V1_LAYER_TOP, "odd");
		zwlr_layer_surface_v1_set_size(layer, 0, 64);
		zwlr_layer_surface_v1_set_anchor(layer, 13);
		zwlr_layer_surface_v1_set_exclusive_zone(layer, zones[at]);
		zwlr_layer_surface_v1_set_margin(layer, HUGE_SIZE, HUGE_SIZE, HUGE_SIZE, HUGE_SIZE);
		zwlr_layer_surface_v1_add_listener(layer, &layer_listener, surface);
		wl_surface_commit(surface);
		settle();
		// Windows still have a place.
		struct sheet *sheet = window_open(odd.program, 200, 100, RED, "Red");
		struct shot shot = shot_screen(odd.program);
		int box[4];
		CHECK(shot_find(&shot, RED, box) && box[2] - box[0] == 199 && box[3] - box[1] == 99);
		sheet_close(sheet);
	}
}

// Screens

static void far_screens(void) {
	CHECK(kill(process, SIGUSR1) == 0); // a second one
	for (int tries = 0; odd.count < 2 && tries < 100; tries++) {
		usleep(20000);
		settle();
	}
	CHECK(odd.count == 2);
	struct zwlr_output_configuration_v1 *all = zwlr_output_manager_v1_create_configuration(odd.screens, odd.serial);
	for (int at = 0; at < 2; at++) {
		struct zwlr_output_configuration_head_v1 *head = zwlr_output_configuration_v1_enable_head(all, odd.heads[at]);
		zwlr_output_configuration_head_v1_set_position(head, at == 0 ? -2000000000 : 2000000000, 0);
	}
	zwlr_output_configuration_v1_apply(all);
	settle();
	CHECK(kill(process, SIGUSR2) == 0);
	settle();
}


static void on_succeeded(void *data, struct zwlr_output_configuration_v1 *all) {
	applied = true;
}
static void on_failed(void *data, struct zwlr_output_configuration_v1 *all) {
	refused = true;
}
static void on_cancelled(void *data, struct zwlr_output_configuration_v1 *all) {
}
static const struct zwlr_output_configuration_v1_listener configuration_listener = {
	.succeeded = on_succeeded,
	.failed = on_failed,
	.cancelled = on_cancelled,
};

// It would have no room for a single point.
static void small_screen(void) {
	CHECK(odd.count > 0);
	struct odd_window window = open();
	struct zwlr_output_configuration_v1 *all = zwlr_output_manager_v1_create_configuration(odd.screens, odd.serial);
	zwlr_output_configuration_v1_add_listener(all, &configuration_listener, NULL);
	struct zwlr_output_configuration_head_v1 *head = zwlr_output_configuration_v1_enable_head(all, odd.heads[0]);
	zwlr_output_configuration_head_v1_set_custom_mode(head, 1, 1, 0);
	zwlr_output_configuration_head_v1_set_scale(head, wl_fixed_from_int(8));
	zwlr_output_configuration_v1_apply(all);
	settle();
	CHECK(refused && !applied);
	xdg_toplevel_set_maximized(window.toplevel);
}

static void on_picture(void *data, struct zwlr_screencopy_frame_v1 *frame, uint32_t format, uint32_t width,
		uint32_t height, uint32_t stride) {
	applied = true;
}
static void on_flags(void *data, struct zwlr_screencopy_frame_v1 *frame, uint32_t flags) {
}
static void on_ready(void *data, struct zwlr_screencopy_frame_v1 *frame, uint32_t high, uint32_t low, uint32_t rest) {
}
static void on_no_picture(void *data, struct zwlr_screencopy_frame_v1 *frame) {
	refused = true;
}
static const struct zwlr_screencopy_frame_v1_listener picture_listener = {
	.buffer = on_picture,
	.flags = on_flags,
	.ready = on_ready,
	.failed = on_no_picture,
};

// Where the part ends is more than a number can say, and looked as if it was on the screen.
static void far_picture(void) {
	CHECK(odd.pictures != NULL);
	applied = refused = false;
	zwlr_screencopy_frame_v1_add_listener(zwlr_screencopy_manager_v1_capture_output_region(odd.pictures, 0,
		odd.program->output, HUGE_SIZE - 10, 0, 100, 100), &picture_listener, NULL);
	settle();
	CHECK(refused && !applied);
}

static const struct {
	const char *name;
	void (*does)(void);
} all[] = {
	{"large geometry", large_geometry},
	{"wide parts", wide_parts},
	{"large view", large_view},
	{"large limits", large_limits},
	{"far menu", far_menu},
	{"menu far away", menu_far_away},
	{"menu farther away", menu_farther_away},
	{"greedy layer", greedy_layer},
	{"far screens", far_screens},
	{"small screen", small_screen},
	{"far picture", far_picture},
	{"deep menus", deep_menus},
	{"early menu", early_menu},
	{"pushed menu", pushed_menu},
	{"deep parts", deep_parts},
};

int main(int count, char *words[]) {
	CHECK(count >= 2);
	struct program *program = program_start(words[1]);
	process = program->manager;
	for (size_t at = 0; at < sizeof(all) / sizeof(all[0]); at++) {
		if (count == 2 || strcmp(words[2], all[at].name) == 0) {
			try(program, all[at].name, all[at].does);
		}
	}
	program_end(program);
	return EXIT_SUCCESS;
}
