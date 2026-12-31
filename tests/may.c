// Who may see the screen and type for a person: may <luminus>
// It is also the program that Luminus starts: may --look <file> writes there how much of that it is offered.
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "program.h"
#include "security-context-v1-client.h"

static const char *const guarded[] = {
	"zwlr_screencopy_manager_v1",
	"ext_output_image_capture_source_manager_v1",
	"ext_foreign_toplevel_image_capture_source_manager_v1",
	"ext_image_copy_capture_manager_v1",
	"zwp_virtual_keyboard_manager_v1",
	"zwlr_virtual_pointer_manager_v1",
	"zwp_input_method_manager_v2",
};
// What a program in a sandbox does not get either.
static const char *const outside[] = {
	"ext_session_lock_manager_v1",
	"zwlr_layer_shell_v1",
	"zwlr_data_control_manager_v1",
	"zwlr_gamma_control_manager_v1",
	"ext_data_control_manager_v1",
	"zwlr_foreign_toplevel_manager_v1",
	"ext_foreign_toplevel_list_v1",
	"ext_workspace_manager_v1",
	"zwlr_output_manager_v1",
	"zwlr_output_power_manager_v1",
	"wp_security_context_manager_v1",
};
// What only a graphics card can do. The tests have none, so nobody may be offered it.
static const char *const rare[] = {
	"zwlr_export_dmabuf_manager_v1",
	"wp_drm_lease_device_v1",
	"wp_linux_drm_syncobj_manager_v1",
};

enum {
	GUARDED = sizeof(guarded) / sizeof(guarded[0]),
	OUTSIDE = sizeof(outside) / sizeof(outside[0]),
	RARE = sizeof(rare) / sizeof(rare[0]),
};

struct view {
	int guarded, outside;
	bool has_no_card;
	struct wp_security_context_manager_v1 *contexts;
};

static void on_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
	struct view *view = data;
	for (int at = 0; at < GUARDED; at++) {
		view->guarded += strcmp(interface, guarded[at]) == 0;
	}
	for (int at = 0; at < OUTSIDE; at++) {
		view->outside += strcmp(interface, outside[at]) == 0;
	}
	for (int at = 0; at < RARE; at++) {
		CHECK(!view->has_no_card || strcmp(interface, rare[at]) != 0);
	}
	if (strcmp(interface, wp_security_context_manager_v1_interface.name) == 0) {
		view->contexts = wl_registry_bind(registry, name, &wp_security_context_manager_v1_interface, 1);
	}
}
static void on_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
}
static const struct wl_registry_listener listener = {.global = on_global, .global_remove = on_global_remove};

static struct view look(struct wl_display *display) {
	const char *renderer = getenv("WLR_RENDERER");
	struct view view = {.has_no_card = renderer != NULL && strcmp(renderer, "pixman") == 0};
	CHECK(display != NULL);
	struct wl_registry *registry = wl_display_get_registry(display);
	wl_registry_add_listener(registry, &listener, &view);
	CHECK(wl_display_roundtrip(display) >= 0);
	wl_registry_destroy(registry);
	return view;
}

static int look_and_tell(const char *path, bool leaves) {
	// Then a child goes its own way once it has come. What it may do was said by then: its number means nothing later, when
	// it may be that of another program.
	const pid_t child = leaves ? fork() : 0;
	if (child != 0) {
		CHECK(child > 0 && waitpid(child, NULL, 0) == child);
		return EXIT_SUCCESS;
	}
	struct wl_display *display = wl_display_connect(NULL);
	CHECK(!leaves || (display != NULL && wl_display_roundtrip(display) >= 0 && setsid() > 0));
	const struct view view = look(display);
	wl_display_disconnect(display);
	char beside[128];
	snprintf(beside, sizeof(beside), "%s.new", path);
	FILE *file = fopen(beside, "w");
	CHECK(file != NULL && fprintf(file, "%d", view.guarded) > 0 && fclose(file) == 0 && rename(beside, path) == 0);
	return EXIT_SUCCESS;
}

// What such a program has written, once it has.
static int told(const char *folder, const char *name) {
	char path[128];
	int seen = -1;
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	for (int left = 200; left > 0; left--) {
		FILE *file = fopen(path, "r");
		if (file != NULL) {
			CHECK(fscanf(file, "%d", &seen) == 1);
			fclose(file);
			CHECK(unlink(path) == 0);
			return seen;
		}
		usleep(50000);
	}
	CHECK(!"the program was started");
	return seen;
}

static void write_settings(const char *path, const char *own, const char *folder, const char *more) {
	char beside[128];
	snprintf(beside, sizeof(beside), "%s.new", path);
	FILE *file = fopen(beside, "w");
	CHECK(file != NULL);
	fprintf(file, "start = %s --look %s/usual\n", own, folder);
	fprintf(file, "start trusted = %s --look %s/trusted\n", own, folder);
	// A program that it starts may do the same, also when the first one has ended.
	fprintf(file, "start trusted = (sleep 0.3; %s --look %s/later) &\n", own, folder);
	fprintf(file, "start trusted = %s --leave %s/leaves\n", own, folder);
	fprintf(file, "%s\n", more);
	CHECK(fclose(file) == 0 && rename(beside, path) == 0);
}

// As a script asks. Whether that was understood, with the answer in `said`.
static bool ask(const char *folder, const char *socket_name, const char *what, char said[512]) {
	struct sockaddr_un place = {.sun_family = AF_UNIX};
	snprintf(place.sun_path, sizeof(place.sun_path), "%s/luminus-%s.sock", folder, socket_name);
	const int file = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	CHECK(file >= 0 && connect(file, (struct sockaddr *)&place, sizeof(place)) == 0);
	char line[512];
	const int length = snprintf(line, sizeof(line), "do %s\n", what);
	CHECK(write(file, line, (size_t)length) == length);
	size_t got = 0;
	ssize_t more;
	while (got < 511 && (more = read(file, said + got, 511 - got)) > 0) {
		got += (size_t)more;
	}
	said[got] = '\0';
	close(file);
	return strncmp(said, "done", 4) == 0;
}

// Through a socket of its own, as Flatpak does it.
static struct view look_from_sandbox(struct wl_display *display, struct wp_security_context_manager_v1 *contexts,
		const char *folder) {
	struct sockaddr_un place = {.sun_family = AF_UNIX};
	snprintf(place.sun_path, sizeof(place.sun_path), "%s/sandbox", folder);
	const int door = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	CHECK(door >= 0 && bind(door, (struct sockaddr *)&place, sizeof(place)) == 0 && listen(door, 4) == 0);
	int alive[2];
	CHECK(pipe(alive) == 0);
	struct wp_security_context_v1 *context = wp_security_context_manager_v1_create_listener(contexts, door, alive[0]);
	wp_security_context_v1_set_sandbox_engine(context, "org.flatpak");
	wp_security_context_v1_set_app_id(context, "org.example.trial");
	wp_security_context_v1_commit(context);
	wp_security_context_v1_destroy(context);
	CHECK(wl_display_roundtrip(display) >= 0);
	struct wl_display *inner = wl_display_connect(place.sun_path);
	const struct view view = look(inner);
	wl_display_disconnect(inner);
	close(door);
	close(alive[0]);
	close(alive[1]);
	CHECK(unlink(place.sun_path) == 0);
	return view;
}

static struct view look_now(const char *socket) {
	struct wl_display *display = wl_display_connect(socket);
	const struct view view = look(display);
	wl_display_disconnect(display);
	return view;
}

int main(int count, char *words[]) {
	if (count == 3 && (strcmp(words[1], "--look") == 0 || strcmp(words[1], "--leave") == 0)) {
		return look_and_tell(words[2], strcmp(words[1], "--leave") == 0);
	}
	CHECK(count == 2);
	char folder[] = "/tmp/luminus-XXXXXX", own[256] = "", settings[64], what[512], said[512];
	CHECK(mkdtemp(folder) != NULL && readlink("/proc/self/exe", own, sizeof(own) - 1) > 0);
	snprintf(settings, sizeof(settings), "%s/settings", folder);
	write_settings(settings, own, folder, "");
	setenv("XDG_RUNTIME_DIR", folder, 1);
	setenv("WLR_BACKENDS", "headless", 1);
	int ready[2];
	CHECK(pipe(ready) == 0);
	const pid_t manager = fork();
	if (manager == 0) {
		prctl(PR_SET_PDEATHSIG, SIGKILL);
		char number[16];
		snprintf(number, sizeof(number), "%d", ready[1]);
		close(ready[0]);
		execl(words[1], words[1], "--ready", number, "--config", settings, (char *)NULL);
		_exit(127);
	}
	close(ready[1]);
	char socket[64] = "";
	CHECK(read(ready[0], socket, sizeof(socket) - 1) > 0);
	*strchr(socket, '\n') = '\0';

	CHECK(told(folder, "usual") == 0);
	CHECK(told(folder, "trusted") == GUARDED);
	CHECK(told(folder, "later") == GUARDED);
	CHECK(told(folder, "leaves") == GUARDED);

	// One that nobody has named sees the rest, and in a sandbox not even that.
	struct wl_display *display = wl_display_connect(socket);
	const struct view view = look(display);
	CHECK(view.guarded == 0 && view.outside == OUTSIDE && view.contexts != NULL);
	const struct view inner = look_from_sandbox(display, view.contexts, folder);
	CHECK(inner.guarded == 0 && inner.outside == 0);
	wl_display_disconnect(display);

	// A script cannot let a program in, also not in a longer line.
	snprintf(what, sizeof(what), "run %s --look %s/script", own, folder);
	CHECK(ask(folder, socket, what, said) && told(folder, "script") == 0);
	snprintf(what, sizeof(what), "run trusted %s --look %s/script", own, folder);
	CHECK(!ask(folder, socket, what, said) && strstr(said, "settings") != NULL);
	snprintf(what, sizeof(what), "if maximized then none else run trusted %s --look %s/script", own, folder);
	CHECK(!ask(folder, socket, what, said) && strstr(said, "settings") != NULL);
	CHECK(!ask(folder, socket, "picture", said) && strstr(said, "settings") != NULL);

	// Somebody wants to have it easier. Then only a sandbox stops a program.
	write_settings(settings, own, folder, "trust = all");
	for (int left = 200; left > 0 && look_now(socket).guarded == 0; left--) {
		usleep(50000);
	}
	display = wl_display_connect(socket);
	const struct view all = look(display);
	CHECK(all.guarded == GUARDED && look_from_sandbox(display, all.contexts, folder).guarded == 0);
	wl_display_disconnect(display);
	snprintf(what, sizeof(what), "run trusted %s --look %s/script", own, folder);
	CHECK(ask(folder, socket, what, said) && told(folder, "script") == GUARDED);

	int state;
	CHECK(kill(manager, SIGTERM) == 0 && waitpid(manager, &state, 0) == manager);
	CHECK(WIFEXITED(state) && WEXITSTATUS(state) == 0 && unlink(settings) == 0 && rmdir(folder) == 0);
	return EXIT_SUCCESS;
}
