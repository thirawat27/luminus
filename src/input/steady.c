#include "input/steady.h"

#include <time.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/types/wlr_keyboard.h>
#include <xkbcommon/xkbcommon.h>

#include "base/server.h"
#include "settings/deed.h"
#include "settings/settings.h"

enum {
	SHIFTS = 5, // taps of Shift that switch the sticky keys
	PAUSE = 1000, // milliseconds between two of them at the most
	USUAL = 300, // milliseconds, when only a key asks for slow keys or bounce keys
};

static struct {
	struct wl_event_loop *loop;
	struct wl_list keyboards; // struct steady
	bool sticky;
	int slow, bounce; // milliseconds, or 0
	// What the settings said last. Only what has changed there takes the place of what a key has said.
	enum sticky wanted_sticky;
	int wanted_slow, wanted_bounce;

	struct wl_listener settings_change;
	struct wl_listener lock_change;
} parts;

static uint32_t now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (uint32_t)(time.tv_sec * 1000 + time.tv_nsec / 1000000);
}

static xkb_keysym_t sign_of(const struct steady *steady, uint32_t key) {
	// The numbers of Linux begin 8 below those of XKB.
	return xkb_state_key_get_one_sym(steady->keyboard->xkb_state, key + 8);
}

static uint32_t modifier_of(xkb_keysym_t sign) {
	switch (sign) {
	case XKB_KEY_Shift_L:
	case XKB_KEY_Shift_R:
		return WLR_MODIFIER_SHIFT;
	case XKB_KEY_Control_L:
	case XKB_KEY_Control_R:
		return WLR_MODIFIER_CTRL;
	case XKB_KEY_Alt_L:
	case XKB_KEY_Alt_R:
	case XKB_KEY_Meta_L: // This is what Alt is together with Shift.
	case XKB_KEY_Meta_R:
		return WLR_MODIFIER_ALT;
	case XKB_KEY_Super_L:
	case XKB_KEY_Super_R:
		return WLR_MODIFIER_LOGO;
	case XKB_KEY_ISO_Level3_Shift:
		return WLR_MODIFIER_MOD5;
	default:
		return 0;
	}
}

// Those that change what other keys mean have done that already when we hear of them, such as Caps Lock.
static bool changes_others(xkb_keysym_t sign) {
	return (sign >= XKB_KEY_Shift_L && sign <= XKB_KEY_Hyper_R) || sign == XKB_KEY_Num_Lock ||
		sign == XKB_KEY_Mode_switch || (sign >= XKB_KEY_ISO_Lock && sign <= XKB_KEY_ISO_Last_Group_Lock);
}

// Sticky keys

static void give(struct steady *steady) {
	const uint32_t wanted = steady->once | steady->held, last = steady->given;
	if (wanted != last) {
		const struct wlr_keyboard_modifiers *modifiers = &steady->keyboard->modifiers;
		steady->given = wanted;
		wlr_keyboard_notify_modifiers(steady->keyboard, modifiers->depressed, (modifiers->latched & ~last) | wanted,
			modifiers->locked, modifiers->group);
	}
}

static void spend(struct steady *steady) {
	steady->spends = 0;
	steady->once = 0;
	give(steady);
}

static void let_all_go(void) {
	struct steady *steady;
	wl_list_for_each(steady, &parts.keyboards, link) {
		steady->held = steady->tapped = 0;
		steady->shifts = 0;
		spend(steady);
	}
}

bool steady_is_sticky(void) {
	return parts.sticky;
}

// Shift was tapped once more. Whether that switches the sticky keys.
static bool count_shift(struct steady *steady, uint32_t time) {
	steady->shifts = steady->shifts > 0 && time - steady->shift_time <= PAUSE ? steady->shifts + 1 : 1;
	steady->shift_time = time;
	if (steady->shifts < SHIFTS || settings()->sticky_keys != STICKY_SHIFT) {
		return false;
	}
	steady_use_sticky(NULL, CHANGE_OTHER);
	return true;
}

// For the next key, then until it is pressed again, and then no longer.
static void turn(struct steady *steady, uint32_t modifier) {
	if (steady->spends != 0) {
		spend(steady);
	}
	if ((steady->held & modifier) != 0) {
		steady->held &= ~modifier;
	} else if ((steady->once & modifier) != 0) {
		steady->once &= ~modifier;
		steady->held |= modifier;
	} else {
		steady->once |= modifier;
	}
	give(steady);
}

void steady_before(struct steady *steady, uint32_t key, bool down, uint32_t time) {
	const uint32_t modifier = modifier_of(sign_of(steady, key));
	if (!down) {
		return;
	}
	if (modifier == 0) {
		steady->tapped = 0; // They were held together with this key, as usual.
		steady->shifts = 0;
		if (steady->spends != 0) {
			spend(steady);
		}
		steady->spends = steady->once != 0 ? key : 0;
		return;
	}
	steady->shifts = modifier == WLR_MODIFIER_SHIFT ? steady->shifts : 0;
	if (parts.bounce == 0 || key != steady->last || time - steady->last_time >= (uint32_t)parts.bounce) {
		steady->tapped |= modifier;
		steady->tapped_time = time;
	}
}

void steady_after(struct steady *steady, uint32_t key, bool down, uint32_t time) {
	if (down) {
		return;
	}
	if (key == steady->spends) {
		spend(steady);
		return;
	}
	const uint32_t modifier = modifier_of(sign_of(steady, key)) & steady->tapped;
	steady->tapped &= ~modifier;
	if (modifier == 0 || time - steady->tapped_time < (uint32_t)parts.slow) {
		return;
	}
	if ((modifier != WLR_MODIFIER_SHIFT || !count_shift(steady, time)) && parts.sticky) {
		turn(steady, modifier);
	}
}

void steady_click(bool down) {
	struct steady *steady;
	wl_list_for_each(steady, &parts.keyboards, link) {
		steady->tapped = 0;
		if (!down) {
			spend(steady);
		}
	}
}

// Slow keys and bounce keys

static void refuse(struct steady *steady, uint32_t key) {
	for (int at = 0; at < REFUSED; at++) {
		if (steady->refused[at] == 0) {
			steady->refused[at] = key;
			return;
		}
	}
}

static bool was_refused(struct steady *steady, uint32_t key) {
	for (int at = 0; at < REFUSED; at++) {
		if (steady->refused[at] == key) {
			steady->refused[at] = 0;
			return true;
		}
	}
	return false;
}

static int on_long_enough(void *data) {
	struct steady *steady = data;
	const uint32_t key = steady->waits;
	steady->waits = 0;
	if (key != 0) {
		steady->use(steady, key, now());
	}
	return 0;
}

bool steady_keeps(struct steady *steady, uint32_t key, bool down, uint32_t time) {
	if (!down) {
		if (key == steady->waits) {
			steady->waits = 0;
			wl_event_source_timer_update(steady->timer, 0);
			return true;
		}
		if (was_refused(steady, key)) {
			return true;
		}
		// A key that changes others needs it to know whether it was tapped once more.
		steady->last = key;
		steady->last_time = time;
		return false;
	}
	if (changes_others(sign_of(steady, key))) {
		return false;
	}
	if (parts.bounce > 0 && key == steady->last && time - steady->last_time < (uint32_t)parts.bounce) {
		refuse(steady, key);
		return true;
	}
	if (parts.slow == 0 || steady->timer == NULL) {
		return false;
	}
	if (steady->waits != 0) {
		refuse(steady, steady->waits); // Only the last one that went down counts.
	}
	steady->waits = key;
	wl_event_source_timer_update(steady->timer, parts.slow);
	return true;
}

// Switching

static bool turned(bool on, uint32_t change) {
	return change == CHANGE_OTHER ? !on : change == CHANGE_ON;
}

void steady_use_sticky(struct server *server, uint32_t change) {
	parts.sticky = turned(parts.sticky, change);
	let_all_go();
}

void steady_use_slow(struct server *server, uint32_t change) {
	const int wanted = settings()->slow_keys;
	parts.slow = !turned(parts.slow > 0, change) ? 0 : wanted > 0 ? wanted : USUAL;
}

void steady_use_bounce(struct server *server, uint32_t change) {
	const int wanted = settings()->bounce_keys;
	parts.bounce = !turned(parts.bounce > 0, change) ? 0 : wanted > 0 ? wanted : USUAL;
}

static void read_settings(void) {
	if (parts.wanted_sticky != settings()->sticky_keys) {
		parts.wanted_sticky = settings()->sticky_keys;
		steady_use_sticky(NULL, parts.wanted_sticky == STICKY_YES ? CHANGE_ON : CHANGE_OFF);
	}
	if (parts.wanted_slow != settings()->slow_keys) {
		parts.slow = parts.wanted_slow = settings()->slow_keys;
	}
	if (parts.wanted_bounce != settings()->bounce_keys) {
		parts.bounce = parts.wanted_bounce = settings()->bounce_keys;
	}
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	read_settings();
}

// What somebody has pressed for the lock screen does not count behind it, nor the other way round.
static void on_lock_change(struct wl_listener *listener, void *data) {
	let_all_go();
}

// Coming and going

void steady_start(struct server *server) {
	parts.loop = server->loop;
	wl_list_init(&parts.keyboards);
	read_settings();
	parts.settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
	parts.lock_change.notify = on_lock_change;
	wl_signal_add(&server->events.lock_change, &parts.lock_change);
}

void steady_finish(struct server *server) {
	wl_list_remove(&parts.settings_change.link);
	wl_list_remove(&parts.lock_change.link);
}

void steady_add(struct steady *steady, struct wlr_keyboard *keyboard,
		void (*use)(struct steady *steady, uint32_t key, uint32_t time)) {
	*steady = (struct steady){.keyboard = keyboard, .use = use};
	steady->timer = wl_event_loop_add_timer(parts.loop, on_long_enough, steady);
	wl_list_insert(&parts.keyboards, &steady->link);
}

void steady_remove(struct steady *steady) {
	if (steady->timer != NULL) {
		wl_event_source_remove(steady->timer);
	}
	wl_list_remove(&steady->link);
}
