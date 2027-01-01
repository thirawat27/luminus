#include "input/keyboard.h"

#include <stdlib.h>
#include <wlr/backend/session.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/log.h>
#include <xkbcommon/xkbcommon.h>

#include "base/server.h"
#include "base/tap.h"
#include "input/cursor.h"
#include "input/grab.h"
#include "input/method.h"
#include "input/number.h"
#include "input/steady.h"
#include "programs/idle.h"
#include "settings/layout.h"
#include "settings/settings.h"
#include "settings/shortcut.h"
#include "window/choice.h"

enum {
	TAKEN = 8, // more keys than are held at once
};

struct keyboard {
	struct wl_list link; // server.keyboards
	struct server *server;
	struct wlr_keyboard *keyboard;
	struct layout layout;
	struct steady steady;
	uint32_t taken[TAKEN]; // the keys that are held down and went to us, or 0
	uint32_t again; // the one of them that goes on as long as it is held
	struct wl_event_source *timer; // for that one, or NULL

	struct wl_listener key;
	struct wl_listener modifiers;
	struct wl_listener destroy;
};

// Ctrl+Alt+F1 to F12 always lead to another console, also when nothing else answers.
static bool switch_console(struct server *server, xkb_keysym_t sign) {
	if (server->session == NULL || sign < XKB_KEY_XF86Switch_VT_1 || sign > XKB_KEY_XF86Switch_VT_12) {
		return false;
	}
	wlr_session_change_vt(server->session, sign - XKB_KEY_XF86Switch_VT_1 + 1);
	return true;
}

static bool is_modifier(xkb_keysym_t sign) {
	return (sign >= XKB_KEY_Shift_L && sign <= XKB_KEY_Hyper_R) || sign == XKB_KEY_ISO_Level3_Shift;
}

// Whether this key went down for us. Then no program hears that it goes up.
static bool take_back(struct keyboard *keyboard, uint32_t key) {
	for (size_t at = 0; at < TAKEN; at++) {
		if (keyboard->taken[at] == key) {
			keyboard->taken[at] = 0;
			return true;
		}
	}
	return false;
}

static void take(struct keyboard *keyboard, uint32_t key) {
	for (size_t at = 0; at < TAKEN; at++) {
		if (keyboard->taken[at] == 0) {
			keyboard->taken[at] = key;
			return;
		}
	}
}

// Programs repeat the keys that they get themselves.
static void repeat(struct keyboard *keyboard, uint32_t key, int after) {
	const bool goes_on = shortcut_repeats(key) && keyboard->keyboard->repeat_info.rate > 0;
	keyboard->again = goes_on ? key : 0;
	if (keyboard->timer != NULL) {
		wl_event_source_timer_update(keyboard->timer, goes_on ? after : 0);
	}
}

static int on_again(void *data) {
	struct keyboard *keyboard = data;
	const uint32_t key = keyboard->again;
	if (key != 0 && shortcut_repeats(key) && shortcut_use(keyboard->server, keyboard->keyboard, key)) {
		repeat(keyboard, key, 1000 / keyboard->keyboard->repeat_info.rate + 1);
	}
	return 0;
}

static void use(struct keyboard *keyboard, uint32_t key, bool down, uint32_t time) {
	struct server *server = keyboard->server;
	const xkb_keysym_t plain = xkb_state_key_get_one_sym(keyboard->keyboard->xkb_state, key + 8);
	const bool tapped = !down && tap_end(key);
	if (down) {
		// With sticky keys it is for the next key.
		const bool begins = (plain == XKB_KEY_Super_L || plain == XKB_KEY_Super_R) &&
			keyboard->keyboard->num_keycodes == 1 && !steady_is_sticky();
		tap_begin(begins ? key : 0);
	}

	if (!down) {
		if (key == keyboard->again) {
			keyboard->again = 0;
		}
		if (take_back(keyboard, key)) {
			shortcut_let_go(server, key);
			return;
		}
	} else {
		const xkb_keysym_t *signs;
		// The numbers of Linux begin 8 below those of XKB.
		int count = xkb_state_key_get_syms(keyboard->keyboard->xkb_state, key + 8, &signs);
		bool ours = false;
		for (int at = 0; at < count; at++) {
			ours = switch_console(server, signs[at]) || ours;
		}
		if (ours || shortcut_use(server, keyboard->keyboard, key)) {
			take(keyboard, key);
			repeat(keyboard, key, keyboard->keyboard->repeat_info.delay);
			return;
		}
	}
	if (down && settings()->cursor_hides_typing && !grab_is_on() && !is_modifier(plain)) {
		cursor_hide(server);
	}
	if (!method_takes_key(keyboard->keyboard, time, key, down)) {
		wlr_seat_set_keyboard(server->seat, keyboard->keyboard);
		wlr_seat_keyboard_notify_key(server->seat, time, key,
			down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED);
	}
	if (tapped) {
		shortcut_tap(server);
	}
}

// A key that somebody has pressed with a finger, and that counts.
static void use_finger(struct keyboard *keyboard, uint32_t key, bool down, uint32_t time) {
	steady_before(&keyboard->steady, key, down, time);
	if (!numbers_take(keyboard->keyboard, key, down, time)) {
		use(keyboard, key, down, time);
	}
	steady_after(&keyboard->steady, key, down, time);
}

static void on_late(struct steady *steady, uint32_t key, uint32_t time) {
	struct keyboard *keyboard = wl_container_of(steady, keyboard, steady);
	use_finger(keyboard, key, true, time);
}

static void on_key(struct wl_listener *listener, void *data) {
	struct keyboard *keyboard = wl_container_of(listener, keyboard, key);
	const struct wlr_keyboard_key_event *event = data;
	struct server *server = keyboard->server;
	const bool down = event->state == WL_KEYBOARD_KEY_STATE_PRESSED;
	if (method_owns(keyboard->keyboard)) {
		// These were ours already, before the input method got them.
		wlr_seat_set_keyboard(server->seat, keyboard->keyboard);
		wlr_seat_keyboard_notify_key(server->seat, event->time_msec, event->keycode, event->state);
		return;
	}
	idle_end();
	if (!layout_is_real(keyboard->keyboard)) {
		use(keyboard, event->keycode, down, event->time_msec);
	} else if (!steady_keeps(&keyboard->steady, event->keycode, down, event->time_msec)) {
		use_finger(keyboard, event->keycode, down, event->time_msec);
	}
}

static void on_modifiers(struct wl_listener *listener, void *data) {
	struct keyboard *keyboard = wl_container_of(listener, keyboard, modifiers);
	if (!method_takes_modifiers(keyboard->keyboard)) {
		wlr_seat_set_keyboard(keyboard->server->seat, keyboard->keyboard);
		wlr_seat_keyboard_notify_modifiers(keyboard->server->seat, &keyboard->keyboard->modifiers);
	}
	// The keyboard of an input method does not know what somebody holds.
	if (!method_owns(keyboard->keyboard) && (wlr_keyboard_get_modifiers(keyboard->keyboard) & WLR_MODIFIER_ALT) == 0) {
		choice_end();
	}
}

static void on_destroy(struct wl_listener *listener, void *data) {
	struct keyboard *keyboard = wl_container_of(listener, keyboard, destroy);
	choice_cancel(); // Perhaps nobody can let go of Alt any more.
	if (keyboard->timer != NULL) {
		wl_event_source_remove(keyboard->timer);
	}
	layout_remove(&keyboard->layout);
	steady_remove(&keyboard->steady);
	wl_list_remove(&keyboard->key.link);
	wl_list_remove(&keyboard->modifiers.link);
	wl_list_remove(&keyboard->destroy.link);
	wl_list_remove(&keyboard->link);
	free(keyboard);
}

void keyboards_start(struct server *server) {
	wl_list_init(&server->keyboards);
}

void keyboards_add(struct server *server, struct wlr_input_device *device) {
	struct keyboard *keyboard = calloc(1, sizeof(*keyboard));
	if (keyboard == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot keep the keyboard %s", device->name);
		return;
	}
	keyboard->server = server;
	keyboard->keyboard = wlr_keyboard_from_input_device(device);
	keyboard->timer = wl_event_loop_add_timer(server->loop, on_again, keyboard);
	layout_add(&keyboard->layout, keyboard->keyboard);
	steady_add(&keyboard->steady, keyboard->keyboard, on_late);

	keyboard->key.notify = on_key;
	wl_signal_add(&keyboard->keyboard->events.key, &keyboard->key);
	keyboard->modifiers.notify = on_modifiers;
	wl_signal_add(&keyboard->keyboard->events.modifiers, &keyboard->modifiers);
	keyboard->destroy.notify = on_destroy;
	wl_signal_add(&device->events.destroy, &keyboard->destroy);
	wl_list_insert(&server->keyboards, &keyboard->link);
	if (keyboard->keyboard->keymap != NULL) {
		wlr_seat_set_keyboard(server->seat, keyboard->keyboard);
	} // Otherwise it is one of a program, which says later what its keys are. Until then no program hears of it.
}
