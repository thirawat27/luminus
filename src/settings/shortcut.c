#include "settings/shortcut.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/util/log.h>

#include "base/near.h"
#include "base/server.h"
#include "base/words.h"
#include "settings/action.h"
#include "settings/deed.h"
#include "settings/keys.h"
#include "settings/settings.h"
#include "window/adjust.h"
#include "window/board.h"
#include "window/choice.h"
#include "window/window.h"

enum {
	SHIFT = WLR_MODIFIER_SHIFT,
	CTRL = WLR_MODIFIER_CTRL,
	ALT = WLR_MODIFIER_ALT,
	SUPER = WLR_MODIFIER_LOGO,
};

// What may stand behind a key.
enum {
	WORD_REPEAT = 1 << 0,
	WORD_LOCKED = 1 << 1, // it also counts while the screens are locked
	WORD_RELEASE = 1 << 2, // it acts when the key goes up
	WORD_ALWAYS = 1 << 3, // also while a window has all keys, or a layer keeps the keyboard for itself
	WORD_PLACE = 1 << 4, // it is the one at this place of an English keyboard, whatever is written on it
	WORD_LETTER = 1 << 5, // or not, whatever the settings say about all keys
};

static const char *const words[] = {"repeat", "locked", "release", "always", "place", "letter"}; // in the order of these

enum { WORDS = sizeof(words) / sizeof(words[0]) };

// The keys of Plumora 0.4.0, and others that people know from Windows.
static const struct {
	const char *keys, *orders;
} usual[] = {
	{"super", "launcher"},
	{"super+return", "terminal"},
	{"super+space locked", "layout next"},
	{"super+shift+space locked", "layout previous"},
	{"print", "picture"},
	{"shift+print", "picture area"},
	{"super+l", "lock"},
	{"volume-up repeat", "volume up"},
	{"volume-down repeat", "volume down"},
	{"volume-mute", "volume mute"},
	{"microphone-mute", "microphone mute"},
	{"brightness-up repeat", "brightness up"},
	{"brightness-down repeat", "brightness down"},
	{"play", "play"},
	{"play-next", "play next"},
	{"play-previous", "play previous"},
	{"alt+tab", "windows next"},
	{"alt+shift+tab", "windows previous"},
	{"alt+`", "windows same next"},
	{"alt+shift+`", "windows same previous"},
	{"alt+f4", "close"},
	{"alt+space", "menu"},
	{"alt+f7", "move"},
	{"alt+f8", "resize"},
	{"super+x", "menu desktop"},
	{"super+tab", "menu windows"},
	{"super+d", "show-desktop"},
	{"super+ctrl+t", "on-top"},
	{"super+ctrl+a", "everywhere"},
	{"super+ctrl+up", "roll"},
	{"super+ctrl+down", "unroll"},
	{"super+left", "snap left"},
	{"super+right", "snap right"},
	{"super+up", "snap up"},
	{"super+down", "snap down"},
	{"super+t", "arrange next"},
	{"super+f", "float"},
	{"super+w", "widen"},
	{"super+j", "join"},
	{"super+alt+left", "look left"},
	{"super+alt+right", "look right"},
	{"super+alt+up", "look up"},
	{"super+alt+down", "look down"},
	{"super+s", "aside show"},
	{"super+alt+s", "aside"},
	{"super+g", "tabs"},
	{"super+page-down", "tab next"},
	{"super+page-up", "tab previous"},
	{"super+shift+page-down", "tab take next"},
	{"super+shift+page-up", "tab take previous"},
	{"super+ctrl+left", "workspace previous"},
	{"super+ctrl+right", "workspace next"},
	{"super+ctrl+shift+left", "workspace take previous"},
	{"super+ctrl+shift+right", "workspace take next"},
	{"super+ctrl+d", "workspace add"},
	{"super+ctrl+f4", "workspace remove"},
	{"super+`", "screen next"},
	{"super+o", "screen take next"},
	{"super+shift+o", "screen swap"},
	{"super+shift+right", "screen take next"},
	{"super+shift+left", "screen take previous"},
	{"super+p", "stage"},
	{"super+shift+p", "stage hold"},
	{"super+1", "workspace 1"},
	{"super+2", "workspace 2"},
	{"super+3", "workspace 3"},
	{"super+4", "workspace 4"},
	{"super+5", "workspace 5"},
	{"super+6", "workspace 6"},
	{"super+7", "workspace 7"},
	{"super+8", "workspace 8"},
	{"super+9", "workspace 9"},
	{"super+shift+1", "workspace take 1"},
	{"super+shift+2", "workspace take 2"},
	{"super+shift+3", "workspace take 3"},
	{"super+shift+4", "workspace take 4"},
	{"super+shift+5", "workspace take 5"},
	{"super+shift+6", "workspace take 6"},
	{"super+shift+7", "workspace take 7"},
	{"super+shift+8", "workspace take 8"},
	{"super+shift+9", "workspace take 9"},
};

struct shortcut {
	struct wl_list link;
	struct keys keys;
	unsigned words; // that stand behind it
	bool usual; // nobody has written it down
	struct orders *orders;
};

static struct wl_list all;
static struct xkb_keymap *english;
static bool goes_on; // the last one that was used repeats

// The keys that are held now, and for which something is to be done when they go up. The others that were held with them
// may be up by then, and the settings may have been read again.
static struct {
	uint32_t key; // or 0
	struct keys keys;
} held[8];

enum { WAITING = sizeof(held) / sizeof(held[0]) };

bool shortcuts_start(void) {
	const struct xkb_rule_names names = {.layout = "us"};
	struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	english = context != NULL ? xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS) : NULL;
	xkb_context_unref(context);
	wl_list_init(&all);
	if (english == NULL) {
		wlr_log(WLR_ERROR, "Shortcuts need the English layout, which is not installed");
		return false;
	}
	shortcuts_reset();
	return true;
}

static void drop(struct shortcut *shortcut) {
	wl_list_remove(&shortcut->link);
	orders_free(shortcut->orders);
	free(shortcut);
}

static void drop_all(bool only_usual) {
	struct shortcut *shortcut, *next;
	wl_list_for_each_safe(shortcut, next, &all, link) {
		if (shortcut->usual || !only_usual) {
			drop(shortcut);
		}
	}
}

void shortcuts_finish(void) {
	drop_all(false);
	xkb_keymap_unref(english);
	english = NULL;
}

static bool goes_by_place(const struct shortcut *shortcut) {
	return (shortcut->words & WORD_PLACE) != 0 || (settings()->keys_by_place && (shortcut->words & WORD_LETTER) == 0);
}

// One key may do one thing when it goes down, and another one when it goes up.
static struct shortcut *find(uint32_t modifiers, xkb_keysym_t sign, bool goes_up) {
	struct shortcut *shortcut;
	wl_list_for_each(shortcut, &all, link) {
		if (shortcut->keys.modifiers == modifiers && shortcut->keys.sign == sign &&
				((shortcut->words & WORD_RELEASE) != 0) == goes_up) {
			return shortcut;
		}
	}
	return NULL;
}

// Takes the words behind the key away. What is no such word stays there, and `wrong` says so when it looks like one.
static unsigned read_words(char *text, char wrong[]) {
	unsigned found = 0;
	for (char *room = strrchr(text, ' '); room != NULL && room[1] != '\0'; room = strrchr(text, ' ')) {
		struct near near = near_to(room + 1);
		int at = 0;
		while (at < WORDS && strcasecmp(words[at], room + 1) != 0) {
			near_try(&near, words[at++]);
		}
		if (at == WORDS && near.best != NULL && room[-1] != '+') {
			snprintf(wrong, WORDS_MESSAGE, "No key has \"%.60s\" behind it. Perhaps it is \"%s\"", room + 1, near.best);
		}
		if (at == WORDS || room == text) {
			break;
		}
		found |= 1u << at;
		*room = '\0';
	}
	return found;
}

static void set(const char *text, const char *orders, bool is_usual, char wrong[]) {
	char copy[128];
	snprintf(copy, sizeof(copy), "%s", text);
	wrong[0] = '\0';
	unsigned behind = read_words(copy, wrong);
	const struct keys keys = wrong[0] == '\0' ? keys_read(english, copy, wrong) : (struct keys){0};
	if (keys.sign == XKB_KEY_Super_L && keys.modifiers == 0) {
		behind &= ~(unsigned)WORD_RELEASE; // It never does anything before it goes up.
	} else if (wrong[0] == '\0' && (behind & WORD_RELEASE) != 0 && (behind & WORD_REPEAT) != 0) {
		snprintf(wrong, WORDS_MESSAGE, "A key goes up only once, so it cannot be \"repeat\" and \"release\"");
	} else if (wrong[0] == '\0' && (behind & WORD_PLACE) != 0 && (behind & WORD_LETTER) != 0) {
		snprintf(wrong, WORDS_MESSAGE, "A key counts either by its \"place\" or by its \"letter\"");
	}
	struct orders *read = wrong[0] == '\0' ? orders_read(orders, wrong) : NULL;
	const char *unfit = read != NULL && (behind & WORD_LOCKED) != 0 ? orders_wrong_while_locked(read, true) : NULL;
	if (unfit != NULL) {
		snprintf(wrong, WORDS_MESSAGE, "No key does \"%s\" while the screens are locked, so it cannot be \"locked\"", unfit);
		orders_free(read);
		read = NULL;
	}
	struct shortcut *shortcut = read != NULL ? calloc(1, sizeof(*shortcut)) : NULL;
	if (shortcut == NULL) {
		orders_free(read);
		return;
	}
	struct shortcut *last = find(keys.modifiers, keys.sign, (behind & WORD_RELEASE) != 0);
	if (last != NULL) {
		drop(last);
	}
	// Whoever wants something when it goes up does not want what it usually does when it goes down.
	last = find(keys.modifiers, keys.sign, false);
	if (last != NULL && last->usual && !is_usual) {
		drop(last);
	}
	if (strcasecmp(orders, "none") == 0) {
		orders_free(read); // The key goes to the program.
		free(shortcut);
		return;
	}
	*shortcut = (struct shortcut){.keys = keys, .words = behind, .usual = is_usual, .orders = read};
	wl_list_insert(&all, &shortcut->link);
}

void shortcut_set(const char *keys, const char *orders, char wrong[]) {
	set(keys, orders, false, wrong);
}

void shortcuts_reset(void) {
	drop_all(false);
	char wrong[WORDS_MESSAGE];
	for (size_t at = 0; at < sizeof(usual) / sizeof(usual[0]); at++) {
		set(usual[at].keys, usual[at].orders, true, wrong);
		if (wrong[0] != '\0') {
			wlr_log(WLR_ERROR, "%s: %s", usual[at].keys, wrong);
		}
	}
}

void shortcuts_drop_usual(void) {
	drop_all(true);
}

void shortcuts_print(FILE *file) {
	for (size_t at = 0; at < sizeof(usual) / sizeof(usual[0]); at++) {
		fprintf(file, "#key %-24s = %s\n", usual[at].keys, usual[at].orders);
	}
}

bool shortcut_repeats(uint32_t key) {
	static const xkb_keysym_t steps[] = {XKB_KEY_Left, XKB_KEY_Right, XKB_KEY_Up, XKB_KEY_Down, XKB_KEY_Tab, XKB_KEY_grave};
	const xkb_keysym_t sign = keys_sign(english, key + 8, 0);
	bool is_step = false;
	for (size_t at = 0; at < sizeof(steps) / sizeof(steps[0]); at++) {
		is_step = is_step || sign == steps[at];
	}
	return goes_on || (is_step && (choice_is_open() || adjust_is_on()));
}

// Whether it counts now, and not only for a program.
static bool counts(const struct server *server, const struct shortcut *shortcut) {
	if (server->locked) {
		return (shortcut->words & WORD_LOCKED) != 0 || (keys_are_special(shortcut->keys.sign) &&
			orders_wrong_while_locked(shortcut->orders, false) == NULL);
	}
	if ((shortcut->words & WORD_ALWAYS) != 0) {
		return true;
	}
	if (server->holder != NULL) {
		return false; // A layer keeps the keyboard for itself.
	}
	// The window that is used has all keys, except for the one that takes them back.
	return server->active == NULL || !window_has_all_keys(server->active) || orders_give_keys_back(shortcut->orders);
}

// The one for this sign, or at this place of an English keyboard, if it counts now. A key can mean both, and then the sign
// comes first.
static const struct shortcut *find_now(const struct server *server, uint32_t modifiers, xkb_keysym_t sign,
		xkb_keysym_t plain, bool goes_up) {
	const struct shortcut *shortcut = find(modifiers, sign, goes_up), *here = find(modifiers, plain, goes_up);
	if (shortcut == NULL || (goes_by_place(shortcut) && sign != plain)) {
		shortcut = here != NULL && goes_by_place(here) ? here : NULL;
	}
	// Where the key has no Latin letter, as in Thai, it counts as the one at this place of an English keyboard. The same
	// goes for the digits in France, which need Shift there.
	if (shortcut == NULL && (sign < XKB_KEY_a || sign > XKB_KEY_z)) {
		shortcut = here;
	}
	return shortcut != NULL && counts(server, shortcut) ? shortcut : NULL;
}

static bool wait_for_end(uint32_t key, struct keys keys) {
	int place = -1;
	for (int at = 0; at < WAITING; at++) {
		if (held[at].key == key) {
			return true; // It repeats.
		}
		place = held[at].key == 0 ? at : place;
	}
	if (place >= 0) {
		held[place].key = key;
		held[place].keys = keys;
	}
	return place >= 0;
}

// What a menu does with it. Holding the key goes on, but never chooses a second time.
static bool press_board(struct wlr_keyboard *keyboard, xkb_keycode_t code, uint32_t modifiers) {
	char typed[16] = "";
	const xkb_keysym_t sign = xkb_state_key_get_one_sym(keyboard->xkb_state, code);
	xkb_state_key_get_utf8(keyboard->xkb_state, code, typed, sizeof(typed));
	if (!board_press(sign, typed, (modifiers & ~(uint32_t)SHIFT) != 0)) {
		return false;
	}
	goes_on = board_is_open() && sign != XKB_KEY_Return && sign != XKB_KEY_KP_Enter;
	return true;
}

bool shortcut_use(struct server *server, struct wlr_keyboard *keyboard, uint32_t key) {
	const uint32_t modifiers = wlr_keyboard_get_modifiers(keyboard) & (SHIFT | CTRL | ALT | SUPER);
	// The numbers of Linux begin 8 below those of XKB.
	const xkb_keycode_t code = key + 8;
	const xkb_keysym_t plain = keys_sign(english, code, 0);
	const bool free = server->holder == NULL && !server->locked;
	goes_on = false;
	if (free && (press_board(keyboard, code, modifiers) || choice_press(plain, (modifiers & SHIFT) != 0) ||
			adjust_press(plain, (modifiers & (SHIFT | CTRL)) != 0, (modifiers & (ALT | SUPER)) != 0))) {
		return true;
	}
	const xkb_layout_index_t layout = xkb_state_key_get_layout(keyboard->xkb_state, code);
	const xkb_keysym_t sign = keys_sign(keyboard->keymap, code, layout);
	if (plain == XKB_KEY_Super_L || plain == XKB_KEY_Super_R) {
		return false; // This is for shortcut_tap.
	}
	// Always the same way out, whatever the settings say about this key.
	const struct window *window = server->active;
	if (free && plain == XKB_KEY_Escape && modifiers == SUPER && window != NULL &&
			(window->takes_keys || window->asks_keys)) {
		deed_all_keys(server, CHANGE_OTHER);
		return true;
	}
	const struct shortcut *later = find_now(server, modifiers, sign, plain, true);
	const bool waits = later != NULL && wait_for_end(key, later->keys);
	const struct shortcut *shortcut = find_now(server, modifiers, sign, plain, false);
	if (shortcut != NULL) {
		goes_on = (shortcut->words & WORD_REPEAT) != 0;
		orders_do(server, shortcut->orders);
	}
	return shortcut != NULL || waits;
}

void shortcut_let_go(struct server *server, uint32_t key) {
	for (int at = 0; at < WAITING; at++) {
		if (held[at].key == key) {
			held[at].key = 0;
			const struct shortcut *shortcut = find(held[at].keys.modifiers, held[at].keys.sign, true);
			if (shortcut != NULL && counts(server, shortcut)) {
				orders_do(server, shortcut->orders);
			}
			return;
		}
	}
}

void shortcut_tap(struct server *server) {
	const struct shortcut *shortcut = find(0, XKB_KEY_Super_L, false);
	if (shortcut != NULL && counts(server, shortcut)) {
		orders_do(server, shortcut->orders);
	}
}
