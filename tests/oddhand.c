#define _GNU_SOURCE
// What a broken or hostile program may do with fingers, with what it drags and with a keyboard of its own, and the
// window manager goes on: oddhand <luminus>
#include <linux/input-event-codes.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "finger.h"
#include "luminus-trial-client.h"
#include "program.h"
#include "virtual-keyboard-unstable-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
};

static const char type[] = "text/plain";

// The program that does it, with a red window in the middle of the screen.
static struct {
	struct program *program;
	struct fingers *fingers;
	struct wl_data_device *device;
	struct sheet *red;
	struct wl_data_offer *offer; // below the pointer
	uint32_t serial; // of that
	bool cancelled, dropped;
} odd;

static void on_target(void *data, struct wl_data_source *source, const char *name) {
}
static void on_send(void *data, struct wl_data_source *source, const char *name, int32_t file) {
	close(file);
}
static void on_cancelled(void *data, struct wl_data_source *source) {
	odd.cancelled = true;
}
static void on_drop_performed(void *data, struct wl_data_source *source) {
}
static void on_finished(void *data, struct wl_data_source *source) {
}
static void on_action(void *data, struct wl_data_source *source, uint32_t action) {
}
static const struct wl_data_source_listener source_listener = {
	.target = on_target,
	.send = on_send,
	.cancelled = on_cancelled,
	.dnd_drop_performed = on_drop_performed,
	.dnd_finished = on_finished,
	.action = on_action,
};

static void on_offer(void *data, struct wl_data_device *device, struct wl_data_offer *offer) {
}
static void on_enter(void *data, struct wl_data_device *device, uint32_t serial, struct wl_surface *surface,
		wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *offer) {
	odd.offer = offer;
	odd.serial = serial;
}
static void on_leave(void *data, struct wl_data_device *device) {
}
static void on_motion(void *data, struct wl_data_device *device, uint32_t time, wl_fixed_t x, wl_fixed_t y) {
}
static void on_drop(void *data, struct wl_data_device *device) {
	odd.dropped = true;
}
static void on_selection(void *data, struct wl_data_device *device, struct wl_data_offer *offer) {
}
static const struct wl_data_device_listener device_listener = {
	.data_offer = on_offer,
	.enter = on_enter,
	.leave = on_leave,
	.motion = on_motion,
	.drop = on_drop,
	.selection = on_selection,
};

static struct wl_data_source *carry(void) {
	struct wl_data_source *source = wl_data_device_manager_create_data_source(odd.program->data);
	wl_data_source_add_listener(source, &source_listener, NULL);
	wl_data_source_offer(source, type);
	wl_data_source_set_actions(source, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
	return source;
}

// It comes, does it, and goes. Afterwards the keyboard, the pointer and a finger still work for the others.
static void try(struct program *program, struct fingers *fingers, const char *name, void (*does)(void)) {
	fprintf(stderr, "%s\n", name);
	memset(&odd, 0, sizeof(odd));
	odd.program = program_join(program);
	odd.fingers = fingers_start(odd.program, true);
	odd.device = wl_data_device_manager_get_data_device(odd.program->data, odd.program->seat);
	wl_data_device_add_listener(odd.device, &device_listener, NULL);
	odd.red = window_open(odd.program, 200, 200, RED, "red");
	does();
	wl_display_disconnect(odd.program->display);
	free(odd.program);
	finger_up(program, fingers, 1); // It may still be down.

	struct sheet *green = window_open(program, 200, 200, GREEN, "green");
	const unsigned heard = program->keys_heard, clicks = program->clicks, downs = fingers->downs;
	keys_press(program, 0, KEY_A, 0);
	CHECK(program->typed == green->surface && program->keys_heard == heard + 2);
	hand_move(program, 640, 360);
	hand_press(program, true);
	hand_press(program, false);
	CHECK(program->pointed == green->surface && program->clicks == clicks + 1);
	finger_down(program, fingers, 2, 640, 360);
	finger_up(program, fingers, 2);
	CHECK(fingers->on == green->surface && fingers->downs == downs + 1);
	sheet_close(green);
}

static void drag_with_finger(struct wl_data_source *source) {
	finger_down(odd.program, odd.fingers, 1, 640, 360);
	CHECK(odd.fingers->on == odd.red->surface);
	wl_data_device_start_drag(odd.device, source, odd.red->surface, NULL, odd.fingers->serial);
	program_settle(odd.program);
	finger_move(odd.program, odd.fingers, 1, 650, 370);
}

// Without anything to drag only its own windows hear of it.
static void finger_with_nothing(void) {
	drag_with_finger(NULL);
	finger_up(odd.program, odd.fingers, 1);
}

// The screen takes the finger back.
static void lost_finger(void) {
	drag_with_finger(NULL);
	luminus_trial_v1_touch_cancel(odd.fingers->trial, 1);
	program_settle(odd.program);
	const unsigned heard = odd.program->keys_heard;
	keys_press(odd.program, 0, KEY_A, 0);
	CHECK(odd.program->keys_heard == heard + 2);

	drag_with_finger(carry());
	CHECK(!odd.cancelled);
	luminus_trial_v1_touch_cancel(odd.fingers->trial, 1);
	program_settle(odd.program);
	CHECK(odd.cancelled);
}

// The program goes while the finger is still down.
static void finger_left_behind(void) {
	drag_with_finger(NULL);
}

static void drag_with_hand(struct wl_data_source *source) {
	hand_move(odd.program, 640, 360);
	hand_press(odd.program, true);
	wl_data_device_start_drag(odd.device, source, odd.red->surface, NULL, odd.program->serial);
	hand_move(odd.program, 650, 370);
}

// What was dropped stays with the program, and it drags it once more.
static void same_thing_twice(void) {
	struct wl_data_source *source = carry();
	drag_with_hand(source);
	CHECK(odd.offer != NULL);
	wl_data_offer_accept(odd.offer, odd.serial, type);
	wl_data_offer_set_actions(odd.offer, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY,
		WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
	program_settle(odd.program);
	hand_press(odd.program, false);
	CHECK(odd.dropped && !odd.cancelled);
	drag_with_hand(source);
	hand_move(odd.program, 5, 5);
	hand_press(odd.program, false);
}

// Nobody holds a button down, and later something is dragged already. The memory checkers count what stays.
static void refused_drags(void) {
	for (int times = 0; times < 1000; times++) {
		wl_data_device_start_drag(odd.device, NULL, odd.red->surface, NULL, 0);
	}
	program_settle(odd.program);
	drag_with_hand(NULL);
	for (int times = 0; times < 1000; times++) {
		wl_data_device_start_drag(odd.device, NULL, odd.red->surface, NULL, odd.program->serial);
	}
	program_settle(odd.program);
	hand_press(odd.program, false);
}

// The file of its keymap has less in it than it says.
static void short_keymap(void) {
	const int file = memfd_create("keymap", MFD_CLOEXEC);
	CHECK(file >= 0 && write(file, "xkb_keymap {", 12) == 12);
	zwp_virtual_keyboard_v1_keymap(odd.program->keys, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1, file, 1 << 20);
	close(file);
	wl_display_roundtrip(odd.program->display);
	CHECK(wl_display_get_error(odd.program->display) != 0); // It is thrown out.
}

static const struct {
	const char *name;
	void (*does)(void);
} all[] = {
	{"finger with nothing", finger_with_nothing},
	{"lost finger", lost_finger},
	{"finger left behind", finger_left_behind},
	{"same thing twice", same_thing_twice},
	{"refused drags", refused_drags},
	{"short keymap", short_keymap},
};

int main(int count, char *words[]) {
	CHECK(count >= 2);
	struct program *program = program_start(words[1]);
	struct fingers *fingers = fingers_start(program, true);
	for (size_t at = 0; at < sizeof(all) / sizeof(all[0]); at++) {
		if (count == 2 || strcmp(words[2], all[at].name) == 0) {
			try(program, fingers, all[at].name, all[at].does);
		}
	}
	program_end(program);
	return EXIT_SUCCESS;
}
