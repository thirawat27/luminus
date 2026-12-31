// Rules for windows of one kind, of a sandbox, and for the first one of a program: sorts <luminus>
#define _GNU_SOURCE
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xcb/xcb.h>

#include "program.h"
#include "security-context-v1-client.h"

enum {
	RED = 0xffff0000,
	GREEN = 0xff00ff00,
	BLUE = 0xff0000ff,
};

static char path[] = "/tmp/luminus-sorts-XXXXXX";

static void save(const char *text) {
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0);
}

static bool is(struct program *program, uint32_t color, int left, int top) {
	struct shot shot = shot_screen(program);
	int box[4] = {-1, -1};
	shot_find(&shot, color, box);
	munmap(shot.dots, (size_t)shot.width * (size_t)shot.height * 4);
	if (box[0] != left || box[1] != top) {
		fprintf(stderr, "it is at %d,%d\n", box[0], box[1]);
	}
	return box[0] == left && box[1] == top;
}

static void lines(const char *manager) {
	static const struct {
		const char *line, *wrong; // or NULL
	} all[] = {
		{"window firefox kind dialog = center", NULL},
		{"window Kind X11 = center", NULL},
		{"window kind = center", NULL}, // a program of this name
		{"window first = center", NULL},
		{"window some program first title *a kind thing* = center", NULL},
		{"window firefox sandbox org.* kind wayland first = center", NULL},
		{"window firefox kind dialg = center", "There is no kind \"dialg\". Perhaps it is \"dialog\""},
		{"window kind zzzzzzzz = center", "There is no kind \"zzzzzzzz\", only dialog, splash, utility, x11 and wayland"},
	};
	for (size_t at = 0; at < sizeof(all) / sizeof(all[0]); at++) {
		char words[256], said[1024];
		save(all[at].line);
		snprintf(words, sizeof(words), "%s check %s", manager, path);
		FILE *pipe = popen(words, "r");
		CHECK(pipe != NULL);
		said[fread(said, 1, sizeof(said) - 1, pipe)] = '\0';
		const int state = pclose(pipe);
		const bool good = WIFEXITED(state) && WEXITSTATUS(state) == (all[at].wrong != NULL ? 1 : 0) &&
			strstr(said, all[at].wrong != NULL ? all[at].wrong : "Everything is right") != NULL;
		if (!good) {
			fprintf(stderr, "%s\n%s", all[at].line, said);
		}
		CHECK(good);
	}
}

static void usual(struct program *program) {
	struct sheet *one = window_open_as(program, "web", 200, 100, RED, "one");
	CHECK(is(program, RED, 0, 0));
	struct sheet *two = window_open_as(program, "web", 200, 100, GREEN, "two");
	CHECK(!is(program, GREEN, 0, 0) && !is(program, GREEN, 1080, 620));
	sheet_close(two);
	sheet_close(one);
	program_settle(program);
	one = window_open_as(program, "web", 200, 100, RED, "one"); // the first one again
	CHECK(is(program, RED, 0, 0));
	sheet_close(one);

	program->fixed = true;
	struct sheet *dialog = window_open_as(program, "tool", 200, 100, BLUE, "dialog");
	program->fixed = false;
	CHECK(is(program, BLUE, 1080, 620));
	sheet_close(dialog);
	program_settle(program);
}

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	if (strcmp(interface, wp_security_context_manager_v1_interface.name) == 0) {
		*(struct wp_security_context_manager_v1 **)data =
			wl_registry_bind(registry, name, &wp_security_context_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener registry_listener = {.global = on_global, .global_remove = on_global_remove};

// Through a socket of its own, as Flatpak does it.
static void sandbox(struct program *program) {
	struct wp_security_context_manager_v1 *contexts = NULL;
	struct wl_registry *registry = wl_display_get_registry(program->display);
	wl_registry_add_listener(registry, &registry_listener, &contexts);
	CHECK(wl_display_roundtrip(program->display) >= 0 && contexts != NULL);
	struct sockaddr_un place = {.sun_family = AF_UNIX};
	CHECK(snprintf(place.sun_path, sizeof(place.sun_path), "%s/sandbox", program->folder) > 0);
	const int door = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	CHECK(door >= 0 && bind(door, (struct sockaddr *)&place, sizeof(place)) == 0 && listen(door, 4) == 0);
	int alive[2];
	CHECK(pipe(alive) == 0);
	struct wp_security_context_v1 *context = wp_security_context_manager_v1_create_listener(contexts, door, alive[0]);
	wp_security_context_v1_set_sandbox_engine(context, "org.flatpak");
	wp_security_context_v1_set_app_id(context, "org.example.trial");
	wp_security_context_v1_commit(context);
	wp_security_context_v1_destroy(context);
	CHECK(wl_display_roundtrip(program->display) >= 0);

	char *outside = strdup(getenv("WAYLAND_DISPLAY"));
	setenv("WAYLAND_DISPLAY", place.sun_path, 1);
	struct program *inner = program_join(program);
	setenv("WAYLAND_DISPLAY", outside, 1);
	free(outside);
	struct sheet *red = window_open_as(inner, "trial", 200, 100, RED, "by its name");
	CHECK(is(program, RED, 0, 620));
	struct sheet *green = window_open_as(inner, "engine", 200, 100, GREEN, "by its sandbox");
	CHECK(is(program, GREEN, 1080, 0));
	sheet_close(red);
	sheet_close(green);
	program_settle(inner);
	// The same names outside of it mean nothing.
	red = window_open_as(program, "trial", 200, 100, RED, "outside");
	CHECK(!is(program, RED, 0, 620));
	sheet_close(red);
	program_settle(program);
	unlink(place.sun_path);
}

static xcb_atom_t atom(xcb_connection_t *x, const char *name) {
	xcb_intern_atom_reply_t *reply =
		xcb_intern_atom_reply(x, xcb_intern_atom(x, 0, (uint16_t)strlen(name), name), NULL);
	CHECK(reply != NULL);
	const xcb_atom_t found = reply->atom;
	free(reply);
	return found;
}

// A window for X11 of this type, or without one, is there in the end.
static void old(struct program *program, xcb_connection_t *x, const char *type, int left, int top) {
	const xcb_window_t window = xcb_generate_id(x), root = xcb_setup_roots_iterator(xcb_get_setup(x)).data->root;
	const uint32_t color = RED & 0xffffff;
	xcb_create_window(x, XCB_COPY_FROM_PARENT, window, root, 0, 0, 200, 100, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
		XCB_COPY_FROM_PARENT, XCB_CW_BACK_PIXEL, &color);
	if (type != NULL) {
		const xcb_atom_t value = atom(x, type);
		xcb_change_property(x, XCB_PROP_MODE_REPLACE, window, atom(x, "_NET_WM_WINDOW_TYPE"), XCB_ATOM_ATOM, 32, 1,
			&value);
	}
	xcb_map_window(x, window);
	xcb_flush(x);
	bool there = false;
	for (int times = 0; times < 100 && !there; times++) {
		usleep(50000);
		there = is(program, RED, left, top);
	}
	CHECK(there);
	xcb_destroy_window(x, window);
	xcb_flush(x);
	usleep(100000);
}

int main(int count, char *words[]) {
	CHECK(count == 2);
	close(mkstemp(path));
	lines(words[1]);
	save("titles = no\n"
		"window web first = place 0 0\n"
		"window kind x11 = place 0 100%\n"
		"window kind dialog = place 100% 100%\n"
		"window trial sandbox org.example.* = place 0 100%\n"
		"window engine kind wayland sandbox org.flatpak = place 100% 0\n"
		"window kind splash = place 0 0\n"
		"window kind utility = place 100% 0\n");
	struct program *program = program_start_with(words[1], path);
	usual(program);
	sandbox(program);
	xcb_connection_t *x = xcb_connect(NULL, NULL);
	CHECK(xcb_connection_has_error(x) == 0);
	old(program, x, NULL, 0, 620);
	old(program, x, "_NET_WM_WINDOW_TYPE_SPLASH", 0, 0);
	old(program, x, "_NET_WM_WINDOW_TYPE_UTILITY", 1080, 0);
	old(program, x, "_NET_WM_WINDOW_TYPE_DIALOG", 1080, 620);
	xcb_disconnect(x);
	program_end(program);
	unlink(path);
	return EXIT_SUCCESS;
}
