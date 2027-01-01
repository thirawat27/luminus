#define _GNU_SOURCE
#include "stranger.h"

#include <fcntl.h>
#include <limits.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "program.h"
#include "wlr-layer-shell-unstable-v1-client.h"
#include "xdg-shell-client.h"

enum {
	THINGS = 400, // that it has at most
	WORDS = 10, // of one request
};

// Every protocol by the name of what is offered. The last ones are for trusted programs.
#define OFFERED(with) \
	with(wl_compositor) with(wl_subcompositor) with(wl_shm) with(wl_seat) with(wl_output) with(wl_fixes) \
	with(wl_data_device_manager) with(xdg_wm_base) with(wp_viewporter) with(wp_presentation) \
	with(wp_alpha_modifier_v1) with(wp_cursor_shape_manager_v1) with(wp_fractional_scale_manager_v1) \
	with(wp_security_context_manager_v1) \
	with(wp_single_pixel_buffer_manager_v1) with(wp_tearing_control_manager_v1) with(xdg_activation_v1) \
	with(xdg_system_bell_v1) with(xdg_toplevel_tag_manager_v1) with(xdg_wm_dialog_v1) \
	with(zwp_idle_inhibit_manager_v1) \
	with(zwp_keyboard_shortcuts_inhibit_manager_v1) with(zwp_linux_dmabuf_v1) with(zwp_pointer_constraints_v1) \
	with(zwp_pointer_gestures_v1) with(zwp_primary_selection_device_manager_v1) with(zwp_relative_pointer_manager_v1) \
	with(zwp_tablet_manager_v2) with(zwp_text_input_manager_v3) with(zxdg_decoration_manager_v1) \
	with(zxdg_exporter_v1) with(zxdg_importer_v1) with(zxdg_exporter_v2) with(zxdg_importer_v2) \
	with(zxdg_output_manager_v1) with(ext_background_effect_manager_v1) with(ext_data_control_manager_v1) \
	with(ext_foreign_toplevel_list_v1) with(ext_idle_notifier_v1) with(ext_session_lock_manager_v1) \
	with(ext_workspace_manager_v1) with(zwlr_data_control_manager_v1) with(zwlr_foreign_toplevel_manager_v1) \
	with(zwlr_gamma_control_manager_v1) with(zwlr_layer_shell_v1) with(zwlr_output_manager_v1) \
	with(zwlr_output_power_manager_v1) with(ext_foreign_toplevel_image_capture_source_manager_v1) \
	with(ext_image_copy_capture_manager_v1) with(ext_output_image_capture_source_manager_v1) \
	with(luminus_desktop_v1) with(luminus_frames_v1) with(zwlr_screencopy_manager_v1) \
	with(zwlr_virtual_pointer_manager_v1) with(zwp_input_method_manager_v2) with(zwp_virtual_keyboard_manager_v1)

#define DECLARE(name) extern const struct wl_interface name##_interface;
#define PLACE(name) &name##_interface,
OFFERED(DECLARE)
static const struct wl_interface *const offered[] = {OFFERED(PLACE)};
enum {
	KNOWN = sizeof(offered) / sizeof(offered[0]),
	TRUSTED = 9, // so many of them, at the end
};

struct thing {
	struct wl_proxy *proxy;
	const struct wl_interface *kind;
};

static struct {
	struct wl_display *display;
	bool trusted;
	struct thing things[THINGS];
	int count;
	uint32_t serials[8]; // numbers that it was told, for its answers
	unsigned told;
	int width, height; // of the pictures that it may take
	unsigned answered; // how often it said that it has a new size
} odd;

unsigned long stranger_sent, stranger_thrown_out;

// Chance

static uint64_t state;

uint32_t chance(uint32_t below) {
	state ^= state << 13;
	state ^= state >> 7;
	state ^= state << 17;
	return (uint32_t)(state >> 32) % below;
}

static int32_t number(void) {
	static const int32_t far[] = {INT32_MAX, INT32_MIN, INT32_MAX / 2, 1 << 30, 1 << 16, -(1 << 16), 40000, -1};
	const uint32_t kind = chance(20);
	return kind < 12 ? (int32_t)chance(9) : kind < 16 ? (int32_t)chance(700) : kind < 17 ? -(int32_t)chance(100) :
		kind < 19 ? (int32_t)odd.serials[chance(8)] : far[chance(sizeof(far) / sizeof(far[0]))];
}

static const char *text(void) {
	static char long_text[3000];
	static const char *const some[] = {"", "text/plain", "text/plain;charset=utf-8", "a", "%s%n%d", "\xff\xfe\x80",
		"\n\t\"\\{", "../../etc", "maximize", "animation minimize", "if hidden then back else hide", "1", long_text};
	memset(long_text, 'x', sizeof(long_text) - 1);
	return some[chance(sizeof(some) / sizeof(some[0]))];
}

static int file(void) {
	if (chance(4) == 0) {
		return open("/dev/null", O_RDWR | O_CLOEXEC);
	}
	if (chance(4) == 0) {
		int ends[2];
		CHECK(pipe2(ends, O_CLOEXEC) == 0);
		const uint32_t end = chance(2);
		close(ends[1 - end]);
		return ends[end];
	}
	const int file = memfd_create("random", MFD_CLOEXEC);
	CHECK(file >= 0 && ftruncate(file, chance(3) == 0 ? 0 : (off_t)chance(1 << 16)) == 0);
	return file;
}

// Things

// Answers what has to be answered, and remembers all numbers and new things.
static int on_event(const void *data, void *target, uint32_t opcode, const struct wl_message *event,
		union wl_argument *words);

static void keep(struct wl_proxy *proxy, const struct wl_interface *kind) {
	if (proxy != NULL && kind != NULL) {
		wl_proxy_add_dispatcher(proxy, on_event, kind, NULL);
		if (odd.count < THINGS) {
			odd.things[odd.count++] = (struct thing){.proxy = proxy, .kind = kind};
		}
	}
}

static struct wl_proxy *any(const struct wl_interface *kind) {
	int found = 0;
	struct wl_proxy *one = NULL;
	for (int at = 0; at < odd.count; at++) {
		one = odd.things[at].kind == kind && chance((uint32_t)++found) == 0 ? odd.things[at].proxy : one;
	}
	return one;
}

static struct wl_proxy *send_words(struct wl_proxy *proxy, const struct wl_interface *kind, uint32_t opcode,
		const struct wl_interface *makes, uint32_t version, bool ends, union wl_argument *words) {
	stranger_sent++;
	struct wl_proxy *made = wl_proxy_marshal_array_flags(proxy, opcode, makes, version,
		ends ? WL_MARSHAL_FLAG_DESTROY : 0, words);
	keep(made, makes);
	return made;
}

static int on_event(const void *data, void *target, uint32_t opcode, const struct wl_message *event,
		union wl_argument *words) {
	const struct wl_interface *kind = data;
	int at = 0;
	for (const char *sign = event->signature; *sign != '\0'; sign++) {
		if (*sign == '?' || (*sign >= '0' && *sign <= '9')) {
			continue;
		}
		if (*sign == 'u') {
			odd.serials[odd.told++ % 8] = words[at].u;
		} else if (*sign == 'h') {
			close(words[at].h);
		} else if (*sign == 'n') {
			keep((struct wl_proxy *)words[at].o, event->types[at]);
		}
		at++;
	}
	if (strcmp(event->name, "buffer") == 0 || strcmp(event->name, "buffer_size") == 0) {
		const int first = at == 4; // The format of the dots may come before.
		odd.width = (int)words[first].u;
		odd.height = (int)words[first + 1].u;
	}
	if (strcmp(event->name, "finished") == 0) {
		for (at = 0; at < odd.count; at++) {
			if (odd.things[at].proxy == target) {
				odd.things[at] = odd.things[--odd.count]; // Some are gone with that.
			}
		}
		return 0;
	}
	// Without this hardly any window would ever be seen.
	if (strcmp(event->name, "configure") == 0 && at > 0 && event->signature[0] == 'u' && chance(40) != 0) {
		for (int method = 0; method < kind->method_count; method++) {
			if (strcmp(kind->methods[method].name, "ack_configure") == 0) {
				odd.answered++;
				union wl_argument answer = {.u = words[0].u};
				send_words(target, kind, (uint32_t)method, NULL, wl_proxy_get_version(target), false, &answer);
			}
		}
	}
	return 0;
}

static bool is_end(const char *name) {
	return strcmp(name, "destroy") == 0 || strcmp(name, "release") == 0 || strcmp(name, "unlock_and_destroy") == 0;
}

static uint32_t since(const struct wl_message *request) {
	return request->signature[0] >= '0' && request->signature[0] <= '9' ? (uint32_t)atoi(request->signature) : 1;
}

// These nearly always end the program, so that nothing else would ever happen. The rest of them comes with the windows.
static bool is_rash(const char *name) {
	static const char *const rash[] = {"ack_configure", "apply", "attach", "axis", "axis_source", "configure_head",
		"confine_pointer", "copy_with_damage", "create_buffer", "create_immed", "create_listener", "create_pool",
		"disable_head", "enable_head", "export_toplevel", "get_fractional_scale", "get_input_popup_surface",
		"get_layer_surface", "get_lock_surface", "get_popup", "get_subsurface", "get_surface", "get_toplevel",
		"get_toplevel_decoration", "get_viewport", "get_xdg_dialog", "get_xdg_surface", "grab",
		"inhibit_shortcuts", "key", "keymap", "lock_pointer", "modifiers", "resize", "set_actions",
		"set_adaptive_sync", "set_anchor", "set_buffer_scale", "set_buffer_transform", "set_constraint_adjustment",
		"set_cursor", "set_exclusive_edge", "set_gravity", "set_keyboard_interactivity", "set_layer", "set_mode",
		"set_parent", "set_rectangle", "set_scale", "set_style", "set_window_geometry", "start_drag", "test"};
	for (size_t at = 0; at < sizeof(rash) / sizeof(rash[0]); at++) {
		if (strcmp(name, rash[at]) == 0) {
			return true;
		}
	}
	return false;
}

// One request to this thing with words that fit, but mean nothing. False when it cannot be sent.
static bool ask(int at, uint32_t opcode) {
	static char bytes[64];
	const struct thing thing = odd.things[at];
	const struct wl_message *request = &thing.kind->methods[opcode];
	const uint32_t version = wl_proxy_get_version(thing.proxy);
	union wl_argument words[WORDS] = {0};
	struct wl_array array = {.size = chance(16) * 4, .alloc = sizeof(bytes), .data = bytes};
	const struct wl_interface *makes = NULL;
	int files[WORDS], opened = 0, word = 0;
	bool may = since(request) <= version && (!is_rash(request->name) || chance(25) == 0), may_lack = false;
	for (const char *sign = request->signature; *sign != '\0' && may; sign++) {
		if (*sign == '?' || (*sign >= '0' && *sign <= '9')) {
			may_lack = *sign == '?';
			continue;
		}
		const bool lacks = may_lack && chance(3) == 0;
		CHECK(word < WORDS);
		switch (*sign) {
		case 'i':
			words[word].i = number();
			break;
		case 'u':
			words[word].u = (uint32_t)number();
			break;
		case 'f':
			words[word].f = chance(2) == 0 ? number() : wl_fixed_from_int((int)chance(800));
			break;
		case 's':
			words[word].s = lacks ? NULL : text();
			break;
		case 'a':
			words[word].a = &array;
			break;
		case 'h':
			words[word].h = files[opened++] = file();
			break;
		case 'o':
			words[word].o = lacks ? NULL : (struct wl_object *)any(request->types[word]);
			if (!lacks && chance(3000) == 0) {
				words[word].o = (struct wl_object *)odd.things[chance((uint32_t)odd.count)].proxy; // of another kind
			}
			may = words[word].o != NULL || may_lack;
			break;
		case 'n':
			makes = request->types[word];
			may = makes != NULL && odd.count < THINGS;
			break;
		}
		may_lack = false;
		word++;
	}
	if (may) {
		const bool ends = is_end(request->name);
		if (ends) {
			odd.things[at] = odd.things[--odd.count];
		}
		send_words(thing.proxy, thing.kind, opcode, makes, version, ends, words);
	}
	while (opened > 0) {
		close(files[--opened]);
	}
	return may;
}

// What works, so that the rest has something to work with

static struct wl_proxy *call(struct wl_proxy *proxy, const struct wl_interface *kind, const char *name,
		union wl_argument *words) {
	for (uint32_t opcode = 0; proxy != NULL && opcode < (uint32_t)kind->method_count; opcode++) {
		const struct wl_message *request = &kind->methods[opcode];
		if (strcmp(request->name, name) == 0) {
			const struct wl_interface *makes = NULL;
			const char *sign = request->signature + strspn(request->signature, "0123456789");
			for (int word = 0; *sign != '\0'; sign++) {
				makes = *sign == 'n' ? request->types[word] : makes;
				word += *sign != '?';
			}
			return send_words(proxy, kind, opcode, makes, wl_proxy_get_version(proxy), false, words);
		}
	}
	return NULL;
}
#define CALL(proxy, kind, name, ...) \
	call(proxy, &kind##_interface, name, (union wl_argument[WORDS]){__VA_ARGS__})

static void settle(void) {
	if (wl_display_get_error(odd.display) == 0) {
		wl_display_roundtrip(odd.display);
	}
}

static struct wl_object *object(struct wl_proxy *proxy) {
	return (struct wl_object *)proxy;
}

static struct wl_proxy *buffer(void) {
	const int most = 1 << 12; // A window may say that it is far larger.
	const bool fits = odd.width > 0 && odd.height > 0 && odd.width <= most && odd.height <= most && chance(3) == 0;
	const int width = fits ? odd.width : 1 + (int)chance(300), height = fits ? odd.height : 1 + (int)chance(300);
	const int size = width * height * 4;
	const int dots = memfd_create("dots", MFD_CLOEXEC);
	CHECK(dots >= 0 && ftruncate(dots, size) == 0);
	struct wl_proxy *pool = CALL(any(&wl_shm_interface), wl_shm, "create_pool", {0}, {.h = dots}, {.i = size});
	close(dots);
	return CALL(pool, wl_shm_pool, "create_buffer", {0}, {0}, {.i = width}, {.i = height}, {.i = width * 4},
		{.u = chance(2)});
}

static void show(struct wl_proxy *surface) {
	const unsigned before = odd.answered;
	CALL(surface, wl_surface, "commit");
	settle();
	settle();
	if (odd.answered == before) {
		return; // It has no size yet, as a menu of a window that is not shown.
	}
	CALL(surface, wl_surface, "attach", {.o = object(buffer())}, {0}, {0});
	CALL(surface, wl_surface, "damage", {0}, {0}, {.i = 1000}, {.i = 1000});
	CALL(surface, wl_surface, "commit");
	settle();
}

static void open_window(void) {
	struct wl_proxy *surface = CALL(any(&wl_compositor_interface), wl_compositor, "create_surface");
	struct wl_proxy *shell = any(&xdg_wm_base_interface), *parent = any(&xdg_surface_interface);
	if (shell == NULL || surface == NULL) {
		return;
	}
	struct wl_proxy *xdg = CALL(shell, xdg_wm_base, "get_xdg_surface", {0}, {.o = object(surface)});
	if (parent != NULL && chance(2) == 0) {
		struct wl_proxy *place = CALL(shell, xdg_wm_base, "create_positioner");
		CALL(place, xdg_positioner, "set_size", {.i = 50}, {.i = 40});
		CALL(place, xdg_positioner, "set_anchor_rect", {.i = 5}, {.i = 5}, {.i = 10}, {.i = 10});
		CALL(xdg, xdg_surface, "get_popup", {0}, {.o = object(parent)}, {.o = object(place)});
	} else {
		struct wl_proxy *window = CALL(xdg, xdg_surface, "get_toplevel");
		struct wl_proxy *frames = chance(2) == 0 ? any(&zxdg_decoration_manager_v1_interface) : NULL;
		CALL(frames, zxdg_decoration_manager_v1, "get_toplevel_decoration", {0}, {.o = object(window)});
	}
	show(surface);
}

static void open_layer(void) {
	struct wl_proxy *surface = CALL(any(&wl_compositor_interface), wl_compositor, "create_surface");
	struct wl_proxy *layer = surface == NULL ? NULL : CALL(any(&zwlr_layer_shell_v1_interface), zwlr_layer_shell_v1,
		"get_layer_surface", {0}, {.o = object(surface)}, {0}, {.u = chance(4)}, {.s = "random"});
	if (layer != NULL) {
		CALL(layer, zwlr_layer_surface_v1, "set_size", {.u = 1 + chance(300)}, {.u = 1 + chance(300)});
		show(surface);
	}
}

static void step(void) {
	const uint32_t what = chance(60);
	if (what == 0) {
		open_window();
	} else if (what == 2) {
		buffer();
	} else if (what == 1) {
		open_layer();
	} else if (odd.count > 0) {
		const int at = (int)chance((uint32_t)odd.count);
		const uint32_t requests = (uint32_t)odd.things[at].kind->method_count;
		const uint32_t opcode = requests > 0 ? chance(requests) : 0;
		// Things stay long enough to meet others.
		if (requests > 0 && (!is_end(odd.things[at].kind->methods[opcode].name) || chance(6) == 0)) {
			ask(at, opcode);
		}
	}
}

// Coming and going

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface,
		uint32_t version) {
	for (int at = 0; at < (odd.trusted ? KNOWN : KNOWN - TRUSTED); at++) {
		if (strcmp(interface, offered[at]->name) == 0) {
			const uint32_t newest = (uint32_t)offered[at]->version;
			keep(wl_registry_bind(registry, name, offered[at], version < newest ? version : newest), offered[at]);
		}
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

void stranger_comes(uint32_t seed) {
	state = 0x9e3779b97f4a7c15 * (seed + 1ULL);
	memset(&odd, 0, sizeof(odd));
	odd.trusted = seed % 2 == 0;
	odd.display = wl_display_connect(NULL);
	CHECK(odd.display != NULL);
	wl_registry_add_listener(wl_display_get_registry(odd.display), &registry_listener, NULL);
	settle();
	settle();
	open_window();
}

bool stranger_does(void) {
	for (int times = 0; times < 16 && wl_display_get_error(odd.display) == 0; times++) {
		step();
		if (times % 8 == 0) {
			settle();
		}
	}
	return wl_display_get_error(odd.display) == 0;
}

void stranger_goes(void) {
	stranger_thrown_out += wl_display_get_error(odd.display) != 0;
	wl_display_disconnect(odd.display);
}
