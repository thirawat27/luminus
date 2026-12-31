#include "input/method.h"

#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_input_method_v2.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_text_input_v3.h>
#include <wlr/types/wlr_virtual_keyboard_v1.h>
#include <wlr/util/log.h>

#include "base/server.h"
#include "draw/scene.h"
#include "screen/screen.h"

enum {
	KEYS_HELD = 16, // more keys than are held at once
};

// A program has one for all the texts in its windows.
struct text {
	struct wl_list link; // parts.texts
	struct wlr_text_input_v3 *input;
	struct wl_listener enable;
	struct wl_listener commit;
	struct wl_listener disable;
	struct wl_listener destroy;
};

// The words to choose from.
struct words {
	struct wl_list link; // parts.words
	struct wlr_input_popup_surface_v2 *popup;
	struct wlr_scene_tree *tree;
	struct wl_listener commit;
	struct wl_listener destroy;
};

static struct {
	struct server *server;
	struct wlr_input_method_v2 *method; // the first one that came, or NULL
	struct text *written; // that the input method hears of now, or NULL
	struct wl_list texts;
	struct wl_list words;
	uint32_t held[KEYS_HELD]; // the keys that went down for the input method, each one more by 1, or 0

	struct wl_listener new_method;
	struct wl_listener method_commit;
	struct wl_listener method_destroy;
	struct wl_listener new_popup;
	struct wl_listener new_text;
	struct wl_listener focus_change;
	struct wl_listener lock_change;
} parts;

static void listen(struct wl_signal *signal, struct wl_listener *listener, wl_notify_func_t notify) {
	listener->notify = notify;
	wl_signal_add(signal, listener);
}

// The list of words, just below what is written or above it

struct place {
	const struct wlr_surface *surface;
	bool found;
	int x, y;
};

static void look_at(struct wlr_scene_buffer *buffer, int x, int y, void *data) {
	struct place *place = data;
	const struct wlr_scene_surface *surface = wlr_scene_surface_try_from_buffer(buffer);
	if (surface != NULL && surface->surface == place->surface) {
		*place = (struct place){.surface = place->surface, .found = true, .x = x, .y = y};
	}
}

static void lay(const struct words *words) {
	struct place place = {.surface = parts.written != NULL ? parts.written->input->focused_surface : NULL};
	if (place.surface != NULL) {
		wlr_scene_node_for_each_buffer(&parts.server->scene->tree.node, look_at, &place);
	}
	wlr_scene_node_set_enabled(&words->tree->node, place.found);
	if (!place.found) {
		return;
	}
	struct wlr_box text = {0};
	if ((parts.written->input->active_features & WLR_TEXT_INPUT_V3_FEATURE_CURSOR_RECTANGLE) != 0) {
		text = parts.written->input->current.cursor_rectangle;
	}
	text.x += place.x;
	text.y += place.y;
	const int width = words->popup->surface->current.width, height = words->popup->surface->current.height;
	int x = text.x, y = text.y + text.height;
	const struct screen *screen = screens_at(parts.server, text.x, text.y);
	if (screen != NULL) {
		const struct wlr_box box = screens_box(parts.server, screen);
		x = x + width > box.x + box.width ? box.x + box.width - width : x;
		x = x < box.x ? box.x : x;
		y = y + height > box.y + box.height && text.y - height >= box.y ? text.y - height : y;
	}
	wlr_scene_node_set_position(&words->tree->node, x, y);
	text.x -= x;
	text.y -= y;
	wlr_input_popup_surface_v2_send_text_input_rectangle(words->popup, &text);
}

static void lay_all(void) {
	const struct words *words;
	wl_list_for_each(words, &parts.words, link) {
		lay(words);
	}
}

static void on_words_commit(struct wl_listener *listener, void *data) {
	const struct words *words = wl_container_of(listener, words, commit);
	lay(words);
}

static void on_words_destroy(struct wl_listener *listener, void *data) {
	struct words *words = wl_container_of(listener, words, destroy);
	wl_list_remove(&words->commit.link);
	wl_list_remove(&words->destroy.link);
	wl_list_remove(&words->link);
	wlr_scene_node_destroy(&words->tree->node);
	free(words);
}

static void on_new_popup(struct wl_listener *listener, void *data) {
	struct words *words = calloc(1, sizeof(*words));
	if (words == NULL) {
		wlr_log_errno(WLR_ERROR, "Cannot show the words of the input method");
		return;
	}
	words->popup = data;
	words->tree = wlr_scene_subsurface_tree_create(parts.server->depths[DEPTH_POPUPS], words->popup->surface);
	listen(&words->popup->surface->events.commit, &words->commit, on_words_commit);
	listen(&words->popup->events.destroy, &words->destroy, on_words_destroy);
	wl_list_insert(&parts.words, &words->link);
	lay(words);
}

// What the input method hears of the text

static void tell(const struct text *text) {
	const struct wlr_text_input_v3 *input = text->input;
	const struct wlr_text_input_v3_state *now = &input->current;
	if ((input->active_features & WLR_TEXT_INPUT_V3_FEATURE_SURROUNDING_TEXT) != 0) {
		wlr_input_method_v2_send_surrounding_text(parts.method, now->surrounding.text != NULL ? now->surrounding.text : "",
			now->surrounding.cursor, now->surrounding.anchor);
	}
	wlr_input_method_v2_send_text_change_cause(parts.method, now->text_change_cause);
	if ((input->active_features & WLR_TEXT_INPUT_V3_FEATURE_CONTENT_TYPE) != 0) {
		wlr_input_method_v2_send_content_type(parts.method, now->content_type.hint, now->content_type.purpose);
	}
	wlr_input_method_v2_send_done(parts.method);
	lay_all();
}

static void begin(struct text *text) {
	parts.written = text;
	wlr_input_method_v2_send_activate(parts.method);
	tell(text);
}

static void end(void) {
	parts.written = NULL;
	if (parts.method != NULL) {
		wlr_input_method_v2_send_deactivate(parts.method);
		wlr_input_method_v2_send_done(parts.method);
	}
	lay_all();
}

static void on_enable(struct wl_listener *listener, void *data) {
	struct text *text = wl_container_of(listener, text, enable);
	if (parts.method != NULL && text->input->focused_surface != NULL && text->input->current_enabled) {
		begin(text);
	}
}

static void on_commit(struct wl_listener *listener, void *data) {
	struct text *text = wl_container_of(listener, text, commit);
	if (parts.written == text) {
		tell(text);
	} else {
		on_enable(&text->enable, NULL); // It never said that it had ended, before the keyboard went away and came back.
	}
}

static void on_disable(struct wl_listener *listener, void *data) {
	const struct text *text = wl_container_of(listener, text, disable);
	if (parts.written == text) {
		end();
	}
}

static void on_text_destroy(struct wl_listener *listener, void *data) {
	struct text *text = wl_container_of(listener, text, destroy);
	if (parts.written == text) {
		end();
	}
	wl_list_remove(&text->link);
	wl_list_remove(&text->enable.link);
	wl_list_remove(&text->commit.link);
	wl_list_remove(&text->disable.link);
	wl_list_remove(&text->destroy.link);
	free(text);
}

// Where the keyboard is

// Nothing hears of a password with which somebody unlocks the screens.
static void follow(const struct text *text, struct wlr_surface *surface) {
	struct wlr_text_input_v3 *input = text->input;
	const bool same = surface != NULL && !parts.server->locked &&
		wl_resource_get_client(input->resource) == wl_resource_get_client(surface->resource);
	if (same && input->focused_surface == surface) {
		return;
	}
	if (parts.written == text) {
		end();
	}
	if (input->focused_surface != NULL) {
		wlr_text_input_v3_send_leave(input);
	}
	if (same) {
		wlr_text_input_v3_send_enter(input, surface);
	}
}

static void follow_all(struct wlr_surface *surface) {
	const struct text *text;
	wl_list_for_each(text, &parts.texts, link) {
		follow(text, surface);
	}
}

static void on_focus_change(struct wl_listener *listener, void *data) {
	const struct wlr_seat_keyboard_focus_change_event *event = data;
	follow_all(event->new_surface);
}

static void on_lock_change(struct wl_listener *listener, void *data) {
	follow_all(parts.server->seat->keyboard_state.focused_surface);
}

static void on_new_text(struct wl_listener *listener, void *data) {
	struct text *text = calloc(1, sizeof(*text));
	if (text == NULL) {
		wlr_log_errno(WLR_ERROR, "A program cannot use the input method");
		return;
	}
	text->input = data;
	listen(&text->input->events.enable, &text->enable, on_enable);
	listen(&text->input->events.commit, &text->commit, on_commit);
	listen(&text->input->events.disable, &text->disable, on_disable);
	listen(&text->input->events.destroy, &text->destroy, on_text_destroy);
	wl_list_insert(&parts.texts, &text->link);
	follow(text, parts.server->seat->keyboard_state.focused_surface);
}

// What the input method says

static void on_method_commit(struct wl_listener *listener, void *data) {
	const struct wlr_input_method_v2_state *said = &parts.method->current;
	if (parts.written == NULL) {
		return;
	}
	struct wlr_text_input_v3 *input = parts.written->input;
	if (said->preedit.text != NULL) {
		wlr_text_input_v3_send_preedit_string(input, said->preedit.text, said->preedit.cursor_begin,
			said->preedit.cursor_end);
	}
	if (said->commit_text != NULL) {
		wlr_text_input_v3_send_commit_string(input, said->commit_text);
	}
	if (said->delete.before_length != 0 || said->delete.after_length != 0) {
		wlr_text_input_v3_send_delete_surrounding_text(input, said->delete.before_length, said->delete.after_length);
	}
	wlr_text_input_v3_send_done(input);
}

static void forget_method(void) {
	wl_list_remove(&parts.method_commit.link);
	wl_list_remove(&parts.method_destroy.link);
	wl_list_remove(&parts.new_popup.link);
	parts.method = NULL;
}

static void on_method_destroy(struct wl_listener *listener, void *data) {
	if (parts.written != NULL) {
		// What it had not finished is gone.
		wlr_text_input_v3_send_done(parts.written->input);
	}
	forget_method();
	parts.written = NULL;
	lay_all();
}

static void on_new_method(struct wl_listener *listener, void *data) {
	struct wlr_input_method_v2 *method = data;
	struct text *text;
	if (parts.method != NULL) {
		wlr_input_method_v2_send_unavailable(method);
		return;
	}
	parts.method = method;
	listen(&method->events.commit, &parts.method_commit, on_method_commit);
	listen(&method->events.destroy, &parts.method_destroy, on_method_destroy);
	listen(&method->events.new_popup_surface, &parts.new_popup, on_new_popup);
	wl_list_for_each(text, &parts.texts, link) {
		on_enable(&text->enable, NULL);
	}
}

// Keys

bool method_owns(struct wlr_keyboard *keyboard) {
	const struct wlr_virtual_keyboard_v1 *own = wlr_input_device_get_virtual_keyboard(&keyboard->base);
	return own != NULL && parts.method != NULL &&
		wl_resource_get_client(own->resource) == wl_resource_get_client(parts.method->resource);
}

// Or NULL when it does not want them, or may not have them.
static struct wlr_input_method_keyboard_grab_v2 *grab_for(struct wlr_keyboard *keyboard) {
	if (parts.method == NULL || parts.method->keyboard_grab == NULL || parts.server->locked || method_owns(keyboard)) {
		return NULL;
	}
	wlr_input_method_keyboard_grab_v2_set_keyboard(parts.method->keyboard_grab, keyboard);
	return parts.method->keyboard_grab;
}

// Whether there was such a one, which then takes the other value.
static bool change_held(uint32_t from, uint32_t to) {
	for (int at = 0; at < KEYS_HELD; at++) {
		if (parts.held[at] == from) {
			parts.held[at] = to;
			return true;
		}
	}
	return false;
}

bool method_takes_key(struct wlr_keyboard *keyboard, uint32_t time, uint32_t key, bool down) {
	struct wlr_input_method_keyboard_grab_v2 *grab = grab_for(keyboard);
	// Whoever heard that it went down hears that it goes up.
	const bool ours = down ? grab != NULL && change_held(0, key + 1) : !method_owns(keyboard) && change_held(key + 1, 0);
	if (ours && grab != NULL) {
		wlr_input_method_keyboard_grab_v2_send_key(grab, time, key,
			down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED);
	}
	return ours;
}

bool method_takes_modifiers(struct wlr_keyboard *keyboard) {
	struct wlr_input_method_keyboard_grab_v2 *grab = grab_for(keyboard);
	if (grab != NULL) {
		wlr_input_method_keyboard_grab_v2_send_modifiers(grab, &keyboard->modifiers);
	}
	return grab != NULL;
}

void methods_start(struct server *server) {
	parts.server = server;
	wl_list_init(&parts.texts);
	wl_list_init(&parts.words);
	struct wlr_text_input_manager_v3 *texts = wlr_text_input_manager_v3_create(server->display);
	struct wlr_input_method_manager_v2 *methods = wlr_input_method_manager_v2_create(server->display);
	if (texts == NULL || methods == NULL) {
		abort(); // At the start, when nothing is lost.
	}
	listen(&texts->events.new_text_input, &parts.new_text, on_new_text);
	listen(&methods->events.new_input_method, &parts.new_method, on_new_method);
	listen(&server->seat->keyboard_state.events.focus_change, &parts.focus_change, on_focus_change);
	listen(&server->events.lock_change, &parts.lock_change, on_lock_change);
}

// The programs are gone by now.
void methods_finish(struct server *server) {
	wl_list_remove(&parts.new_text.link);
	wl_list_remove(&parts.new_method.link);
	wl_list_remove(&parts.focus_change.link);
	wl_list_remove(&parts.lock_change.link);
}
