// A program holds the pointer, as games do, and hears how far the hand goes: hold <luminus>
#define _GNU_SOURCE
#include <linux/input-event-codes.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "ext-session-lock-v1-client.h"
#include "finger.h"
#include "holder.h"
#include "pointer-constraints-unstable-v1-client.h"
#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "wlr-virtual-pointer-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	BLUE = 0xff0000ff,
	SUPER = 64,
	ONCE = ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_ONESHOT,
	ALWAYS = ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT,
};

static struct ext_session_lock_manager_v1 *locks;
static struct wl_subcompositor *composer;

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	} else if (strcmp(interface, wl_subcompositor_interface.name) == 0) {
		composer = wl_registry_bind(registry, name, &wl_subcompositor_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

static struct wl_region *region(struct program *program, int x, int y, int width, int height) {
	struct wl_region *region = wl_compositor_create_region(program->compositor);
	wl_region_add(region, x, y, width, height);
	return region;
}

static bool is_on(const struct program *program, const struct sheet *sheet, int x, int y) {
	const bool right = program->pointed == sheet->surface && program->pointed_x == x && program->pointed_y == y;
	if (!right) {
		fprintf(stderr, "it is %s it at %d,%d\n", program->pointed == sheet->surface ? "on" : "beside", program->pointed_x,
			program->pointed_y);
	}
	return right;
}

static void hold_keys(struct program *program, uint32_t keys) {
	zwp_virtual_keyboard_v1_modifiers(program->keys, keys, 0, 0, 0);
	program_settle(program);
}

static bool finds(struct program *program, uint32_t color, int box[4]) {
	const struct shot shot = shot_screen(program);
	return shot_find(&shot, color, box);
}

// It stands still, the program hears of the hand, and a way out is always there.
static void stands(struct program *program, struct sheet *red) {
	hand_move(program, 540, 360);
	CHECK(is_on(program, red, 100, 150));
	went(0, 0);
	push(program, 5, -3.5);
	CHECK(is_on(program, red, 105, 146) && went(5, -3.5));

	struct zwp_locked_pointer_v1 *wish = lock(program, red->surface, ALWAYS);
	CHECK(held && begun == 1);
	push(program, 700, 20);
	push(program, -10, 0.5);
	CHECK(is_on(program, red, 105, 146) && went(690, 20.5));
	// A device that says places and not ways, such as the pointer of a virtual machine.
	hand_move(program, 600, 300);
	hand_move(program, 610, 320);
	CHECK(is_on(program, red, 105, 146));
	went(0, 0);
	hand_move(program, 612, 319);
	CHECK(went(2, -1));
	const unsigned clicks = program->clicks;
	hand_press(program, true);
	hand_press(program, false);
	CHECK(program->clicks == clicks + 1 && held);

	// Something small comes over it that nobody has asked for. The clicks still belong to the game.
	struct sheet *note = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, 0, 400, 400, 0, BLUE);
	zwlr_layer_surface_v1_set_keyboard_interactivity(note->layer, 2); // It would take the keyboard with a click.
	wl_surface_commit(note->surface);
	push(program, 1, 0);
	hand_press(program, true);
	hand_press(program, false);
	CHECK(held && program->clicks == clicks + 2 && is_on(program, red, 105, 146) && went(1, 0));
	// One that takes the keyboard ends it.
	zwlr_layer_surface_v1_set_keyboard_interactivity(note->layer, 1);
	wl_surface_commit(note->surface);
	program_settle(program);
	CHECK(!held && program->typed == note->surface);
	push(program, 1, 0);
	CHECK(program->pointed == note->surface);
	sheet_close(note);
	push(program, 1, 0);
	CHECK(held && begun == 2 && program->typed == red->surface);

	// The keys of the window manager still work: this fills the screen, and the pointer comes along with the window.
	keys_press(program, SUPER, KEY_UP, 0);
	CHECK(red->maximized && held);
	keys_press(program, SUPER, KEY_DOWN, 0);
	CHECK(!red->maximized && held);
	unlock(program, wish);
	push(program, 0, 0.5);
	CHECK(is_on(program, red, 107, 147));

	// Another window is used, and at once the pointer is free.
	wish = lock(program, red->surface, ALWAYS);
	CHECK(held && begun == 3);
	struct sheet *green = window_open(program, 200, 100, GREEN, "green");
	CHECK(!held && ended == 2 && green->active);
	went(0, 0);
	hand_move(program, 600, 340);
	hand_move(program, 640, 360);
	CHECK(is_on(program, green, 100, 50));
	keys_alt(program, KEY_TAB);
	CHECK(red->active && !held);
	hand_move(program, 540, 360);
	CHECK(held && begun == 4);
	keys_alt(program, KEY_TAB);
	CHECK(green->active && !held);
	keys_alt(program, KEY_TAB);
	push(program, 1, 0); // It is above the other one now, and the pointer finds that out with its next step.
	CHECK(red->active && held);
	sheet_close(green);
	CHECK(held);
	unlock(program, wish);
}

// The program says where its own pointer is.
static void hints(struct program *program, struct sheet *red) {
	hand_move(program, 540, 360);
	struct zwp_locked_pointer_v1 *wish = lock(program, red->surface, ALWAYS);
	zwp_locked_pointer_v1_set_cursor_position_hint(wish, wl_fixed_from_int(300), wl_fixed_from_int(20));
	wl_surface_commit(red->surface);
	program_settle(program);
	CHECK(held && is_on(program, red, 100, 150));
	unlock(program, wish);
	CHECK(is_on(program, red, 300, 20));

	// But not outside of its window.
	wish = lock(program, red->surface, ALWAYS);
	zwp_locked_pointer_v1_set_cursor_position_hint(wish, wl_fixed_from_int(500), wl_fixed_from_int(20));
	wl_surface_commit(red->surface);
	program_settle(program);
	unlock(program, wish);
	CHECK(is_on(program, red, 300, 20));

	// The window has moved meanwhile.
	int box[4];
	wish = lock(program, red->surface, ALWAYS);
	zwp_locked_pointer_v1_set_cursor_position_hint(wish, wl_fixed_from_int(10), wl_fixed_from_int(10));
	wl_surface_commit(red->surface);
	keys_press(program, SUPER, KEY_LEFT, 0);
	CHECK(held && finds(program, RED, box) && box[0] < 20);
	unlock(program, wish);
	CHECK(is_on(program, red, 10, 10));
	push(program, 1, 0);
	CHECK(is_on(program, red, 11, 10));
	keys_press(program, SUPER, KEY_B, 0);
	program_settle(program);
	CHECK(finds(program, RED, box) && box[0] == 440);
	hand_move(program, 540, 360);
}

static void once(struct program *program, struct sheet *red) {
	struct sheet *green = window_open(program, 200, 100, GREEN, "green");
	keys_alt(program, KEY_TAB);
	hand_move(program, 500, 250);
	struct zwp_locked_pointer_v1 *wish = lock(program, red->surface, ONCE);
	CHECK(held);
	const unsigned before = begun;
	keys_alt(program, KEY_TAB);
	CHECK(!held);
	keys_alt(program, KEY_TAB);
	push(program, 1, 0);
	CHECK(red->active && !held && begun == before);
	// The next one may come at once.
	struct zwp_locked_pointer_v1 *next = lock(program, red->surface, ONCE);
	CHECK(held);
	zwp_locked_pointer_v1_destroy(wish);
	unlock(program, next);
	sheet_close(green);
}

// Within the window, or a part of it.
static void stays_inside(struct program *program, struct sheet *red) {
	hand_move(program, 540, 360);
	struct zwp_confined_pointer_v1 *wish = fence(program, red->surface, NULL, ALWAYS);
	CHECK(held);
	went(0, 0);
	push(program, 1000, 10);
	CHECK(is_on(program, red, 399, 160) && went(1000, 10));
	hand_move(program, 0, 0);
	CHECK(held && is_on(program, red, 0, 0));
	push(program, -5, 700);
	CHECK(held && is_on(program, red, 0, 299));
	// Another size, and it is brought back into it.
	struct wl_region *part = region(program, 50, 60, 100, 80);
	wl_region_add(part, 150, 60, 100, 20);
	zwp_confined_pointer_v1_set_region(wish, part);
	wl_surface_commit(red->surface);
	push(program, 1, 0);
	CHECK(held && is_on(program, red, 50, 139));
	push(program, 500, 0);
	CHECK(is_on(program, red, 149, 139));
	push(program, 0, -70);
	push(program, 500, 0);
	CHECK(is_on(program, red, 249, 69));
	unfence(program, wish);

	// It begins only once the pointer is there.
	hand_move(program, 450, 220);
	wish = fence(program, red->surface, part, ALWAYS);
	CHECK(!held);
	push(program, 45, 0);
	CHECK(!held);
	push(program, 0, 60);
	CHECK(held && is_on(program, red, 55, 70));

	// A person moves the window, and the program has to let go of the pointer for that.
	int box[4];
	hold_keys(program, SUPER);
	hand_press(program, true);
	CHECK(!held);
	push(program, 100, 50);
	hand_press(program, false);
	hold_keys(program, 0);
	CHECK(finds(program, RED, box) && box[0] == 540 && box[1] == 260 && held);
	unfence(program, wish);
	hold_keys(program, SUPER);
	hand_press(program, true);
	push(program, -100, -50);
	hand_press(program, false);
	hold_keys(program, 0);
	CHECK(finds(program, RED, box) && box[0] == 440 && box[1] == 210);
	wl_region_destroy(part);
}

// The window itself has no wish, but a part of it that is a surface of its own.
static void parts(struct program *program, struct sheet *red) {
	struct wl_surface *part = wl_compositor_create_surface(program->compositor);
	struct wl_subsurface *place = wl_subcompositor_get_subsurface(composer, part, red->surface);
	wl_subsurface_set_position(place, 50, 50);
	wl_subsurface_set_desync(place);
	struct sheet small = {.program = program, .surface = part, .color = BLUE, .width = 100, .height = 100};
	sheet_paint(&small);
	wl_surface_commit(red->surface);
	hand_move(program, 460, 230);
	hand_move(program, 500, 270);
	CHECK(is_on(program, &small, 10, 10));
	struct zwp_confined_pointer_v1 *wish = fence(program, part, NULL, ALWAYS);
	CHECK(held);
	push(program, 300, 0);
	CHECK(held && is_on(program, &small, 99, 10));
	wl_subsurface_destroy(place);
	wl_surface_destroy(part);
	program_settle(program);
	push(program, 300, 0);
	unfence(program, wish);
	CHECK(program->pointed == NULL || program->pointed == red->surface);
}

// While the screens are locked no program has the pointer, and it is free.
static void locked(struct program *program, struct sheet *red) {
	hand_move(program, 540, 360);
	struct zwp_locked_pointer_v1 *wish = lock(program, red->surface, ALWAYS);
	CHECK(held);
	went(0, 0);
	struct ext_session_lock_v1 *all = ext_session_lock_manager_v1_lock(locks);
	program_settle(program);
	program_settle(program);
	CHECK(!held);
	push(program, 5, 0);
	CHECK(!held && went(0, 0));
	ext_session_lock_v1_unlock_and_destroy(all);
	program_settle(program);
	CHECK(held);
	push(program, 5, 0);
	CHECK(went(5, 0));
	unlock(program, wish);
}

// A finger takes the pointer away, and a mouse brings it back.
static void finger(struct program *program, struct sheet *red) {
	struct fingers *fingers = fingers_start(program, true);
	hand_move(program, 540, 360);
	struct zwp_locked_pointer_v1 *wish = lock(program, red->surface, ALWAYS);
	CHECK(held);
	finger_down(program, fingers, 1, 600, 300);
	CHECK(!held && fingers->on == red->surface && fingers->x == 160 && program->pointed == NULL);
	finger_up(program, fingers, 1);
	push(program, 1, 0);
	CHECK(held);
	unlock(program, wish);
}

// A corner does nothing while somebody plays, and the glass stays where the pointer is.
static void corner(struct program *program, struct sheet *red) {
	int box[4];
	keys_press(program, SUPER, KEY_UP, 0);
	hand_move(program, 640, 360);
	CHECK(red->maximized);
	struct zwp_confined_pointer_v1 *wish = fence(program, red->surface, NULL, ALWAYS);
	hand_move(program, 0, 0);
	usleep(100000);
	CHECK(held && finds(program, RED, box));
	unfence(program, wish);
	hand_move(program, 640, 360);
	// It comes to the corner by itself, and is held there before the corner counts.
	zwlr_virtual_pointer_v1_motion_absolute(program->hand, 0, 0, 0, 1280, 720);
	struct zwp_locked_pointer_v1 *still = lock(program, red->surface, ALWAYS);
	usleep(100000);
	CHECK(held && finds(program, RED, box));
	keys_press(program, SUPER, KEY_Z, 0);
	push(program, 50, 50);
	CHECK(held && is_on(program, red, 0, 0) && finds(program, RED, box));
	keys_press(program, SUPER, KEY_Z, 0);
	unlock(program, still);
	hand_move(program, 640, 360);
	hand_move(program, 0, 0);
	usleep(100000);
	CHECK(!finds(program, RED, box));
	hand_move(program, 640, 360);
	hand_move(program, 0, 0);
	usleep(100000);
	CHECK(finds(program, RED, box));
	keys_press(program, SUPER, KEY_DOWN, 0);
}

// Its screen goes, and the window goes to another one with the pointer.
static void screen(struct program *program, struct sheet *red) {
	CHECK(kill(program->manager, SIGUSR1) == 0);
	program_settle(program);
	keys_press(program, SUPER, KEY_O, 0);
	program_settle(program);
	// Points of all screens together, which are now twice as wide.
	hand_move(program, (1280 + 640) / 2, 360);
	CHECK(program->pointed == red->surface);
	struct zwp_locked_pointer_v1 *wish = lock(program, red->surface, ALWAYS);
	CHECK(held);
	CHECK(kill(program->manager, SIGUSR2) == 0);
	program_settle(program);
	program_settle(program);
	push(program, 1, 0);
	hand_press(program, true);
	hand_press(program, false);
	CHECK(program->pointed == red->surface && red->active);
	unlock(program, wish);
	push(program, 1, 0);
	CHECK(program->pointed == red->surface);
}

// A program that gives the mouse to another computer does it from a thin layer at an edge, which takes the keyboard.
static void layer(struct program *program, struct sheet *red) {
	hand_move(program, 540, 360);
	struct sheet *edge = layer_open(program, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, 0, 200, 200, 0, BLUE);
	CHECK(edge->surface == program->pointed || (hand_move(program, 640, 360), edge->surface == program->pointed));
	struct zwp_locked_pointer_v1 *wish = lock(program, edge->surface, ALWAYS);
	CHECK(!held); // It does not have the keyboard.
	zwlr_layer_surface_v1_set_keyboard_interactivity(edge->layer, 1);
	wl_surface_commit(edge->surface);
	program_settle(program);
	CHECK(held && program->typed == edge->surface);
	const int x = program->pointed_x, y = program->pointed_y;
	went(0, 0);
	push(program, 500, 20);
	CHECK(is_on(program, edge, x, y) && went(500, 20));
	// It says where the pointer goes on.
	zwp_locked_pointer_v1_set_cursor_position_hint(wish, wl_fixed_from_int(30), wl_fixed_from_int(40));
	wl_surface_commit(edge->surface);
	unlock(program, wish);
	push(program, 1, 0);
	CHECK(!held && is_on(program, edge, 31, 40));
	// It goes while it holds the pointer.
	lock(program, edge->surface, ALWAYS);
	CHECK(held);
	sheet_close(edge);
	hand_move(program, 540, 360);
	CHECK(program->pointed == red->surface && program->typed == red->surface);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	char path[] = "/tmp/luminus-hold-XXXXXX";
	FILE *file = fdopen(mkstemp(path), "w");
	CHECK(file != NULL);
	fputs("titles = no\ncorner delay = 0\ncorner top-left = show-desktop\nkey super+z = zoom\nkey super+b = back\n", file);
	fclose(file);
	struct program *program = program_start_with(words[1], path);
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, NULL);
	program_settle(program);
	CHECK(locks != NULL && composer != NULL);
	holder_start(program);

	struct sheet *red = window_open(program, 400, 300, RED, "red");
	stands(program, red);
	hints(program, red);
	once(program, red);
	stays_inside(program, red);
	parts(program, red);
	locked(program, red);
	finger(program, red);
	corner(program, red);
	screen(program, red);
	layer(program, red);

	// The window goes while it holds the pointer, and so does the program.
	hand_move(program, 640, 360);
	struct program *other = program_join(program);
	struct sheet *green = window_open(other, 1280, 720, GREEN, "green");
	sheet_close(red);
	red = window_open(program, 400, 300, RED, "red");
	hand_move(program, 600, 340);
	hand_move(program, 640, 360);
	lock(program, red->surface, ALWAYS);
	CHECK(held);
	sheet_close(red);
	hand_move(program, 660, 360);
	program_settle(other);
	CHECK(other->pointed == green->surface);
	program_end(other);
	red = window_open(program, 400, 300, RED, "red");
	hand_move(program, 640, 360);
	lock(program, red->surface, ALWAYS);
	CHECK(held);
	program_end(program); // with a pointer that is held
	unlink(path);
	return EXIT_SUCCESS;
}
