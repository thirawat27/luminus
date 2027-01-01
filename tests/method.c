// Somebody writes with an input method: method <luminus>
#include <linux/input-event-codes.h>
#include <string.h>

#include "ext-session-lock-v1-client.h"
#include "input-method-unstable-v2-client.h"
#include "program.h"
#include "text-input-unstable-v3-client.h"
#include "virtual-keyboard-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	BLUE = 0xff0000ff,
	GREEN = 0xff00ff00,
	ALT = 8,
	SUPER = 64,
};

static struct zwp_text_input_manager_v3 *texts;
static struct ext_session_lock_manager_v1 *locks;
static struct zwp_input_method_manager_v2 *methods;

// Each program finds its own.
static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	const bool writes = data != NULL;
	if (writes && strcmp(interface, zwp_text_input_manager_v3_interface.name) == 0) {
		texts = wl_registry_bind(registry, name, &zwp_text_input_manager_v3_interface, 1);
	} else if (writes && strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0) {
		locks = wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1);
	} else if (!writes && strcmp(interface, zwp_input_method_manager_v2_interface.name) == 0) {
		methods = wl_registry_bind(registry, name, &zwp_input_method_manager_v2_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

// The program with the text
static struct {
	struct wl_surface *surface;
	char preedit[64], committed[64];
	unsigned before, after, done;
} text;

static void on_enter(void *data, struct zwp_text_input_v3 *input, struct wl_surface *surface) {
	text.surface = surface;
}
static void on_leave(void *data, struct zwp_text_input_v3 *input, struct wl_surface *surface) {
	text.surface = NULL;
}
static void on_preedit(void *data, struct zwp_text_input_v3 *input, const char *said, int32_t begin, int32_t end) {
	snprintf(text.preedit, sizeof(text.preedit), "%s", said != NULL ? said : "");
}
static void on_committed(void *data, struct zwp_text_input_v3 *input, const char *said) {
	snprintf(text.committed, sizeof(text.committed), "%s", said != NULL ? said : "");
}
static void on_delete(void *data, struct zwp_text_input_v3 *input, uint32_t before, uint32_t after) {
	text.before = before;
	text.after = after;
}
static void on_text_done(void *data, struct zwp_text_input_v3 *input, uint32_t serial) {
	text.done++;
}
static const struct zwp_text_input_v3_listener text_listener = {
	.enter = on_enter,
	.leave = on_leave,
	.preedit_string = on_preedit,
	.commit_string = on_committed,
	.delete_surrounding_text = on_delete,
	.done = on_text_done,
};

// The input method
static struct {
	bool active, unavailable;
	unsigned done;
	char around[64];
	uint32_t cursor, purpose;
	uint32_t key;
	unsigned keys;
	int words_x, words_y, words_height; // the text, from the list of words
} method;

static void on_activate(void *data, struct zwp_input_method_v2 *own) {
	method.active = true;
}
static void on_deactivate(void *data, struct zwp_input_method_v2 *own) {
	method.active = false;
}
static void on_surrounding(void *data, struct zwp_input_method_v2 *own, const char *said, uint32_t cursor, uint32_t anchor) {
	snprintf(method.around, sizeof(method.around), "%s", said);
	method.cursor = cursor;
}
static void on_cause(void *data, struct zwp_input_method_v2 *own, uint32_t cause) {
}
static void on_content(void *data, struct zwp_input_method_v2 *own, uint32_t hint, uint32_t purpose) {
	method.purpose = purpose;
}
static void on_method_done(void *data, struct zwp_input_method_v2 *own) {
	method.done++;
}
static void on_unavailable(void *data, struct zwp_input_method_v2 *own) {
	*(bool *)data = true;
}
static const struct zwp_input_method_v2_listener method_listener = {
	.activate = on_activate,
	.deactivate = on_deactivate,
	.surrounding_text = on_surrounding,
	.text_change_cause = on_cause,
	.content_type = on_content,
	.done = on_method_done,
	.unavailable = on_unavailable,
};

static void on_keymap(void *data, struct zwp_input_method_keyboard_grab_v2 *grab, uint32_t format, int32_t file,
		uint32_t size) {
}
static void on_key(void *data, struct zwp_input_method_keyboard_grab_v2 *grab, uint32_t serial, uint32_t time,
		uint32_t key, uint32_t state) {
	method.key = key;
	method.keys++;
}
static void on_modifiers(void *data, struct zwp_input_method_keyboard_grab_v2 *grab, uint32_t serial, uint32_t depressed,
		uint32_t latched, uint32_t locked, uint32_t group) {
}
static void on_repeat(void *data, struct zwp_input_method_keyboard_grab_v2 *grab, int32_t rate, int32_t delay) {
}
static const struct zwp_input_method_keyboard_grab_v2_listener grab_listener = {
	.keymap = on_keymap,
	.key = on_key,
	.modifiers = on_modifiers,
	.repeat_info = on_repeat,
};

static void on_rectangle(void *data, struct zwp_input_popup_surface_v2 *popup, int32_t x, int32_t y, int32_t width,
		int32_t height) {
	method.words_x = x;
	method.words_y = y;
	method.words_height = height;
}
static const struct zwp_input_popup_surface_v2_listener popup_listener = {.text_input_rectangle = on_rectangle};

static void settle(struct program *one, struct program *other) {
	for (int times = 0; times < 2; times++) {
		program_settle(one);
		program_settle(other);
	}
}

static void find(struct program *program, void *data) {
	wl_registry_add_listener(wl_display_get_registry(program->display), &registry_listener, data);
	program_settle(program);
}

static void write_here(struct zwp_text_input_v3 *input, int y) {
	zwp_text_input_v3_enable(input);
	zwp_text_input_v3_set_surrounding_text(input, "abc", 3, 3);
	zwp_text_input_v3_set_content_type(input, 0, ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NAME);
	zwp_text_input_v3_set_cursor_rectangle(input, 50, y, 2, 20);
	zwp_text_input_v3_commit(input);
}

// It hears Alt as well and tells of its own keyboard, which knows nothing of the one that somebody holds. That ends no
// choice with Alt+Tab.
static void chooses(struct program *program, struct program *other, struct sheet *red) {
	struct sheet *blue = window_open(program, 300, 200, BLUE, "blue");
	settle(program, other);
	CHECK(blue->active && !red->active);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_LEFTALT, 1);
	zwp_virtual_keyboard_v1_modifiers(program->keys, ALT, 0, 0, 0);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_TAB, 1);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_TAB, 0);
	settle(program, other);
	zwp_virtual_keyboard_v1_modifiers(other->keys, 0, 0, 2, 0);
	zwp_virtual_keyboard_v1_modifiers(other->keys, 0, 0, 0, 0);
	settle(other, program);
	CHECK(blue->active && !red->active);
	zwp_virtual_keyboard_v1_key(program->keys, 0, KEY_LEFTALT, 0);
	zwp_virtual_keyboard_v1_modifiers(program->keys, 0, 0, 0, 0);
	settle(program, other);
	CHECK(red->active);
	sheet_close(blue);
	settle(program, other);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	struct program *program = program_start(words[1]), *other = program_join(program);
	find(program, program);
	find(other, NULL);
	CHECK(texts != NULL && locks != NULL && methods != NULL);
	struct sheet *red = window_open(program, 400, 300, RED, "red");
	struct zwp_text_input_v3 *input = zwp_text_input_manager_v3_get_text_input(texts, program->seat);
	zwp_text_input_v3_add_listener(input, &text_listener, NULL);
	program_settle(program);
	CHECK(text.surface == red->surface);

	// It hears of a text that was there before it, and only one of them can be there.
	write_here(input, 100);
	program_settle(program);
	struct zwp_input_method_v2 *own = zwp_input_method_manager_v2_get_input_method(methods, other->seat);
	zwp_input_method_v2_add_listener(own, &method_listener, &method.unavailable);
	settle(program, other);
	CHECK(method.active && method.done == 1 && !method.unavailable);
	CHECK(strcmp(method.around, "abc") == 0 && method.cursor == 3);
	CHECK(method.purpose == ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NAME);
	bool second = false;
	struct zwp_input_method_v2 *late = zwp_input_method_manager_v2_get_input_method(methods, other->seat);
	zwp_input_method_v2_add_listener(late, &method_listener, &second);
	program_settle(other);
	CHECK(second && !method.unavailable);
	zwp_input_method_v2_destroy(late);

	// The keys go to it, and what it makes of them to the text.
	unsigned heard = program->keys_heard;
	keys_press(program, 0, KEY_A, 0);
	CHECK(program->keys_heard == heard + 2 && method.keys == 0);
	struct zwp_input_method_keyboard_grab_v2 *grab = zwp_input_method_v2_grab_keyboard(own);
	zwp_input_method_keyboard_grab_v2_add_listener(grab, &grab_listener, NULL);
	program_settle(other);
	keys_press(program, 0, KEY_N, 0);
	program_settle(other);
	CHECK(program->keys_heard == heard + 2 && method.keys == 2 && method.key == KEY_N);
	zwp_input_method_v2_set_preedit_string(own, "ni", 0, 2);
	zwp_input_method_v2_commit(own, method.done);
	settle(other, program);
	CHECK(strcmp(text.preedit, "ni") == 0 && text.done == 1 && text.committed[0] == '\0');
	zwp_input_method_v2_commit_string(own, "你");
	zwp_input_method_v2_delete_surrounding_text(own, 1, 0);
	zwp_input_method_v2_commit(own, method.done);
	settle(other, program);
	CHECK(strcmp(text.committed, "你") == 0 && text.done == 2 && text.before == 1 && text.after == 0);
	// What it does not want it gives back.
	zwp_virtual_keyboard_v1_key(other->keys, 0, KEY_B, 1);
	zwp_virtual_keyboard_v1_key(other->keys, 0, KEY_B, 0);
	settle(other, program);
	CHECK(program->keys_heard == heard + 4 && method.keys == 2);

	// The list of words lies below the text, or above it where there is no room.
	struct wl_surface *surface = wl_compositor_create_surface(other->compositor);
	struct zwp_input_popup_surface_v2 *popup = zwp_input_method_v2_get_input_popup_surface(own, surface);
	zwp_input_popup_surface_v2_add_listener(popup, &popup_listener, NULL);
	struct sheet list = {.program = other, .surface = surface, .color = GREEN, .width = 120, .height = 40};
	sheet_paint(&list);
	settle(other, program);
	int window[4], box[4];
	struct shot shot = shot_screen(program);
	CHECK(shot_find(&shot, RED, window) && shot_find(&shot, GREEN, box));
	CHECK(box[0] == window[0] + 50 && box[1] == window[1] + 120 && box[2] - box[0] == 119 && box[3] - box[1] == 39);
	CHECK(method.words_x == 0 && method.words_y == -20 && method.words_height == 20);

	// The keys of Luminus still work.
	keys_press(program, SUPER, KEY_UP, 0);
	settle(program, other);
	CHECK(red->maximized);
	write_here(input, red->height - 20);
	settle(program, other);
	shot = shot_screen(program);
	CHECK(shot_find(&shot, GREEN, box) && box[3] == 720 - 20 - 1);

	chooses(program, other, red);
	write_here(input, red->height - 20);
	settle(program, other);

	// Another window has no text, and the same one gets it back.
	struct sheet *blue = window_open(program, 300, 200, BLUE, "blue");
	settle(program, other);
	CHECK(text.surface == blue->surface && !method.active);
	shot = shot_screen(program);
	CHECK(!shot_find(&shot, GREEN, box));
	sheet_close(blue);
	settle(program, other);
	CHECK(text.surface == red->surface);
	write_here(input, 100);
	settle(program, other);
	CHECK(method.active);
	zwp_text_input_v3_disable(input);
	zwp_text_input_v3_commit(input);
	settle(program, other);
	CHECK(!method.active);
	write_here(input, 100);
	settle(program, other);
	CHECK(method.active);

	// It does not hear the password that unlocks the screens.
	const unsigned before = method.keys;
	struct ext_session_lock_v1 *lock = ext_session_lock_manager_v1_lock(locks);
	settle(program, other);
	CHECK(!method.active && text.surface == NULL);
	keys_press(program, 0, KEY_P, 0);
	program_settle(other);
	CHECK(method.keys == before);
	program_settle(program);
	ext_session_lock_v1_unlock_and_destroy(lock);
	settle(program, other);
	CHECK(text.surface == red->surface);
	write_here(input, 100);
	settle(program, other);
	CHECK(method.active);

	// It crashes in the middle of a word, and the keys come again.
	zwp_input_method_v2_set_preedit_string(own, "ha", 0, 2);
	zwp_input_method_v2_commit(own, method.done);
	settle(other, program);
	const unsigned done = text.done;
	heard = program->keys_heard;
	program_end(other);
	program_settle(program);
	CHECK(text.done == done + 1);
	keys_press(program, 0, KEY_C, 0);
	CHECK(program->keys_heard == heard + 2);
	program_end(program);
	return EXIT_SUCCESS;
}
