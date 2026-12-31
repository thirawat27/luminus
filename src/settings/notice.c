#include "settings/notice.h"

#include <stdio.h>
#include <string.h>
#include <wayland-server-core.h>

#include "base/run.h"
#include "base/server.h"
#include "base/text.h"
#include "base/words.h"
#include "settings/settings.h"

static struct {
	struct server *server;
	struct wl_event_source *timer;
	char first[2 * WORDS_MESSAGE];
	int count;
} parts;

// As one word for the shell. What shows it takes some signs for orders.
static void add_word(struct text *line, const char *word) {
	text_add(line, " '");
	for (; *word != '\0'; word++) {
		switch (*word) {
		case '\'': text_add(line, "'\\''"); break;
		case '&': text_add(line, "&amp;"); break;
		case '<': text_add(line, "&lt;"); break;
		case '>': text_add(line, "&gt;"); break;
		default: text_add_bytes(line, word, 1); break;
		}
	}
	text_add(line, "'");
}

static int on_time(void *data) {
	char title[64] = "A line of the settings is wrong";
	struct text line = {0};
	if (parts.count == 0 || !parts.server->is_session || !settings()->notices) {
		return 0;
	}
	if (parts.count > 1) {
		snprintf(title, sizeof(title), "%d lines of the settings are wrong", parts.count);
	}
	text_add(&line, "if command -v notify-send > /dev/null; then exec notify-send --app-name=Luminus --");
	add_word(&line, title);
	add_word(&line, parts.first);
	text_add(&line, "; fi");
	if (!line.failed) {
		run(line.bytes);
	}
	text_finish(&line);
	return 0;
}

void notices_reset(void) {
	parts.count = 0;
}

void notices_add(const char *message) {
	if (parts.count++ == 0) {
		snprintf(parts.first, sizeof(parts.first), "%s", message);
	}
}

void notices_show(int after) {
	if (parts.timer != NULL) {
		wl_event_source_timer_update(parts.timer, parts.count > 0 ? after : 0);
	}
}

void notices_start(struct server *server) {
	parts.server = server;
	parts.timer = wl_event_loop_add_timer(server->loop, on_time, NULL);
}

void notices_finish(struct server *server) {
	if (parts.timer != NULL) {
		wl_event_source_remove(parts.timer);
		parts.timer = NULL;
	}
}
