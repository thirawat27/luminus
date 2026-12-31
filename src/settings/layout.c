#include "settings/layout.h"

#include <stdlib.h>
#include <string.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/log.h>
#include <xkbcommon/xkbcommon.h>

#include "base/server.h"
#include "settings/settings.h"

// The layout that somebody has used in a window last.
struct memory {
	struct wl_list link; // parts.memories
	const struct wlr_surface *surface;
	xkb_layout_index_t layout;
	struct wl_listener destroy;
};

static struct {
	struct server *server;
	struct wl_list keyboards;
	struct wl_list memories;
	struct memory *last; // of the window that had the keyboard last, or NULL
	struct wl_listener settings_change;
	struct wl_listener focus_change;
	struct xkb_keymap *keymap; // for all of them, or NULL
	char *made_of; // the settings that it comes from
} parts;

// "us, th" without the room, as XKB wants it.
static void squeeze(const char *from, char to[], size_t size) {
	size_t length = 0;
	for (; *from != '\0' && length + 1 < size; from++) {
		if (*from != ' ') {
			to[length++] = *from;
		}
	}
	to[length] = '\0';
}

// Where there is no setting, XKB takes the variables XKB_DEFAULT_* or what the system has.
static struct xkb_keymap *make(bool ours) {
	char layouts[256], variants[256], options[512];
	squeeze(settings()->layouts, layouts, sizeof(layouts));
	squeeze(settings()->variants, variants, sizeof(variants));
	squeeze(settings()->layout_options, options, sizeof(options));
	struct xkb_rule_names names = {0};
	if (ours) {
		names.layout = layouts[0] != '\0' ? layouts : NULL;
		names.variant = variants[0] != '\0' ? variants : NULL;
		names.options = options[0] != '\0' ? options : NULL;
	}
	struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	struct xkb_keymap *keymap =
		context != NULL ? xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS) : NULL;
	xkb_context_unref(context);
	return keymap;
}

// Whether it is another one than before.
static bool make_keymap(void) {
	char from[1100];
	snprintf(from, sizeof(from), "%.255s\n%.255s\n%.511s", settings()->layouts, settings()->variants,
		settings()->layout_options);
	if (parts.keymap != NULL && parts.made_of != NULL && strcmp(from, parts.made_of) == 0) {
		return false;
	}
	struct xkb_keymap *keymap = make(true);
	if (keymap == NULL) {
		wlr_log(WLR_ERROR, "There is no such layout of a keyboard: \"%s\"", settings()->layouts);
		keymap = parts.keymap == NULL ? make(false) : NULL;
	}
	if (keymap == NULL) {
		return false; // The one from before is better than none.
	}
	xkb_keymap_unref(parts.keymap);
	parts.keymap = keymap;
	free(parts.made_of);
	parts.made_of = strdup(from);
	return true;
}

// The keyboards of a test, and of programs that type, bring their own keymap.
static bool is_real(const struct wlr_keyboard *keyboard) {
	return keyboard->impl == NULL || strcmp(keyboard->impl->name, "virtual-keyboard") != 0;
}

static void set_up(struct wlr_keyboard *keyboard) {
	wlr_keyboard_set_repeat_info(keyboard, settings()->repeat_rate, settings()->repeat_delay);
	if (parts.keymap == NULL || !is_real(keyboard) || keyboard->keymap == parts.keymap) {
		return;
	}
	wlr_keyboard_set_keymap(keyboard, parts.keymap);
	const xkb_mod_index_t number = xkb_keymap_mod_get_index(parts.keymap, XKB_MOD_NAME_NUM);
	if (settings()->num_lock && number != XKB_MOD_INVALID) {
		wlr_keyboard_notify_modifiers(keyboard, 0, 0, 1u << number, 0);
	}
}

static void on_settings_change(struct wl_listener *listener, void *data) {
	make_keymap();
	const struct layout *layout;
	wl_list_for_each(layout, &parts.keyboards, link) {
		set_up(layout->keyboard);
	}
}

static xkb_layout_index_t layout_now(const struct wlr_keyboard *keyboard) {
	return xkb_state_serialize_layout(keyboard->xkb_state, XKB_STATE_LAYOUT_EFFECTIVE);
}

static xkb_layout_index_t count_of(const struct wlr_keyboard *keyboard) {
	return keyboard->keymap != NULL ? xkb_keymap_num_layouts(keyboard->keymap) : 0;
}

static void use(struct wlr_keyboard *keyboard, xkb_layout_index_t next) {
	wlr_keyboard_notify_modifiers(keyboard, keyboard->modifiers.depressed, keyboard->modifiers.latched,
		keyboard->modifiers.locked, next);
}

// One for each window

static struct memory *memory_of(const struct wlr_surface *surface) {
	struct memory *memory;
	wl_list_for_each(memory, &parts.memories, link) {
		if (memory->surface == surface) {
			return memory;
		}
	}
	return NULL;
}

static void forget(struct memory *memory) {
	parts.last = parts.last != memory ? parts.last : NULL;
	wl_list_remove(&memory->link);
	wl_list_remove(&memory->destroy.link);
	free(memory);
}

static void on_surface_destroy(struct wl_listener *listener, void *data) {
	struct memory *memory = wl_container_of(listener, memory, destroy);
	forget(memory);
}

// A window begins with the first layout.
static void on_focus_change(struct wl_listener *listener, void *data) {
	const struct wlr_seat_keyboard_focus_change_event *event = data;
	const struct wlr_keyboard *used = wlr_seat_get_keyboard(parts.server->seat);
	if (settings()->layout_for != LAYOUT_FOR_WINDOW || event->new_surface == NULL) {
		return; // While nobody has the keyboard, the last one still counts.
	}
	struct memory *memory = memory_of(event->new_surface);
	if (memory != NULL && memory == parts.last) {
		return;
	}
	if (parts.last != NULL && used != NULL && used->xkb_state != NULL) {
		parts.last->layout = layout_now(used);
	}
	if (memory == NULL && (memory = calloc(1, sizeof(*memory))) != NULL) {
		memory->surface = event->new_surface;
		memory->destroy.notify = on_surface_destroy;
		wl_signal_add(&event->new_surface->events.destroy, &memory->destroy);
		wl_list_insert(&parts.memories, &memory->link);
	}
	parts.last = memory;
	const struct layout *layout;
	wl_list_for_each(layout, &parts.keyboards, link) {
		if (memory != NULL && memory->layout < count_of(layout->keyboard)) {
			use(layout->keyboard, memory->layout);
		}
	}
}

void layouts_start(struct server *server) {
	parts.server = server;
	wl_list_init(&parts.keyboards);
	wl_list_init(&parts.memories);
	parts.focus_change.notify = on_focus_change;
	wl_signal_add(&server->seat->keyboard_state.events.focus_change, &parts.focus_change);
	make_keymap();
	parts.settings_change.notify = on_settings_change;
	wl_signal_add(&server->events.settings_change, &parts.settings_change);
}

void layouts_finish(struct server *server) {
	struct memory *memory, *next;
	wl_list_for_each_safe(memory, next, &parts.memories, link) {
		forget(memory);
	}
	wl_list_remove(&parts.focus_change.link);
	wl_list_remove(&parts.settings_change.link);
	xkb_keymap_unref(parts.keymap);
	parts.keymap = NULL;
	free(parts.made_of);
	parts.made_of = NULL;
}

void layout_add(struct layout *layout, struct wlr_keyboard *keyboard) {
	layout->keyboard = keyboard;
	wl_list_insert(&parts.keyboards, &layout->link);
	set_up(keyboard);
}

void layout_remove(struct layout *layout) {
	wl_list_remove(&layout->link);
}

void layout_go(struct server *server, uint32_t next) {
	const struct layout *layout;
	wl_list_for_each(layout, &parts.keyboards, link) {
		const xkb_layout_index_t count = count_of(layout->keyboard);
		if (count > 1) {
			use(layout->keyboard, (layout_now(layout->keyboard) + (next != 0 ? 1 : count - 1)) % count);
		}
	}
}
