#define _GNU_SOURCE
#include "session.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wlr/util/log.h>

#include "base/run.h"
#include "base/server.h"
#include "programs/trust.h"
#include "settings/settings.h"

void session_become_plain(char *words[]) {
	static const char ending[] = "-plain";
	char path[PATH_MAX + sizeof(ending)];
	const ssize_t length = readlink("/proc/self/exe", path, PATH_MAX);
	if (!LUMINUS_EFFECTS || length <= 0) {
		return;
	}
	memcpy(path + length, ending, sizeof(ending));
	wlr_log(WLR_INFO, "Going on with %s, which needs no graphics card but shows no blur and no shadows", path);
	execv(path, words);
	wlr_log_errno(WLR_ERROR, "Cannot start it");
}

// What a program needs to find this display, and to look like the others on it.
#define NAMES "WAYLAND_DISPLAY DISPLAY LUMINUS_SOCKET XDG_CURRENT_DESKTOP XDG_SESSION_TYPE XCURSOR_THEME XCURSOR_SIZE"
#define HAS(program) "command -v " program " > /dev/null"
#define TARGET "luminus-session.target"

enum {
	UNTELL = 3000, // milliseconds, for systemd ends the programs of the target first
};

void session_tell(struct server *server) {
	const enum session kind = settings()->session;
	setenv("XDG_CURRENT_DESKTOP", "Luminus:wlroots", 0);
	setenv("XDG_SESSION_TYPE", "wayland", 1);
	if (kind == SESSION_NO || (kind == SESSION_CONSOLE && server->session == NULL)) {
		return; // It runs in a window of another desktop, whose programs go on there.
	}
	server->is_session = true;
	// What D-Bus and systemd start otherwise knows nothing of this display. Without systemd, or without its file, there is
	// no such target.
	run("if " HAS("dbus-update-activation-environment") "; then dbus-update-activation-environment --systemd " NAMES "; fi; "
		"if " HAS("systemctl") "; then exec systemctl --user --quiet --no-block start " TARGET " 2> /dev/null; fi");
	if (settings()->sharing) {
		trust_run("[ ! -e " LUMINUS_SHARE "/share.sh ] || exec sh " LUMINUS_SHARE "/share.sh");
	}
}

void session_untell(struct server *server) {
	if (!server->is_session) {
		return;
	}
	server->is_session = false;
	// D-Bus cannot forget a name, but it can be empty. systemd hears of that as well, so its turn comes afterwards.
	run_wait("if " HAS("systemctl") "; then systemctl --user --quiet stop " TARGET "; fi 2> /dev/null; "
		"if " HAS("dbus-update-activation-environment") "; then "
		"for name in " NAMES "; do set -- \"$@\" $name=; done; dbus-update-activation-environment \"$@\"; fi; "
		"if " HAS("systemctl") "; then systemctl --user --quiet unset-environment " NAMES "; fi 2> /dev/null", UNTELL);
}
