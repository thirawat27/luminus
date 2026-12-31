// How a session begins, reads its settings again and ends: session <luminus>
// It is also a program that Luminus starts at the end: session --look <file> writes there that it saw the screens.
#define _GNU_SOURCE
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "program.h"

#define RED 0xffff0000

static char folder[] = "/tmp/luminus-session-XXXXXX";
static char own[256];

static void path_of(char path[128], const char *name) {
	snprintf(path, 128, "%s/%s", folder, name);
}

static void write_to(const char *name, const char *text, mode_t mode) {
	char path[128];
	path_of(path, name);
	FILE *file = fopen(path, "w");
	CHECK(file != NULL && fputs(text, file) >= 0 && fclose(file) == 0 && chmod(path, mode) == 0);
}

// What the programs have said so far.
static const char *said(void) {
	static char all[8192];
	char path[128];
	path_of(path, "said");
	FILE *file = fopen(path, "r");
	const size_t got = file != NULL ? fread(all, 1, sizeof(all) - 1, file) : 0;
	all[got] = '\0';
	if (file != NULL) {
		fclose(file);
	}
	return all;
}

static bool says(const char *what) {
	for (int left = 100; left > 0; left--) {
		if (strstr(said(), what) != NULL) {
			return true;
		}
		usleep(20000);
	}
	fprintf(stderr, "not said: %s\n%s", what, said());
	return false;
}

static double now(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

static void forget(void) {
	write_to("said", "", 0600);
}

// Programs of the system that only say what they were asked for.
static void pretend(const char *name, const char *more) {
	char text[512];
	snprintf(text, sizeof(text), "#!/bin/sh\necho \"%s $*\" >> %s/said\n%s", name, folder, more);
	write_to(name, text, 0700);
}

static struct program *start_with(const char *manager, const char *settings) {
	char path[128];
	forget();
	write_to("settings", settings, 0600);
	path_of(path, "settings");
	return program_start_with(manager, path);
}

static void tells_the_system(const char *manager) {
	static const char names[] = "WAYLAND_DISPLAY DISPLAY LUMINUS_SOCKET XDG_CURRENT_DESKTOP XDG_SESSION_TYPE XCURSOR_THEME "
		"XCURSOR_SIZE";
	char wanted[512];
	// Without a console it is no session by itself.
	struct program *program = start_with(manager, "titles = no\n");
	program_settle(program);
	program_end(program);
	CHECK(said()[0] == '\0');

	program = start_with(manager, "session = yes\ncursor theme = Trial\ncursor size = 32\n");
	snprintf(wanted, sizeof(wanted), "dbus-update-activation-environment --systemd %s\ntheme Trial 32\n", names);
	CHECK(says(wanted) && says("systemctl --user --quiet --no-block start luminus-session.target\n"));
	forget();
	program_end(program);
	snprintf(wanted, sizeof(wanted), "systemctl --user --quiet stop luminus-session.target\n"
		"dbus-update-activation-environment WAYLAND_DISPLAY= DISPLAY= LUMINUS_SOCKET= XDG_CURRENT_DESKTOP= "
		"XDG_SESSION_TYPE= XCURSOR_THEME= XCURSOR_SIZE=\ntheme Trial 32\n"
		"systemctl --user --quiet unset-environment %s\n", names);
	CHECK(strcmp(said(), wanted) == 0);
}

static bool is_at(struct program *program, int left, int top) {
	int box[4] = {0};
	for (int left_over = 20; left_over > 0; left_over--) {
		const struct shot shot = shot_screen(program);
		if (shot_find(&shot, RED, box) && box[0] == left && box[1] == top) {
			return true;
		}
		usleep(20000);
		program_settle(program);
	}
	fprintf(stderr, "it is at %d,%d\n", box[0], box[1]);
	return false;
}

static void reads_again(const char *manager) {
	char path[128], other[128];
	struct program *program = start_with(manager, "titles = no\ngap = 20\n");
	window_open(program, 300, 200, RED, "red");
	keys_press(program, 64, 105, 0); // Super+Left
	CHECK(is_at(program, 20, 20));
	// Through its name in another folder, where nobody watches it.
	path_of(path, "settings");
	path_of(other, "elsewhere/settings");
	CHECK(link(path, other) == 0);
	write_to("elsewhere/settings", "titles = no\ngap = 30\n", 0600);
	usleep(200000);
	CHECK(is_at(program, 20, 20));
	CHECK(kill(program->manager, SIGHUP) == 0);
	CHECK(is_at(program, 30, 30));
	program_end(program);
	CHECK(unlink(other) == 0);
}

static void ends(const char *manager) {
	char settings[1024];
	// They see the screens, and all of them are waited for.
	snprintf(settings, sizeof(settings), "end = echo forgotten >> %s/said\nend = none\n"
		"end = %s --look %s/said\nend = sleep 0.3; echo last >> %s/said\n", folder, own, folder, folder);
	struct program *program = start_with(manager, settings);
	CHECK(said()[0] == '\0');
	program_end(program);
	CHECK(strcmp(said(), "looked\nlast\n") == 0);

	// But not for ever, and not when somebody asks twice.
	double began = now();
	program = start_with(manager, "end = exec sleep 6\n");
	program_settle(program);
	began = now();
	program_end(program);
	CHECK(now() - began > 2.5 && now() - began < 5.5);
	program = start_with(manager, "end = exec sleep 6\n");
	program_settle(program);
	began = now();
	CHECK(kill(program->manager, SIGTERM) == 0);
	usleep(200000);
	program_end(program);
	CHECK(now() - began < 2.5);
}

static void tells_what_is_wrong(const char *manager) {
	struct program *program = start_with(manager, "session = yes\ngapp = 8\nfocus = 'no' & <b>\n");
	CHECK(strstr(said(), "notify-send") == NULL); // What shows it begins only now.
	usleep(1500000);
	CHECK(says("notify-send --app-name=Luminus -- 2 lines of the settings are wrong Line 2: There is no setting \"gapp\". "
		"Perhaps it is \"gap\"\n"));
	forget();
	write_to("settings", "session = yes\ntitles = no\n\nkey super+q = 'a' & <b>\n", 0600);
	CHECK(says("notify-send --app-name=Luminus -- A line of the settings is wrong Line 4: Nothing is called \"'a' &amp; "
		"&lt;b&gt;\"."));
	forget();
	write_to("settings", "session = yes\n", 0600);
	usleep(300000);
	write_to("settings", "session = yes\nnotices = no\ngapp = 8\n", 0600);
	usleep(300000);
	CHECK(said()[0] == '\0');
	program_end(program);
}

int main(int count, char *words[]) {
	if (count == 3 && strcmp(words[1], "--look") == 0) {
		struct wl_display *display = wl_display_connect(NULL);
		CHECK(display != NULL && wl_display_roundtrip(display) >= 0);
		wl_display_disconnect(display);
		FILE *file = fopen(words[2], "a");
		CHECK(file != NULL && fputs("looked\n", file) >= 0 && fclose(file) == 0);
		return EXIT_SUCCESS;
	}
	char programs[1024], line[128];
	CHECK(count == 2 && mkdtemp(folder) != NULL && readlink("/proc/self/exe", own, sizeof(own) - 1) > 0);
	snprintf(programs, sizeof(programs), "%s:%s", folder, getenv("PATH"));
	setenv("PATH", programs, 1);
	path_of(line, "elsewhere");
	CHECK(mkdir(line, 0700) == 0);
	snprintf(programs, sizeof(programs), "echo \"theme $XCURSOR_THEME $XCURSOR_SIZE\" >> %s/said\n", folder);
	pretend("dbus-update-activation-environment", programs);
	pretend("systemctl", "");
	pretend("notify-send", "");
	tells_the_system(words[1]);
	tells_what_is_wrong(words[1]);
	reads_again(words[1]);
	ends(words[1]);
	snprintf(line, sizeof(line), "rm -r %s", folder);
	CHECK(system(line) == 0);
	return EXIT_SUCCESS;
}
