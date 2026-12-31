#define _XOPEN_SOURCE 700 // for realpath
#include "settings/files.h"

#include <libgen.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <wayland-server-core.h>
#include <wlr/util/log.h>

#include "base/server.h"

enum { MOST = 256 }; // names, two for each file

static struct {
	int watch; // inotify, or -1
	struct wl_event_source *source;
	void (*changed)(void);
	char *names[MOST]; // without their folders
	int count;
} parts = {.watch = -1};

static bool is_named(const char *name) {
	for (int at = 0; at < parts.count; at++) {
		if (strcmp(parts.names[at], name) == 0) {
			return true;
		}
	}
	return false;
}

static int on_changed(int file, uint32_t mask, void *data) {
	char events[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
	ssize_t got;
	while ((got = read(file, events, sizeof(events))) > 0) {
		const struct inotify_event *event;
		for (const char *at = events; at < events + got; at += sizeof(*event) + event->len) {
			event = (const struct inotify_event *)at;
			if (event->len > 0 && is_named(event->name)) {
				parts.changed();
			}
		}
	}
	return 0;
}

// The folder, as many editors put a new file in the place of the old one.
static void watch_folder(const char *path) {
	char copy[PATH_MAX];
	const char *slash = strrchr(path, '/'), *name = slash != NULL ? slash + 1 : path;
	snprintf(copy, sizeof(copy), "%s", path);
	inotify_add_watch(parts.watch, dirname(copy), IN_CLOSE_WRITE | IN_MOVED_TO);
	if (!is_named(name) && parts.count < MOST && (parts.names[parts.count] = strdup(name)) != NULL) {
		parts.count++;
	}
}

void files_watch(const char *path) {
	char real[PATH_MAX];
	if (parts.watch >= 0) {
		watch_folder(path);
		// It may be a link to another folder, where somebody keeps all such files.
		if (realpath(path, real) != NULL) {
			watch_folder(real);
		}
	}
}

void files_reset(void) {
	while (parts.count > 0) {
		free(parts.names[--parts.count]);
	}
}

void files_start(struct server *server, void (*changed)(void)) {
	parts.changed = changed;
	parts.watch = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
	if (parts.watch < 0) {
		wlr_log_errno(WLR_ERROR, "New settings are only used after \"reload\"");
		return;
	}
	parts.source = wl_event_loop_add_fd(server->loop, parts.watch, WL_EVENT_READABLE, on_changed, NULL);
}

void files_finish(struct server *server) {
	files_reset();
	if (parts.source != NULL) {
		wl_event_source_remove(parts.source);
		parts.source = NULL;
	}
	if (parts.watch >= 0) {
		close(parts.watch);
		parts.watch = -1;
	}
}
