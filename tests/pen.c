// A drawing tablet: a program that knows of it gets the pen, and for all others it is a mouse: pen <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <math.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "luminus-trial-v1-client.h"
#include "painter.h"
#include "program.h"
#include "told.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	BLUE = 0xff0000ff,
	SUPER = 64,
	TITLE = 36,
};

static struct luminus_trial_v1 *trial;
static struct ext_session_lock_manager_v1 *locks;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static void pen_near(struct program *program, bool near, int x, int y) {
	luminus_trial_v1_pen_near(trial, near, wl_fixed_from_int(x), wl_fixed_from_int(y));
	program_settle(program);
}
static void pen_move(struct program *program, int x, int y, double pressure) {
	luminus_trial_v1_pen_move(trial, wl_fixed_from_int(x), wl_fixed_from_int(y), wl_fixed_from_double(pressure));
	program_settle(program);
}
static void pen_tip(struct program *program, bool down) {
	luminus_trial_v1_pen_tip(trial, down);
	program_settle(program);
}
static void pen_button(struct program *program, uint32_t button, bool down) {
	luminus_trial_v1_pen_button(trial, button, down);
	program_settle(program);
}
static void hold_keys(struct program *program, uint32_t keys) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, keys, 0, 0, 0);
	program_settle(program);
}

static bool is_at(struct program *program, uint32_t color, int x, int y) {
	int box[4] = {0};
	const struct shot shot = shot_screen(program);
	const bool right = shot_find(&shot, color, box) && box[0] == x && box[1] == y;
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	if (!right) {
		fprintf(stderr, "it is at %d,%d\n", box[0], box[1]);
	}
	return right;
}
static void place(struct program *program, uint32_t color, int *x, int *y) {
	int box[4];
	const struct shot shot = shot_screen(program);
	CHECK(shot_find(&shot, color, box));
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	*x = box[0];
	*y = box[1];
}

static bool shown; // the picture of the pen
static void on_enter(void *data, struct wl_surface *surface, struct wl_output *output) {
	shown = true;
}
static void on_leave(void *data, struct wl_surface *surface, struct wl_output *output) {
	shown = false;
}
static void on_scale(void *data, struct wl_surface *surface, int32_t scale) {
}
static void on_transform(void *data, struct wl_surface *surface, uint32_t transform) {
}
static const struct wl_surface_listener picture_listener = {
	.enter = on_enter,
	.leave = on_leave,
	.preferred_buffer_scale = on_scale,
	.preferred_buffer_transform = on_transform,
};

// A program that knows nothing of pens.
static void as_mouse(struct program *program, struct painter *painter, struct sheet *red) {
	int x, y;
	place(program, RED, &x, &y);
	pen_near(program, true, x + 50, y + 60);
	CHECK(program->pointed == red->surface && program->pointed_x == 50 && program->pointed_y == 60);
	CHECK(painter->on == NULL);
	pen_tip(program, true);
	CHECK(program->clicks == 1 && program->button == BTN_LEFT);
	pen_move(program, x - 20, y + 70, 0.5); // It holds on to the window meanwhile.
	CHECK(program->pointed == red->surface && program->pointed_x == -20);
	pen_move(program, x + 60, y + 70, 0.5);
	pen_tip(program, false);
	pen_button(program, BTN_STYLUS, true);
	CHECK(program->clicks == 2 && program->button == BTN_RIGHT);
	pen_button(program, BTN_STYLUS, false);
	pen_button(program, BTN_STYLUS2, true);
	CHECK(program->clicks == 3 && program->button == BTN_MIDDLE);
	pen_near(program, false, x + 60, y + 70);
	// It is gone, and has let go of what it held.
	CHECK(program->pointed == NULL);
	pen_near(program, true, x + 10, y + 10);
	CHECK(program->pointed == red->surface);
	pen_tip(program, true);
	CHECK(program->clicks == 4);
	pen_tip(program, false);

	// By its title, and by its edge.
	pen_move(program, x + 100, y - TITLE / 2, 0);
	CHECK(program->pointed == NULL);
	pen_tip(program, true);
	pen_move(program, x + 130, y - TITLE / 2 + 40, 0.3);
	pen_move(program, x + 150, y - TITLE / 2 + 50, 0.3);
	pen_tip(program, false);
	CHECK(is_at(program, RED, x + 50, y + 50));
	pen_move(program, x + 100, y - TITLE / 2 + 50, 0);
	CHECK(is_at(program, RED, x + 50, y + 50));
	pen_tip(program, true);
	pen_move(program, x + 50, y - TITLE / 2, 0.3);
	pen_near(program, false, 0, 0); // This also lets go of it.
	CHECK(is_at(program, RED, x, y));
	pen_near(program, true, 10, 10);
	CHECK(is_at(program, RED, x, y));

	hold_keys(program, SUPER);
	pen_move(program, x + 100, y + 100, 0);
	pen_tip(program, true);
	pen_move(program, x + 120, y + 100, 0.3);
	pen_tip(program, false);
	hold_keys(program, 0);
	CHECK(is_at(program, RED, x + 20, y) && painter->nears == 0);
	pen_near(program, false, 0, 0);
}

// One that knows of them gets all of it.
static void as_pen(struct program *program, struct program *other, struct painter *painter, struct sheet *green) {
	int x, y;
	place(program, GREEN, &x, &y);
	const unsigned clicks = other->clicks;
	pen_near(program, true, x + 30, y + 40);
	program_settle(other);
	CHECK(painter->on == green->surface && painter->x == 30 && painter->y == 40 && painter->nears == 1);
	CHECK(other->pointed == NULL && program->pointed == NULL);
	pen_move(program, x + 31, y + 42, 0);
	luminus_trial_v1_pen_lean(trial, wl_fixed_from_double(20.5), wl_fixed_from_int(-30));
	program_settle(program);
	program_settle(other);
	CHECK(painter->x == 31 && painter->y == 42 && painter->tilt_x == 20.5 && painter->tilt_y == -30);

	// It may draw the pen itself.
	struct wl_surface *picture = wl_compositor_create_surface(other->compositor);
	wl_surface_add_listener(picture, &picture_listener, NULL);
	struct sheet sheet = {.program = other, .surface = picture, .color = BLUE, .width = 16, .height = 16};
	painter_show(painter, picture);
	sheet_paint(&sheet);
	program_settle(other);
	program_settle(other);
	CHECK(shown);

	pen_tip(program, true);
	pen_move(program, x + 40, y + 50, 0.25);
	program_settle(other);
	CHECK(painter->down && painter->downs == 1 && painter->x == 40 && fabs(painter->pressure - 0.25) < 0.01);
	const unsigned frames = painter->frames;
	pen_move(program, x - 200, y + 50, 0.75); // A line goes on beside the window.
	program_settle(other);
	CHECK(painter->on == green->surface && painter->x == -200 && fabs(painter->pressure - 0.75) < 0.01);
	CHECK(painter->frames > frames);
	pen_button(program, BTN_STYLUS, true);
	program_settle(other);
	CHECK(painter->button == BTN_STYLUS && painter->button_down);
	pen_button(program, BTN_STYLUS, false);
	pen_tip(program, false);
	program_settle(other);
	CHECK(!painter->button_down && !painter->down && painter->ups == 1 && painter->on == NULL && painter->fars == 1);

	// It is no mouse there, and brings the window to the front all the same.
	CHECK(other->clicks == clicks && other->pointed == NULL);
	keys_alt(program, KEY_TAB);
	program_settle(other);
	CHECK(!green->active);
	pen_move(program, x + 10, y + 180, 0); // The rest is behind the other one.
	pen_tip(program, true);
	pen_tip(program, false);
	program_settle(other);
	CHECK(green->active && painter->downs == 2);

	// On its title it is a mouse, as everywhere.
	pen_move(program, x + 100, y - TITLE / 2, 0);
	program_settle(other);
	CHECK(painter->on == NULL);
	pen_tip(program, true);
	pen_move(program, x + 100, y - TITLE / 2 + 30, 0.5);
	pen_tip(program, false);
	CHECK(is_at(program, GREEN, x, y + 30));
	// With Super the window manager gets it, and the program does not hear of the tip.
	pen_move(program, x + 280, y + 200, 0);
	program_settle(other);
	CHECK(painter->on == green->surface);
	hold_keys(program, SUPER);
	pen_tip(program, true);
	pen_move(program, x + 280, y + 170, 0.5);
	pen_tip(program, false);
	hold_keys(program, 0);
	program_settle(other);
	CHECK(is_at(program, GREEN, x, y) && painter->downs == 2 && painter->on == green->surface);

	// The program asks to be moved, as those that draw their titles themselves.
	pen_tip(program, true);
	program_settle(other);
	CHECK(painter->downs == 3);
	xdg_toplevel_move(green->toplevel, other->seat, painter->serial);
	program_settle(other);
	pen_move(program, x + 290, y + 190, 0.5);
	program_settle(other);
	CHECK(painter->on == NULL);
	pen_move(program, x + 300, y + 200, 0.5);
	pen_tip(program, false);
	program_settle(other);
	CHECK(is_at(program, GREEN, x + 20, y + 30) && painter->on == green->surface);
	// But not once the pen is up.
	xdg_toplevel_move(green->toplevel, other->seat, painter->serial);
	program_settle(other);
	pen_move(program, x + 280, y + 170, 0);
	pen_move(program, x + 280, y + 160, 0);
	CHECK(is_at(program, GREEN, x + 20, y + 30));
	pen_near(program, false, 0, 0);
	program_settle(other);
	CHECK(painter->on == NULL && painter->nears == painter->fars);
}

// The buttons on the tablet go where the keys go.
static void buttons(struct program *program, struct program *other, struct painter *painter, struct sheet *green) {
	CHECK(painter->pad != NULL && painter->pad_buttons == 4 && painter->pad_on == green->surface);
	luminus_trial_v1_tablet_button(trial, 2, 1, 0);
	luminus_trial_v1_tablet_button(trial, 2, 0, 1);
	luminus_trial_v1_tablet_ring(trial, wl_fixed_from_int(90));
	program_settle(program);
	program_settle(other);
	CHECK(painter->pad_downs == 1 && painter->pad_ups == 1 && painter->pad_button == 2 && painter->pad_mode == 1);
	CHECK(painter->angle == 90);
	luminus_trial_v1_tablet_ring(trial, wl_fixed_from_int(-1));
	luminus_trial_v1_tablet_button(trial, 9, 1, 0); // There is no such button.
	program_settle(program);
	program_settle(other);
	CHECK(painter->angle == -1 && painter->pad_downs == 1);
	keys_alt(program, KEY_TAB);
	program_settle(other);
	CHECK(painter->pad_on == NULL);
	luminus_trial_v1_tablet_button(trial, 1, 1, 0);
	luminus_trial_v1_tablet_button(trial, 1, 0, 0);
	program_settle(program);
	program_settle(other);
	CHECK(painter->pad_downs == 1);
	keys_alt(program, KEY_TAB);
	program_settle(other);
	CHECK(painter->pad_on == green->surface);
}

// Nothing reaches a program while the screens are locked, not even the rest of a line.
static void locked(struct program *program, struct program *other, struct painter *painter, struct sheet *green) {
	int x, y;
	place(program, GREEN, &x, &y);
	pen_near(program, true, x + 200, y + 150);
	pen_tip(program, true);
	program_settle(other);
	CHECK(painter->down);
	struct ext_session_lock_v1 *all = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	program_settle(program);
	program_settle(other);
	CHECK(!painter->down && painter->on == NULL && painter->pad_on == NULL);
	const unsigned nears = painter->nears, downs = painter->downs, pads = painter->pad_downs;
	pen_move(program, x + 210, y + 150, 0.5);
	pen_tip(program, false);
	pen_move(program, x + 200, y + 150, 0.5);
	pen_tip(program, true);
	pen_tip(program, false);
	luminus_trial_v1_tablet_button(trial, 1, 1, 0);
	luminus_trial_v1_tablet_button(trial, 1, 0, 0);
	program_settle(program);
	program_settle(other);
	CHECK(painter->nears == nears && painter->downs == downs && painter->pad_downs == pads);
	ext_session_lock_v1_unlock_and_destroy(all);
	program_settle(program);
	pen_move(program, x + 210, y + 150, 0);
	program_settle(other);
	CHECK(painter->on == green->surface);
}

// What it is on goes, and then the tablet itself.
static void gone(struct program *program, struct program *other, struct painter *painter, struct sheet *green,
		struct sheet *red) {
	int x, y;
	pen_tip(program, true);
	program_settle(other);
	CHECK(painter->down);
	sheet_close(green);
	program_settle(other);
	CHECK(painter->on == NULL);
	place(program, RED, &x, &y);
	pen_move(program, x + 50, y + 50, 0.5);
	pen_tip(program, false);
	CHECK(program->pointed == red->surface);

	pen_move(program, x + 50, y - TITLE / 2, 0);
	pen_tip(program, true);
	pen_move(program, x + 60, y - TITLE / 2, 0.5);
	luminus_trial_v1_tablet_out(trial);
	program_settle(program);
	program_settle(other);
	CHECK(painter->tablet == NULL && painter->pen == NULL && painter->pad == NULL);
	CHECK(is_at(program, RED, x + 10, y));
	// Nothing holds on to the window any more.
	hand_move(program, 20, 20);
	hand_move(program, x + 30, y + 30);
	CHECK(is_at(program, RED, x + 10, y) && program->pointed == red->surface);
	const unsigned clicks = program->clicks;
	hand_press(program, true);
	hand_press(program, false);
	CHECK(program->clicks == clicks + 1);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	struct program *program = program_start(words[1]);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	trial = wl_registry_bind(program->registry, program->trial_name, &luminus_trial_v1_interface, 2);
	program_settle(program);
	CHECK(locks != NULL);
	told_start(program);
	struct program *other = program_join(program);
	struct painter *painter = painter_start(other);
	CHECK(painter->tablet != NULL && painter->pad != NULL);
	program->wants_frames = other->wants_frames = true;
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	as_mouse(program, painter, red);
	struct sheet *green = window_open(other, 400, 300, GREEN, "green");
	program_settle(program);
	as_pen(program, other, painter, green);
	buttons(program, other, painter, green);
	locked(program, other, painter, green);
	gone(program, other, painter, green, red);
	program_end(other);
	program_end(program);
	return EXIT_SUCCESS;
}
